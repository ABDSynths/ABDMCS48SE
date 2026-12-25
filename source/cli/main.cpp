// main.cpp - CLI de referencia del host headless.
//
// Subcomandos:
//   demo <dir>                     escribe el paquete de demostracion
//   enhanced <dir>                 escribe el paquete de voz mejorada con mayor paleta sonora
//   mono <dir>                     escribe el paquete de voz monofonica simple
//   mario <dir>                    escribe el paquete de efectos sonoros estilo Mario Bros
//   inspect <paquete>              muestra el manifiesto en texto
//   diagnose <paquete> [opciones]  renderiza y vuelca el diagnostico JSON
//   render <paquete> [opciones]    renderiza audio a un fichero WAV
//   serve <paquete> [opciones]     sirve el cliente WebView y el diagnostico
//
// Todo lo que hace la CLI se hace FUERA del hilo de audio: la CLI no tiene
// hilo de audio, el bloque se renderiza en el hilo principal. El servidor
// HTTP si tiene hilo propio, y por eso el reparto de responsabilidades del
// host (audio / control) es el mismo que en el plugin.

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

#include "cli/CliOptions.h"

using namespace bdmcs48::cli;

int main(int argc, char** argv) {
    std::vector<std::string> args;
    for (int i = 1; i < argc; ++i) {
        args.emplace_back(argv[i]);
    }

    if (args.empty()) {
        printUsage();
        return 0;
    }

    const std::string command = args[0];
    const std::vector<std::string> rest(args.begin() + 1, args.end());

    if (command == "help" || command == "--help" || command == "-h") {
        printUsage();
        return 0;
    }
    if (command == "demo") {
        return commandDemo(rest);
    }
    if (command == "wavetable") {
        return commandWavetable(rest);
    }
    if (command == "enhanced") {
        return commandEnhanced(rest);
    }
    if (command == "mono") {
        return commandMono(rest);
    }
    if (command == "mario") {
        return commandMario(rest);
    }
    if (command == "inspect") {
        return commandInspect(rest);
    }
    if (command == "diagnose") {
        return commandDiagnose(rest);
    }
    if (command == "render") {
        return commandRender(rest);
    }
    if (command == "serve") {
        return commandServe(rest);
    }

    std::cerr << "[ERROR] comando desconocido: " << command << "\n\n";
    printUsage();
    return 2;
}
