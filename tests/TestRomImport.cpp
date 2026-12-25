// TestRomImport.cpp - ROM real (.bin y .hex) -> paquete -> maquina.
//
// Recorre el mismo camino que la WebUI: `loadRawRomData` (lo que envia el
// arrastre y la importacion inteligente) y `convertRomToPackage` (lo que envia
// el conversor del gestor de Firmware). En los dos casos se comprueba que el
// paquete existe en disco, que el loader lo acepta, que aparece en los listados
// y que la maquina suena: el firmware de la ROM corre de verdad.
//
// La ROM del test es un programa MCS-48 escrito aqui mismo: alterna el DAC en
// P1 con un retardo DJNZ. No contiene codigo de terceros.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "firmware/FirmwarePackage.h"
#include "firmware/PackageLoader.h"
#include "firmware/demo/DemoFirmware.h"
#include "instrument/FlatParamStore.h"
#include "instrument/SynthEngineCore.h"
#include "plugin/Mcs48BridgeCommands.h"

namespace fs = std::filesystem;
using bdmcs48::instrument::FlatParamStore;
using bdmcs48::instrument::SynthEngineCore;

namespace {

int failures = 0;

void check(bool condition, const char* label, const std::string& detail = {}) {
    if (condition) {
        std::printf("  ok    %s\n", label);
        return;
    }
    ++failures;
    std::printf("  FAIL  %s%s%s\n", label, detail.empty() ? "" : " -> ", detail.c_str());
}

void setWorkspace(const std::string& path) {
#if defined(_WIN32)
    _putenv_s("ABDMCS48SE_WORKSPACE", path.c_str());
#else
    setenv("ABDMCS48SE_WORKSPACE", path.c_str(), 1);
#endif
}

std::string base64Encode(const std::vector<std::uint8_t>& bytes) {
    static const char* table = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    int buffer = 0;
    int bits = 0;
    for (std::uint8_t byte : bytes) {
        buffer = (buffer << 8) | byte;
        bits += 8;
        while (bits >= 6) {
            bits -= 6;
            out.push_back(table[(buffer >> bits) & 0x3F]);
        }
    }
    if (bits > 0) out.push_back(table[(buffer << (6 - bits)) & 0x3F]);
    while (out.size() % 4 != 0) out.push_back('=');
    return out;
}

// Intel HEX con registros de 16 bytes y checksum correcto.
std::string intelHex(const std::vector<std::uint8_t>& bytes) {
    std::string text;
    char line[80];
    for (std::size_t offset = 0; offset < bytes.size(); offset += 16) {
        const std::size_t count = std::min<std::size_t>(16, bytes.size() - offset);
        std::uint8_t checksum = static_cast<std::uint8_t>(count + (offset >> 8) + (offset & 0xFF));
        int written = std::snprintf(line, sizeof(line), ":%02X%04X00", static_cast<int>(count),
                                    static_cast<int>(offset));
        for (std::size_t i = 0; i < count; ++i) {
            checksum = static_cast<std::uint8_t>(checksum + bytes[offset + i]);
            written += std::snprintf(line + written, sizeof(line) - static_cast<std::size_t>(written),
                                     "%02X", bytes[offset + i]);
        }
        std::snprintf(line + written, sizeof(line) - static_cast<std::size_t>(written), "%02X\n",
                      static_cast<int>(static_cast<std::uint8_t>(-checksum)));
        text += line;
    }
    text += ":00000001FF\n";
    return text;
}

// MOV A,#5A / OUTL P1,A / MOV A,#C0 / OUTL P1,A / MOV R0,#FF /
// DJNZ R0,0x008 / JMP 0. Alterna el DAC con un retardo de ~1 kHz.
std::vector<std::uint8_t> programRom() {
    std::vector<std::uint8_t> rom(1024, 0x00);
    const std::uint8_t code[] = {0x23, 0x5A, 0x39, 0x23, 0xC0, 0x39, 0xB8, 0xFF, 0xE8, 0x00, 0x04, 0x00};
    std::copy(std::begin(code), std::end(code), rom.begin());
    return rom;
}

// ROM de 4096 bytes con codigo en los dos bancos. Banco 0 (0x000): SEL MB1 y
// JMP 0x000, que cae en 0x800. Banco 1 (0x800): alterna el DAC en P1 y vuelve
// al banco 0. Si el banco 1 no se cargase, la maquina no tocaria el DAC.
std::vector<std::uint8_t> bankedRom() {
    std::vector<std::uint8_t> rom(4096, 0x00);
    const std::uint8_t bank0[] = {0xF5, 0x04, 0x00};
    const std::uint8_t bank1[] = {0x23, 0x5A, 0x39, 0x23, 0xC0, 0x39,
                                  0xB8, 0xFF, 0xE8, 0x00, 0xE5, 0x04, 0x00};
    std::copy(std::begin(bank0), std::end(bank0), rom.begin());
    std::copy(std::begin(bank1), std::end(bank1), rom.begin() + 2048);
    return rom;
}

std::vector<std::uint8_t> readBytes(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(in),
                                     std::istreambuf_iterator<char>());
}

// El puente devuelve JSON: una cadena va entre comillas. El wrapper entrega a
// la pagina el valor ya desenvuelto, asi que el test hace lo mismo.
std::string bridge(const char* method, const std::string& args, SynthEngineCore& engine,
                   FlatParamStore& store) {
    std::string json = bdmcs48::plugin::handleBridgeCall(method, args, engine, store, 48000.0, 128);
    if (json.size() >= 2 && json.front() == '"' && json.back() == '"') {
        json = json.substr(1, json.size() - 2);
    }
    std::string plain;
    for (std::size_t i = 0; i < json.size(); ++i) {
        if (json[i] == '\\' && i + 1 < json.size()) {
            plain.push_back(json[++i]);
            continue;
        }
        plain.push_back(json[i]);
    }
    return plain;
}

double renderRms(SynthEngineCore& engine) {
    constexpr int kBlock = 128;
    std::vector<float> left(kBlock, 0.0f);
    std::vector<float> right(kBlock, 0.0f);
    float* pointers[2] = {left.data(), right.data()};
    double sumSquares = 0.0;
    int samples = 0;
    const auto noteOn = abd::synth::MidiEvent::noteOn(1, 60, 0.9f, 0);
    for (int block = 0; block < 40; ++block) {
        engine.processBlock(abd::synth::AudioBlockView(pointers, 2, kBlock), block == 0 ? &noteOn : nullptr,
                            block == 0 ? 1 : 0);
        if (block < 8) continue; // ataque y filtro de continua
        for (int i = 0; i < kBlock; ++i) {
            sumSquares += static_cast<double>(left[i]) * left[i];
        }
        samples += kBlock;
    }
    return samples > 0 ? std::sqrt(sumSquares / samples) : 0.0;
}

} // namespace

int main() {
    const fs::path workspace = fs::temp_directory_path() / "abdmcs48se-rom-import-test";
    std::error_code code;
    fs::remove_all(workspace, code);
    fs::create_directories(workspace, code);
    setWorkspace(workspace.string());

    const std::vector<std::uint8_t> rom = programRom();

    FlatParamStore store;
    store.resetToDefaults();
    SynthEngineCore engine;
    engine.bindFlatParamStore(store);
    engine.prepare(48000.0, 128);

    std::printf("[RomImport]\n");

    // 1. Camino de la WebUI: arrastre / importacion inteligente (base64).
    const std::string base64 = base64Encode(rom);
    const std::string rawError = bridge("loadRawRomData", "[\"tone.bin\",\"" + base64 + "\"]", engine, store);
    check(rawError.empty(), "loadRawRomData acepta la ROM", rawError);

    const std::string romList = bridge("listRomFiles", "[]", engine, store);
    check(romList.find("tone.rom") != std::string::npos, "la ROM queda en workspace/roms", romList);

    const std::string firmwareList = bridge("listFirmwares", "[]", engine, store);
    check(firmwareList.find("user/user-tone-") != std::string::npos,
          "el paquete aparece en el gestor de firmware", firmwareList);

    const double rms = renderRms(engine);
    check(rms > 1.0e-4, "la ROM importada suena", "rms=" + std::to_string(rms));

    // 2. Camino del conversor del drawer: .bin en disco con parametros JSON.
    const fs::path binPath = workspace / "converter-tone.bin";
    {
        std::ofstream out(binPath, std::ios::binary);
        out.write(reinterpret_cast<const char*>(rom.data()), static_cast<std::streamsize>(rom.size()));
    }
    const fs::path hexPath = workspace / "converter-tone.hex";
    {
        std::ofstream out(hexPath, std::ios::binary);
        const std::string text = intelHex(rom);
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
    }

    // El puente recibe un array con el JSON de parametros como unica cadena:
    // las comillas internas van escapadas, igual que hace JSON.stringify.
    const auto converterArgs = [](const std::string& path) {
        // Barras normales: el JSON interior no puede llevar '\' suelto.
        const std::string romPath = fs::path(path).generic_string();
        std::string json = "{\"romPath\":\"" + romPath + "\",\"packageId\":\"converter-tone\","
                           "\"packageName\":\"Conversor Tone\",\"packageVersion\":\"1.0.0\","
                           "\"author\":\"Test\",\"description\":\"Conversion de prueba\","
                           "\"license\":\"CC0-1.0\",\"cpuVariant\":\"8049\",\"clockHz\":6000000,"
                           "\"profile\":\"generic-mcs48\",\"bankCount\":1,\"bankSizeBytes\":2048,"
                           "\"addressBits\":12}";
        std::string escaped;
        for (char c : json) {
            if (c == '"' || c == '\\') escaped.push_back('\\');
            escaped.push_back(c);
        }
        return "[\"" + escaped + "\"]";
    };

    const std::string binError = bridge("convertRomToPackage", converterArgs(binPath.string()), engine, store);
    check(binError.empty(), "convertRomToPackage acepta .bin", binError);

    const fs::path packageDir = workspace / "firmwares" / "user" / "converter-tone";
    check(fs::exists(packageDir / "firmware.json"), "el paquete tiene manifiesto",
          (packageDir / "firmware.json").string());
    check(fs::exists(packageDir / "roms" / "program.rom"), "el paquete tiene la imagen de programa");

    const std::string loadError = bridge("loadFirmware", "[\"user/converter-tone\"]", engine, store);
    check(loadError.empty(), "loadFirmware instala el paquete convertido", loadError);
    check(renderRms(engine) > 1.0e-4, "el paquete convertido suena");

    // 3. Paquete real del generador del proyecto (bdmcs48se demo).
    std::string demoError;
    const bool demoWritten =
        bdmcs48::firmware::demo::writeDemoPackage((workspace / "firmwares" / "demo-tone").string(), demoError);
    check(demoWritten, "el generador escribe el paquete demo", demoError);
    const std::string demoList = bridge("listFirmwares", "[]", engine, store);
    check(demoList.find("\"demo-tone\"") != std::string::npos,
          "el paquete demo aparece en el listado", demoList);
    check(bridge("loadFirmware", "[\"demo-tone\"]", engine, store).empty(),
          "loadFirmware instala el paquete demo");
    check(renderRms(engine) > 1.0e-4, "el paquete demo suena");

    // 4. La misma ROM en Intel HEX produce los mismos bytes.
    const std::string hexError = bridge("convertRomToPackage", converterArgs(hexPath.string()), engine, store);
    check(hexError.empty(), "convertRomToPackage acepta .hex", hexError);
    check(fs::file_size(packageDir / "roms" / "program.rom", code) == rom.size(),
          "el .hex produce una imagen del mismo tamano");

    // 5. ROM real de 4096 bytes: se parte en los dos bancos de 2048, el loader
    //    la acepta y la maquina ejecuta el codigo del banco 1.
    const std::vector<std::uint8_t> bigRom = bankedRom();
    const std::string bigError =
        bridge("loadRawRomData", "[\"banked.bin\",\"" + base64Encode(bigRom) + "\"]", engine, store);
    check(bigError.empty(), "loadRawRomData acepta la ROM de 4096 bytes", bigError);

    fs::path bigDir;
    for (const auto& entry : fs::directory_iterator(workspace / "firmwares" / "user", code)) {
        if (fs::exists(entry.path() / "roms" / "program-bank1.rom")) bigDir = entry.path();
    }
    check(!bigDir.empty(), "la ROM de 4096 crea un paquete con dos bancos", bigDir.string());

    const std::vector<std::uint8_t> bank0 = readBytes(bigDir / "roms" / "program-bank0.rom");
    const std::vector<std::uint8_t> bank1 = readBytes(bigDir / "roms" / "program-bank1.rom");
    check(bank0.size() == 2048 && bank1.size() == 2048, "cada banco tiene 2048 bytes",
          std::to_string(bank0.size()) + " + " + std::to_string(bank1.size()));
    check(std::equal(bank0.begin(), bank0.end(), bigRom.begin()) &&
              std::equal(bank1.begin(), bank1.end(), bigRom.begin() + 2048),
          "los bancos son las dos mitades de la ROM");

    bdmcs48::firmware::LoadedPackage loaded;
    std::vector<bdmcs48::firmware::ValidationIssue> issues;
    const bool loaderOk = bdmcs48::firmware::PackageLoader::load(bigDir.string(), loaded, issues);
    check(loaderOk, "el loader valida el paquete de dos bancos",
          bdmcs48::firmware::FirmwarePackage::formatIssues(issues));
    check(loaded.images.size() == 2 && loaded.images[0].bank == 0 && loaded.images[1].bank == 1 &&
              loaded.images[0].data.size() == 2048 && loaded.images[1].data.size() == 2048,
          "el loader devuelve los dos bancos de 2048");

    // El banco 0 solo salta al banco 1: si el banco 1 no estuviera cargado, el
    // DAC no cambiaria y el RMS seria cero.
    check(renderRms(engine) > 1.0e-4, "la ROM de 4096 suena desde el banco 1");

    std::printf(failures == 0 ? "[RomImport] PASS\n" : "[RomImport] FAIL (%d)\n", failures);
    return failures == 0 ? 0 : 1;
}
