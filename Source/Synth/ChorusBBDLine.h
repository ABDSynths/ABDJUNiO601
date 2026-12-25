#pragma once
#include "../Core/JunoPureUtils.h"
#include "BBDFilter.h"
#include <algorithm>
#include <array>
#include <cmath>
#if !defined(ABD_EMBEDDED_STATIC)
#include <vector>
#endif

struct BBDClick
{
    int mCounter                             = -1;
    int mDurationSamples                     = 0;
    bool mWasInZone                          = false;
    static constexpr float kTriggerThreshold = 0.95f;
    static constexpr float kDurationMs       = 180.f;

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
        bool inZone = (lfoForLine > kTriggerThreshold);
        if (inZone && !mWasInZone) mCounter = 0;
        mWasInZone = inZone;

        if (mCounter < 0 || mCounter >= mDurationSamples)
        {
            mCounter = -1;
            return 0.f;
        }

        constexpr float kAsymPoint       = 0.20f;
        constexpr float kSecondLobeScale = 0.85f;
        constexpr float kLeadDecayRate   = 4.0f;
        constexpr float kTrailDecayRate  = 8.0f;

        float t = static_cast<float>(mCounter) / static_cast<float>(mDurationSamples);
        mCounter++;

        float out;
        float piVal = JunoPure::kPiF;
        if (t < kAsymPoint)
        {
            float u = t / kAsymPoint;
            out     = -std::exp(-kLeadDecayRate * u) * std::sin(piVal * u);
        }
        else
        {
            float u = (t - kAsymPoint) / (1.f - kAsymPoint);
            out     = kSecondLobeScale * std::exp(-kTrailDecayRate * u) * std::sin(piVal * u);
        }
        return out;
    }
};

struct BBDLine
{
    static constexpr int kNumStages = 256;

    /** Peor retardo que puede pedir el coro, en ms.

        `ChorusBBD::process()` calcula
            delay = (centro + swing * lfo) * (1 +- trimDeReloj)
        y los rangos de calibracion permiten centro = `chorusDelayII` 20 ms y
        swing = 2,13 * (5,0 / 1,5) = 7,1 ms (`chorusModDepth` 5 ms), con un
        trim de reloj del 1,5 %. Eso da 27,5 ms: 32 ms deja aire suficiente.

        Antes eran 20 ms fijos, asi que en los extremos validos la linea se
        quedaba corta y el anillo aliasaba a una zona viva: el coro sonaba con
        MENOS retardo del pedido, sin ningun aviso. */
    static constexpr float kMaxDelayMs = 32.0f;

    /** Muestras extra que necesita la interpolacion de Hermite (i1-1 .. i1+2). */
    static constexpr int kInterpPad = 4;

#if defined(ABD_EMBEDDED_STATIC)
    std::array<float, 2048> mBuf{};
#else
    std::vector<float> mBuf;
#endif
    int mMask = 0;
    int mWPos = 0;

    BBDFilter mPreFilter;
    BBDFilter mPostFilter;

    float mSatDrive       = 0.12f;
    float mSatDriveSmooth = 0.12f;
    float mSampleRate     = 44100.f;

    void Init(float sampleRate, float biquadFc)
    {
        mSampleRate = sampleRate;

#if defined(ABD_EMBEDDED_STATIC)
        (void)sampleRate;
        std::fill(mBuf.begin(), mBuf.end(), 0.f);
        mMask = static_cast<int>(mBuf.size()) - 1;
        mWPos = 0;
#else
        int minLen = static_cast<int>(sampleRate * kMaxDelayMs * 0.001f) + kInterpPad;
        int len    = 1;
        while (len < minLen) len <<= 1;
        mBuf.assign(static_cast<size_t>(len), 0.f);
        mMask = len - 1;
        mWPos = 0;
#endif

        mPreFilter.Init(sampleRate, biquadFc);
        mPostFilter.Init(sampleRate, biquadFc);
    }

    void Clear()
    {
        std::fill(mBuf.begin(), mBuf.end(), 0.f);
        mWPos = 0;
        mPreFilter.Reset();
        mPostFilter.Reset();
    }

    static float Hermite(float frac, float y0, float y1, float y2, float y3)
    {
        float c0 = y1;
        float c1 = 0.5f * (y2 - y0);
        float c2 = y0 - 2.5f * y1 + 2.f * y2 - 0.5f * y3;
        float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * frac + c2) * frac + c1) * frac + c0;
    }

    float ReadHermite(float delaySamples) const
    {
        // Recorte defensivo. Sin el, un retardo mayor que el buffer da la
        // vuelta y lee una zona que el escritor acaba de rellenar: el coro
        // suena con un retardo mas corto que el pedido y no falla nada.
        if (mBuf.size() < (size_t)(kInterpPad + 2))
            return 0.f;
        delaySamples = std::clamp(delaySamples, 1.0f, static_cast<float>(mMask - 2));

        float rPos = static_cast<float>(mWPos) - delaySamples;
        if (rPos < 0.f) rPos += static_cast<float>(mMask + 1);

        int i1     = static_cast<int>(rPos);
        float frac = rPos - static_cast<float>(i1);

        return Hermite(frac,
                       mBuf[(i1 - 1) & mMask],
                       mBuf[i1 & mMask],
                       mBuf[(i1 + 1) & mMask],
                       mBuf[(i1 + 2) & mMask]);
    }

    float Process(float input, float delaySamples, float injectedNoise = 0.f)
    {
        float withNoise = input + injectedNoise;
        float filtered  = mPreFilter.Process(withNoise);

        mSatDriveSmooth += (mSatDrive - mSatDriveSmooth) * 0.001f;
        float sd  = mSatDriveSmooth;
        float sat = (sd > 0.01f) ? std::tanh(filtered * sd) / sd : filtered;

        mBuf[mWPos & mMask] = sat;
        float wet           = ReadHermite(delaySamples);
        mWPos               = (mWPos + 1) & mMask;
        float out           = mPostFilter.Process(wet);

        return out;
    }
};
