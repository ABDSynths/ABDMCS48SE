// SynthEngineCoreRender.cpp - Camino de audio de SynthEngineCore.
//
// Separado de SynthEngineCore.cpp para que cada fichero quede corto: aqui
// vive el bucle que pide bloques a la maquina, aplica la envolvente, el filtro
// de continua y la ganancia, y publica el nivel para la telemetria. El estado
// (voz, matriz, host) es el mismo objeto: solo cambia la unidad de compilacion.

#include "instrument/SynthEngineCore.h"

#include <algorithm>
#include <cmath>

namespace bdmcs48::instrument {
namespace {

constexpr double kTwoPi = 6.28318530717958647692;

} // namespace

void SynthEngineCore::renderSegment(abd::synth::AudioBlockView buffer, int startSample, int numSamples) {
    auto* host = activeHost_;
    if (host == nullptr || numSamples <= 0) {
        return;
    }

    const float gainDb = readParam(paramPtrs_.gain, -6.0f);
    const float gain = gainDb > -100.0f ? std::pow(10.0f, gainDb * 0.05f) : 0.0f;
    const float velocity = voice_.velocity();
    const float dcCoeff = readParam(paramPtrs_.dcBlocker, 0.995f);
    float peak = 0.0f;

    constexpr int kGlideSubBlock = 16;
    int samplesRendered = 0;

    while (samplesRendered < numSamples) {
        // Las ruedas mueven el reloj en pasos finos, igual que el glide.
        const int chunkSize = (voice_.isGliding() || voice_.pitchModulationActive())
            ? std::min(kGlideSubBlock, numSamples - samplesRendered)
            : (numSamples - samplesRendered);

        if (voice_.currentNote() >= 0) {
            const auto clockCmd = voice_.clockCommandValue();
            if (voice_.currentNote() != postedNote_ || clockCmd != postedClockValue_) {
                postedNote_ = voice_.currentNote();
                postedClockValue_ = clockCmd;
                host->postCommand(kEngineClockCommand, clockCmd);
            }
        }

        float* output = buffer.getWritePointer(0, startSample + samplesRendered);
        float* outputs[1] = {output};
        host->renderBlock(static_cast<std::uint32_t>(chunkSize), outputs, 1);

        for (int i = 0; i < chunkSize; ++i) {
            const float envelope = voice_.nextGain();
            const float input = output[i];
            const float filtered = input - dcX1_ + dcCoeff * dcY1_;
            dcX1_ = input;
            dcY1_ = filtered;
            const float value = filtered * envelope * velocity * gain;
            output[i] = value;
            peak = std::max(peak, std::abs(value));
        }

        samplesRendered += chunkSize;
    }

    if (diagnosticToneEnabled_.load(std::memory_order_relaxed)) {
        using PR = abd::synth::PhaseReal;
        constexpr PR kFreq = PR(440.0);
        const PR sr = sampleRate_ > 0.0 ? static_cast<PR>(sampleRate_) : PR(44100.0);
        const PR twoPi = static_cast<PR>(kTwoPi);
        const PR phaseDelta = twoPi * kFreq / sr;
        for (int i = 0; i < numSamples; ++i) {
            const float tone = 0.2f * std::sin(static_cast<float>(diagnosticTonePhase_));
            diagnosticTonePhase_ += phaseDelta;
            if (diagnosticTonePhase_ >= twoPi) {
                diagnosticTonePhase_ -= twoPi;
            }
            buffer.addSample(0, startSample + i, tone);
        }
    }

    for (int channel = 1; channel < buffer.getNumChannels(); ++channel) {
        buffer.copyFrom(channel, startSample, buffer, 0, startSample, numSamples);
    }

    displayLevel_.store(peak, std::memory_order_relaxed);
}

} // namespace bdmcs48::instrument
