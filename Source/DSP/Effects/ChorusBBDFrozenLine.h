#pragma once

#include "ChorusBBDFrozenStages.h"

#include <algorithm>
#include <vector>

namespace juno_frozen
{

struct BBDClick
{
    int mCounter                             = -1;
    int mDurationSamples                     = 0;
    bool mWasInZone                          = false;
    static constexpr float kTriggerThreshold = 0.95f;
    static constexpr float kDurationMs       = 180.0f;

    void Init(float sampleRate)
    {
        mDurationSamples = static_cast<int>(kDurationMs * 0.001f * sampleRate);
    }

    void Reset()
    {
        mCounter   = -1;
        mWasInZone = false;
    }
    void Suppress()
    {
        mCounter   = -1;
        mWasInZone = true;
    }

    float Process(float lfoForLine)
    {
        const bool inZone = (lfoForLine > kTriggerThreshold);
        if (inZone && !mWasInZone) mCounter = 0;
        mWasInZone = inZone;

        if (mCounter < 0 || mCounter >= mDurationSamples)
        {
            mCounter = -1;
            return 0.0f;
        }

        constexpr float kAsymPoint       = 0.20f;
        constexpr float kSecondLobeScale = 0.85f;
        constexpr float kLeadDecayRate   = 4.0f;
        constexpr float kTrailDecayRate  = 8.0f;

        const float t = static_cast<float>(mCounter) / static_cast<float>(mDurationSamples);
        mCounter++;

        float out;
        if (t < kAsymPoint)
        {
            const float u = t / kAsymPoint;
            out           = -expDet(-kLeadDecayRate * u) * abd::dsp::sin(kPi * u);
        }
        else
        {
            const float u = (t - kAsymPoint) / (1.0f - kAsymPoint);
            out           = kSecondLobeScale * expDet(-kTrailDecayRate * u) * abd::dsp::sin(kPi * u);
        }
        return out;
    }
};

struct BBDLine
{
    static constexpr int kNumStages = 256;

    std::vector<float> mBuf;
    int mMask = 0;
    int mWPos = 0;

    BBDFilter mPreFilter;
    BBDFilter mPostFilter;

    float mSatDrive       = 0.12f;
    float mSatDriveSmooth = 0.12f;
    float mSampleRate     = 44100.0f;

    void Init(float sampleRate, float biquadFc)
    {
        mSampleRate = sampleRate;

        const int minLen = static_cast<int>(sampleRate * 0.020f) + 4;
        int len          = 1;
        while (len < minLen) len <<= 1;
        mBuf.assign(static_cast<size_t>(len), 0.0f);
        mMask = len - 1;
        mWPos = 0;

        mPreFilter.Init(sampleRate, biquadFc);
        mPostFilter.Init(sampleRate, biquadFc);
    }

    void Clear()
    {
        std::fill(mBuf.begin(), mBuf.end(), 0.0f);
        mWPos = 0;
        mPreFilter.Reset();
        mPostFilter.Reset();
    }

    static float Hermite(float frac, float y0, float y1, float y2, float y3)
    {
        const float c0 = y1;
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * frac + c2) * frac + c1) * frac + c0;
    }

    float ReadHermite(float delaySamples) const
    {
        float rPos = static_cast<float>(mWPos) - delaySamples;
        if (rPos < 0.0f) rPos += static_cast<float>(mMask + 1);

        const int i1     = static_cast<int>(rPos);
        const float frac = rPos - static_cast<float>(i1);

        return Hermite(frac,
                       mBuf[(i1 - 1) & mMask], mBuf[i1 & mMask],
                       mBuf[(i1 + 1) & mMask], mBuf[(i1 + 2) & mMask]);
    }

    float Process(float input, float delaySamples, float injectedNoise = 0.0f)
    {
        const float withNoise = input + injectedNoise;
        const float filtered  = mPreFilter.Process(withNoise);

        mSatDriveSmooth += (mSatDrive - mSatDriveSmooth) * 0.001f;
        const float sd  = mSatDriveSmooth;
        const float sat = (sd > 0.01f) ? abd::dsp::tanh(filtered * sd) / sd : filtered;

        mBuf[mWPos & mMask] = sat;
        const float wet     = ReadHermite(delaySamples);
        mWPos               = (mWPos + 1) & mMask;
        return mPostFilter.Process(wet);
    }
};

} // namespace juno_frozen
