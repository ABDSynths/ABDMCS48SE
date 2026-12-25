#include "PluginWrapper/IPluginEngine.h"
#include "Testing/RtAllocationGuard.h"

ABD_INSTALL_GLOBAL_RT_NEW_HOOKS()

#include <array>
#include <cmath>
#include <cstdio>
#include <string>

namespace
{
int gPassed = 0;
int gFailed = 0;

void check(bool cond, const char* msg)
{
    if (cond) { ++gPassed; std::printf("  [PASS] %s\n", msg); }
    else { ++gFailed; std::printf("  [FAIL] %s\n", msg); }
}
} // namespace

int main()
{
    std::printf("=== ABDMCS48SE PluginAdapter & DAW Roundtrip Tests ===\n");

    auto engine = abd::plugin::createPluginEngine();
    check(engine != nullptr, "createPluginEngine returns non-null");
    if (!engine) return 1;

    engine->prepare(48000.0, 128);
    check(engine->getParamCount() > 0, "exposes parameters from FlatParamStore");
    check(engine->getLatencySamples() == 0u, "getLatencySamples is 0");

    engine->setParamByIndex(0, -3.0f);
    const std::string savedJson = engine->serializeStateJson();
    check(!savedJson.empty(), "serializeStateJson produces non-empty JSON");

    engine->setParamByIndex(0, -12.0f);
    check(engine->deserializeStateJson(savedJson), "deserializeStateJson succeeds");
    check(std::fabs(engine->getParamByIndex(0) - (-3.0f)) < 1e-3f, "deserializeStateJson restores param 0");

    check(engine->handleCustomBridgeCall("getState", "[]").size() > 2, "RPC getState works");
    check(engine->getTelemetryJson().find('{') != std::string::npos, "getTelemetryJson works");
    check(engine->handleCustomBridgeCall("listFirmwares", "[]").find("firmwares") != std::string::npos, "RPC listFirmwares works");
    const std::string unknown = engine->handleCustomBridgeCall("unknown_method", "{}");
    check(unknown == "{}", "RPC unknown_method returns {}");

    float regVal = 0.0f;
    check(engine->setParamByKey("gain", -6.0f) && engine->getParamByKey("gain", regVal), "setParamByKey/getParamByKey available");

    engine->noteOn(60, 0.9f);
    std::array<float, 128> outL {}, outR {};
    bool allFinite = true;
    bool nonSilent = false;
    for (int b = 0; b < 4; ++b) {
        engine->renderBlock(outL.data(), outR.data(), 128);
        for (int i = 0; i < 128; ++i) {
            if (!std::isfinite(outL[i]) || !std::isfinite(outR[i])) allFinite = false;
            if (std::fabs(outL[i]) > 0.0001f || std::fabs(outR[i]) > 0.0001f) nonSilent = true;
        }
    }
    check(allFinite, "renderBlock produces finite audio");
    check(nonSilent, "renderBlock produces non-silent audio");

    {
        abd::testing::RtAllocationGuard rtGuard;
        engine->renderBlock(outL.data(), outR.data(), 128);
        check(rtGuard.isZeroAlloc(), "0 heap allocations on RT renderBlock");
    }

    engine->noteOff(60);
    engine->renderBlock(outL.data(), outR.data(), 128);
    engine->allNotesOff();
    check(engine->handleCustomBridgeCall("allNotesOff", "[]") == "\"\"", "RPC allNotesOff accepted");

    std::printf("Passed: %d, Failed: %d\n", gPassed, gFailed);
    return (gFailed == 0) ? 0 : 1;
}
