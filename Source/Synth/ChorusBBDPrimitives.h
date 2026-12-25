#pragma once
#include "../Core/JunoPureUtils.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

struct RailRipple
{
    float mPhase = 0.f;
    float mInc   = 0.f;
    float mA1 = 0.f, mA2 = 0.f, mA3 = 0.f;

    void SetMainsHz(float mainsHz, float sampleRate)
    {
        mInc = (2.f * mainsHz) / sampleRate; // full-wave = 2× mains
    }

    void SetAmplitudes(float a1, float a2, float a3)
    {
        mA1 = a1;
        mA2 = a2;
        mA3 = a3;
    }

    void Reset() { mPhase = 0.f; }

    float Process()
    {
        mPhase += mInc;
        if (mPhase >= 1.f) mPhase -= 1.f;
        const float tp = 2.f * JunoPure::kPiF * mPhase;
        return mA1 * std::sin(tp) + mA2 * std::sin(2.f * tp) + mA3 * std::sin(3.f * tp);
    }
};

struct AnalogFloorNoise
{
    uint32_t mSeed    = 0x12345678u;
    float mLpState    = 0.f;
    float mLpCoeff    = 0.f;
    float mShelfState = 0.f;
    float mShelfCoeff = 0.f;
    float mShelfGain  = 0.f;
    float mPink0 = 0, mPink1 = 0, mPink2 = 0, mPink3 = 0, mPink4 = 0, mPink5 = 0, mPink6 = 0;
    bool mPinkEnabled = false;

    void Init(float sampleRate, float cutoffHz = 20000.f)
    {
        const float fc = std::min(cutoffHz, sampleRate * 0.45f);
        mLpCoeff       = 1.f - std::exp(-2.f * JunoPure::kPiF * fc / sampleRate);
        mShelfCoeff    = 0.f;
        mShelfGain     = 0.f;
    }

    void SetHighShelf(float shelfFcHz, float hfBoostDb, float sampleRate)
    {
        const float fc = std::min(shelfFcHz, sampleRate * 0.45f);
        mShelfCoeff    = 1.f - std::exp(-2.f * JunoPure::kPiF * fc / sampleRate);
        mShelfGain     = std::pow(10.f, hfBoostDb / 20.f) - 1.f;
    }

    float Process(float whiteToPink = 0.0f)
    {
        mSeed       = mSeed * 196314165u + 907633515u;
        float white = (2.f * static_cast<float>(mSeed) / static_cast<float>(0xFFFFFFFFu)) - 1.f;

        float noiseOut = white;
        if (mPinkEnabled)
        {
            mPink0     = 0.99886f * mPink0 + white * 0.0555179f;
            mPink1     = 0.99332f * mPink1 + white * 0.0750759f;
            mPink2     = 0.96900f * mPink2 + white * 0.1538520f;
            mPink3     = 0.86650f * mPink3 + white * 0.3104856f;
            mPink4     = 0.55000f * mPink4 + white * 0.5329522f;
            mPink5     = -0.7616f * mPink5 - white * 0.0168980f;
            float pink = mPink0 + mPink1 + mPink2 + mPink3 + mPink4 + mPink5 + mPink6 + white * 0.5362f;
            mPink6     = white * 0.115926f;

            float pinkOut = pink * 0.11f;
            noiseOut      = pinkOut * (1.f - whiteToPink) + white * whiteToPink;
        }
        else
        {
            mLpState += mLpCoeff * (white - mLpState);
            noiseOut = mLpState;
        }

        if (mShelfGain != 0.f)
        {
            mShelfState += mShelfCoeff * (noiseOut - mShelfState);
            return noiseOut + mShelfGain * (noiseOut - mShelfState);
        }
        return noiseOut;
    }
};

struct ClickRing
{
    float mFreqCoeff = 0.f;
    float mDamp      = 0.f;
    float mLow = 0.f, mBand = 0.f;

    void Init(float resHz, float Q, float sampleRate)
    {
        mFreqCoeff = 2.f * std::sin(JunoPure::kPiF * resHz / sampleRate);
        mDamp      = 1.f / Q;
        Reset();
    }

    void Reset()
    {
        mLow  = 0.f;
        mBand = 0.f;
    }

    float Process(float input)
    {
        mLow += mFreqCoeff * mBand;
        float high = input - mLow - mDamp * mBand;
        mBand += mFreqCoeff * high;
        return mLow;
    }
};

struct LeakNoise
{
    uint32_t mSeed = 0xDEADBEEFu;
    float mHpState = 0.f;
    float mHpCoeff = 0.f;
    float mLpState = 0.f;
    float mLpCoeff = 0.f;

    void Init(float sampleRate, float hpCornerHz = 1500.f)
    {
        float piVal = JunoPure::kPiF;
        mHpCoeff    = 1.f - std::exp(-2.f * piVal * hpCornerHz / sampleRate);
        mLpCoeff    = 1.f - std::exp(-2.f * piVal * 4000.f / sampleRate);
    }

    float Process()
    {
        mSeed       = mSeed * 196314165u + 907633515u;
        float white = (2.f * static_cast<float>(mSeed) / static_cast<float>(0xFFFFFFFFu)) - 1.f;
        mHpState += mHpCoeff * (white - mHpState);
        float hp = white - mHpState;
        mLpState += mLpCoeff * (hp - mLpState);
        return mLpState;
    }
};
