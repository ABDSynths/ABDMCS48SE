#include "plugin/Mcs48UiStateJson.h"

#include "instrument/FlatParamStore.h"
#include "instrument/SynthEngineCore.h"

#include <cstdio>
#include <string>

namespace bdmcs48::plugin
{

namespace
{

const char* targetName(bdmcs48::instrument::MatrixTarget target) noexcept
{
    switch (target)
    {
        case bdmcs48::instrument::MatrixTarget::LatchWrite: return "latch_write";
        case bdmcs48::instrument::MatrixTarget::DacQuantize: return "dac_quantize";
        case bdmcs48::instrument::MatrixTarget::Freeze: return "freeze";
        case bdmcs48::instrument::MatrixTarget::EngineClock:
        default: return "engine_clock";
    }
}

} // namespace

std::string buildUiStateJson(const bdmcs48::instrument::SynthEngineCore& engine,
                             const bdmcs48::instrument::FlatParamStore& store)
{
    std::string st = "{\"protocol\":1";
    for (std::size_t i = 0; i < bdmcs48::instrument::FlatParamStore::kNumSlots; ++i)
    {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%.6g", static_cast<double>(store.getSlot(i)));
        st += ",\"";
        st += bdmcs48::instrument::FlatParamStore::spec(i).id;
        st += "\":";
        st += buf;
    }

    st += ",\"seed\":0,\"rows\":[";
    const auto& rows = engine.matrix().rows();
    for (std::size_t r = 0; r < rows.size(); ++r)
    {
        if (r > 0) st += ',';
        const auto& row = rows[r];
        st += "{\"enabled\":";
        st += row.enabled ? "true" : "false";
        st += ",\"note\":" + std::to_string(row.note);
        st += ",\"target\":\"";
        st += targetName(row.target);
        st += "\",\"value\":" + std::to_string(row.value);
        st += ",\"currentValue\":" + std::to_string(row.currentValue);
        st += ",\"probability\":" + std::to_string(row.probability);
        st += ",\"delayMs\":" + std::to_string(row.delayMs);
        st += ",\"mutation\":\"none\",\"mutationAmount\":0}";
    }
    st += "]";

    st += ",\"firmware\":{\"label\":\"MCS-48 Enhanced Mono Voice\",\"hash\":\"demo\","
          "\"id\":\"enhanced-mono\",\"name\":\"Enhanced Mono Voice\",\"version\":\"1.0.0\"}";

    st += ",\"engine\":{\"note\":" + std::to_string(engine.displayNote());
    st += ",\"frequency\":" + std::to_string(engine.displayFrequency());
    st += ",\"sounding\":";
    st += engine.sounding() ? "true" : "false";
    st += ",\"diagnosticTone\":";
    st += engine.isDiagnosticToneEnabled() ? "true" : "false";
    st += ",\"level\":" + std::to_string(engine.displayLevel());
    st += ",\"lastCommandId\":" + std::to_string(engine.lastCommandId());
    st += ",\"lastCommandValue\":" + std::to_string(engine.lastCommandValue());
    st += ",\"droppedMatrixCommands\":" + std::to_string(engine.matrixDropped());
    st += ",\"underruns\":" + std::to_string(engine.underruns());
    // Ruedas: la UI las refleja cuando el pitch bend o el CC1 llegan por MIDI.
    st += ",\"pitchBend\":" + std::to_string(engine.pitchBend());
    st += ",\"modWheel\":" + std::to_string(engine.modWheel());

    if (const auto* host = engine.activeHost())
    {
        const auto status = host->status();
        st += ",\"pc\":" + std::to_string(status.programCounter);
        st += ",\"a\":" + std::to_string(status.accumulator);
        st += ",\"psw\":" + std::to_string(status.psw);
        st += ",\"bank\":" + std::to_string(status.bank);
        st += ",\"cycles\":" + std::to_string(status.cpuCycles);
        st += ",\"faulted\":";
        st += status.faulted != 0 ? "true" : "false";
        st += ",\"peakLevel\":" + std::to_string(status.peakLevel);
        st += ",\"rmsLevel\":" + std::to_string(status.rmsLevel);
        st += ",\"waveform\":[";
        for (std::size_t w = 0; w < 8; ++w)
        {
            if (w > 0) st += ',';
            st += std::to_string(status.waveform[w]);
        }
        st += "]";
    }

    st += "}}";
    return st;
}

} // namespace bdmcs48::plugin
