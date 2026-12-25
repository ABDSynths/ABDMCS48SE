#include "instrument/SynthEngineCore.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "firmware/demo/EnhancedMonoVoiceFirmware.h"
#include "firmware/demo/MonoVoiceFirmware.h"

namespace bdmcs48::instrument {

SynthEngineCore::SynthEngineCore() {
    matrix_.prepare(44'100.0);
    const auto defs = CommandMatrix::defaults();
    matrix_.publishRows(defs);
    matrix_.consumePublishedRows();

    VoiceConfig config;
    config.baseFrequencyHz = bdmcs48::firmware::demo::kEnhancedMonoVoiceBaseFrequencyHz;
    voice_.prepare(44'100.0, config);
}

void SynthEngineCore::bindFlatParamStore(FlatParamStore& store) noexcept {
    ParamPtrs ptrs;
    ptrs.gain = store.getAtomicPtr("gain");
    ptrs.release = store.getAtomicPtr("release");
    ptrs.attack = store.getAtomicPtr("attack");
    ptrs.diagnosticTone = store.getAtomicPtr("diagnosticTone");
    ptrs.tuningA4 = store.getAtomicPtr("tuningA4");
    ptrs.dcBlocker = store.getAtomicPtr("dcBlocker");
    ptrs.velocitySens = store.getAtomicPtr("velocitySens");
    ptrs.glide = store.getAtomicPtr("glide");
    ptrs.velocityCurve = store.getAtomicPtr("velocityCurve");
    ptrs.dacTolerance = store.getAtomicPtr("dacTolerance");
    ptrs.dacQuantize = store.getAtomicPtr("dacQuantize");
    ptrs.freeze = store.getAtomicPtr("freeze");
    bindParamPointers(ptrs);
}

void SynthEngineCore::setPitchBend(float normalized) noexcept {
    pitchBendNormalized_.store(std::clamp(normalized, -1.0f, 1.0f), std::memory_order_relaxed);
}

void SynthEngineCore::setModWheel(float depth01) noexcept {
    modWheel_.store(std::clamp(depth01, 0.0f, 1.0f), std::memory_order_relaxed);
}

float SynthEngineCore::readParam(const std::atomic<float>* ptr, float fallback) const noexcept {
    return ptr != nullptr ? ptr->load(std::memory_order_relaxed) : fallback;
}

double SynthEngineCore::frequencyForNote(int midiNote) noexcept {
    return 440.0 * std::pow(2.0, (static_cast<double>(midiNote) - 69.0) / 12.0);
}

void SynthEngineCore::prepare(double sampleRate, int maxBlockSize, bool installDefaultHost) {
    sampleRate_ = sampleRate > 0.0 ? sampleRate : 44'100.0;

    if (installDefaultHost) {
        auto host = std::make_unique<bdmcs48::host::MachineHost>(
            bdmcs48::host::MachineHost::Config{
                static_cast<std::uint32_t>(sampleRate_),
                static_cast<std::uint32_t>(std::max(1, maxBlockSize))});
        std::string error;
        if (!host->loadPackage(bdmcs48::firmware::demo::enhancedMonoVoicePackage(), error)) {
            host->loadPackage(bdmcs48::firmware::demo::monoVoicePackage(), error);
        }
        ownedHost_ = std::move(host);
        activeHost_ = ownedHost_.get();
    }

    matrix_.prepare(sampleRate_);
    matrix_.clearSchedule();
    underruns_.store(0, std::memory_order_relaxed);

    VoiceConfig config;
    config.baseFrequencyHz = bdmcs48::firmware::demo::kEnhancedMonoVoiceBaseFrequencyHz;
    config.releaseMs = readParam(paramPtrs_.release, 80.0f);
    config.attackMs = readParam(paramPtrs_.attack, 4.0f);
    config.referenceHz = readParam(paramPtrs_.tuningA4, 440.0f);
    config.glideMs = readParam(paramPtrs_.glide, 0.0f);
    config.velocityCurve = static_cast<VelocityCurve>(
        std::clamp(static_cast<int>(readParam(paramPtrs_.velocityCurve, 0.0f)), 0, 3));
    voice_.prepare(sampleRate_, config);
    voice_.setVelocitySens(readParam(paramPtrs_.velocitySens, 1.0f));
    pitchBendNormalized_.store(0.0f, std::memory_order_relaxed);
    modWheel_.store(0.0f, std::memory_order_relaxed);
    appliedPitchBend_ = 0.0f;
    appliedModWheel_ = 0.0f;

    postedNote_ = -2;
    postedClockValue_ = -1;
    postedDacTolerance_ = -1.0f;
    postedDacQuantize_ = -1.0f;
    postedFreeze_ = -1.0f;

    if (paramPtrs_.dacTolerance != nullptr) {
        postedDacTolerance_ = paramPtrs_.dacTolerance->load(std::memory_order_relaxed);
        if (activeHost_ != nullptr) {
            activeHost_->postCommand(
                kDacToleranceCommand,
                static_cast<std::int32_t>(postedDacTolerance_ * 32767.0f));
        }
    }

    dcX1_ = 0.0f;
    dcY1_ = 0.0f;
    diagnosticTonePhase_ = abd::synth::PhaseReal(0.0);
    updateDisplay();
}

void SynthEngineCore::updateDisplay() noexcept {
    const int note = voice_.currentNote();
    displayNote_.store(note, std::memory_order_relaxed);
    displayFrequency_.store(note >= 0 ? static_cast<float>(frequencyForNote(note)) : 0.0f,
                            std::memory_order_relaxed);
    sounding_.store(voice_.sounding() ? 1 : 0, std::memory_order_relaxed);
}

void SynthEngineCore::processBlock(abd::synth::AudioBlockView buffer,
                                   const abd::synth::MidiEvent* midiEvents,
                                   int numMidiEvents) {
    buffer.clear();

    const int total = buffer.getNumSamples();
    if (activeHost_ == nullptr) {
        underruns_.fetch_add(1, std::memory_order_relaxed);
        return;
    }

    matrix_.consumePublishedRows();
    if (const auto seed = pendingSeed_.exchange(0, std::memory_order_acq_rel); seed != 0) {
        matrix_.setSeed(seed);
    }

    voice_.setReleaseMs(readParam(paramPtrs_.release, 80.0f));
    if (paramPtrs_.attack != nullptr) {
        voice_.setAttackMs(paramPtrs_.attack->load(std::memory_order_relaxed));
    }
    if (paramPtrs_.tuningA4 != nullptr) {
        voice_.setReferenceHz(paramPtrs_.tuningA4->load(std::memory_order_relaxed));
    }
    if (paramPtrs_.velocitySens != nullptr) {
        voice_.setVelocitySens(paramPtrs_.velocitySens->load(std::memory_order_relaxed));
    }
    if (paramPtrs_.glide != nullptr) {
        voice_.setGlideMs(paramPtrs_.glide->load(std::memory_order_relaxed));
    }
    if (paramPtrs_.velocityCurve != nullptr) {
        voice_.setVelocityCurve(static_cast<VelocityCurve>(
            std::clamp(static_cast<int>(paramPtrs_.velocityCurve->load(std::memory_order_relaxed)), 0, 3)));
    }
    if (paramPtrs_.dacTolerance != nullptr) {
        const float dacVal = paramPtrs_.dacTolerance->load(std::memory_order_relaxed);
        if (std::abs(dacVal - postedDacTolerance_) > 1e-4f) {
            postedDacTolerance_ = dacVal;
            activeHost_->postCommand(kDacToleranceCommand, static_cast<std::int32_t>(dacVal * 32767.0f));
        }
    }
    if (paramPtrs_.dacQuantize != nullptr) {
        const float qVal = paramPtrs_.dacQuantize->load(std::memory_order_relaxed);
        if (std::abs(qVal - postedDacQuantize_) > 1e-4f) {
            postedDacQuantize_ = qVal;
            activeHost_->postCommand(kDacQuantizeCommand, static_cast<std::int32_t>((qVal / 7.0f) * 32767.0f));
        }
    }
    if (paramPtrs_.freeze != nullptr) {
        const float frzVal = paramPtrs_.freeze->load(std::memory_order_relaxed);
        if (std::abs(frzVal - postedFreeze_) > 1e-4f) {
            postedFreeze_ = frzVal;
            activeHost_->postCommand(kFreezeCommand, static_cast<std::int32_t>(frzVal >= 0.5f ? 32767 : 0));
        }
    }
    if (paramPtrs_.diagnosticTone != nullptr) {
        diagnosticToneEnabled_.store(
            paramPtrs_.diagnosticTone->load(std::memory_order_relaxed) > 0.5f,
            std::memory_order_relaxed);
    }

    // Ruedas del host: solo se escriben en la voz cuando cambian.
    if (const float bend = pitchBendNormalized_.load(std::memory_order_relaxed);
        bend != appliedPitchBend_) {
        appliedPitchBend_ = bend;
        voice_.setPitchBend(bend);
    }
    if (const float wheel = modWheel_.load(std::memory_order_relaxed);
        wheel != appliedModWheel_) {
        appliedModWheel_ = wheel;
        voice_.setModWheel(wheel);
    }

    int position = 0;
    const std::uint64_t blockStart = matrix_.now();

    auto applyDueCommands = [this]() {
        CommandMatrix::Command command;
        while (matrix_.popDue(command)) {
            activeHost_->postCommand(command.id, command.value);
            lastCommandId_.store(static_cast<int>(command.id), std::memory_order_relaxed);
            lastCommandValue_.store(command.value, std::memory_order_relaxed);
        }
    };

    auto renderTo = [&](int target) {
        while (position < target) {
            const std::uint64_t deadline = matrix_.nextDeadline();
            if (deadline != 0 && deadline <= matrix_.now()) {
                applyDueCommands();
                continue;
            }

            int boundary = target;
            if (deadline != 0) {
                const std::uint64_t offset = deadline - blockStart;
                if (offset < static_cast<std::uint64_t>(total)) {
                    boundary = std::min(target, static_cast<int>(offset));
                }
            }
            if (boundary <= position) {
                applyDueCommands();
                continue;
            }

            renderSegment(buffer, position, boundary - position);
            matrix_.advance(static_cast<std::uint64_t>(boundary - position));
            position = boundary;
            applyDueCommands();
        }
    };

    const int safeMidiCount = (midiEvents != nullptr && numMidiEvents > 0) ? numMidiEvents : 0;
    for (int i = 0; i < safeMidiCount; ++i) {
        const auto& message = midiEvents[i];
        const int at = std::clamp(message.samplePosition, 0, total);
        renderTo(at);
        if (message.isNoteOn()) {
            voice_.noteOn(message.getNoteNumber(), message.getFloatVelocity());
            matrix_.noteOn(message.getNoteNumber());
        } else if (message.isNoteOff()) {
            voice_.noteOff(message.getNoteNumber());
        } else if (message.isAllNotesOff() || message.isAllSoundOff()) {
            voice_.allNotesOff();
        } else if (message.size >= 3 && (message.data[0] & 0xF0u) == 0xE0u) {
            // Pitch bend de 14 bits: 8192 es el centro, +/-2 semitonos.
            const int raw = static_cast<int>(message.data[1] & 0x7Fu) |
                            (static_cast<int>(message.data[2] & 0x7Fu) << 7);
            const float normalized =
                std::clamp((static_cast<float>(raw) - 8192.0f) / 8192.0f, -1.0f, 1.0f);
            voice_.setPitchBend(normalized);
            pitchBendNormalized_.store(normalized, std::memory_order_relaxed);
            appliedPitchBend_ = normalized;
        } else if (message.isController() && message.getControllerNumber() == 1) {
            // CC1: profundidad del vibrato.
            const float depth = static_cast<float>(message.data[2] & 0x7Fu) / 127.0f;
            voice_.setModWheel(depth);
            modWheel_.store(depth, std::memory_order_relaxed);
            appliedModWheel_ = depth;
        }
    }
    renderTo(total);

    matrixDropped_.store(matrix_.droppedCommands(), std::memory_order_relaxed);
    updateDisplay();
}

} // namespace bdmcs48::instrument
