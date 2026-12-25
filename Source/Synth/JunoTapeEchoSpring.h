#pragma once
#include "JunoTapeEchoFilters.h"

namespace JunoTapeEchoDetail
{

class SpringReverb
{
public:
    static constexpr int NUM_SPRINGS       = 8;
    static constexpr int GUIDES_PER_SPRING = 4;

    SpringReverb() = default;

    void prepare(double sr)
    {
        sampleRate_    = sr;
        uint32_t state = 777u;
        auto nextRand  = [&]() {
            state ^= state << 13;
            state ^= state >> 17;
            state ^= state << 5;
            return (float)(int32_t)state / 2147483648.0f;
        };

        for (int s = 0; s < NUM_SPRINGS; ++s)
        {
            for (int g = 0; g < GUIDES_PER_SPRING; ++g)
            {
                int idx       = s * GUIDES_PER_SPRING + g;
                float ms      = 30.0f + std::abs(nextRand()) * 20.0f;
                int delaySamp = (int)(ms * sr / 1000.0f);
                if (delaySamp < 4) delaySamp = 4;
                delayTimes_[idx] = (float)delaySamp * 0.9f;

                uint32_t seed = 1000u + (uint32_t)(s * 100 + g * 10);
                guides_[idx].prepare(delaySamp + 4, (float)sr, seed);
            }
        }
    }

    void process(float inL, float inR, float& outL, float& outR, float feedbackGain = 0.15f, float reflectionScale = 0.25f)
    {
        float sumL = 0.0f, sumR = 0.0f;

        for (int s = 0; s < NUM_SPRINGS; ++s)
        {
            float input     = (s < NUM_SPRINGS / 2) ? inL : inR;
            float springOut = 0.0f;

            for (int g = 0; g < GUIDES_PER_SPRING; ++g)
            {
                int idx = s * GUIDES_PER_SPRING + g;
                springOut += guides_[idx].process(input, delayTimes_[idx], feedbackGain) * reflectionScale;
            }

            if (s < NUM_SPRINGS / 2)
                sumL += springOut;
            else
                sumR += springOut;
        }

        outL = sumL;
        outR = sumR;
    }

    void reset()
    {
        for (int i = 0; i < NUM_SPRINGS * GUIDES_PER_SPRING; ++i)
            guides_[i].reset();
    }

private:
    struct WaveguideUnit
    {
        DelayLine delay_;
        AllPassDelay ap_[5];
        Biquad lpf_;
        Biquad hpf_;

        void prepare(int delaySamples, float sr, uint32_t seed)
        {
            delay_.prepare(sr, delaySamples);

            uint32_t state = seed;
            auto nextRand  = [&]() {
                state ^= state << 13;
                state ^= state >> 17;
                state ^= state << 5;
                return (float)(int32_t)state / 2147483648.0f;
            };

            for (int i = 0; i < 5; ++i)
            {
                int apDelay  = 3 + (int)(std::abs(nextRand()) * 30.0f);
                float apGain = 0.2f + std::abs(nextRand()) * 0.25f;
                ap_[i].prepare(apDelay, apGain);
            }

            lpf_.setType(Biquad::LowPass);
            lpf_.setParams(6000.0f, 0.707f, 0.0f, sr);

            hpf_.setType(Biquad::HighPass);
            hpf_.setParams(120.0f, 0.707f, 0.0f, sr);
        }

        float process(float x, float delaySamp, float feedbackGain = 0.15f)
        {
            float d = delay_.read(delaySamp);
            float y = d;
            for (int i = 0; i < 5; ++i)
                y = ap_[i].process(y);

            y = lpf_.process(y);
            y = hpf_.process(y);

            if (std::isnan(y) || std::isinf(y)) y = 0.0f;
            y = std::clamp(y, -1.0f, 1.0f);

            delay_.write(x + y * feedbackGain);
            return y;
        }

        void reset()
        {
            delay_.reset();
            for (int i = 0; i < 5; ++i) ap_[i].reset();
            lpf_.reset();
            hpf_.reset();
        }
    };

    WaveguideUnit guides_[NUM_SPRINGS * GUIDES_PER_SPRING];
    float delayTimes_[NUM_SPRINGS * GUIDES_PER_SPRING];
    double sampleRate_ = 44100.0;
};

} // namespace JunoTapeEchoDetail
