#pragma once

#include "DspCore/DspCore.h"

#include <algorithm>
#include <cstdint>

namespace juno_frozen
{

using abd::dsp::dspmath_detail::kPi;

//--- Las dos identidades, escritas aqui y no importadas del motor, a proposito -
constexpr float kLog2E = 1.4426950408889634f;

inline float tanDet(float x) noexcept
{
    return abd::dsp::sin(x) / abd::dsp::cos(x);
}
inline float expDet(float y) noexcept
{
    return abd::dsp::exp2(y * kLog2E);
}

using abd::dsp::jlimit;
using abd::dsp::jmax;
using abd::dsp::jmin;

//==============================================================================
// --- Source/Synth/BBDFilter.h, verbatim -------------------------------------
struct BBDFilter
{
    static constexpr float kBiquadFc = 9661.0f;
    static constexpr float kBiquadQ  = 0.7071f;
    static constexpr float kPoleFc   = 20000.0f;

    struct SVFBiquad
    {
        float mIC1eq = 0.0f;
        float mIC2eq = 0.0f;

        void Reset() { mIC1eq = mIC2eq = 0.0f; }
        void SetState(float v)
        {
            mIC1eq = 0.0f;
            mIC2eq = v;
        }

        float Process(float input, float g, float a1)
        {
            float v3 = input - mIC2eq;
            float v1 = a1 * mIC1eq + a1 * g * v3;
            float v2 = mIC2eq + g * v1;
            mIC1eq   = 2.0f * v1 - mIC1eq;
            mIC2eq   = 2.0f * v2 - mIC2eq;
            return v2;
        }
    };

    struct TPT1
    {
        float mS = 0.0f;

        void Reset() { mS = 0.0f; }
        void SetState(float v) { mS = v; }

        float Process(float input, float g)
        {
            const float v  = (input - mS) * g / (1.0f + g);
            const float lp = mS + v;
            mS             = lp + v;
            return lp;
        }
    };

    SVFBiquad mBiquad;
    TPT1 mPole;
    float mG_bq = 0.0f, mA1_bq = 0.0f, mG_p = 0.0f;

    void Init(float sampleRate, float biquadFc = kBiquadFc)
    {
        const float fc = std::min(biquadFc, sampleRate * 0.45f);
        mG_bq          = tanDet(kPi * fc / sampleRate);
        mA1_bq         = 1.0f / (1.0f + mG_bq / kBiquadQ + mG_bq * mG_bq);

        const float fcP = std::min(kPoleFc, sampleRate * 0.45f);
        mG_p            = tanDet(kPi * fcP / sampleRate);

        Reset();
    }

    void Reset()
    {
        mBiquad.Reset();
        mPole.Reset();
    }
    void SetState(float v)
    {
        mBiquad.SetState(v);
        mPole.SetState(v);
    }

    float Process(float input)
    {
        float x = mBiquad.Process(input, mG_bq, mA1_bq);
        x       = mPole.Process(x, mG_p);
        return x;
    }
};

//==============================================================================
// --- Source/Synth/ChorusBBD.h, las estructuras de ruido/ripple/ring, verbatim -
struct RailRipple
{
    float mPhase = 0.0f;
    float mInc   = 0.0f;
    float mA1 = 0.0f, mA2 = 0.0f, mA3 = 0.0f;

    void SetMainsHz(float mainsHz, float sampleRate) { mInc = (2.0f * mainsHz) / sampleRate; }
    void SetAmplitudes(float a1, float a2, float a3)
    {
        mA1 = a1;
        mA2 = a2;
        mA3 = a3;
    }
    void Reset() { mPhase = 0.0f; }

    float Process()
    {
        mPhase += mInc;
        if (mPhase >= 1.0f) mPhase -= 1.0f;
        const float tp = 2.0f * kPi * mPhase;
        return mA1 * abd::dsp::sin(tp) + mA2 * abd::dsp::sin(2.0f * tp) + mA3 * abd::dsp::sin(3.0f * tp);
    }
};

struct AnalogFloorNoise
{
    std::uint32_t mSeed = 0x12345678u;
    float mLpState = 0.0f, mLpCoeff = 0.0f;
    float mShelfState = 0.0f, mShelfCoeff = 0.0f, mShelfGain = 0.0f;
    float mPink0 = 0.0f, mPink1 = 0.0f, mPink2 = 0.0f, mPink3 = 0.0f;
    float mPink4 = 0.0f, mPink5 = 0.0f, mPink6 = 0.0f;
    bool mPinkEnabled = false;

    void Init(float sampleRate, float cutoffHz = 20000.0f)
    {
        const float fc = std::min(cutoffHz, sampleRate * 0.45f);
        mLpCoeff       = 1.0f - expDet(-2.0f * kPi * fc / sampleRate);
        mShelfCoeff    = 0.0f;
        mShelfGain     = 0.0f;
    }

    void SetHighShelf(float shelfFcHz, float hfBoostDb, float sampleRate)
    {
        const float fc = std::min(shelfFcHz, sampleRate * 0.45f);
        mShelfCoeff    = 1.0f - expDet(-2.0f * kPi * fc / sampleRate);
        mShelfGain     = abd::dsp::pow(10.0f, hfBoostDb / 20.0f) - 1.0f;
    }

    float Process(float whiteToPink = 0.0f)
    {
        mSeed             = mSeed * 196314165u + 907633515u;
        const float white = (2.0f * static_cast<float>(mSeed) / static_cast<float>(0xFFFFFFFFu)) - 1.0f;

        float noiseOut;
        if (mPinkEnabled)
        {
            mPink0           = 0.99886f * mPink0 + white * 0.0555179f;
            mPink1           = 0.99332f * mPink1 + white * 0.0750759f;
            mPink2           = 0.96900f * mPink2 + white * 0.1538520f;
            mPink3           = 0.86650f * mPink3 + white * 0.3104856f;
            mPink4           = 0.55000f * mPink4 + white * 0.5329522f;
            mPink5           = -0.7616f * mPink5 - white * 0.0168980f;
            const float pink = mPink0 + mPink1 + mPink2 + mPink3 + mPink4 + mPink5 + mPink6 + white * 0.5362f;
            mPink6           = white * 0.115926f;
            noiseOut         = (pink * 0.11f) * (1.0f - whiteToPink) + white * whiteToPink;
        }
        else
        {
            mLpState += mLpCoeff * (white - mLpState);
            noiseOut = mLpState;
        }

        if (mShelfGain != 0.0f)
        {
            mShelfState += mShelfCoeff * (noiseOut - mShelfState);
            return noiseOut + mShelfGain * (noiseOut - mShelfState);
        }
        return noiseOut;
    }
};

struct ClickRing
{
    float mFreqCoeff = 0.0f, mDamp = 0.0f, mLow = 0.0f, mBand = 0.0f;

    void Init(float resHz, float Q, float sampleRate)
    {
        mFreqCoeff = 2.0f * abd::dsp::sin(kPi * resHz / sampleRate);
        mDamp      = 1.0f / Q;
        Reset();
    }

    void Reset()
    {
        mLow  = 0.0f;
        mBand = 0.0f;
    }

    float Process(float input)
    {
        mLow += mFreqCoeff * mBand;
        const float high = input - mLow - mDamp * mBand;
        mBand += mFreqCoeff * high;
        return mLow;
    }
};

struct LeakNoise
{
    std::uint32_t mSeed = 0xDEADBEEFu;
    float mHpState = 0.0f, mHpCoeff = 0.0f, mLpState = 0.0f, mLpCoeff = 0.0f;

    void Init(float sampleRate, float hpCornerHz = 1500.0f)
    {
        mHpCoeff = 1.0f - expDet(-2.0f * kPi * hpCornerHz / sampleRate);
        mLpCoeff = 1.0f - expDet(-2.0f * kPi * 4000.0f / sampleRate);
    }

    float Process()
    {
        mSeed             = mSeed * 196314165u + 907633515u;
        const float white = (2.0f * static_cast<float>(mSeed) / static_cast<float>(0xFFFFFFFFu)) - 1.0f;
        mHpState += mHpCoeff * (white - mHpState);
        const float hp = white - mHpState;
        mLpState += mLpCoeff * (hp - mLpState);
        return mLpState;
    }
};

} // namespace juno_frozen
