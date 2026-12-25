// TestAudioSupport.h - Helpers compartidos por los tests de invariantes de audio.
//
// El contador de reservas es una variable inline: la sustituci\u00f3n de operator
// new vive en TestAudioInvariants.cpp (una sola unidad) y las tres unidades de
// test comparten el mismo contador. Sin sanitizers la ventana se abre con
// gCountAllocations; con ASan/TSan el operator new del runtime manda y el
// contador queda a cero, igual que antes de dividir el fichero.

#pragma once

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "TestFramework.h"

#include "core/CommandQueue.h"
#include "core/Diagnostics.h"
#include "core/ProgramMemory.h"
#include "firmware/demo/DemoFirmware.h"
#include "host/MachineHost.h"
#include "machines/GenericMcs48Machine.h"
#include "machines/MachineFactory.h"

using bdmcs48::core::CommandQueue;
using bdmcs48::core::EngineStatus;
using bdmcs48::core::LogBus;
using bdmcs48::core::LogRecord;
using bdmcs48::core::MachineSnapshot;
using bdmcs48::core::SnapshotChannel;
using bdmcs48::host::MachineHost;

namespace testsupport {

namespace fs = std::filesystem;

inline std::atomic<bool> gCountAllocations{false};
inline std::atomic<std::uint64_t> gAllocationCount{0};

inline bool allFinite(const std::vector<float>& samples) {
    for (float sample : samples) {
        if (!std::isfinite(sample)) {
            return false;
        }
    }
    return true;
}

inline bool allEqual(const std::vector<float>& samples) {
    for (float sample : samples) {
        if (sample != samples.front()) {
            return false;
        }
    }
    return !samples.empty();
}

inline std::vector<float> render(bdmcs48::host::MachineHost& host, std::uint32_t frames,
                                 std::uint32_t blockSize) {
    std::vector<float> samples;
    samples.reserve(frames);
    std::vector<float> buffer(blockSize, 0.0f);
    std::uint32_t rendered = 0;
    while (rendered < frames) {
        const std::uint32_t count = frames - rendered < blockSize ? frames - rendered : blockSize;
        std::fill(buffer.begin(), buffer.end(), 0.0f);
        float* outputs[1] = {buffer.data()};
        host.renderBlock(count, outputs, 1);
        host.service();
        samples.insert(samples.end(), buffer.begin(), buffer.begin() + count);
        rendered += count;
    }
    return samples;
}

// Paquete de demostracion en disco, en un directorio temporal propio.
struct TempPackage {
    fs::path root;

    TempPackage() {
        static std::atomic<unsigned> counter{0};
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        root = fs::temp_directory_path() /
               ("bdmcs48se-invariants-" + std::to_string(stamp) + "-" +
                std::to_string(counter.fetch_add(1)));
        std::error_code code;
        fs::remove_all(root, code);
    }

    ~TempPackage() {
        std::error_code code;
        fs::remove_all(root, code);
    }

    bool write(std::string& error) const {
        return bdmcs48::firmware::demo::writeDemoPackage(root.string(), error);
    }
};

// Invierte un byte de la imagen indicada para romper el SHA-256 del manifiesto.
inline bool corruptImage(const fs::path& root, const std::string& imageId, std::string& error) {
    const fs::path path = root / "roms" / (imageId + ".rom");
    std::fstream file(path, std::ios::in | std::ios::out | std::ios::binary);
    if (!file.is_open()) {
        error = "no se pudo abrir " + path.string();
        return false;
    }
    char byte = 0;
    file.read(&byte, 1);
    if (!file) {
        error = "no se pudo leer " + path.string();
        return false;
    }
    byte = static_cast<char>(~static_cast<unsigned char>(byte));
    file.seekp(0);
    file.write(&byte, 1);
    file.flush();
    return static_cast<bool>(file);
}

} // namespace testsupport
