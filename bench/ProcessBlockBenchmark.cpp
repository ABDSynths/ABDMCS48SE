// ProcessBlockBenchmark.cpp - Coste de renderBlock() en la matriz de audio.
//
// Mide el camino completo que usa el host (maquina MCS-48 + reloj + DAC) sin
// JUCE y sin DAW, con std::chrono como unica dependencia. La matriz cubre los
// objetivos declarados en las fases 3 y 5 del roadmap:
//
//   * frecuencia de muestreo: 44 100 y 48 000 Hz
//   * tamano de bloque: 64, 128, 256, 512 y 1024 muestras
//   * instancias simultaneas: 1, 2 y 4 (cada una con su propio MachineHost)
//
// Para cada combinacion publica milisegundos por bloque (total y por
// instancia), el factor de tiempo real y el porcentaje de un nucleo que
// consume una instancia. No hay umbral de presupuesto acordado: el benchmark
// informa, y solo el modo --smoke falla si una regresion de orden de magnitud
// deja el render por debajo de un minimo evidente.
//
// Uso:
//   bdmcs48se_bench                        matriz completa (tabla legible)
//   bdmcs48se_bench --csv                  la misma matriz en CSV
//   bdmcs48se_bench --smoke                subconjunto rapido + umbral
//   bdmcs48se_bench --blocks 64,1024 --instances 1,8
//   bdmcs48se_bench --sample-rates 48000 --seconds 2 --repeats 5
//
// Metodo: se descarta el calentamiento (instalacion de la maquina y cache),
// se mide el mismo fragmento de audio `repeats` veces y se publica el minimo,
// que es la medida menos contaminada por el planificador. `seconds` es tiempo
// de audio por medida, no tiempo de pared.

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "BenchReport.h"
#include "firmware/demo/DemoFirmware.h"
#include "host/MachineHost.h"

namespace {

using Clock = std::chrono::steady_clock;

// Umbral del modo --smoke: deliberadamente bajo. Detecta un bloqueo o un
// recorrido multiple del bloque, no caracteriza la maquina de desarrollo.
constexpr double kMinRealtimeFactor = 4.0;
constexpr int kSmokeWarmupBlocks = 4;

struct Options {
    bool smoke = false;
    bool csv = false;
    std::vector<std::uint32_t> sampleRates{44'100, 48'000};
    std::vector<std::uint32_t> blockSizes{64, 128, 256, 512, 1024};
    std::vector<std::uint32_t> instances{1, 2, 4};
    double seconds = 1.0;
    int repeats = 3;
};

bool parseList(const char* text, std::vector<std::uint32_t>& out) {
    std::vector<std::uint32_t> values;
    std::istringstream stream(text);
    std::string token;
    while (std::getline(stream, token, ',')) {
        if (token.empty()) {
            continue;
        }
        char* end = nullptr;
        const unsigned long value = std::strtoul(token.c_str(), &end, 10);
        if (end == nullptr || *end != '\0' || value == 0 || value > 10'000'000ul) {
            return false;
        }
        values.push_back(static_cast<std::uint32_t>(value));
    }
    if (values.empty()) {
        return false;
    }
    out = values;
    return true;
}

// Mide `instances` hosts independientes renderizando el mismo fragmento de
// audio. Devuelve una medida vacia (sampleRateHz == 0) si algo no carga.
void printHelp() {
    std::printf(
        "uso: bdmcs48se_bench [opciones]\n"
        "  --smoke                    subconjunto rapido y umbral de tiempo real\n"
        "  --csv                      salida CSV en lugar de tabla\n"
        "  --sample-rates LISTA       por defecto 44100,48000\n"
        "  --blocks LISTA             por defecto 64,128,256,512,1024\n"
        "  --instances LISTA          por defecto 1,2,4\n"
        "  --seconds N                audio por medida (defecto 1.0)\n"
        "  --repeats N                repeticiones por medida (defecto 3)\n"
        "  --help                     esta ayuda\n");
}

} // namespace

int main(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        const auto nextValue = [&](std::vector<std::uint32_t>& target) {
            return i + 1 < argc && parseList(argv[++i], target);
        };

        if (argument == "--smoke") {
            options.smoke = true;
        } else if (argument == "--csv") {
            options.csv = true;
        } else if (argument == "--sample-rates") {
            if (!nextValue(options.sampleRates)) {
                std::fprintf(stderr, "lista invalida en --sample-rates\n");
                return 2;
            }
        } else if (argument == "--blocks") {
            if (!nextValue(options.blockSizes)) {
                std::fprintf(stderr, "lista invalida en --blocks\n");
                return 2;
            }
        } else if (argument == "--instances") {
            if (!nextValue(options.instances)) {
                std::fprintf(stderr, "lista invalida en --instances\n");
                return 2;
            }
        } else if (argument == "--seconds") {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "falta el valor de --seconds\n");
                return 2;
            }
            options.seconds = std::strtod(argv[++i], nullptr);
            if (options.seconds <= 0.0) {
                std::fprintf(stderr, "--seconds debe ser positivo\n");
                return 2;
            }
        } else if (argument == "--repeats") {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "falta el valor de --repeats\n");
                return 2;
            }
            options.repeats = std::atoi(argv[++i]);
            if (options.repeats <= 0) {
                std::fprintf(stderr, "--repeats debe ser positivo\n");
                return 2;
            }
        } else if (argument == "--help" || argument == "-h") {
            printHelp();
            return 0;
        } else {
            std::fprintf(stderr, "argumento desconocido: %s\n", argument.c_str());
            printHelp();
            return 2;
        }
    }

    // El modo --smoke es el que corre en CTest: subconjunto minimo, una sola
    // repeticion y una sola instancia, pero cubriendo todos los tamanos.
    if (options.smoke) {
        options.sampleRates = {48'000};
        options.blockSizes = {64, 128, 256, 512, 1024};
        options.instances = {1};
        options.seconds = 0.5;
        options.repeats = 1;
    }

    if (options.csv) {
        printCsvHeader();
    }

    bool belowThreshold = false;
    std::size_t measured = 0;
    for (std::uint32_t sampleRateHz : options.sampleRates) {
        if (!options.csv) {
            printTableHeader(sampleRateHz, options.seconds, options.repeats);
        }
        for (std::uint32_t blockSize : options.blockSizes) {
            for (std::uint32_t instanceCount : options.instances) {
                const Measurement measurement = measure(sampleRateHz, blockSize, instanceCount,
                                                        options.seconds, options.repeats);
                if (measurement.sampleRateHz == 0) {
                    return 2;
                }
                ++measured;
                if (options.csv) {
                    printCsvRow(measurement);
                } else {
                    printTableRow(measurement);
                }
                if (measurement.realtimeFactorInstance < kMinRealtimeFactor) {
                    belowThreshold = true;
                }
            }
        }
    }

    if (!options.csv) {
        std::printf("\n%d medidas. Tiempo real por instancia: (audio de una instancia) / "
                    "(pared). CPU %% inst: 100 / ese factor.\n",
                    static_cast<int>(measured));
    }

    if (options.smoke) {
        if (belowThreshold) {
            std::fprintf(stderr, "[FALLO] alguna combinacion no llega a x%.0f tiempo real\n",
                         kMinRealtimeFactor);
            return 1;
        }
        std::printf("[OK] la matriz de humo supera x%.0f tiempo real por instancia\n",
                    kMinRealtimeFactor);
    }
    return 0;
}
