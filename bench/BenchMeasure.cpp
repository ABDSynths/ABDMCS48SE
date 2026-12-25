// BenchMeasure.cpp - Medida del coste de renderBlock() por combinacion.

#include "BenchReport.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <memory>
#include <vector>

#include "firmware/demo/DemoFirmware.h"
#include "host/MachineHost.h"

namespace {

using Clock = std::chrono::steady_clock;

// Bloques descartados al principio de cada medida (instalacion de la maquina
// y cache tibia). Debe coincidir con el valor que documenta el benchmark.
constexpr int kSmokeWarmupBlocks = 4;

} // namespace


Measurement measure(std::uint32_t sampleRateHz, std::uint32_t blockSize,
                    std::uint32_t instanceCount, double seconds, int repeats) {
    const bdmcs48::firmware::LoadedPackage package = bdmcs48::firmware::demo::demoPackage();

    std::vector<std::unique_ptr<bdmcs48::host::MachineHost>> hosts;
    hosts.reserve(instanceCount);
    for (std::uint32_t index = 0; index < instanceCount; ++index) {
        auto host = std::make_unique<bdmcs48::host::MachineHost>(
            bdmcs48::host::MachineHost::Config{sampleRateHz, blockSize});
        std::string error;
        if (!host->loadPackage(package, error)) {
            std::fprintf(stderr, "no se pudo cargar el paquete (%u Hz, %u): %s\n",
                         sampleRateHz, blockSize, error.c_str());
            return {};
        }
        hosts.push_back(std::move(host));
    }

    std::vector<std::vector<float>> buffers(instanceCount);
    for (auto& buffer : buffers) {
        buffer.assign(blockSize, 0.0f);
    }

    const std::uint64_t blocks =
        static_cast<std::uint64_t>(seconds * static_cast<double>(sampleRateHz)) / blockSize;
    if (blocks == 0) {
        return {};
    }

    // Calentamiento: primera instalacion de la maquina y cache tibia.
    for (int warmup = 0; warmup < kSmokeWarmupBlocks; ++warmup) {
        for (std::uint32_t index = 0; index < instanceCount; ++index) {
            float* outputs[1] = {buffers[index].data()};
            hosts[index]->renderBlock(blockSize, outputs, 1);
            hosts[index]->service();
        }
    }

    double bestSeconds = 0.0;
    for (int repetition = 0; repetition < repeats; ++repetition) {
        const auto start = Clock::now();
        for (std::uint64_t block = 0; block < blocks; ++block) {
            for (std::uint32_t index = 0; index < instanceCount; ++index) {
                float* outputs[1] = {buffers[index].data()};
                hosts[index]->renderBlock(blockSize, outputs, 1);
            }
        }
        const double elapsed = std::chrono::duration<double>(Clock::now() - start).count();
        if (repetition == 0 || elapsed < bestSeconds) {
            bestSeconds = elapsed;
        }
    }

    const double audioSeconds = static_cast<double>(blocks * blockSize) /
                                static_cast<double>(sampleRateHz);
    Measurement result;
    result.sampleRateHz = sampleRateHz;
    result.blockSize = blockSize;
    result.instanceCount = instanceCount;
    result.audioSeconds = audioSeconds;
    result.millisecondsPerBlockTotal = (bestSeconds * 1000.0) / static_cast<double>(blocks);
    result.millisecondsPerBlockInstance =
        result.millisecondsPerBlockTotal / static_cast<double>(instanceCount);
    result.realtimeFactorTotal = bestSeconds > 0.0 ? audioSeconds / bestSeconds : 0.0;
    // Cada instancia renderiza los mismos `audioSeconds`: el factor por
    // instancia es el total multiplicado por el numero de instancias.
    result.realtimeFactorInstance =
        result.realtimeFactorTotal * static_cast<double>(instanceCount);
    return result;
}

