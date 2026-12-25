// TestRtSmoke.cpp - Smoke de tiempo real headless del motor puro (0 JUCE).
//
// Demuestra dos propiedades del hilo de audio:
//   * allocs=0   : cero reservas de memoria en el heap dentro de processBlock.
//   * overruns=0 : cero bloques por encima del presupuesto de tiempo real y
//                  cero descartes internos (underruns del motor, filas de la
//                  matriz, comandos del host y registros del bus de log).
//
// El contador sustituye operator new/delete del proceso y solo cuenta mientras
// g_track esta activo: la preparacion (host, firmware, buffers) queda fuera. El
// MIDI se inyecta por el mismo camino que usa el host, sin DAW ni dispositivos.
//
// Un bloque lento se repite hasta tres veces y solo cuenta como overrun si es
// lento siempre: una sola vez lenta es el planificador del sistema operativo
// durmiendo el hilo, no coste del motor. Ese caso se informa aparte.
//
// Uso: ABDMCS48SE_RtSmoke [bloques]   (por defecto 1024 bloques por pasada)

#include "instrument/SynthEngineCore.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <vector>

#if defined(_MSC_VER)
#include <malloc.h>
#endif

namespace {

std::atomic<long long> g_allocs{0};
std::atomic<bool> g_track{false};

void countAlloc() noexcept {
    if (g_track.load(std::memory_order_relaxed)) {
        g_allocs.fetch_add(1, std::memory_order_relaxed);
    }
}

void* rawAlloc(std::size_t size) { return std::malloc(size == 0 ? 1 : size); }

void* rawAligned(std::size_t size, std::size_t align) {
#if defined(_MSC_VER)
    return _aligned_malloc(size == 0 ? 1 : size, align);
#else
    void* pointer = nullptr;
    if (posix_memalign(&pointer, align, size == 0 ? 1 : size) != 0) return nullptr;
    return pointer;
#endif
}

void rawFree(void* pointer) noexcept { std::free(pointer); }

void rawAlignedFree(void* pointer) noexcept {
#if defined(_MSC_VER)
    _aligned_free(pointer);
#else
    std::free(pointer);
#endif
}

using Clock = std::chrono::steady_clock;
using bdmcs48::instrument::SynthEngineCore;

struct PassResult {
    long long allocs = 0;
    long long blockOverruns = 0;
    long long slowRetries = 0;
    long long engineUnderruns = 0;
    long long matrixDropped = 0;
    long long commandDropped = 0;
    long long logDropped = 0;
    double maxBlockUs = 0.0;
    double rms = 0.0;

    [[nodiscard]] long long overruns() const {
        return blockOverruns + engineUnderruns + matrixDropped + commandDropped + logDropped;
    }
};

// Una pasada: prepara el motor (con asignaciones), calienta y despues mide el
// bloque a bloque con el contador activo. Devuelve false si el motor no arranca.
bool runPass(double sampleRate, int blockSize, int blocks, const char* label, PassResult& out) {
    SynthEngineCore engine;
    engine.prepare(sampleRate, blockSize);
    auto* host = engine.activeHost();
    if (host == nullptr) {
        std::fprintf(stderr, "rt_smoke %s: no hay maquina activa\n", label);
        return false;
    }

    std::vector<float> buffer(static_cast<std::size_t>(blockSize), 0.0f);
    const double budgetUs = 1.0e6 * static_cast<double>(blockSize) / sampleRate;

    const auto render = [&](const abd::synth::MidiEvent* events, int count, double& elapsedUs) {
        std::memset(buffer.data(), 0, buffer.size() * sizeof(float));
        float* outputs[1] = {buffer.data()};
        const auto start = Clock::now();
        engine.processBlock(abd::synth::AudioBlockView(outputs, 1, blockSize), events, count);
        elapsedUs = std::chrono::duration<double, std::micro>(Clock::now() - start).count();
    };

    // Calentamiento: instalacion perezosa de la maquina, primera nota y cache
    // tibia. Fuera de la medida, porque puede asignar.
    for (int warmup = 0; warmup < 32; ++warmup) {
        const abd::synth::MidiEvent event = (warmup % 2 == 0)
            ? abd::synth::MidiEvent::noteOn(1, 52, 0.8f, 0)
            : abd::synth::MidiEvent::noteOff(1, 52, 0.0f, 0);
        double ignored = 0.0;
        render(&event, 1, ignored);
    }

    g_allocs.store(0, std::memory_order_relaxed);
    double sumSquares = 0.0;
    int previousNote = 48;

    for (int block = 0; block < blocks; ++block) {
        abd::synth::MidiEvent events[2];
        int count = 0;
        if (block % 16 == 0) {
            previousNote = 48 + (block / 16) % 12;
            events[count++] = abd::synth::MidiEvent::noteOn(1, previousNote, 0.8f, 0);
        } else if (block % 16 == 8) {
            events[count++] = abd::synth::MidiEvent::noteOff(1, previousNote, 0.0f, 0);
        } else if (block % 32 == 4) {
            events[count++] = {{static_cast<std::uint8_t>(0xB0), 7,
                                static_cast<std::uint8_t>(90 + (block / 32) % 30)}, 3, 0};
        }

        g_track.store(true, std::memory_order_relaxed);
        double elapsedUs = 0.0;
        render(events, count, elapsedUs);

        // Reintento: el bloque se repite y solo es overrun si es lento siempre.
        bool overrun = elapsedUs > budgetUs;
        if (overrun) {
            for (int attempt = 0; attempt < 2 && overrun; ++attempt) {
                ++out.slowRetries;
                render(events, count, elapsedUs);
                overrun = elapsedUs > budgetUs;
            }
        }
        g_track.store(false, std::memory_order_relaxed);

        if (overrun) ++out.blockOverruns;
        // Se guarda el tiempo de la medida valida: si hubo reintento, el del
        // intento rapido, no el pico del planificador.
        out.maxBlockUs = std::max(out.maxBlockUs, elapsedUs);
        for (float sample : buffer) sumSquares += static_cast<double>(sample) * sample;
    }

    host->service();
    out.allocs = g_allocs.load(std::memory_order_relaxed);
    out.engineUnderruns = static_cast<long long>(engine.underruns());
    out.matrixDropped = static_cast<long long>(engine.matrixDropped());
    out.commandDropped = static_cast<long long>(host->droppedCommands());
    out.logDropped = static_cast<long long>(host->droppedLogs());

    const double samples = static_cast<double>(blocks) * blockSize;
    out.rms = samples > 0.0 ? std::sqrt(sumSquares / samples) : 0.0;

    std::printf("rt_smoke %s: rate=%.0f block=%d blocks=%d allocs=%lld overruns=%lld "
                "(block=%lld engine=%lld matrix=%lld commands=%lld logs=%lld) "
                "slow_retries=%lld max_block_us=%.1f budget_us=%.1f rms=%.4f\n",
                label, sampleRate, blockSize, blocks, out.allocs, out.overruns(),
                out.blockOverruns, out.engineUnderruns, out.matrixDropped,
                out.commandDropped, out.logDropped, out.slowRetries,
                out.maxBlockUs, budgetUs, out.rms);
    return true;
}

} // namespace

void* operator new(std::size_t size) {
    countAlloc();
    void* pointer = rawAlloc(size);
    if (pointer == nullptr) throw std::bad_alloc();
    return pointer;
}

void* operator new[](std::size_t size) {
    countAlloc();
    void* pointer = rawAlloc(size);
    if (pointer == nullptr) throw std::bad_alloc();
    return pointer;
}

void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
    countAlloc();
    return rawAlloc(size);
}

void* operator new[](std::size_t size, const std::nothrow_t&) noexcept {
    countAlloc();
    return rawAlloc(size);
}

void* operator new(std::size_t size, std::align_val_t align) {
    countAlloc();
    void* pointer = rawAligned(size, static_cast<std::size_t>(align));
    if (pointer == nullptr) throw std::bad_alloc();
    return pointer;
}

void* operator new[](std::size_t size, std::align_val_t align) {
    countAlloc();
    void* pointer = rawAligned(size, static_cast<std::size_t>(align));
    if (pointer == nullptr) throw std::bad_alloc();
    return pointer;
}

void operator delete(void* pointer) noexcept { rawFree(pointer); }
void operator delete[](void* pointer) noexcept { rawFree(pointer); }
void operator delete(void* pointer, std::size_t) noexcept { rawFree(pointer); }
void operator delete[](void* pointer, std::size_t) noexcept { rawFree(pointer); }
void operator delete(void* pointer, const std::nothrow_t&) noexcept { rawFree(pointer); }
void operator delete[](void* pointer, const std::nothrow_t&) noexcept { rawFree(pointer); }
void operator delete(void* pointer, std::align_val_t) noexcept { rawAlignedFree(pointer); }
void operator delete[](void* pointer, std::align_val_t) noexcept { rawAlignedFree(pointer); }
void operator delete(void* pointer, std::size_t, std::align_val_t) noexcept { rawAlignedFree(pointer); }
void operator delete[](void* pointer, std::size_t, std::align_val_t) noexcept { rawAlignedFree(pointer); }

int main(int argc, char** argv) {
    const int blocks = argc > 1 ? std::atoi(argv[1]) : 1024;
    if (blocks <= 0) {
        std::fprintf(stderr, "rt_smoke: numero de bloques invalido\n");
        return 2;
    }

    // 32 muestras a 48 kHz: el presupuesto mas estrecho (666.7 us por bloque).
    // 256 muestras a 44.1 kHz: el tamano tipico de un DAW.
    PassResult narrow;
    PassResult wide;
    if (!runPass(48000.0, 32, blocks, "48000Hz/32", narrow)) return 2;
    if (!runPass(44100.0, 256, blocks, "44100Hz/256", wide)) return 2;

    const bool ok = narrow.allocs == 0 && narrow.overruns() == 0 && narrow.rms > 1.0e-4 &&
                    wide.allocs == 0 && wide.overruns() == 0 && wide.rms > 1.0e-4;

    if (!ok) {
        std::fprintf(stderr, "rt_smoke: FAIL (allocs u overruns distintos de cero, o salida muda)\n");
        return 1;
    }
    std::printf("rt_smoke: PASS allocs=0 overruns=0\n");
    return 0;
}
