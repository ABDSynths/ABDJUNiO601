#pragma once

#include "FlatParamStoreMeta.h"
#include "JunoVoiceManager.h"
#include "PwmModelRules.h"
#include "SynthParams.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>

namespace abd::junio601
{

/**
 * Flat lock-free parameter store mirroring the 84 APVTS parameters in ParameterLayout.h.
 * Zero JUCE dependency, safe for audio-thread reads and UI/MIDI writes.
 */
struct FlatParamStore
{
    static constexpr int kNumParams = 84;

    enum ParamId : int
    {
        kDcoRange = 0,
        kSawOn,
        kPulseOn,
        kPwm,
        kPwmMode,
        kSubOsc,
        kNoise,
        kLfoToDCO,
        kHpfFreq,
        kHpfFreqFine,
        kVcfFreq,
        kResonance,
        kThermalDrift,
        kUnisonWidth,
        kUnisonDetune,
        kChorusMix,
        kVcfPolarity,
        kKybdTracking,
        kEnvAmount,
        kLfoToVCF,
        kVcaMode,
        kVcaLevel,
        kAttack,
        kDecay,
        kSustain,
        kRelease,
        kLfoRate,
        kLfoDelay,
        kChorus1,
        kChorus2,
        kPolyMode,
        kPortamentoTime,
        kPortamentoOn,
        kPortamentoLegato,
        kBender,
        kBenderToDCO,
        kBenderToVCF,
        kBenderToLFO,
        kTune,
        kMidiOut,
        kMemoryProtect,
        kMasterVolume,
        kLfoTrig,
        kMidiChannel,
        kBenderRange,
        kVelocitySens,
        kLcdBrightness,
        kNumVoices,
        kSustainInverted,
        kArpHold,
        kChorusHiss,
        kMidiFunction,
        kAftertouchToVCF,
        kLowCpuMode,
        kModelDCO,
        kModelHPF,
        kModelVCF,
        kModelADSR,
        kModelChorus,
        kModelArp,
        kModelPoly,
        kModelPorta,
        kModelUnison,
        kArpEnabled,
        kArpMode,
        kArpRange,
        kArpRate,
        kArpSync,
        kArpDivision,
        kDelayEnabled,
        kDelaySetting,
        kDelayRepeatRate,
        kDelayIntensity,
        kDelayBass,
        kDelayTreble,
        kDelayReverbVol,
        kDelayEchoVol,
        kDelayEchoCancel,
        kDelaySyncEnabled,
        kDelaySyncDivision,
        kDelayReverbType,
        kDelayWowFlutter,
        kDelayReverbDecay,
        kDelayEchoIsolator
    };

    using ParamMeta                                                        = FlatParamStoreMeta::ParamMeta;
    static inline constexpr const std::array<ParamMeta, kNumParams>& kMeta = FlatParamStoreMeta::kMeta;

    std::array<std::atomic<float>, kNumParams> values{};

    FlatParamStore() noexcept
    {
        resetToDefaults();
    }

    void resetToDefaults() noexcept
    {
        for (size_t i = 0; i < static_cast<size_t>(kNumParams); ++i)
            values[i].store(kMeta[i].defaultVal, std::memory_order_relaxed);
    }

    void setRaw(int idx, float rawVal) noexcept
    {
        if (idx < 0 || idx >= kNumParams) return;
        const auto& m = kMeta[static_cast<size_t>(idx)];
        float clamped = std::clamp(rawVal, m.minVal, m.maxVal);
        if (m.isDiscrete)
            clamped = static_cast<float>(std::lround(clamped));
        values[static_cast<size_t>(idx)].store(clamped, std::memory_order_relaxed);
    }

    void setNormalized(int idx, float norm01) noexcept
    {
        if (idx < 0 || idx >= kNumParams) return;
        const auto& m = kMeta[static_cast<size_t>(idx)];
        const float n = std::clamp(norm01, 0.0f, 1.0f);
        setRaw(idx, m.minVal + n * (m.maxVal - m.minVal));
    }

    [[nodiscard]] float getRaw(int idx) const noexcept
    {
        if (idx < 0 || idx >= kNumParams) return 0.0f;
        return values[static_cast<size_t>(idx)].load(std::memory_order_relaxed);
    }

    void applyTo(SynthParams& p) const noexcept
    {
        auto getI = [this](int idx) {
            return static_cast<int>(std::lround(getRaw(idx)));
        };
        auto getB = [this](int idx) {
            return getRaw(idx) > 0.5f;
        };

        p.dcoRange          = getI(kDcoRange);
        p.sawOn             = getB(kSawOn);
        p.pulseOn           = getB(kPulseOn);
        p.pwmAmount         = getRaw(kPwm);
        p.pwmMode           = getI(kPwmMode);
        p.subOscLevel       = getRaw(kSubOsc);
        p.noiseLevel        = getRaw(kNoise);
        p.lfoToDCO          = getRaw(kLfoToDCO);
        p.hpfFreq           = getI(kHpfFreq);
        p.hpfFreqFine       = getRaw(kHpfFreqFine);
        p.vcfFreq           = getRaw(kVcfFreq);
        p.resonance         = getRaw(kResonance);
        p.thermalDrift      = getRaw(kThermalDrift);
        p.unisonStereoWidth = getRaw(kUnisonWidth);
        p.unisonDetune      = getRaw(kUnisonDetune);
        p.chorusMix         = getRaw(kChorusMix);
        p.vcfPolarity       = getI(kVcfPolarity);
        p.kybdTracking      = getRaw(kKybdTracking);
        p.envAmount         = getRaw(kEnvAmount);
        p.lfoToVCF          = getRaw(kLfoToVCF);
        p.vcaMode           = getI(kVcaMode);
        p.vcaLevel          = getRaw(kVcaLevel);
        p.attack            = getRaw(kAttack);
        p.decay             = getRaw(kDecay);
        p.sustain           = getRaw(kSustain);
        p.release           = getRaw(kRelease);
        p.lfoRate           = getRaw(kLfoRate);
        p.lfoDelay          = getRaw(kLfoDelay);
        p.chorus1           = getB(kChorus1);
        p.chorus2           = getB(kChorus2);
        if (p.chorus1 && p.chorus2)
            p.chorusMode = 3;
        else if (p.chorus2)
            p.chorusMode = 2;
        else if (p.chorus1)
            p.chorusMode = 1;
        else
            p.chorusMode = 0;

        p.polyMode         = getI(kPolyMode);
        p.portamentoTime   = getRaw(kPortamentoTime);
        p.portamentoOn     = getB(kPortamentoOn);
        p.portamentoLegato = getB(kPortamentoLegato);
        p.benderValue      = getRaw(kBender);
        p.benderToDCO      = getRaw(kBenderToDCO);
        p.benderToVCF      = getRaw(kBenderToVCF);
        p.benderToLFO      = getRaw(kBenderToLFO);
        p.tune             = getRaw(kTune);
        p.midiOut          = getB(kMidiOut);
        p.memoryProtect    = getB(kMemoryProtect);
        p.masterVolume     = getRaw(kMasterVolume);

        p.midiChannel     = getI(kMidiChannel);
        p.benderRange     = getI(kBenderRange);
        p.velocitySens    = getRaw(kVelocitySens);
        p.lcdBrightness   = getRaw(kLcdBrightness);
        p.numVoices       = std::clamp(getI(kNumVoices), 1, ABDJUNIO601_MAX_VOICES);
        p.sustainInverted = getB(kSustainInverted);
        p.arpHold         = getB(kArpHold);
        p.chorusHiss      = getRaw(kChorusHiss);
        p.midiFunction    = getI(kMidiFunction);
        p.aftertouchToVCF = getRaw(kAftertouchToVCF);
        p.lowCpuMode      = getB(kLowCpuMode);

        p.modelDCO    = getI(kModelDCO);
        p.modelHPF    = getI(kModelHPF);
        p.modelVCF    = getI(kModelVCF);
        p.modelADSR   = getI(kModelADSR);
        p.modelChorus = getI(kModelChorus);
        p.modelArp    = getI(kModelArp);
        p.modelPoly   = getI(kModelPoly);
        p.modelPorta  = getI(kModelPorta);
        p.modelUnison = getI(kModelUnison);

        p.arpEnabled  = getB(kArpEnabled);
        p.arpMode     = getI(kArpMode);
        p.arpRange    = getI(kArpRange);
        p.arpRate     = getRaw(kArpRate);
        p.arpSync     = getB(kArpSync);
        p.arpDivision = getI(kArpDivision);

        p.delayEnabled      = getB(kDelayEnabled);
        p.delaySetting      = getI(kDelaySetting);
        p.delayRepeatRate   = getRaw(kDelayRepeatRate);
        p.delayIntensity    = getRaw(kDelayIntensity);
        p.delayBass         = getRaw(kDelayBass);
        p.delayTreble       = getRaw(kDelayTreble);
        p.delayReverbVol    = getRaw(kDelayReverbVol);
        p.delayEchoVol      = getRaw(kDelayEchoVol);
        p.delayEchoCancel   = getB(kDelayEchoCancel);
        p.delaySyncEnabled  = getB(kDelaySyncEnabled);
        p.delaySyncDivision = getI(kDelaySyncDivision);
        p.delayReverbType   = getI(kDelayReverbType);
        p.delayWowFlutter   = getRaw(kDelayWowFlutter);
        p.delayReverbDecay  = getRaw(kDelayReverbDecay);
        p.delayEchoIsolator = getRaw(kDelayEchoIsolator);
    }
};

} // namespace abd::junio601
