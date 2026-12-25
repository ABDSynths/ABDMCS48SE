// CliOptions.cpp - Impresion de ayuda y lectura de opciones de la CLI.

#include "cli/CliOptions.h"

#include <iostream>
#include <string>
#include <vector>

namespace bdmcs48::cli {

void printUsage() {
    std::cout << "ABDMCS48SE - host MCS-48 headless\n\n"
              << "Uso:\n"
              << "  bdmcs48se demo <directorio>        (paquete de demostracion con matriz)\n"
              << "  bdmcs48se wavetable <directorio>   (percusion lo-fi + oscilador wavetable multimodo)\n"
              << "  bdmcs48se enhanced <directorio>    (voz mejorada con control por latch - mayor paleta sonora)\n"
              << "  bdmcs48se mono <directorio>        (voz monofonica cuadrada simple)\n"
              << "  bdmcs48se mario <directorio>       (efectos sonoros estilo Mario Bros)\n"
              << "  bdmcs48se inspect <paquete>\n"
              << "  bdmcs48se diagnose <paquete> [--frames N] [--sample-rate HZ]\n"
              << "  bdmcs48se render <paquete> --salida <fichero.wav> [--segundos N]\n"
              << "  bdmcs48se serve <paquete> [--puerto N] [--webview <dir>] [--segundos N]\n"
              << "  bdmcs48se help\n\n"
              << "El paquete es un directorio con 'firmware.json' y las imagenes que este\n"
              << "declara. Para empezar:  bdmcs48se demo build/demo\n";
}


bool parseOptions(const std::vector<std::string>& args, Options& options, std::string& error) {
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string& argument = args[i];
        const auto value = [&](std::string& out) -> bool {
            if (i + 1 >= args.size()) {
                return false;
            }
            out = args[++i];
            return true;
        };
        const auto number = [&](std::uint32_t& out) -> bool {
            std::string text;
            if (!value(text)) {
                return false;
            }
            try {
                out = static_cast<std::uint32_t>(std::stoul(text));
            } catch (...) {
                return false;
            }
            return true;
        };

        if (argument == "--frames") {
            if (!number(options.frames)) {
                error = "valor invalido para " + argument;
                return false;
            }
        } else if (argument == "--seconds" || argument == "--segundos") {
            if (!number(options.seconds)) {
                error = "valor invalido para " + argument;
                return false;
            }
        } else if (argument == "--sample-rate" || argument == "--frecuencia") {
            if (!number(options.sampleRate)) {
                error = "valor invalido para " + argument;
                return false;
            }
        } else if (argument == "--port" || argument == "--puerto") {
            std::uint32_t port = 0;
            if (!number(port) || port > 65'535) {
                error = "valor invalido para " + argument;
                return false;
            }
            options.port = static_cast<std::uint16_t>(port);
        } else if (argument == "--out" || argument == "--output" || argument == "--salida") {
            if (!value(options.output)) {
                error = "falta el valor de " + argument;
                return false;
            }
        } else if (argument == "--webview") {
            if (!value(options.webview)) {
                error = "falta el valor de " + argument;
                return false;
            }
        } else if (argument == "--help" || argument == "-h") {
            options.help = true;
        } else if (!argument.empty() && argument[0] == '-') {
            error = "opcion desconocida: " + argument;
            return false;
        } else if (options.package.empty()) {
            options.package = argument;
        } else {
            error = "argumento sobrante: " + argument;
            return false;
        }
    }
    return true;
}


} // namespace bdmcs48::cli
