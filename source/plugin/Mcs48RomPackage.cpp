// Mcs48RomPackage.cpp - ROM real -> paquete de firmware -> maquina.
//
// El paquete es el mismo formato que escribe `bdmcs48se demo`: firmware.json
// mas imagenes en roms/ con su SHA-256. Aqui no se valida a mano: se escribe y
// acto seguido PackageLoader lo vuelve a leer. Si el loader no lo acepta, el
// error llega tal cual a la pagina.

#include "plugin/Mcs48RomImport.h"

#include "plugin/Mcs48BridgeStorage.h"

#include "firmware/FirmwarePackage.h"
#include "firmware/PackageLoader.h"
#include "firmware/Sha256.h"
#include "host/MachineHost.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace bdmcs48::plugin
{
namespace
{

struct RomImage {
    std::string id;
    std::string file;
    std::uint32_t bank = 0;
    std::uint32_t size = 0;
    std::string sha256;
};

bool readRomBytes(const fs::path& path, std::vector<std::uint8_t>& out, std::string& error)
{
    std::error_code code;
    const auto length = fs::file_size(path, code);
    if (code || length == 0 || length > 16u * 1024u * 1024u)
    {
        error = "Tamano de ROM invalido: " + path.string();
        return false;
    }
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
    {
        error = "No se pudo leer la ROM: " + path.string();
        return false;
    }
    out.assign(static_cast<std::size_t>(length), 0);
    stream.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(out.size()));
    return stream.good() || stream.eof();
}

bool readTextFile(const fs::path& path, std::string& out, std::string& error)
{
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
    {
        error = "No se pudo leer la ROM: " + path.string();
        return false;
    }
    out.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
    if (out.empty())
    {
        error = "La ROM esta vacia: " + path.string();
        return false;
    }
    return true;
}

bool writeBytes(const fs::path& path, const std::vector<std::uint8_t>& data, std::string& error)
{
    std::error_code code;
    fs::create_directories(path.parent_path(), code);
    if (code)
    {
        error = "No se pudo crear " + path.parent_path().string();
        return false;
    }
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream)
    {
        error = "No se pudo escribir " + path.string();
        return false;
    }
    if (!data.empty())
        stream.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    return stream.good();
}

bool writeText(const fs::path& path, const std::string& text, std::string& error)
{
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream)
    {
        error = "No se pudo escribir " + path.string();
        return false;
    }
    stream.write(text.data(), static_cast<std::streamsize>(text.size()));
    return stream.good();
}

std::string manifestText(const RomPackageSpec& spec, const std::vector<RomImage>& images)
{
    std::string json;
    json += "{\n";
    json += "  \"format\": \"bdmcs48se-firmware\",\n";
    json += "  \"formatVersion\": 1,\n";
    json += "  \"id\": \"" + escapeJsonText(spec.packageId) + "\",\n";
    json += "  \"name\": \"" + escapeJsonText(spec.packageName) + "\",\n";
    json += "  \"version\": \"" + escapeJsonText(spec.packageVersion.empty() ? "1.0.0" : spec.packageVersion) + "\",\n";
    json += "  \"author\": \"" + escapeJsonText(spec.author) + "\",\n";
    json += "  \"description\": \"" + escapeJsonText(spec.description) + "\",\n";
    json += "  \"license\": \"" + escapeJsonText(spec.license.empty() ? "CC0-1.0" : spec.license) + "\",\n";
    json += "  \"provenance\": \"" + escapeJsonText(spec.provenance) + "\",\n";
    json += "  \"machine\": {\n";
    json += "    \"profile\": \"generic-mcs48\",\n";
    json += "    \"cpu\": { \"family\": \"mcs48\", \"variant\": \"" + escapeJsonText(spec.cpuVariant) +
            "\", \"clockHz\": " + std::to_string(spec.clockHz) + " },\n";
    json += "    \"programMemory\": { \"addressBits\": 12, \"bankSizeBytes\": 2048, \"bankCount\": 2 }\n";
    json += "  },\n";
    json += "  \"images\": [\n";
    for (std::size_t i = 0; i < images.size(); ++i)
    {
        const RomImage& image = images[i];
        json += "    { \"id\": \"" + image.id + "\", \"file\": \"roms/" + image.file +
                "\", \"region\": \"program\", \"bank\": " + std::to_string(image.bank) +
                ", \"offset\": 0, \"size\": " + std::to_string(image.size) +
                ", \"sha256\": \"" + image.sha256 + "\" }" + (i + 1 < images.size() ? ",\n" : "\n");
    }
    json += "  ],\n";
    json += "  \"inputs\": [],\n";
    json += "  \"outputs\": [ { \"id\": \"audio\", \"type\": \"mono_stream\" } ],\n";
    json += "  \"parameters\": [ { \"id\": \"engine_clock\", \"type\": \"float\", \"minimum\": 0.0625, "
            "\"maximum\": 8.0, \"initial\": 1.0, \"hostAutomatable\": true } ]\n";
    json += "}\n";
    return json;
}

std::string normalizeVariant(std::string_view variant)
{
    const std::string text(variant);
    return bdmcs48::firmware::FirmwarePackage::isKnownCpuVariant(text) ? text : std::string("8049");
}

} // namespace

std::string convertRomToPackage(const RomPackageSpec& spec, std::string& packageDir)
{
    packageDir.clear();
    std::string error;

    std::vector<std::uint8_t> rom;
    const std::string extension = fs::path(spec.romPath).extension().string();
    if (extension == ".hex" || extension == ".HEX")
    {
        std::string text;
        if (!readTextFile(spec.romPath, text, error)) return error;
        if (!decodeIntelHex(text, rom, error)) return error;
    }
    else if (!readRomBytes(spec.romPath, rom, error))
    {
        return error;
    }
    if (rom.size() != 1024 && rom.size() != 2048 && rom.size() != 4096)
        return "Tamano de ROM invalido: " + std::to_string(rom.size()) + " bytes (esperado 1024, 2048 o 4096).";

    RomPackageSpec normalized = spec;
    normalized.packageId = sanitizePackageId(spec.packageId);
    if (normalized.packageId.empty()) normalized.packageId = sanitizePackageId(fs::path(spec.romPath).stem().string());
    if (normalized.packageId.empty()) return "El paquete necesita un id valido.";
    if (normalized.packageName.empty()) normalized.packageName = fs::path(spec.romPath).stem().string();
    normalized.cpuVariant = normalizeVariant(spec.cpuVariant);
    normalized.clockHz = std::clamp(spec.clockHz, 1000, 20'000'000);

    const fs::path dir = ensureDir(workspaceDir() / "firmwares" / "user" / normalized.packageId);
    const fs::path romsDir = ensureDir(dir / "roms");

    std::vector<RomImage> images;
    if (rom.size() <= 2048)
    {
        RomImage image{"program", "program.rom", 0, static_cast<std::uint32_t>(rom.size()), ""};
        if (!writeBytes(romsDir / image.file, rom, error)) return error;
        image.sha256 = bdmcs48::firmware::Sha256::hexOf(rom);
        images.push_back(image);
    }
    else
    {
        const std::vector<std::uint8_t> bank0(rom.begin(), rom.begin() + 2048);
        const std::vector<std::uint8_t> bank1(rom.begin() + 2048, rom.end());
        for (int bank = 0; bank < 2; ++bank)
        {
            const auto& data = bank == 0 ? bank0 : bank1;
            RomImage image{bank == 0 ? "program-bank0" : "program-bank1",
                           bank == 0 ? "program-bank0.rom" : "program-bank1.rom",
                           static_cast<std::uint32_t>(bank),
                           static_cast<std::uint32_t>(data.size()), ""};
            if (!writeBytes(romsDir / image.file, data, error)) return error;
            image.sha256 = bdmcs48::firmware::Sha256::hexOf(data);
            images.push_back(image);
        }
    }

    const std::string manifest = manifestText(normalized, images);
    if (!writeText(dir / bdmcs48::firmware::PackageLoader::kManifestFileName, manifest, error)) return error;

    // El loader es el juez: si el paquete no se puede cargar, no se publica.
    bdmcs48::firmware::LoadedPackage loaded;
    std::vector<bdmcs48::firmware::ValidationIssue> issues;
    if (!bdmcs48::firmware::PackageLoader::load(dir.string(), loaded, issues))
        return bdmcs48::firmware::FirmwarePackage::formatIssues(issues);

    packageDir = dir.string();
    return "";
}

std::string importRawRom(std::string_view fileName, std::string_view payload,
                         bdmcs48::host::MachineHost& host)
{
    std::vector<std::uint8_t> rom;
    std::string error;
    if (!decodeRomPayload(fileName, payload, rom, error)) return error;
    if (rom.size() != 1024 && rom.size() != 2048 && rom.size() != 4096)
        return "Tamano de ROM invalido: " + std::to_string(rom.size()) + " bytes (esperado 1024, 2048 o 4096).";

    const std::string stem = fs::path(sanitizeFileName(fileName)).stem().string();
    const std::string hash = bdmcs48::firmware::Sha256::hexOf(rom);
    const fs::path stored = ensureDir(workspaceDir() / "roms") / (stem + ".rom");
    if (!writeBytes(stored, rom, error)) return error;

    RomPackageSpec spec;
    spec.romPath = stored.string();
    spec.packageId = "user-" + sanitizePackageId(stem) + "-" + hash.substr(0, 8);
    spec.packageName = "ROM " + stem;
    spec.description = "Paquete generado al importar la ROM " + stem + ".";
    spec.author = "BDMCS48SE";
    spec.provenance = "ROM importada por el usuario; sha256 " + hash;

    std::string packageDir;
    if (const std::string failure = convertRomToPackage(spec, packageDir); !failure.empty()) return failure;

    // Hilo de control: el intercambio solo admite una maquina pendiente. Si la
    // actual aun no la consumio el hilo de audio (motor recien preparado), hay
    // que consumirla antes de publicar la nueva: un bloque de una muestra basta.
    host.service();
    float scratch[1] = {0.0f};
    float* outputs[1] = {scratch};
    host.renderBlock(1, outputs, 1);
    return host.loadPackage(packageDir, error) ? std::string() : error;
}

} // namespace bdmcs48::plugin
