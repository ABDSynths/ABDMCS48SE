// CliDemoCommands.cpp - Subcomandos que escriben paquetes de demostracion.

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

int commandDemo(const std::vector<std::string>& args) {
    Options options;
    std::string error;
    if (!parseOptions(args, options, error)) {
        std::cerr << "[ERROR] " << error << "\n";
        return 2;
    }
    if (options.package.empty()) {
        std::cerr << "[ERROR] falta el directorio de destino\n";
        return 2;
    }
    if (!bdmcs48::firmware::demo::writeDemoPackage(options.package, error)) {
        std::cerr << "[ERROR] " << error << "\n";
        return 1;
    }
    std::cout << "[OK] paquete de demostracion escrito en " << options.package << "\n";
    std::cout << bdmcs48::firmware::demo::demoDescription();
    return 0;
}

int commandEnhanced(const std::vector<std::string>& args) {
    Options options;
    std::string error;
    if (!parseOptions(args, options, error)) {
        std::cerr << "[ERROR] " << error << "\n";
        return 2;
    }
    if (options.package.empty()) {
        std::cerr << "[ERROR] falta el directorio de destino\n";
        return 2;
    }
    if (!bdmcs48::firmware::demo::writeEnhancedMonoVoicePackage(options.package, error)) {
        std::cerr << "[ERROR] " << error << "\n";
        return 1;
    }
    std::cout << "[OK] paquete de voz mejorada escrito en " << options.package << "\n";
    std::cout << bdmcs48::firmware::demo::enhancedMonoVoiceDescription();
    return 0;
}

int commandWavetable(const std::vector<std::string>& args) {
    Options options;
    std::string error;
    if (!parseOptions(args, options, error)) {
        std::cerr << "[ERROR] " << error << "\n";
        return 2;
    }
    if (options.package.empty()) {
        std::cerr << "[ERROR] falta el directorio de destino\n";
        return 2;
    }
    if (!bdmcs48::firmware::demo::writeWavetablePercussionPackage(options.package, error)) {
        std::cerr << "[ERROR] " << error << "\n";
        return 1;
    }
    std::cout << "[OK] paquete de percusion y wavetable escrito en " << options.package << "\n";
    std::cout << bdmcs48::firmware::demo::wavetablePercussionDescription();
    return 0;
}

int commandMono(const std::vector<std::string>& args) {
    Options options;
    std::string error;
    if (!parseOptions(args, options, error)) {
        std::cerr << "[ERROR] " << error << "\n";
        return 2;
    }
    if (options.package.empty()) {
        std::cerr << "[ERROR] falta el directorio de destino\n";
        return 2;
    }
    if (!bdmcs48::firmware::demo::writeMonoVoicePackage(options.package, error)) {
        std::cerr << "[ERROR] " << error << "\n";
        return 1;
    }
    std::cout << "[OK] paquete de voz monofonica escrito en " << options.package << "\n";
    std::cout << bdmcs48::firmware::demo::monoVoiceDescription();
    return 0;
}

int commandMario(const std::vector<std::string>& args) {
    Options options;
    std::string error;
    if (!parseOptions(args, options, error)) {
        std::cerr << "[ERROR] " << error << "\n";
        return 2;
    }
    if (options.package.empty()) {
        std::cerr << "[ERROR] falta el directorio de destino\n";
        return 2;
    }
    if (!bdmcs48::firmware::demo::writeMarioBrosPackage(options.package, error)) {
        std::cerr << "[ERROR] " << error << "\n";
        return 1;
    }
    std::cout << "[OK] paquete de efectos Mario Bros escrito en " << options.package << "\n";
    std::cout << bdmcs48::firmware::demo::marioBrosDescription();
    return 0;
}

int commandInspect(const std::vector<std::string>& args) {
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

    bdmcs48::firmware::LoadedPackage package;
    std::vector<bdmcs48::firmware::ValidationIssue> issues;
    if (!bdmcs48::firmware::PackageLoader::load(options.package, package, issues)) {
        std::cerr << "[ERROR] el paquete no es valido: "
                  << bdmcs48::firmware::FirmwarePackage::formatIssues(issues) << "\n";
        return 1;
    }

    const auto& manifest = package.manifest;
    std::cout << "id:       " << manifest.id << "\n";
    std::cout << "nombre:   " << manifest.name << "\n";
    std::cout << "version:  " << manifest.version << "\n";
    std::cout << "autor:    " << manifest.author << "\n";
    std::cout << "licencia: " << manifest.license << "\n";
    std::cout << "perfil:   " << manifest.machine.profile << "\n";
    std::cout << "cpu:      " << manifest.machine.cpu.variant << " @ " << manifest.machine.cpu.clockHz
              << " Hz\n";
    std::cout << "programa: " << manifest.machine.programMemory.addressBits << " bits, "
              << manifest.machine.programMemory.bankCount << " bancos de "
              << manifest.machine.programMemory.bankSizeBytes << " bytes\n";
    std::cout << "imagenes: " << package.images.size() << "\n";
    for (const auto& image : package.images) {
        std::cout << "  - " << image.id << " [" << image.region << "] banco " << image.bank << " offset 0x"
                  << std::hex << image.offset << std::dec << ", " << image.data.size() << " bytes\n";
    }
    std::cout << "entradas: " << manifest.inputs.size() << ", salidas: " << manifest.outputs.size()
              << ", parametros: " << manifest.parameters.size() << "\n";
    return 0;
}

int commandDiagnose(const std::vector<std::string>& args) {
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

    std::vector<float> buffer(kDefaultBlockSize);
    float* outputs[1] = {buffer.data()};
    std::uint32_t remaining = options.frames;
    while (remaining > 0) {
        const std::uint32_t block = remaining < kDefaultBlockSize ? remaining : kDefaultBlockSize;
        host.renderBlock(block, outputs, 1);
        remaining -= block;
    }
    host.service();

    bdmcs48::core::MachineSnapshot snapshot;
    host.snapshot(snapshot);
    std::cout << bdmcs48::host::buildDiagnosticsJson(host.context(), snapshot, host.status());
    return 0;
}


} // namespace bdmcs48::cli
