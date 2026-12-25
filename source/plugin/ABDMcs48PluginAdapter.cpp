#include <PluginWrapper/IPluginEngine.h>

#include "instrument/FlatParamStore.h"
#include "instrument/SynthEngineCore.h"

#include <choc/text/choc_JSON.h>

#include "plugin/Mcs48BridgeCommands.h"
#include "plugin/Mcs48UiStateJson.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace
{

class ABDMcs48PluginEngine final : public abd::plugin::IPluginEngine
{
public:
    ABDMcs48PluginEngine()
    {
        initDescriptors();
        store_.resetToDefaults();
        engine_.bindFlatParamStore(store_);
    }

    void prepare(double sampleRate, int maxBlockSize) noexcept override
    {
        sampleRate_ = sampleRate;
        maxBlockSize_ = std::max(maxBlockSize, 64);
        bufL_.assign(static_cast<std::size_t>(maxBlockSize_), 0.0f);
        bufR_.assign(static_cast<std::size_t>(maxBlockSize_), 0.0f);
        engine_.prepare(sampleRate_, maxBlockSize_, true);
    }

    void reset() noexcept override
    {
        pendingMidiCount_ = 0;
    }

    const char* getEngineTypeId() const noexcept override { return "abdmcs48se"; }
    const char* getEngineDisplayName() const noexcept override { return "ABDMCS48SE"; }
    bool supportsDrumMode() const noexcept override { return false; }

    const abd::engines::EngineControlInputDescriptor* getControlInputDescriptors(std::size_t& outCount) const noexcept override
    {
        outCount = 0;
        return nullptr;
    }

    void setControlInputs(const float*, std::size_t) noexcept override {}
    void clearControlInputs() noexcept override {}
    void setTransportContext(const abd::engines::EngineTransportContext&) noexcept override {}

    void noteOn(int midiNote, float velocity01, float /*accent01*/) noexcept override
    {
        pushMidi(abd::synth::MidiEvent::noteOn(1, midiNote, velocity01, 0));
    }

    void noteOff(int midiNote) noexcept override
    {
        pushMidi(abd::synth::MidiEvent::noteOff(1, midiNote, 0.0f, 0));
    }

    void allNotesOff() noexcept override
    {
        pendingMidiCount_ = 0;
        for (int n = 0; n < 128; ++n)
            pushMidi(abd::synth::MidiEvent::noteOff(1, n, 0.0f, 0));
    }

    // El host CLAP ya llama a noteOn/noteOff para las notas. Aqui solo pasan
    // las ruedas: pitch bend (0xE0) y CC1 (0xB0 con controlador 1). El resto
    // de CC no llega al motor.
    void handleRawMidi(const std::uint8_t* data, std::size_t size) noexcept override
    {
        if (data == nullptr || size < 2 || size > 3)
            return;
        const std::uint8_t status = data[0] & 0xF0u;
        const bool isPitchBend = status == 0xE0u;
        const bool isModWheel = status == 0xB0u && size >= 3 && (data[1] & 0x7Fu) == 1u;
        if (!isPitchBend && !isModWheel)
            return;
        abd::synth::MidiEvent event;
        event.size = static_cast<std::uint8_t>(size);
        for (std::size_t i = 0; i < size; ++i)
            event.data[i] = data[i];
        event.samplePosition = 0;
        pushMidi(event);
    }

    bool renderBlock(float* outL, float* outR, int numSamples) noexcept override
    {
        if (!outL || !outR || numSamples <= 0)
            return false;

        const int block = std::min(numSamples, maxBlockSize_);
        std::fill_n(bufL_.data(), block, 0.0f);
        std::fill_n(bufR_.data(), block, 0.0f);
        float* ptrs[2] = { bufL_.data(), bufR_.data() };
        abd::synth::AudioBlockView view(ptrs, 2, block);

        engine_.processBlock(view,
                             pendingMidiCount_ > 0 ? pendingMidi_.data() : nullptr,
                             pendingMidiCount_);
        pendingMidiCount_ = 0;

        std::memcpy(outL, bufL_.data(), static_cast<std::size_t>(block) * sizeof(float));
        std::memcpy(outR, bufR_.data(), static_cast<std::size_t>(block) * sizeof(float));
        return true;
    }

    std::size_t getParamCount() const noexcept override
    {
        return bdmcs48::instrument::FlatParamStore::kNumSlots;
    }

    const abd::plugin::ParamDescriptor* getParamDescriptors() const noexcept override
    {
        return descriptors_.data();
    }

    float getParamByIndex(std::uint32_t index) const noexcept override
    {
        return store_.getSlot(index);
    }

    void setParamByIndex(std::uint32_t index, float plainValue) noexcept override
    {
        store_.setSlot(index, plainValue);
    }

    bool setParamByKey(std::string_view key, float value) noexcept override
    {
        const auto slot = bdmcs48::instrument::FlatParamStore::resolveSlot(key);
        if (slot >= bdmcs48::instrument::FlatParamStore::kNumSlots)
            return false;
        store_.setSlot(slot, value);
        return true;
    }

    bool getParamByKey(std::string_view key, float& outValue) const noexcept override
    {
        const auto slot = bdmcs48::instrument::FlatParamStore::resolveSlot(key);
        if (slot >= bdmcs48::instrument::FlatParamStore::kNumSlots)
            return false;
        outValue = store_.getSlot(slot);
        return true;
    }

    std::string serializeStateJson() const override
    {
        std::string out = "{\"params\":{";
        for (std::size_t i = 0; i < bdmcs48::instrument::FlatParamStore::kNumSlots; ++i)
        {
            if (i > 0) out += ',';
            out += '"';
            out += bdmcs48::instrument::FlatParamStore::spec(i).id;
            out += "\":";
            char buf[32];
            std::snprintf(buf, sizeof(buf), "%.6g", static_cast<double>(store_.getSlot(i)));
            out += buf;
        }
        out += "}}";
        return out;
    }

    bool deserializeStateJson(std::string_view jsonText) override
    {
        try
        {
            const choc::value::Value root = choc::json::parse(jsonText);
            if (!root.isObject())
                return false;
            const choc::value::ValueView params = root.getView()["params"];
            const choc::value::ValueView obj = params.isObject() ? params : root.getView();
            for (std::size_t i = 0; i < bdmcs48::instrument::FlatParamStore::kNumSlots; ++i)
            {
                const choc::value::ValueView value = obj[bdmcs48::instrument::FlatParamStore::spec(i).id];
                if (value.isInt() || value.isFloat())
                    store_.setSlot(i, static_cast<float>(value.getWithDefault<double>(0.0)));
            }
            return true;
        }
        catch (...)
        {
            return false;
        }
    }

    std::string getTelemetryJson() const override
    {
        return bdmcs48::plugin::buildUiStateJson(engine_, store_);
    }

    std::string handleCustomBridgeCall(std::string_view method, std::string_view argsJson) override
    {
        return bdmcs48::plugin::handleBridgeCall(method, argsJson, engine_, store_, sampleRate_, maxBlockSize_);
    }

private:
    void initDescriptors()
    {
        for (std::size_t i = 0; i < bdmcs48::instrument::FlatParamStore::kNumSlots; ++i)
        {
            const auto& sp = bdmcs48::instrument::FlatParamStore::spec(i);
            auto& d = descriptors_[i];
            d.id = static_cast<std::uint32_t>(i);
            d.key = sp.id;
            d.name = sp.id;
            d.module = "MCS48";
            d.minValue = sp.min;
            d.maxValue = sp.max;
            d.defaultValue = sp.def;
            d.flags = abd::plugin::kParamAutomatable;
            if (sp.id == std::string_view("diagnosticTone") || sp.id == std::string_view("freeze") || sp.id == std::string_view("dacTolerance"))
                d.flags |= abd::plugin::kParamBoolean;
            else if (sp.id == std::string_view("velocityCurve") || sp.id == std::string_view("dacQuantize"))
                d.flags |= abd::plugin::kParamStepped;
        }
    }

    void pushMidi(const abd::synth::MidiEvent& ev) noexcept
    {
        if (pendingMidiCount_ < static_cast<int>(pendingMidi_.size()))
            pendingMidi_[static_cast<std::size_t>(pendingMidiCount_++)] = ev;
    }

    bdmcs48::instrument::FlatParamStore store_;
    bdmcs48::instrument::SynthEngineCore engine_;
    std::array<abd::plugin::ParamDescriptor, bdmcs48::instrument::FlatParamStore::kNumSlots> descriptors_ {};
    std::array<abd::synth::MidiEvent, 256> pendingMidi_ {};
    int pendingMidiCount_ { 0 };
    std::vector<float> bufL_;
    std::vector<float> bufR_;
    double sampleRate_ { 44100.0 };
    int maxBlockSize_ { 512 };
};

} // namespace

namespace abd::plugin
{

const PluginDescriptor& getPluginDescriptor()
{
    static const PluginDescriptor kDesc {
        "com.abdsynths.abdmcs48se",
        "ABDMCS48SE",
        "ABD Synths",
        "https://abdsynths.com",
        "0.1.0",
        "ABDMCS48SE Sound Machine Emulator",
        'MC48',
        1180,
        760,
        true,
        true
    };
    return kDesc;
}

std::unique_ptr<IPluginEngine> createPluginEngine()
{
    return std::make_unique<ABDMcs48PluginEngine>();
}

} // namespace abd::plugin
