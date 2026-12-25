#pragma once

#include <string>

namespace bdmcs48::instrument
{
class SynthEngineCore;
class FlatParamStore;
}

namespace bdmcs48::plugin
{

/** Builds the JSON snapshot consumed by the WebUI (protocol 1). */
std::string buildUiStateJson(const bdmcs48::instrument::SynthEngineCore& engine,
                             const bdmcs48::instrument::FlatParamStore& store);

} // namespace bdmcs48::plugin
