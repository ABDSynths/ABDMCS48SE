// WavetablePercussionFirmware.cpp - Implementacion de la ROM musical para MCS-48.
//
// Sintesis de percusion lo-fi (Kick, Snare, Hi-Hat) y oscilador wavetable
// multimodo mediante MOVP3 sobre tablas en ROM (pagina 3).
//
// Codigo original y limpio disenado para ABDMCS48SE.

#include "firmware/demo/WavetablePercussionFirmware.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <vector>

#include "firmware/FirmwarePackage.h"
#include "firmware/Sha256.h"
#include "firmware/demo/WavetablePercussionInternal.h"

namespace bdmcs48::firmware::demo {
namespace {

namespace fs = std::filesystem;

constexpr std::size_t kBankSize = 2048;

std::string buildManifest(const std::string& bank0Hash) {
    std::string json;
    json += "{\n";
    json += "  \"format\": \"bdmcs48se-firmware\",\n";
    json += "  \"formatVersion\": 1,\n";
    json += "  \"id\": \"mcs48.musical.wavetable_percussion\",\n";
    json += "  \"name\": \"MCS-48 Lo-Fi Percussion & Wavetable Synth\",\n";
    json += "  \"version\": \"1.0.0\",\n";
    json += "  \"author\": \"ABDMCS48SE Clean-Room Team\",\n";
    json += "  \"description\": \"Sintetizador musical para MCS-48 con percusion lo-fi (Kick, Snare, HiHat) y oscilador wavetable multimodo mediante MOVP3.\",\n";
    json += "  \"license\": \"CC0-1.0\",\n";
    json += "  \"provenance\": \"Microcodigo propio original escrito a mano.\",\n";
    json += "  \"machine\": {\n";
    json += "    \"profile\": \"generic-mcs48\",\n";
    json += "    \"cpu\": { \"family\": \"mcs48\", \"variant\": \"8049\", \"clockHz\": 6000000 },\n";
    json += "    \"programMemory\": { \"addressBits\": 12, \"bankSizeBytes\": 2048, \"bankCount\": 2 }\n";
    json += "  },\n";
    json += "  \"images\": [\n";
    json += "    {\n";
    json += "      \"id\": \"program-bank0\",\n";
    json += "      \"file\": \"roms/wavetable_percussion.rom\",\n";
    json += "      \"region\": \"program\",\n";
    json += "      \"bank\": 0,\n";
    json += "      \"offset\": 0,\n";
    json += "      \"size\": 2048,\n";
    json += "      \"sha256\": \"" + bank0Hash + "\"\n";
    json += "    }\n";
    json += "  ],\n";
    json += "  \"inputs\": [\n";
    json += "    { \"id\": \"latch0\", \"type\": \"latch\", \"index\": 0, \"bits\": 8 },\n";
    json += "    { \"id\": \"latch1\", \"type\": \"latch\", \"index\": 1, \"bits\": 8 }\n";
    json += "  ],\n";
    json += "  \"outputs\": [\n";
    json += "    { \"id\": \"audio\", \"type\": \"mono_stream\" }\n";
    json += "  ],\n";
    json += "  \"parameters\": [\n";
    json += "    { \"id\": \"engine_clock\", \"type\": \"float\", \"minimum\": 0.0625, \"maximum\": 8.0, \"initial\": 1.0, \"hostAutomatable\": true }\n";
    json += "  ]\n";
    json += "}\n";
    return json;
}

bool writeBinaryFile(const fs::path& path, const std::vector<std::uint8_t>& data, std::string& error) {
    std::error_code code;
    fs::create_directories(path.parent_path(), code);
    if (code) {
        error = "no se pudo crear directorio '" + path.parent_path().string() + "'";
        return false;
    }
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream) {
        error = "no se pudo abrir '" + path.string() + "'";
        return false;
    }
    if (!data.empty()) {
        stream.write(reinterpret_cast<const char*>(data.data()),
                     static_cast<std::streamsize>(data.size()));
    }
    return true;
}

bool writeTextFile(const fs::path& path, const std::string& text, std::string& error) {
    std::error_code code;
    if (path.has_parent_path()) {
        fs::create_directories(path.parent_path(), code);
    }
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream) {
        error = "no se pudo abrir '" + path.string() + "'";
        return false;
    }
    stream.write(text.data(), static_cast<std::streamsize>(text.size()));
    return true;
}

} // namespace

const std::vector<WavetablePercussionImage>& wavetablePercussionImages() {
    static const std::vector<WavetablePercussionImage> images = [] {
        std::vector<WavetablePercussionImage> result;
        const std::vector<std::uint8_t> b0 = detail::buildProgramBank();
        result.push_back(WavetablePercussionImage{"program-bank0", "program", 0, 0, b0});
        return result;
    }();
    return images;
}

std::string wavetablePercussionDescription() {
    return "Sintetizador musical MCS-48 con percusion lo-fi y oscilador wavetable.\n"
           "\n"
           "Canales de control:\n"
           "  Puerto 2 (Latch 1): Modo de sonido (bits 7-6) y Pitch (bits 0-4)\n"
           "    00xxxxxx: Wavetable Synth (Senoidal, Triangular, Sierra, Chime)\n"
           "    01xxxxxx: Lo-Fi Kick Drum (Bombo descendente)\n"
           "    10xxxxxx: Lo-Fi Snare Drum (Caja con LFSR de ruido)\n"
           "    11xxxxxx: Lo-Fi Hi-Hat (Platillo metalico con modulacion de anillo)\n"
           "  Puerto 1 (Latch 0): Selector de tabla de onda (bits 0-1) para modo Wavetable\n"
           "\n"
           "Tablas de onda en ROM (Pagina 3, direccion 0x0300) leidas mediante instruccion nativa MOVP3.\n";
}

LoadedPackage wavetablePercussionPackage() {
    const std::vector<WavetablePercussionImage>& images = wavetablePercussionImages();

    LoadedPackage package;
    std::vector<ValidationIssue> issues;
    const std::string text = buildManifest(Sha256::hexOf(images[0].data));
    if (!FirmwarePackage::parseManifest(text, package.manifest, issues)) {
        return {};
    }

    LoadedImage img;
    img.id = images[0].id;
    img.region = images[0].region;
    img.bank = images[0].bank;
    img.offset = images[0].offset;
    img.data = images[0].data;
    package.images.push_back(std::move(img));

    return package;
}

bool writeWavetablePercussionPackage(const std::string& directory, std::string& error) {
    const std::vector<WavetablePercussionImage>& images = wavetablePercussionImages();
    const fs::path root(directory);
    const fs::path roms = root / "roms";

    for (const auto& image : images) {
        const fs::path path = roms / (image.id == "program-bank0" ? "wavetable_percussion.rom" : (image.id + ".rom"));
        if (!writeBinaryFile(path, image.data, error)) {
            return false;
        }
    }

    const std::string manifest = buildManifest(Sha256::hexOf(images[0].data));
    return writeTextFile(root / "firmware.json", manifest, error);
}

} // namespace bdmcs48::firmware::demo
