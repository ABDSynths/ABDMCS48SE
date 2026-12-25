// TestWheelFrequency.cpp - Efecto audible de las ruedas Pitch y Mod.
//
// Mide la frecuencia del audio renderizado para comprobar que el pitch bend
// mueve la afinacion 2 semitonos por lado y que la rueda de modulacion aplica
// su vibrato. Cubre el motor y el adaptador (handleBridgeCall), el mismo
// camino que usan las ruedas de la WebUI.

#include "TestFramework.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <PluginWrapper/IPluginEngine.h>

#include "instrument/FlatParamStore.h"
#include "instrument/SynthEngineCore.h"
#include "plugin/Mcs48BridgeCommands.h"

namespace {

using bdmcs48::instrument::FlatParamStore;
using bdmcs48::instrument::SynthEngineCore;

constexpr double kSampleRate = 48'000.0;

double semitonesAbove(double frequency, double reference) {
    return 12.0 * std::log2(frequency / reference);
}

// Frecuencia estimada: cruces ascendentes de la media del bloque.
double estimateFrequencyHz(const std::vector<float>& samples, double sampleRate) {
    if (samples.size() < 16) {
        return 0.0;
    }
    double mean = 0.0;
    for (const float sample : samples) {
        mean += static_cast<double>(sample);
    }
    mean /= static_cast<double>(samples.size());

    std::size_t first = 0;
    std::size_t last = 0;
    int crossings = 0;
    bool above = samples.front() > mean;
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const bool nowAbove = samples[i] > mean;
        if (nowAbove && !above) {
            if (crossings == 0) {
                first = i;
            }
            last = i;
            ++crossings;
        }
        above = nowAbove;
    }
    if (crossings < 2 || last <= first) {
        return 0.0;
    }
    return static_cast<double>(crossings - 1) * sampleRate /
           static_cast<double>(last - first);
}

} // namespace

TEST(MonoVoiceRuedas, LasRuedasCambianLaFrecuenciaDelAudio) {
    constexpr int kBlock = 128;
    SynthEngineCore engine;
    engine.prepare(kSampleRate, kBlock);

    std::array<float, kBlock> left{};
    std::array<float, kBlock> right{};
    float* pointers[2] = {left.data(), right.data()};
    std::vector<float> rendered;

    const auto render = [&](std::size_t blocks) {
        rendered.clear();
        for (std::size_t block = 0; block < blocks; ++block) {
            engine.processBlock(abd::synth::AudioBlockView(pointers, 2, kBlock), nullptr, 0);
            rendered.insert(rendered.end(), left.begin(), left.end());
        }
    };

    const auto noteOn = abd::synth::MidiEvent::noteOn(1, 69, 0.9f, 0);
    engine.processBlock(abd::synth::AudioBlockView(pointers, 2, kBlock), &noteOn, 1);
    render(16);
    const double center = estimateFrequencyHz(rendered, kSampleRate);
    CHECK(center > 100.0);

    // Rueda de pitch al maximo: +2 semitonos (ratio 2^(2/12) = 1.122462).
    engine.setPitchBend(1.0f);
    render(16);
    const double bent = estimateFrequencyHz(rendered, kSampleRate);
    CHECK(bent > 0.0);
    CHECK_NEAR(bent / center, 1.122462, 0.003);
    CHECK_NEAR(semitonesAbove(bent, center), 2.0, 0.05);

    // Rueda al minimo: -2 semitonos (ratio 2^(-2/12) = 0.890899).
    engine.setPitchBend(-1.0f);
    render(16);
    const double dropped = estimateFrequencyHz(rendered, kSampleRate);
    CHECK(dropped > 0.0);
    CHECK_NEAR(dropped / center, 0.890899, 0.003);
    CHECK_NEAR(semitonesAbove(dropped, center), -2.0, 0.05);

    // Al volver al centro la afinacion regresa al valor original.
    engine.setPitchBend(0.0f);
    render(16);
    const double back = estimateFrequencyHz(rendered, kSampleRate);
    CHECK_NEAR(back, center, center * 0.003);
    CHECK_NEAR(semitonesAbove(back, center), 0.0, 0.05);

    // Rueda de modulacion al maximo: el vibrato mueve la frecuencia. Se mide
    // cada ventana de 4 bloques y se compara la mas alta con la mas baja.
    engine.setModWheel(1.0f);
    double lowest = 1.0e9;
    double highest = 0.0;
    for (int window = 0; window < 12; ++window) {
        render(4);
        const double frequency = estimateFrequencyHz(rendered, kSampleRate);
        if (frequency <= 0.0) {
            continue;
        }
        lowest = std::min(lowest, frequency);
        highest = std::max(highest, frequency);
    }
    CHECK(highest > 0.0);
    CHECK(lowest < highest);
    CHECK_NEAR(semitonesAbove(highest, lowest), 1.0, 0.35);

    // Sin rueda la afinacion vuelve a ser estable.
    engine.setModWheel(0.0f);
    render(4);
    const double steadyA = estimateFrequencyHz(rendered, kSampleRate);
    render(4);
    const double steadyB = estimateFrequencyHz(rendered, kSampleRate);
    CHECK_NEAR(steadyA, steadyB, steadyA * 0.02);
}

TEST(MonoVoiceRuedas, ElAdaptadorAplicaLasRuedasDelTeclado) {
    // Recorrido real de la WebUI: callNative('setPitchBend', v) llega al puente
    // nativo y este llama a handleBridgeCall con los argumentos en un array.
    constexpr int kBlock = 128;
    FlatParamStore store;
    store.resetToDefaults();
    SynthEngineCore engine;
    engine.bindFlatParamStore(store);
    engine.prepare(kSampleRate, kBlock);

    std::array<float, kBlock> left{};
    std::array<float, kBlock> right{};
    float* pointers[2] = {left.data(), right.data()};
    std::vector<float> rendered;

    const auto render = [&](std::size_t blocks) {
        rendered.clear();
        for (std::size_t block = 0; block < blocks; ++block) {
            engine.processBlock(abd::synth::AudioBlockView(pointers, 2, kBlock), nullptr, 0);
            rendered.insert(rendered.end(), left.begin(), left.end());
        }
    };

    const auto noteOn = abd::synth::MidiEvent::noteOn(1, 69, 0.9f, 0);
    engine.processBlock(abd::synth::AudioBlockView(pointers, 2, kBlock), &noteOn, 1);
    render(16);
    const double center = estimateFrequencyHz(rendered, kSampleRate);
    CHECK(center > 100.0);

    bdmcs48::plugin::handleBridgeCall("setPitchBend", "[1.0]", engine, store, kSampleRate, kBlock);
    CHECK_NEAR(engine.pitchBend(), 1.0f, 1e-6);
    render(16);
    const double bent = estimateFrequencyHz(rendered, kSampleRate);
    CHECK(bent > 0.0);
    CHECK_NEAR(semitonesAbove(bent, center), 2.0, 0.2);

    bdmcs48::plugin::handleBridgeCall("setPitchBend", "[0.0]", engine, store, kSampleRate, kBlock);
    render(16);
    const double back = estimateFrequencyHz(rendered, kSampleRate);
    CHECK_NEAR(semitonesAbove(back, center), 0.0, 0.1);

    bdmcs48::plugin::handleBridgeCall("setModWheel", "[1.0]", engine, store, kSampleRate, kBlock);
    CHECK_NEAR(engine.modWheel(), 1.0f, 1e-6);
    double lowest = 1.0e9;
    double highest = 0.0;
    for (int window = 0; window < 12; ++window) {
        render(4);
        const double frequency = estimateFrequencyHz(rendered, kSampleRate);
        if (frequency <= 0.0) {
            continue;
        }
        lowest = std::min(lowest, frequency);
        highest = std::max(highest, frequency);
    }
    CHECK(highest > 0.0);
    CHECK(lowest < highest);

    bdmcs48::plugin::handleBridgeCall("setModWheel", "[0.0]", engine, store, kSampleRate, kBlock);
    CHECK_NEAR(engine.modWheel(), 0.0f, 1e-6);
    render(16);
    const double rested = estimateFrequencyHz(rendered, kSampleRate);
    CHECK_NEAR(semitonesAbove(rested, center), 0.0, 0.1);
}

TEST(MonoVoiceRuedas, ElAdaptadorRecibeLasRuedasDeMIDIDeHardware) {
    // El host CLAP entrega el pitch bend y el CC1 por handleRawMidi. El estado
    // que consume la UI debe publicar los dos valores para mover las ruedas.
    auto engine = abd::plugin::createPluginEngine();
    CHECK(engine != nullptr);
    if (!engine) {
        return;
    }
    engine->prepare(kSampleRate, 128);

    std::array<float, 128> left{};
    std::array<float, 128> right{};
    engine->noteOn(69, 0.9f, 0.0f);
    engine->renderBlock(left.data(), right.data(), 128);

    // Pitch bend de 14 bits al maximo: 0x3FFF -> +1.0.
    const std::uint8_t bend[3] = {0xE0, 0x7F, 0x7F};
    engine->handleRawMidi(bend, 3);
    engine->renderBlock(left.data(), right.data(), 128);
    const std::string bent = engine->getTelemetryJson();
    CHECK(bent.find("\"pitchBend\":0.999") != std::string::npos);

    // CC1 al maximo: profundidad de vibrato 1.0.
    const std::uint8_t mod[3] = {0xB0, 0x01, 0x7F};
    engine->handleRawMidi(mod, 3);
    engine->renderBlock(left.data(), right.data(), 128);
    const std::string modulated = engine->getTelemetryJson();
    CHECK(modulated.find("\"modWheel\":1.000000") != std::string::npos);

    // Las notas no se duplican: handleRawMidi no reenvia 0x90/0x80.
    const std::uint8_t note[3] = {0x90, 69, 100};
    engine->handleRawMidi(note, 3);
    engine->renderBlock(left.data(), right.data(), 128);
    CHECK(engine->getTelemetryJson().find("\"pitchBend\":0.999") != std::string::npos);
}

TEST(MonoVoiceRuedas, CC7NoCambiaLaRuedaDeModulacion) {
    // handleRawMidi solo reenvia CC1. Un CC7 (volumen) no debe mover la rueda
    // de modulacion ni cambiar el estado que publica la telemetria.
    auto engine = abd::plugin::createPluginEngine();
    CHECK(engine != nullptr);
    if (!engine) {
        return;
    }
    engine->prepare(kSampleRate, 128);

    std::array<float, 128> left{};
    std::array<float, 128> right{};
    engine->noteOn(69, 0.9f, 0.0f);
    engine->renderBlock(left.data(), right.data(), 128);

    // CC1 al maximo: la rueda de modulacion queda a 1.0.
    const std::uint8_t mod[3] = {0xB0, 0x01, 0x7F};
    engine->handleRawMidi(mod, 3);
    engine->renderBlock(left.data(), right.data(), 128);
    CHECK(engine->getTelemetryJson().find("\"modWheel\":1.000000") != std::string::npos);

    // CC7 a 0: no debe tocar la rueda de modulacion.
    const std::uint8_t volume[3] = {0xB0, 0x07, 0x00};
    engine->handleRawMidi(volume, 3);
    engine->renderBlock(left.data(), right.data(), 128);
    CHECK(engine->getTelemetryJson().find("\"modWheel\":1.000000") != std::string::npos);
}
