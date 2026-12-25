#pragma once

namespace juno_frozen
{

inline void ChorusBBDFrozen::process(float inL, float inR, float& outL, float& outR)
{
    if (mode == Mode::Off)
    {
        outL = inL;
        outR = inR;
        return;
    }

    const float s = static_cast<float>(sr);

    float baseDepthMs = 2.13f;
    if (mode == Mode::ChorusII)
        baseDepthMs = 1.71f;
    else if (mode == Mode::ChorusBoth)
        baseDepthMs = 0.236f;

    const float delayDepth = baseDepthMs * (calModDepth / 1.5f) * m_depth;

    const float centerDelayMs = (mode == Mode::ChorusII) ? calDelayII : calDelayI;
    const float currentRate   = (mode == Mode::ChorusBoth) ? calBothRate : lfoRate;
    const double phaseInc     = kPi * 2.0 * currentRate / sr;

    const float drive = 0.1f * calSatBoost;
    lineL.mSatDrive   = drive;
    lineR.mSatDrive   = drive;

    float lfo;
    if (mode == Mode::ChorusBoth)
    {
        lfo = abd::dsp::sin(static_cast<float>(lfoPhase));
    }
    else
    {
        const double norm = lfoPhase / (kPi * 2.0);
        lfo               = 1.0f - 4.0f * static_cast<float>(std::abs(norm - 0.5));
    }

    constexpr float kBBDClockTrim = 0.015f;
    float delay0Ms                = (centerDelayMs + delayDepth * lfo) * (1.0f - kBBDClockTrim);
    float delay1Ms                = (centerDelayMs - delayDepth * lfo) * (1.0f + kBBDClockTrim);

    constexpr float kMinDelayMs = 0.1f;
    delay0Ms                    = std::max(delay0Ms, kMinDelayMs);
    delay1Ms                    = std::max(delay1Ms, kMinDelayMs);

    const float delay0samp = delay0Ms * 0.001f * s;
    const float delay1samp = delay1Ms * 0.001f * s;

    constexpr float kMinClockHz = 5000.0f;
    float clock0                = 256.0f / (2.0f * delay0Ms * 0.001f);
    float clock1                = 256.0f / (2.0f * delay1Ms * 0.001f);
    clock0                      = std::max(clock0, kMinClockHz);
    clock1                      = std::max(clock1, kMinClockHz);

    constexpr float kLeakMinFrac = 0.0126f;
    const float invDepth         = (delayDepth > 1.0e-9f) ? 1.0f / delayDepth : 0.0f;
    const float lfo0             = (delay0Ms - centerDelayMs) * invDepth;
    const float lfo1             = (delay1Ms - centerDelayMs) * invDepth;
    const float lfoNorm0         = (lfo0 + 1.0f) * 0.5f;
    const float lfoNorm1         = (lfo1 + 1.0f) * 0.5f;
    const float leakAmount0      = delayDepth * (kLeakMinFrac + (1.0f - kLeakMinFrac) * lfoNorm0);
    const float leakAmount1      = delayDepth * (kLeakMinFrac + (1.0f - kLeakMinFrac) * lfoNorm1);

    const float noiseN0 = leakNoiseL.Process();
    const float noiseN1 = leakNoiseR.Process();

    const float baseNoiseGain = abd::dsp::pow(10.0f, hissLvlDb / 20.0f);
    const float wetPink0      = wetNoiseL.Process(calHissColor) * baseNoiseGain * hissMultiplier;
    const float wetPink1      = wetNoiseR.Process(calHissColor) * baseNoiseGain * hissMultiplier;

    const float gainModScale          = delayDepth / 2.13f;
    constexpr float kBBDClickGain     = 0.11f;
    constexpr float kBBDSlowClickGain = 0.022f;

    const float click0Pri = clickL_Pri.Process(-lfo) * kBBDClickGain * gainModScale;
    const float click1Pri = clickR_Pri.Process(lfo) * kBBDClickGain * gainModScale;
    const float click0Slo = clickL_Slo.Process(lfo) * kBBDSlowClickGain * gainModScale;
    const float click1Slo = clickR_Slo.Process(-lfo) * kBBDSlowClickGain * gainModScale;

    constexpr float kBBDLeakageGain = 8.8e-3f;
    const float bbdIn0              = (wetPink0 + noiseN0 * kBBDLeakageGain * leakAmount0 + click0Pri - click0Slo) * hissMultiplier;
    const float bbdIn1              = (wetPink1 + noiseN1 * kBBDLeakageGain * leakAmount1 + click1Pri - click1Slo) * hissMultiplier;

    float wet0 = lineL.Process(inL, delay0samp, bbdIn0);
    float wet1 = lineR.Process(inR, delay1samp, bbdIn1);

    constexpr float kBBDGainTrim       = 0.04f;
    constexpr float kBBDCTELossCoeff   = 4468.0f;
    constexpr float kBBDInvClockCenter = 1.0f / 40000.0f;

    float gain0 = (1.0f + kBBDGainTrim) * (1.0f - kBBDCTELossCoeff * (1.0f / clock0 - kBBDInvClockCenter));
    float gain1 = (1.0f - kBBDGainTrim) * (1.0f - kBBDCTELossCoeff * (1.0f / clock1 - kBBDInvClockCenter));
    wet0 *= gain0;
    wet1 *= gain1;

    constexpr float kClickRingGain = 0.06f;
    wet0 += clickRingL.Process(click0Pri) * kClickRingGain * hissMultiplier;
    wet1 += clickRingR.Process(click1Pri) * kClickRingGain * hissMultiplier;

    const float ripple = wetRipple.Process() * hissMultiplier;
    wet0 += ripple;
    wet1 += ripple;

    const float dryMix       = 1.0f - wetMix * (1.0f - calGainDry);
    const float wetMixAmount = wetMix * calGainWet;

    outL = dryMix * inL + wetMixAmount * wet0;
    outR = dryMix * inR + wetMixAmount * wet1;

    lfoPhase += phaseInc;
    if (lfoPhase >= kPi * 2.0) lfoPhase -= kPi * 2.0;
}

} // namespace juno_frozen
