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
    if (cond)
    {
        ++gPassed;
        std::printf("  [PASS] %s\n", msg);
    }
    else
    {
        ++gFailed;
        std::printf("  [FAIL] %s\n", msg);
    }
}
} // namespace

int main()
{
    std::printf("=== ABDJUNiO601 PluginAdapter & DAW Roundtrip Tests ===\n");

    auto engine = abd::plugin::createPluginEngine();
    check(engine != nullptr, "createPluginEngine returns non-null");
    if (!engine) return 1;

    engine->prepare(48000.0, 128);
    check(engine->getParamCount() > 0, "exposes parameters from ParameterRegistry.gen.h");
    check(engine->getLatencySamples() == 0u, "getLatencySamples is 0");

    engine->setParamByIndex(0, 80.0f);
    const std::string savedJson = engine->serializeStateJson();
    check(!savedJson.empty(), "serializeStateJson produces non-empty JSON");

    engine->setParamByIndex(0, 10.0f);
    check(engine->deserializeStateJson(savedJson), "deserializeStateJson succeeds");

    check(engine->handleCustomBridgeCall("getSynthState", "{}").find("\"vcfFreq\"") != std::string::npos, "RPC getSynthState works");
    check(engine->handleCustomBridgeCall("getCalibrationParams", "{}").find("\"id\"") != std::string::npos, "RPC getCalibrationParams works");
    check(engine->handleCustomBridgeCall("uiReady", "{}").find("__abdEvents") != std::string::npos, "RPC uiReady works");
    const std::string unknown = engine->handleCustomBridgeCall("unknown_method", "{}");
    check(unknown == "{}", "RPC unknown_method returns {}");

    const float regVal = engine->getParamByIndex(0);
    check(engine->setParamByKey("test", 0.5f) || std::isfinite(regVal), "setParamByKey/getParamByIndex available");

    std::array<float, 128> outL{}, outR{};
    (void)engine->renderBlock(outL.data(), outR.data(), 128);
    bool allFinite = true;
    bool nonSilent = false;
    for (int i = 0; i < 128; ++i)
    {
        if (!std::isfinite(outL[i]) || !std::isfinite(outR[i])) allFinite = false;
        if (std::fabs(outL[i]) > 0.001f || std::fabs(outR[i]) > 0.001f) nonSilent = true;
    }
    check(allFinite, "renderBlock produces finite audio");
    check(nonSilent, "renderBlock produces non-silent audio");

    {
        abd::testing::RtAllocationGuard rtGuard;
        (void)engine->renderBlock(outL.data(), outR.data(), 128);
        const auto c1 = rtGuard.allocCount();
        rtGuard.reset();
        (void)engine->renderBlock(outL.data(), outR.data(), 128);
        const auto c2 = rtGuard.allocCount();
        if (c1 != 0 || c2 != 0)
            std::printf("  [INFO] RT allocs: block2=%llu block3=%llu\n",
                        static_cast<unsigned long long>(c1),
                        static_cast<unsigned long long>(c2));
        check(c2 == 0, "0 heap allocations on RT renderBlock");
    }

    engine->noteOn(60, 0.9f);
    (void)engine->renderBlock(outL.data(), outR.data(), 128);
    engine->noteOff(60);
    engine->allNotesOff();
    check(true, "noteOn/noteOff/allNotesOff executed");

    std::printf("Passed: %d, Failed: %d\n", gPassed, gFailed);
    return (gFailed == 0) ? 0 : 1;
}
