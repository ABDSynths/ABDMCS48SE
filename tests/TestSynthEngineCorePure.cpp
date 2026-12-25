#include <array>
#include <cmath>
#include <cstdio>
#include <memory>

#include "instrument/FlatParamStore.h"
#include "instrument/SynthEngineCore.h"

#if defined(ABD_EMBEDDED_FLOAT32)
static_assert(sizeof(abd::synth::PhaseReal) == 4, "Embedded float32 mode must use 4-byte PhaseReal");
#else
static_assert(sizeof(abd::synth::PhaseReal) == 8, "Desktop/Pi mode must preserve 8-byte double PhaseReal");
#endif

static double computeRms(const float* left, const float* right, int numSamples) noexcept {
    double sumSq = 0.0;
    for (int i = 0; i < numSamples; ++i) {
        if (!std::isfinite(left[i]) || !std::isfinite(right[i])) {
            return -1.0;
        }
        const double l = static_cast<double>(left[i]);
        const double r = static_cast<double>(right[i]);
        sumSq += 0.5 * (l * l + r * r);
    }
    return std::sqrt(sumSq / static_cast<double>(numSamples));
}

int main() {
    constexpr double kSampleRate = 44'100.0;
    constexpr int kBlockSize = 256;

    auto params = std::make_unique<bdmcs48::instrument::FlatParamStore>();
    auto engine = std::make_unique<bdmcs48::instrument::SynthEngineCore>();
    engine->bindFlatParamStore(*params);
    engine->prepare(kSampleRate, kBlockSize, true);

    std::array<float, kBlockSize> outL{};
    std::array<float, kBlockSize> outR{};
    float* ptrs[2] = {outL.data(), outR.data()};
    auto view = [&]() noexcept {
        return abd::synth::AudioBlockView(ptrs, 2, kBlockSize);
    };

    // 1. Initial idle block check
    engine->processBlock(view(), nullptr, 0);
    if (computeRms(outL.data(), outR.data(), kBlockSize) < 0.0) {
        std::printf("FAIL: non-finite audio on idle block\n");
        return 1;
    }

    // 2. Configure active CommandMatrix row (delayed 5 ms on note 69) and trigger A4 -> E5 glide
    auto rows = bdmcs48::instrument::CommandMatrix::defaults();
    rows[0].enabled = true;
    rows[0].note = 69;
    rows[0].target = bdmcs48::instrument::MatrixTarget::LatchWrite;
    rows[0].value = 42.0f;
    rows[0].probability = 1.0f;
    rows[0].delayMs = 5.0f;
    engine->matrix().publishRows(rows);

    params->setRaw("glide", 40.0f);
    params->setRaw("dacQuantize", 4.0f);

    std::array<abd::synth::MidiEvent, 2> events{
        abd::synth::MidiEvent::noteOn(1, 69, 0.9f, 0),
        abd::synth::MidiEvent::noteOn(1, 76, 0.85f, 128),
    };

    int blocksRendered = 1;
    double peakRms = 0.0;
    for (int b = 0; b < 8; ++b) {
        const abd::synth::MidiEvent* evPtr = (b == 0) ? events.data() : nullptr;
        const int evCnt = (b == 0) ? static_cast<int>(events.size()) : 0;
        engine->processBlock(view(), evPtr, evCnt);
        ++blocksRendered;
        const double rms = computeRms(outL.data(), outR.data(), kBlockSize);
        if (rms < 0.0) {
            std::printf("FAIL: non-finite audio in sustain block %d\n", b);
            return 2;
        }
        if (rms > peakRms) peakRms = rms;
    }

    if (peakRms <= 0.005) {
        std::printf("FAIL: expected active RMS > 0.005, got %.6f\n", peakRms);
        return 3;
    }
    if (engine->lastCommandId() < 0) {
        std::printf("FAIL: expected CommandMatrix delayed command execution\n");
        return 4;
    }

    // 3. NoteOff tail check
    std::array<abd::synth::MidiEvent, 2> offs{
        abd::synth::MidiEvent::noteOff(1, 76, 0.0f, 0),
        abd::synth::MidiEvent::noteOff(1, 69, 0.0f, 16),
    };
    for (int b = 0; b < 8; ++b) {
        const abd::synth::MidiEvent* evPtr = (b == 0) ? offs.data() : nullptr;
        const int evCnt = (b == 0) ? static_cast<int>(offs.size()) : 0;
        engine->processBlock(view(), evPtr, evCnt);
        ++blocksRendered;
        if (computeRms(outL.data(), outR.data(), kBlockSize) < 0.0) {
            std::printf("FAIL: non-finite audio in release block %d\n", b);
            return 5;
        }
    }

    std::printf("PASS: sizeof(PhaseReal)=%zu sizeof(SynthEngineCore)=%zu rms=%.6f blocks=%d\n",
                sizeof(abd::synth::PhaseReal),
                sizeof(bdmcs48::instrument::SynthEngineCore),
                peakRms,
                blocksRendered);
    return 0;
}
