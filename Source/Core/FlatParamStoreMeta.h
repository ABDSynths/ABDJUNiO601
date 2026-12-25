#pragma once

#include "JunoVoiceManager.h"
#include "PwmModelRules.h"
#include <algorithm>
#include <array>

namespace abd::junio601
{

struct FlatParamStoreMeta
{
    static constexpr int kNumParams = 84;

    struct ParamMeta
    {
        const char* id;
        float minVal;
        float maxVal;
        float defaultVal;
        bool isDiscrete;
    };

    static inline constexpr std::array<ParamMeta, kNumParams> kMeta = {{
        {"dcoRange", 0.0f, 2.0f, 1.0f, true},
        {"sawOn", 0.0f, 1.0f, 1.0f, true},
        {"pulseOn", 0.0f, 1.0f, 0.0f, true},
        {"pwm", 0.0f, 1.0f, 0.0f, false},
        {"pwmMode", 0.0f, 2.0f, static_cast<float>(PwmModelRules::kDefaultMode), true},
        {"subOsc", 0.0f, 1.0f, 0.0f, false},
        {"noise", 0.0f, 1.0f, 0.0f, false},
        {"lfoToDCO", 0.0f, 1.0f, 0.0f, false},
        {"hpfFreq", 0.0f, 3.0f, 0.0f, true},
        {"hpfFreqFine", 0.0f, 1.0f, 0.0f, false},
        {"vcfFreq", 0.0f, 1.0f, 1.0f, false},
        {"resonance", 0.0f, 1.0f, 0.0f, false},
        {"thermalDrift", 0.0f, 1.0f, 0.0f, false},
        {"unisonWidth", 0.0f, 1.0f, 0.0f, false},
        {"unisonDetune", 0.0f, 1.0f, 0.15f, false},
        {"chorusMix", 0.0f, 1.0f, 1.0f, false},
        {"vcfPolarity", 0.0f, 1.0f, 0.0f, true},
        {"kybdTracking", 0.0f, 1.0f, 0.0f, false},
        {"envAmount", 0.0f, 1.0f, 0.5f, false},
        {"lfoToVCF", 0.0f, 1.0f, 0.0f, false},
        {"vcaMode", 0.0f, 1.0f, 0.0f, true},
        {"vcaLevel", 0.0f, 1.0f, 1.0f, false},
        {"attack", 0.0f, 1.0f, 0.0f, false},
        {"decay", 0.0f, 1.0f, 0.0f, false},
        {"sustain", 0.0f, 1.0f, 1.0f, false},
        {"release", 0.0f, 1.0f, 0.0f, false},
        {"lfoRate", 0.0f, 1.0f, 0.5f, false},
        {"lfoDelay", 0.0f, 1.0f, 0.0f, false},
        {"chorus1", 0.0f, 1.0f, 0.0f, true},
        {"chorus2", 0.0f, 1.0f, 0.0f, true},
        {"polyMode", 1.0f, 3.0f, 1.0f, true},
        {"portamentoTime", 0.0f, 1.0f, 0.0f, false},
        {"portamentoOn", 0.0f, 1.0f, 0.0f, true},
        {"portamentoLegato", 0.0f, 1.0f, 0.0f, true},
        {"bender", -1.0f, 1.0f, 0.0f, false},
        {"benderToDCO", 0.0f, 1.0f, 0.0f, false},
        {"benderToVCF", 0.0f, 1.0f, 0.0f, false},
        {"benderToLFO", 0.0f, 1.0f, 0.0f, false},
        {"tune", -50.0f, 50.0f, 0.0f, false},
        {"midiOut", 0.0f, 1.0f, 0.0f, true},
        {"memoryProtect", 0.0f, 1.0f, 0.0f, true},
        {"masterVolume", 0.0f, 1.0f, 1.0f, false},
        {"lfoTrig", 0.0f, 1.0f, 0.0f, true},
        {"midiChannel", 1.0f, 16.0f, 1.0f, true},
        {"benderRange", 1.0f, 12.0f, 2.0f, true},
        {"velocitySens", 0.0f, 1.0f, 0.5f, false},
        {"lcdBrightness", 0.0f, 1.0f, 0.8f, false},
        {"numVoices", 1.0f, 16.0f, static_cast<float>(std::min(6, ABDJUNIO601_MAX_VOICES)), true},
        {"sustainInverted", 0.0f, 1.0f, 0.0f, true},
        {"arpHold", 0.0f, 1.0f, 0.0f, true},
        {"chorusHiss", 0.0f, 2.0f, 1.0f, false},
        {"midiFunction", 0.0f, 2.0f, 2.0f, true},
        {"aftertouchToVCF", 0.0f, 1.0f, 0.5f, false},
        {"lowCpuMode", 0.0f, 1.0f, 0.0f, true},
        {"modelDCO", 0.0f, 2.0f, 2.0f, true},
        {"modelHPF", 0.0f, 2.0f, 2.0f, true},
        {"modelVCF", 0.0f, 2.0f, 2.0f, true},
        {"modelADSR", 0.0f, 2.0f, 2.0f, true},
        {"modelChorus", 0.0f, 2.0f, 2.0f, true},
        {"modelArp", 0.0f, 2.0f, 0.0f, true},
        {"modelPoly", 0.0f, 2.0f, 2.0f, true},
        {"modelPorta", 0.0f, 2.0f, 2.0f, true},
        {"modelUnison", 0.0f, 2.0f, 2.0f, true},
        {"arpEnabled", 0.0f, 1.0f, 0.0f, true},
        {"arpMode", 0.0f, 2.0f, 0.0f, true},
        {"arpRange", 0.0f, 2.0f, 0.0f, true},
        {"arpRate", 0.0f, 1.0f, 0.5f, false},
        {"arpSync", 0.0f, 1.0f, 0.0f, true},
        {"arpDivision", 0.0f, 8.0f, 6.0f, true},
        {"delayEnabled", 0.0f, 1.0f, 0.0f, true},
        {"delaySetting", 0.0f, 11.0f, 11.0f, true},
        {"delayRepeatRate", 0.0f, 1.0f, 0.5f, false},
        {"delayIntensity", 0.0f, 1.0f, 0.5f, false},
        {"delayBass", 0.0f, 1.0f, 0.5f, false},
        {"delayTreble", 0.0f, 1.0f, 0.5f, false},
        {"delayReverbVol", 0.0f, 1.0f, 0.5f, false},
        {"delayEchoVol", 0.0f, 1.0f, 0.5f, false},
        {"delayEchoCancel", 0.0f, 1.0f, 0.0f, true},
        {"delaySyncEnabled", 0.0f, 1.0f, 0.0f, true},
        {"delaySyncDivision", 0.0f, 8.0f, 2.0f, true},
        {"delayReverbType", 0.0f, 2.0f, 0.0f, true},
        {"delayWowFlutter", 0.0f, 1.0f, 0.5f, false},
        {"delayReverbDecay", 0.0f, 1.0f, 0.5f, false},
        {"delayEchoIsolator", 0.0f, 1.0f, 0.5f, false},
    }};
};

} // namespace abd::junio601
