// TestVoiceModulation.cpp - Ruedas de expresion de la voz.
//
// Cubre el contrato que usa el keybed de la WebUI: el pitch bend normalizado
// cubre +/-2 semitonos, la rueda de modulacion fija la profundidad de un
// vibrato de 5.5 Hz y ninguna de las dos reinicia la envolvente. Al final se
// comprueba el mismo camino en SynthEngineCore, que es quien recibe las
// llamadas del puente nativo y el MIDI del DAW.

#include "TestFramework.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

#include "instrument/FlatParamStore.h"
#include "instrument/MonoVoice.h"
#include "instrument/SynthEngineCore.h"
#include "machines/GenericMcs48Machine.h"
#include "plugin/Mcs48BridgeCommands.h"

namespace {

using bdmcs48::instrument::FlatParamStore;
using bdmcs48::instrument::MonoVoice;
using bdmcs48::instrument::SynthEngineCore;
using bdmcs48::instrument::VoiceConfig;

constexpr double kSampleRate = 48'000.0;

// Escala de reloj que aplicara la maquina, reconstruida desde el entero que
// viaja por la cola de comandos (el host divide por 32767).
double clockScale(const MonoVoice& voice) {
    const double normalized = static_cast<double>(voice.clockCommandValue()) / 32767.0;
    return bdmcs48::machines::GenericMcs48Machine::kMinClockScale +
           normalized * (bdmcs48::machines::GenericMcs48Machine::kMaxClockScale -
                         bdmcs48::machines::GenericMcs48Machine::kMinClockScale);
}

double semitonesAbove(double scale, double reference) {
    return 12.0 * std::log2(scale / reference);
}

} // namespace

TEST(MonoVoiceRuedas, ElPitchBendCubreDosSemitonosPorLado) {
    MonoVoice voice;
    voice.prepare(kSampleRate);
    voice.noteOn(69, 1.0f);

    const double center = clockScale(voice);
    voice.setPitchBend(1.0f);
    CHECK_NEAR(semitonesAbove(clockScale(voice), center), 2.0, 0.02);
    voice.setPitchBend(-1.0f);
    CHECK_NEAR(semitonesAbove(clockScale(voice), center), -2.0, 0.02);
    voice.setPitchBend(0.0f);
    CHECK_NEAR(semitonesAbove(clockScale(voice), center), 0.0, 0.02);
}

TEST(MonoVoiceRuedas, ElPitchBendSeRecortaAlRango) {
    MonoVoice voice;
    voice.prepare(kSampleRate);
    voice.noteOn(60, 1.0f);

    voice.setPitchBend(6.0f);
    CHECK_EQ(voice.pitchBend(), 1.0f);
    const auto clipped = voice.clockCommandValue();
    voice.setPitchBend(1.0f);
    CHECK_EQ(voice.clockCommandValue(), clipped);

    voice.setPitchBend(-6.0f);
    CHECK_EQ(voice.pitchBend(), -1.0f);
}

TEST(MonoVoiceRuedas, SinRuedaDeModulacionNoHayVibrato) {
    MonoVoice voice;
    voice.prepare(kSampleRate);
    voice.noteOn(69, 1.0f);
    voice.setModWheel(0.0f);

    const auto center = voice.clockCommandValue();
    bool stable = true;
    for (int sample = 0; sample < 1024; ++sample) {
        voice.nextGain();
        stable = stable && voice.clockCommandValue() == center;
    }
    CHECK(stable);
    CHECK_NEAR(voice.vibratoSemitones(), 0.0, 1e-12);
}

TEST(MonoVoiceRuedas, LaRuedaDeModulacionFijaLaProfundidadDelVibrato) {
    MonoVoice voice;
    voice.prepare(kSampleRate);
    voice.noteOn(69, 1.0f);
    voice.setModWheel(1.0f);

    double lowest = 1.0e9;
    double highest = 0.0;
    // Dos ciclos completos del vibrato a 5.5 Hz.
    for (int sample = 0; sample < 20'000; ++sample) {
        voice.nextGain();
        const double scale = clockScale(voice);
        lowest = std::min(lowest, scale);
        highest = std::max(highest, scale);
    }
    // Pico a pico: 2 x 0.5 semitonos con la rueda al maximo.
    CHECK_NEAR(semitonesAbove(highest, lowest), 1.0, 0.05);

    // A media rueda, la mitad de profundidad.
    voice.setModWheel(0.5f);
    lowest = 1.0e9;
    highest = 0.0;
    for (int sample = 0; sample < 20'000; ++sample) {
        voice.nextGain();
        const double scale = clockScale(voice);
        lowest = std::min(lowest, scale);
        highest = std::max(highest, scale);
    }
    CHECK_NEAR(semitonesAbove(highest, lowest), 0.5, 0.05);
}

TEST(MonoVoiceRuedas, LasRuedasNoReinicianLaEnvolvente) {
    VoiceConfig config;
    config.attackMs = 0.0;
    config.releaseMs = 100.0;
    MonoVoice voice;
    voice.prepare(kSampleRate, config);

    voice.noteOn(69, 1.0f);
    CHECK_NEAR(voice.nextGain(), 1.0, 1e-6);
    voice.setPitchBend(0.5f);
    voice.setModWheel(0.8f);
    CHECK_NEAR(voice.nextGain(), 1.0, 1e-6);
    CHECK(voice.sounding());
    CHECK_EQ(voice.currentNote(), 69);
}

TEST(MonoVoiceRuedas, ElMotorAplicaElPuenteYElMidi) {
    SynthEngineCore engine;
    engine.prepare(kSampleRate, 64);

    std::array<float, 64> left{};
    std::array<float, 64> right{};
    float* pointers[2] = {left.data(), right.data()};
    const auto view = [&pointers]() { return abd::synth::AudioBlockView(pointers, 2, 64); };

    const auto noteOn = abd::synth::MidiEvent::noteOn(1, 69, 0.9f, 0);
    engine.processBlock(view(), &noteOn, 1);
    const auto center = engine.voice().clockCommandValue();

    // Camino del puente nativo (rueda de la WebUI).
    engine.setPitchBend(1.0f);
    engine.processBlock(view(), nullptr, 0);
    CHECK(engine.voice().clockCommandValue() > center + 300);
    engine.setPitchBend(0.0f);
    engine.processBlock(view(), nullptr, 0);
    CHECK_EQ(engine.voice().clockCommandValue(), center);

    // Camino MIDI: pitch bend al minimo y CC1 al maximo.
    abd::synth::MidiEvent bendDown{{0xE0, 0x00, 0x00}, 3, 0};
    engine.processBlock(view(), &bendDown, 1);
    CHECK(engine.voice().clockCommandValue() < center - 300);
    CHECK_NEAR(engine.pitchBend(), -1.0f, 1e-6);

    abd::synth::MidiEvent modWheel{{0xB0, 1, 127}, 3, 0};
    engine.processBlock(view(), &modWheel, 1);
    CHECK_NEAR(engine.modWheel(), 1.0f, 1e-6);
    CHECK_NEAR(engine.voice().modWheel(), 1.0f, 1e-6);
    CHECK(engine.voice().pitchModulationActive());
}

