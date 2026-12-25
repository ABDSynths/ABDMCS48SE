#pragma once

#include <string>
#include <string_view>

namespace bdmcs48::instrument
{
class SynthEngineCore;
class FlatParamStore;
}

namespace bdmcs48::plugin
{

/**
 * Handles the WebUI RPC calls that the CHOC host forwards through callEngine().
 * Returns a JSON string response (already quoted when the payload is a string).
 */
std::string handleBridgeCall(std::string_view method,
                             std::string_view argsJson,
                             bdmcs48::instrument::SynthEngineCore& engine,
                             bdmcs48::instrument::FlatParamStore& store,
                             double sampleRate,
                             int maxBlockSize);

} // namespace bdmcs48::plugin
