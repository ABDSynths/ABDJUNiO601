#include "../Core/CalibrationSettings.h"
#include "../Core/JunoPureUtils.h"
#include "JunoVCF.h"
#include <algorithm>
#include <cmath>

// ------------------------------------------------------------
// Proceso ZDF VCF principal
// ------------------------------------------------------------
float JunoVCF::processSample(float input,
                             float cutoff01,
                             float resonance,
                             float envAmount,
                             float envVal,
                             bool envInverted,
                             float lfoAmount,
                             float lfoVal,
                             float kybdTrack,
                             float currentFreqHz,
                             float benderValue,
                             float benderToVCF,
                             float selfOscThreshold,
                             float saturationScale,
                             float selfOscInt,
                             float vcfWidth,
                             float vcfFrqTrim,
                             CalibrationSettings* cal)
{
    float cutoffHz = computeCutoffHz(cutoff01, envAmount, envVal, envInverted, lfoAmount, lfoVal,
                                     kybdTrack, currentFreqHz, benderValue, benderToVCF, vcfWidth, vcfFrqTrim, cal);

    float safeMaxHz = (float)sampleRate * 0.45f;
    cutoffHz        = std::clamp(cutoffHz, 10.0f, safeMaxHz);

    float frq = cutoffHz / (float)(sampleRate * 0.5);

    float resPolK = cal != nullptr ? cal->getValue("vcfResPolK") : 1.24f;

    float k = mJ106Res ? (resPolK * computeResonanceFeedback(resonance, selfOscThreshold, selfOscInt))
                       : ResK_J6(resonance);
    if (!mJ106Res) k = SoftClipK(k);

    float kPassed = k;

    // VCF Saturation controla el drive de la etapa OTA (1.0 = neutro al default 1.2).
    mDrive = std::clamp((saturationScale > 0.0f ? saturationScale : 1.0f) / 1.2f, 0.5f, 2.0f);

    if (frq > 0.5f)
    {
        k *= std::max(1.f - (frq - 0.5f) * 1.f, 0.5f);
    }

    mFreqComp = FreqCompensationClamped(k, frq * 0.25f);

    if (mOversample == 4)
        lastOutput = process4x(input, frq, resonance, kPassed);
    else if (mOversample == 2)
        lastOutput = process2x(input, frq, resonance, kPassed);
    else
        lastOutput = processSampleInternal(input, frq, resonance, kPassed);

    return lastOutput;
}

float JunoVCF::process2x(float input, float frq, float res, float k)
{
    float up[2], down[2];
    mUp1.process_sample(up[0], up[1], input);

    float frq2x = frq * 0.5f;
    down[0]     = processSampleInternal(up[0], frq2x, res, k);
    down[1]     = processSampleInternal(up[1], frq2x, res, k);

    return mDown1.process_sample(down);
}

float JunoVCF::process4x(float input, float frq, float res, float k)
{
    float frq4x = frq * 0.25f;

    float up2x[2];
    mUp1.process_sample(up2x[0], up2x[1], input);

    float down4x[2], down2x[2];

    float up4x_a[2];
    mUp2.process_sample(up4x_a[0], up4x_a[1], up2x[0]);
    down4x[0] = processSampleInternal(up4x_a[0], frq4x, res, k);
    down4x[1] = processSampleInternal(up4x_a[1], frq4x, res, k);
    down2x[0] = mDown2.process_sample(down4x);

    float up4x_b[2];
    mUp2.process_sample(up4x_b[0], up4x_b[1], up2x[1]);
    down4x[0] = processSampleInternal(up4x_b[0], frq4x, res, k);
    down4x[1] = processSampleInternal(up4x_b[1], frq4x, res, k);
    down2x[1] = mDown2.process_sample(down4x);

    return mDown1.process_sample(down2x);
}

float JunoVCF::processSampleInternal(float input, float frq, float res, float k)
{
    mNoiseSeed        = mNoiseSeed * 196314165u + 907633515u;
    float white       = static_cast<float>(mNoiseSeed) / static_cast<float>(0xFFFFFFFFu) * 2.f - 1.f;
    mInputEnv         = std::max(std::abs(input), mInputEnv * mEnvDecay);
    float stateEnergy = std::abs(s[0]) + std::abs(s[1]) + std::abs(s[2]) + std::abs(s[3]);
    float energy      = std::max(mInputEnv, stateEnergy);
    float noiseLevel  = 1e-2f / (static_cast<float>(mOversample) * (1.f + energy * 1000.f));
    input += white * noiseLevel;

    if (frq > 0.5f)
        k *= std::max(1.f - (frq - 0.5f) * 1.f, 0.5f);

    float frqUnclamped = frq;
    frq                = std::min(frq, 0.85f);
    float g            = std::tan(frq * JunoPure::kPiF * 0.5f);
    g *= mFreqComp;

    float g1 = g / (1.f + g);
    float G  = g1 * g1 * g1 * g1;

    float S = s[0] * g1 * g1 * g1 + s[1] * g1 * g1 + s[2] * g1 + s[3];

    float comp = InputComp(k, frq);

    float kFbScale = mFbScale * std::clamp((k - 2.5f) * 1.0f, 0.3f, 1.f);
    float fbSig    = OTASat(S * kFbScale * mDrive) / kFbScale;

    float u = (input * comp * mDrive - k * fbSig) / (1.f + k * G);

    float lp4;
    if (mOTASaturation)
    {
        float stateAmp = std::abs(s[3]);
        float dfGain   = 1.f / std::sqrt(1.f + 0.6f * stateAmp * stateAmp);
        dfGain         = std::max(dfGain, 0.65f);

        float hfFade = std::clamp((0.12f - frq) * 25.f, 0.f, 1.f);
        dfGain       = 1.f - hfFade * (1.f - dfGain);
        float g1NL   = g1 / dfGain;
        g1NL         = std::min(g1NL, 0.98f);

        float gNL = g1NL / (1.f - g1NL);
        float ota = OTAScaleForFreq(frq, res);

        float lp1 = NLStage(s[0], u, gNL, g1NL, ota);
        float lp2 = NLStage(s[1], lp1, gNL, g1NL, ota);
        float lp3 = NLStage(s[2], lp2, gNL, g1NL, ota);
        lp4       = NLStage(s[3], lp3, gNL, g1NL, ota);
    }
    else
    {
        float g1L = g1 * (1.f + k * 0.0003f);
        float v, st;
        st        = s[0];
        v         = g1L * (u - st);
        s[0]      = st + 2.f * v;
        float lp1 = st + v;
        st        = s[1];
        v         = g1L * (lp1 - st);
        s[1]      = st + 2.f * v;
        float lp2 = st + v;
        st        = s[2];
        v         = g1L * (lp2 - st);
        s[2]      = st + 2.f * v;
        float lp3 = st + v;
        st        = s[3];
        v         = g1L * (lp3 - st);
        s[3]      = st + 2.f * v;
        lp4       = st + v;
    }

    for (auto& st : s)
    {
        if (std::abs(st) < 1e-15f)
        {
            st = 0.f;
        }
    }

    float frqFactor   = std::clamp((frqUnclamped - 0.02f) * 20.f, 0.f, 1.f);
    float resFactor   = std::clamp((k - 2.f) * 0.5f, 0.f, 1.f);
    float outputScale = 1.f - frqFactor * resFactor * 0.5f;
    return lp4 * 3.22f * outputScale / mDrive;
}
