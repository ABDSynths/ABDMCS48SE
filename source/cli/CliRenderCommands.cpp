// CliRenderCommands.cpp - Subcomandos de render, WAV y servidor de diagnostico.

#include "cli/CliOptions.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include "core/MachineInstance.h"
#include "firmware/FirmwarePackage.h"
#include "firmware/PackageLoader.h"
#include "firmware/demo/DemoFirmware.h"
#include "firmware/demo/MonoVoiceFirmware.h"
#include "firmware/demo/EnhancedMonoVoiceFirmware.h"
#include "firmware/demo/WavetablePercussionFirmware.h"
#include "firmware/demo/MarioBrosFirmware.h"
#include "host/DiagnosticsProtocol.h"
#include "host/HttpServer.h"
#include "host/MachineHost.h"


namespace bdmcs48::cli {

bool writeWav(const std::string& path, const std::vector<float>& samples, std::uint32_t sampleRate,
              std::string& error) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream) {
        error = "no se pudo abrir '" + path + "' para escritura";
        return false;
    }

    const std::uint32_t dataBytes = static_cast<std::uint32_t>(samples.size() * 2);
    const std::uint32_t riffSize = 36 + dataBytes;

    const auto putU32 = [&stream](std::uint32_t value) {
        const unsigned char bytes[4] = {static_cast<unsigned char>(value & 0xff),
                                       static_cast<unsigned char>((value >> 8) & 0xff),
                                       static_cast<unsigned char>((value >> 16) & 0xff),
                                       static_cast<unsigned char>((value >> 24) & 0xff)};
        stream.write(reinterpret_cast<const char*>(bytes), 4);
    };
    const auto putU16 = [&stream](std::uint16_t value) {
        const unsigned char bytes[2] = {static_cast<unsigned char>(value & 0xff),
                                       static_cast<unsigned char>((value >> 8) & 0xff)};
        stream.write(reinterpret_cast<const char*>(bytes), 2);
    };

    stream.write("RIFF", 4);
    putU32(riffSize);
    stream.write("WAVE", 4);
    stream.write("fmt ", 4);
    putU32(16);
    putU16(1);
    putU16(1);
    putU32(sampleRate);
    putU32(sampleRate * 2);
    putU16(2);
    putU16(16);
    stream.write("data", 4);
    putU32(dataBytes);

    for (const float sample : samples) {
        float clamped = std::clamp(sample, -1.0f, 1.0f);
        const auto value = static_cast<std::int16_t>(std::lround(clamped * 32767.0f));
        putU16(static_cast<std::uint16_t>(value));
    }
    stream.flush();
    if (!stream) {
        error = "fallo al escribir '" + path + "'";
        return false;
    }
    return true;
}

int commandRender(const std::vector<std::string>& args) {
    Options options;
    std::string error;
    if (!parseOptions(args, options, error)) {
        std::cerr << "[ERROR] " << error << "\n";
        return 2;
    }
    if (options.package.empty()) {
        std::cerr << "[ERROR] falta el paquete\n";
        return 2;
    }
    if (options.output.empty()) {
        std::cerr << "[ERROR] falta el fichero de salida (--salida)\n";
        return 2;
    }

    bdmcs48::host::MachineHost host({options.sampleRate, kDefaultBlockSize});
    if (!host.loadPackage(options.package, error)) {
        std::cerr << "[ERROR] " << error << "\n";
        return 1;
    }

    const std::size_t totalFrames = static_cast<std::size_t>(options.seconds) * options.sampleRate;
    std::vector<float> samples(totalFrames, 0.0f);

    std::size_t rendered = 0;
    while (rendered < totalFrames) {
        const std::uint32_t block = static_cast<std::uint32_t>(
            std::min<std::size_t>(kDefaultBlockSize, totalFrames - rendered));
        float* outputs[1] = {samples.data() + rendered};
        host.renderBlock(block, outputs, 1);
        rendered += block;
    }
    host.service();

    if (!writeWav(options.output, samples, options.sampleRate, error)) {
        std::cerr << "[ERROR] " << error << "\n";
        return 1;
    }
    std::cout << "[OK] " << options.output << " (" << samples.size() << " muestras a "
              << options.sampleRate << " Hz)\n";
    return 0;
}

int commandServe(const std::vector<std::string>& args) {
    Options options;
    std::string error;
    if (!parseOptions(args, options, error)) {
        std::cerr << "[ERROR] " << error << "\n";
        return 2;
    }
    if (options.package.empty()) {
        std::cerr << "[ERROR] falta el paquete\n";
        return 2;
    }

    bdmcs48::host::MachineHost host({options.sampleRate, kDefaultBlockSize});
    if (!host.loadPackage(options.package, error)) {
        std::cerr << "[ERROR] " << error << "\n";
        return 1;
    }

    std::string webviewRoot = options.webview;
    if (webviewRoot.empty()) {
        webviewRoot = "webview";
    }

    bdmcs48::host::HttpServer server;
    const bool started = server.start(
        options.port, webviewRoot,
        [&host](const bdmcs48::host::HttpRequest& request, bdmcs48::host::HttpResponse& response) {
            if (request.path == "/api/diagnostics") {
                bdmcs48::core::MachineSnapshot snapshot;
                host.snapshot(snapshot);
                response.status = 200;
                response.contentType = "application/json; charset=utf-8";
                response.body = bdmcs48::host::buildDiagnosticsJson(host.context(), snapshot, host.status());
                return true;
            }
            if (request.path == "/api/logs") {
                response.status = 200;
                response.contentType = "application/json; charset=utf-8";
                response.body = bdmcs48::host::buildLogJson(host.logBus(), 64);
                return true;
            }
            return false;
        },
        error);
    if (!started) {
        std::cerr << "[ERROR] " << error << "\n";
        return 1;
    }

    std::cout << "[OK] servidor en http://127.0.0.1:" << server.port() << "/\n";
    std::cout << "     diagnostico: http://127.0.0.1:" << server.port() << "/api/diagnostics\n";
    std::cout << "     registros:    http://127.0.0.1:" << server.port() << "/api/logs\n";
    std::cout << "     Ctrl+C para salir.\n";

    const auto blockDuration = std::chrono::microseconds(
        (static_cast<std::uint64_t>(kDefaultBlockSize) * 1000000ull) / options.sampleRate);
    std::vector<float> buffer(kDefaultBlockSize, 0.0f);
    float* outputs[1] = {buffer.data()};
    while (true) {
        const auto start = std::chrono::steady_clock::now();
        host.renderBlock(kDefaultBlockSize, outputs, 1);
        host.service();
        const auto elapsed = std::chrono::steady_clock::now() - start;
        if (elapsed < blockDuration) {
            std::this_thread::sleep_for(blockDuration - elapsed);
        }
    }
    return 0;
}


} // namespace bdmcs48::cli
