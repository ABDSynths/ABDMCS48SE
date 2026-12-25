#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <string_view>

namespace bdmcs48::instrument {

/**
 * Pure C++20 flat atomic parameter store for ABDMCS48SE (0 JUCE, 0 heap allocs).
 * Mirrors the 12 APVTS parameters so SynthEngineCore runs identically headless, on Raspberry Pi, or MCU.
 */
class FlatParamStore {
public:
    enum Slot : std::size_t {
        Gain = 0,
        Release,
        Attack,
        DiagnosticTone,
        TuningA4,
        DcBlocker,
        VelocitySens,
        Glide,
        VelocityCurve,
        DacTolerance,
        DacQuantize,
        Freeze,
        kNumSlots
    };

    FlatParamStore() noexcept { resetToDefaults(); }

    void resetToDefaults() noexcept {
        for (std::size_t i = 0; i < kNumSlots; ++i) {
            values_[i].store(kSpecs[i].def, std::memory_order_relaxed);
        }
    }

    static std::size_t resolveSlot(std::string_view id) noexcept {
        for (std::size_t i = 0; i < kNumSlots; ++i) {
            if (id == kSpecs[i].id) {
                return i;
            }
        }
        return kNumSlots;
    }

    bool setRaw(const char* id, float val) noexcept {
        if (id == nullptr) return false;
        const std::size_t slot = resolveSlot(std::string_view(id));
        if (slot >= kNumSlots) return false;
        const auto& spec = kSpecs[slot];
        values_[slot].store(std::clamp(val, spec.min, spec.max), std::memory_order_relaxed);
        return true;
    }

    [[nodiscard]] float getRaw(const char* id, float fallback = 0.0f) const noexcept {
        if (id == nullptr) return fallback;
        const std::size_t slot = resolveSlot(std::string_view(id));
        return (slot < kNumSlots) ? values_[slot].load(std::memory_order_relaxed) : fallback;
    }

    [[nodiscard]] std::atomic<float>* getAtomicPtr(const char* id) noexcept {
        if (id == nullptr) return nullptr;
        const std::size_t slot = resolveSlot(std::string_view(id));
        return (slot < kNumSlots) ? &values_[slot] : nullptr;
    }

    struct Spec {
        const char* id;
        float min;
        float max;
        float def;
    };

    static constexpr const Spec& spec(std::size_t slot) noexcept { return kSpecs[slot]; }

    [[nodiscard]] float getSlot(std::size_t slot) const noexcept {
        return (slot < kNumSlots) ? values_[slot].load(std::memory_order_relaxed) : 0.0f;
    }

    void setSlot(std::size_t slot, float val) noexcept {
        if (slot < kNumSlots) {
            values_[slot].store(std::clamp(val, kSpecs[slot].min, kSpecs[slot].max), std::memory_order_relaxed);
        }
    }

private:

    static constexpr std::array<Spec, kNumSlots> kSpecs {{
        {"gain",           -24.0f,    6.0f,   -6.0f},
        {"release",         10.0f,  500.0f,   80.0f},
        {"attack",           1.0f,  100.0f,    4.0f},
        {"diagnosticTone",   0.0f,    1.0f,    0.0f},
        {"tuningA4",       432.0f,  448.0f,  440.0f},
        {"dcBlocker",        0.900f,  0.999f,  0.995f},
        {"velocitySens",     0.0f,    1.0f,    1.0f},
        {"glide",            0.0f, 2000.0f,    0.0f},
        {"velocityCurve",    0.0f,    3.0f,    0.0f},
        {"dacTolerance",     0.0f,    1.0f,    0.0f},
        {"dacQuantize",      0.0f,    7.0f,    7.0f},
        {"freeze",           0.0f,    1.0f,    0.0f},
    }};

    std::array<std::atomic<float>, kNumSlots> values_{};
};

} // namespace bdmcs48::instrument
