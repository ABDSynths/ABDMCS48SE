#pragma once

#if __has_include(<SynthCore/EngineTypes.h>)
#include <SynthCore/EngineTypes.h>
#else
#include <algorithm>
#include <cmath>
#include <cstring>
#include <type_traits>
namespace abd::synth {
#if defined(ABD_EMBEDDED_FLOAT32)
using PhaseReal = float;
#else
using PhaseReal = double;
#endif
struct MidiEvent {
    std::uint8_t data[3]{0, 0, 0};
    std::uint8_t size = 0;
    int samplePosition = 0;
    [[nodiscard]] bool isNoteOn() const noexcept { return size >= 3 && (data[0] & 0xF0u) == 0x90u && (data[2] & 0x7Fu) > 0u; }
    [[nodiscard]] bool isNoteOff() const noexcept { return (size >= 2 && (data[0] & 0xF0u) == 0x80u) || (size >= 3 && (data[0] & 0xF0u) == 0x90u && (data[2] & 0x7Fu) == 0u); }
    [[nodiscard]] int getNoteNumber() const noexcept { return static_cast<int>(data[1] & 0x7Fu); }
    [[nodiscard]] float getFloatVelocity() const noexcept { return static_cast<float>(data[2] & 0x7Fu) / 127.0f; }
    [[nodiscard]] bool isController() const noexcept { return size >= 3 && (data[0] & 0xF0u) == 0xB0u; }
    [[nodiscard]] int getControllerNumber() const noexcept { return static_cast<int>(data[1] & 0x7Fu); }
    [[nodiscard]] bool isAllNotesOff() const noexcept { return isController() && getControllerNumber() == 123; }
    [[nodiscard]] bool isAllSoundOff() const noexcept { return isController() && getControllerNumber() == 120; }
    static MidiEvent noteOn(int ch, int note, float vel01, int pos = 0) noexcept {
        return {{static_cast<std::uint8_t>(0x90u | std::clamp(ch - 1, 0, 15)), static_cast<std::uint8_t>(note & 0x7F), static_cast<std::uint8_t>(std::clamp(static_cast<int>(std::lround(vel01 * 127.0f)), 1, 127))}, 3, pos};
    }
    static MidiEvent noteOff(int ch, int note, float vel01 = 0.0f, int pos = 0) noexcept {
        return {{static_cast<std::uint8_t>(0x80u | std::clamp(ch - 1, 0, 15)), static_cast<std::uint8_t>(note & 0x7F), static_cast<std::uint8_t>(std::clamp(static_cast<int>(std::lround(vel01 * 127.0f)), 0, 127))}, 3, pos};
    }
};
struct AudioBlockView {
    static constexpr int kMaxChannels = 16;
    float* channels[kMaxChannels]{};
    int numChannels = 0;
    int numSamples = 0;
    AudioBlockView() = default;
    AudioBlockView(float* const* ptrs, int nCh, int nSamples) noexcept
        : numChannels(std::clamp(nCh, 0, kMaxChannels)), numSamples(std::max(0, nSamples)) {
        for (int i = 0; i < numChannels; ++i) channels[i] = ptrs ? ptrs[i] : nullptr;
    }
    [[nodiscard]] int getNumChannels() const noexcept { return numChannels; }
    [[nodiscard]] int getNumSamples() const noexcept { return numSamples; }
    [[nodiscard]] float* getWritePointer(int ch, int offset = 0) noexcept {
        return (ch >= 0 && ch < numChannels && channels[ch] != nullptr) ? (channels[ch] + offset) : nullptr;
    }
    void addSample(int ch, int s, float v) noexcept {
        if (float* p = getWritePointer(ch); p != nullptr && s >= 0 && s < numSamples) p[s] += v;
    }
    void clear() noexcept {
        if (numSamples <= 0) return;
        for (int ch = 0; ch < numChannels; ++ch)
            if (channels[ch] != nullptr) std::memset(channels[ch], 0, static_cast<std::size_t>(numSamples) * sizeof(float));
    }
    void copyFrom(int destCh, int destStart, const AudioBlockView& src, int srcCh, int srcStart, int count) noexcept {
        if (count <= 0) return;
        float* dst = getWritePointer(destCh, destStart);
        const float* sp = (srcCh >= 0 && srcCh < src.numChannels && src.channels[srcCh] != nullptr) ? (src.channels[srcCh] + srcStart) : nullptr;
        if (dst != nullptr && sp != nullptr) std::memcpy(dst, sp, static_cast<std::size_t>(count) * sizeof(float));
    }
};
} // namespace abd::synth
#endif

#include <atomic>
#include <cstdint>
#include <memory>

#include "host/MachineHost.h"
#include "instrument/CommandMatrix.h"
#include "instrument/FlatParamStore.h"
#include "instrument/MonoVoice.h"

namespace bdmcs48::instrument {

/**
 * Pure C++20 instrument engine over MachineHost + MonoVoice + CommandMatrix (0 JUCE).
 * Executes identically on Desktop (thin JUCE wrapper), Raspberry Pi ARM64, or MCU.
 */
class SynthEngineCore {
public:
    static constexpr std::uint32_t kEngineClockCommand = 0x1000u + 1u;
    static constexpr std::uint32_t kDacToleranceCommand = 0x1000u + 2u;
    static constexpr std::uint32_t kDacQuantizeCommand = 0x1000u + 3u;
    static constexpr std::uint32_t kFreezeCommand = 0x1000u + 4u;

    struct ParamPtrs {
        std::atomic<float>* gain = nullptr;
        std::atomic<float>* release = nullptr;
        std::atomic<float>* attack = nullptr;
        std::atomic<float>* diagnosticTone = nullptr;
        std::atomic<float>* tuningA4 = nullptr;
        std::atomic<float>* dcBlocker = nullptr;
        std::atomic<float>* velocitySens = nullptr;
        std::atomic<float>* glide = nullptr;
        std::atomic<float>* velocityCurve = nullptr;
        std::atomic<float>* dacTolerance = nullptr;
        std::atomic<float>* dacQuantize = nullptr;
        std::atomic<float>* freeze = nullptr;
    };

    SynthEngineCore();

    void bindParamPointers(const ParamPtrs& ptrs) noexcept { paramPtrs_ = ptrs; }
    void bindFlatParamStore(FlatParamStore& store) noexcept;

    // Ruedas de expresion del host (WebUI o MIDI del DAW). Son estado atomico:
    // el hilo de audio las aplica al principio de cada bloque. El pitch bend
    // cubre +/-2 semitonos y la rueda de modulacion fija la profundidad del
    // vibrato de la voz.
    void setPitchBend(float normalized) noexcept;
    void setModWheel(float depth01) noexcept;
    [[nodiscard]] float pitchBend() const noexcept { return pitchBendNormalized_.load(std::memory_order_relaxed); }
    [[nodiscard]] float modWheel() const noexcept { return modWheel_.load(std::memory_order_relaxed); }

    void prepare(double sampleRate, int maxBlockSize, bool installDefaultHost = true);
    void attachExternalHost(bdmcs48::host::MachineHost* externalHost) noexcept { activeHost_ = externalHost; }

    void processBlock(abd::synth::AudioBlockView buffer,
                      const abd::synth::MidiEvent* midiEvents,
                      int numMidiEvents);

    void updateDisplay() noexcept;
    void setPendingSeed(std::uint32_t seed) noexcept { pendingSeed_.store(seed, std::memory_order_release); }
    void setDiagnosticToneEnabled(bool enabled) noexcept { diagnosticToneEnabled_.store(enabled, std::memory_order_relaxed); }

    [[nodiscard]] bool isDiagnosticToneEnabled() const noexcept { return diagnosticToneEnabled_.load(std::memory_order_relaxed); }
    [[nodiscard]] MonoVoice& voice() noexcept { return voice_; }
    [[nodiscard]] const MonoVoice& voice() const noexcept { return voice_; }
    [[nodiscard]] CommandMatrix& matrix() noexcept { return matrix_; }
    [[nodiscard]] const CommandMatrix& matrix() const noexcept { return matrix_; }
    [[nodiscard]] bdmcs48::host::MachineHost* activeHost() const noexcept { return activeHost_; }
    [[nodiscard]] double sampleRate() const noexcept { return sampleRate_; }

    [[nodiscard]] int displayNote() const noexcept { return displayNote_.load(std::memory_order_relaxed); }
    [[nodiscard]] float displayFrequency() const noexcept { return displayFrequency_.load(std::memory_order_relaxed); }
    [[nodiscard]] float displayLevel() const noexcept { return displayLevel_.load(std::memory_order_relaxed); }
    [[nodiscard]] bool sounding() const noexcept { return sounding_.load(std::memory_order_relaxed) != 0; }
    [[nodiscard]] std::uint64_t underruns() const noexcept { return underruns_.load(std::memory_order_relaxed); }
    [[nodiscard]] int lastCommandId() const noexcept { return lastCommandId_.load(std::memory_order_relaxed); }
    [[nodiscard]] int lastCommandValue() const noexcept { return lastCommandValue_.load(std::memory_order_relaxed); }
    [[nodiscard]] std::uint64_t matrixDropped() const noexcept { return matrixDropped_.load(std::memory_order_relaxed); }

    static double frequencyForNote(int midiNote) noexcept;

private:
    void renderSegment(abd::synth::AudioBlockView buffer, int startSample, int numSamples);
    [[nodiscard]] float readParam(const std::atomic<float>* ptr, float fallback) const noexcept;

    ParamPtrs paramPtrs_{};
    std::unique_ptr<bdmcs48::host::MachineHost> ownedHost_;
    bdmcs48::host::MachineHost* activeHost_ = nullptr;
    MonoVoice voice_;
    CommandMatrix matrix_;

    double sampleRate_ = 44'100.0;
    std::atomic<int> displayNote_{-1};
    std::atomic<float> displayFrequency_{0.0f};
    std::atomic<float> displayLevel_{0.0f};
    std::atomic<int> sounding_{0};
    std::atomic<int> lastCommandId_{-1};
    std::atomic<int> lastCommandValue_{0};
    std::atomic<std::uint64_t> matrixDropped_{0};
    std::atomic<std::uint64_t> underruns_{0};
    std::atomic<std::uint32_t> pendingSeed_{0};
    std::atomic<bool> diagnosticToneEnabled_{false};
    std::atomic<float> pitchBendNormalized_{0.0f};
    std::atomic<float> modWheel_{0.0f};
    float appliedPitchBend_ = 0.0f;
    float appliedModWheel_ = 0.0f;

    int postedNote_ = -2;
    std::int32_t postedClockValue_ = -1;
    float postedDacTolerance_ = -1.0f;
    float postedDacQuantize_ = -1.0f;
    float postedFreeze_ = -1.0f;
    float dcX1_ = 0.0f;
    float dcY1_ = 0.0f;
    abd::synth::PhaseReal diagnosticTonePhase_ = abd::synth::PhaseReal(0.0);
};

} // namespace bdmcs48::instrument
