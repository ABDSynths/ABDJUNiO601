#include "../Core/SynthParams.h"
#include "JunoVoice.h"
#include <algorithm>

void Voice::updateParams(const SynthParams& p)
{
    params = p;

    // Compute dynamic voice variance offsets from LCG seed
    uint32_t seed = static_cast<uint32_t>(voiceIndex) * 2654435761u + 0x46756E6Bu;
    auto rng      = [&seed]() -> float {
        seed = seed * 196314165u + 907633515u;
        return static_cast<float>(seed) / static_cast<float>(0xFFFFFFFF) * 2.0f - 1.0f;
    };
    float uFrq   = rng();
    float uWidth = rng();
    float uGain  = rng();

    mVcfFrqTrim   = uFrq * p.voiceVcfFrqSpread;
    mVcfWidthTrim = 1.0f + uWidth * (p.voiceVcfWidthSpread / 1200.0f);
    mVcaGainScale = 1.0f + uGain * p.voiceVcaGainSpread;

    // [Fidelity] Staggered CV update: compute phase offsets based on voice slot
    if (params.staggeredUpdateMaxMs == 0.0f)
    {
        mVcfPhase      = 0.0f;
        mVcaPhase      = 0.0f;
        mVcfDacPending = params.vcfFreq;
        mVcaDacPending = params.vcaLevel;
        mVcfDacNext    = params.vcfFreq;
        mVcaDacNext    = params.vcaLevel;
    }
    else
    {
        int slot           = voiceIndex % 6;
        float tickPeriodMs = std::max(0.5f, params.adsrMcuRate);
        float staggerScale = params.staggeredUpdateMaxMs / 1.4371f;
        float vcfDelayMs   = slot * 0.2874f * staggerScale;
        float vcaDelayMs   = (slot * 0.2874f + 0.1253f) * staggerScale;

        mVcfPhase = std::clamp(vcfDelayMs / tickPeriodMs, 0.0f, 1.0f);
        mVcaPhase = std::clamp(vcaDelayMs / tickPeriodMs, 0.0f, 1.0f);

        mVcfDacPending = params.vcfFreq;
        mVcaDacPending = params.vcaLevel;
    }
    smoothedResonance.setTargetValue(params.resonance);

    dco.setRange(static_cast<JunoDCO::Range>(p.dcoRange));
    dco.setSawLevel(p.sawOn ? 1.0f : 0.0f);
    dco.setPulseLevel(p.pulseOn ? 1.0f : 0.0f);
    dco.setSubLevel(p.subOscLevel);
    dco.setNoiseLevel(p.noiseLevel);
    dco.setPWM(p.pwmAmount);
    // Vocabulario del panel (SynthParams): 0 = LFO, 1 = MAN, 2 = ENV.
    // El enum del DSP tiene otro orden (Manual = 0), asi que un static_cast
    // dejaba el interruptor invertido: el init — que el panel pone en LFO —
    // sonaba a MAN fijo, y el barrido de PWM nunca ocurria (F1 del Sprint 18).
    // El mapa vive en JunoDCO::pwmModeFromPanel() y tiene su propio test.
    dco.setPWMMode(JunoDCO::pwmModeFromPanel(p.pwmMode));
    dco.setMasterClock(p.masterClockHz);
    dco.setModel(GET_MODEL_DCO(p));

    // [Fidelity] VCF always uses ADSR (VCA mode switch only affects VCA)
    int adsrModel = GET_MODEL_ADSR(p);
    if (adsrModel == 0)
    {
        adsr.setMode(ADSRMode::kJ6);
    }
    else if (adsrModel == 1)
    {
        adsr.setMode(ADSRMode::kJ60);
    }
    else
    {
        adsr.setMode(ADSRMode::kJ106);
    }
    adsr.setAttackRaw(p.attack);
    adsr.setDecayRaw(p.decay);
    adsr.setSustain(p.sustain);
    adsr.setReleaseRaw(p.release);

    float adsrVar     = p.adsrVariance;
    float voiceOffset = (static_cast<float>(voiceIndex) - 2.5f) / 2.5f;
    adsr.setTimeScale(1.0f + adsrVar * voiceOffset);

    // [Fidelity] Ensure ADSR is never in Gate mode for the VCF
    adsr.setGateMode(false);
    adsr.setSlewMs(p.adsrSlewMs);
    adsr.setAttackFactor(p.adsrAttackFactor);
    adsr.setMcuRate(p.adsrMcuRate);
    adsr.setDacSteps(p.adsrDacSteps);
    adsr.setOvershoot(p.adsrOvershoot);

    // VCF Model and Resonance Curve
    int vcfModel = GET_MODEL_VCF(p);
    if (vcfModel == 0 || vcfModel == 1)
    {                                            // J6 or J60
        filter.setModelAndResCurve(false, true); // J6/60 ResK curve, OTA Saturation on
    }
    else
    {
        filter.setModelAndResCurve(true, true); // J106 ResK curve
    }
    filter.setOversample(static_cast<int>(p.oversampling));

    dco.setCalibration(calibrationPtr);
    dco.setMixerGain(p.dcoMixerGain);
    dco.setPWMOffset(p.pwmOffset);
    dco.setNoiseGain(p.noiseGain);
    dco.setVoiceVariance(p.voiceVariance);
    dco.setGlobalDriftScale(p.dcoGlobalDrift);
    dco.setVoiceDriftScale(p.dcoVoiceDrift);
    dco.setDriftRate(p.dcoDriftRate);
    dco.setLfoPitchDepth(p.dcoLfoPitchDepth);
    dco.setPwmCalibration(p.pwmMinDuty, p.pwmMaxDuty, p.pwmCenterDuty, p.pwmOffThreshold);
    dco.setPwmSlew(p.pwmSlewRateManual, p.pwmSlewRateLFO);
    dco.setNoiseGainScale(p.noiseGainScale);

    updateHPF();
}

void Voice::updateHPF(int position)
{
    int activePos = (position >= 0) ? position : params.hpfFreq;
    int hpfModel  = GET_MODEL_HPF(params);
    if (hpfModel == 0)
    {
        // Juno-6: potenciometro continuo. hpfFreq da el escalon y hpfFreqFine la
        // fraccion dentro de el, de modo que los cuatro anclajes medidos se
        // conservan y entre ellos la curva PCHIP no tiene escalones.
        hpf.setMode(HPFMode::J6Continuous);
        const float fine  = std::clamp(params.hpfFreqFine, 0.0f, 1.0f);
        const float steps = std::clamp((float)activePos + fine, 0.0f, 3.0f);
        hpf.setContinuousPosition(steps / 3.0f, params.hpfBassBoostGain);
        return;
    }
    else if (hpfModel == 1)
    {
        hpf.setMode(HPFMode::J60);
    }
    else
    {
        hpf.setMode(HPFMode::J106);
    }
    hpf.setPosition(activePos, params.hpfFreq1, params.hpfFreq2, params.hpfFreq3, params.hpfBassBoostGain);
}

void Voice::forceUpdate()
{
    updateParams(params);
    smoothedCutoff.setCurrentAndTargetValue(params.vcfFreq);
    smoothedResonance.setCurrentAndTargetValue(params.resonance);
    smoothedVCALevel.setCurrentAndTargetValue(params.vcaLevel);
    mVcfDacPending = params.vcfFreq;
    mVcfDacNext    = params.vcfFreq;
    mVcaDacPending = params.vcaLevel;
    mVcaDacNext    = params.vcaLevel;
    filter.reset();
    hpf.reset();
}
