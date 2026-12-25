#pragma once
#include "../Core/JunoPureUtils.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace JunoTapeEchoDetail
{

class DelayLine
{
public:
    DelayLine() = default;

    void prepare(double sampleRate, int maxDelaySamples)
    {
        sr_   = sampleRate;
        size_ = JunoPure::nextPowerOfTwo(maxDelaySamples + 1024);
        mask_ = size_ - 1;
        buffer_.resize(size_, 0.0f);
        writePos_ = 0;
    }

    void reset()
    {
        std::fill(buffer_.begin(), buffer_.end(), 0.0f);
        writePos_ = 0;
    }

    void write(float sample)
    {
        buffer_[writePos_ & mask_] = sample;
        ++writePos_;
    }

    float read(float delaySamples) const
    {
        if (delaySamples <= 0.0f) return buffer_[(writePos_ - 1) & mask_];
        if (delaySamples >= (float)size_) delaySamples = (float)(size_ - 1);

        float readPos = (float)writePos_ - delaySamples - 1.0f;
        while (readPos < 0.0f)
        {
            readPos += (float)size_;
        }
        int idx    = (int)readPos;
        float frac = readPos - (float)idx;

        const float x0 = buffer_[(idx - 1) & mask_];
        const float x1 = buffer_[(idx)&mask_];
        const float x2 = buffer_[(idx + 1) & mask_];
        const float x3 = buffer_[(idx + 2) & mask_];

        const float a0 = x3 - x2 + x1 - x0;
        const float a1 = x0 - x1 - a0;
        const float a2 = x2 - x0;
        const float a3 = x1;

        return a0 * frac * frac * frac + a1 * frac * frac + a2 * frac + a3;
    }

private:
    std::vector<float> buffer_;
    double sr_    = 44100.0;
    int size_     = 1;
    int mask_     = 0;
    int writePos_ = 0;
};

class OnePoleLPF
{
public:
    void setCutoff(float freqHz, float sr)
    {
        float g = 1.0f - std::exp(-2.0f * JunoPure::kPiF * freqHz / sr);
        g_      = std::clamp(g, 0.0f, 1.0f);
    }

    float process(float input)
    {
        z_ = input * g_ + z_ * (1.0f - g_);
        return z_;
    }

    void reset() { z_ = 0.0f; }

private:
    float g_ = 0.0f;
    float z_ = 0.0f;
};

class Biquad
{
public:
    enum Type
    {
        LowShelf,
        HighShelf,
        LowPass,
        HighPass
    };

    void setType(Type t) { type_ = t; }

    void setParams(float freq, float q, float gainDb, float sr)
    {
        float w0    = 2.0f * JunoPure::kPiF * freq / sr;
        float cosW0 = std::cos(w0);

        if (type_ == LowPass)
        {
            float alpha = std::sin(w0) / (2.0f * q);
            a0_         = 1.0f + alpha;
            b0_         = (1.0f - cosW0) * 0.5f;
            b1_         = 1.0f - cosW0;
            b2_         = (1.0f - cosW0) * 0.5f;
            a1_         = -2.0f * cosW0;
            a2_         = 1.0f - alpha;
        }
        else if (type_ == HighPass)
        {
            float alpha = std::sin(w0) / (2.0f * q);
            a0_         = 1.0f + alpha;
            b0_         = (1.0f + cosW0) * 0.5f;
            b1_         = -(1.0f + cosW0);
            b2_         = (1.0f + cosW0) * 0.5f;
            a1_         = -2.0f * cosW0;
            a2_         = 1.0f - alpha;
        }
        else
        {
            float A     = std::pow(10.0f, gainDb / 40.0f);
            float alpha = std::sin(w0) / (2.0f * q);

            if (type_ == LowShelf)
            {
                float beta = 2.0f * std::sqrt(A) * alpha;
                b0_        = A * ((A + 1.0f) - (A - 1.0f) * cosW0 + beta);
                b1_        = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * cosW0);
                b2_        = A * ((A + 1.0f) - (A - 1.0f) * cosW0 - beta);
                a0_        = (A + 1.0f) + (A - 1.0f) * cosW0 + beta;
                a1_        = -2.0f * ((A - 1.0f) + (A + 1.0f) * cosW0);
                a2_        = (A + 1.0f) + (A - 1.0f) * cosW0 - beta;
            }
            else
            {
                float beta = 2.0f * std::sqrt(A) * alpha;
                b0_        = A * ((A + 1.0f) + (A - 1.0f) * cosW0 + beta);
                b1_        = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cosW0);
                b2_        = A * ((A + 1.0f) + (A - 1.0f) * cosW0 - beta);
                a0_        = (A + 1.0f) - (A - 1.0f) * cosW0 + beta;
                a1_        = 2.0f * ((A - 1.0f) - (A + 1.0f) * cosW0);
                a2_        = (A + 1.0f) - (A - 1.0f) * cosW0 - beta;
            }
        }

        float invA0 = 1.0f / a0_;
        b0_ *= invA0;
        b1_ *= invA0;
        b2_ *= invA0;
        a1_ *= invA0;
        a2_ *= invA0;
    }

    float process(float input)
    {
        float out = b0_ * input + b1_ * x1_ + b2_ * x2_ - a1_ * y1_ - a2_ * y2_;
        x2_       = x1_;
        x1_       = input;
        y2_       = y1_;
        y1_       = out;

        if (std::isnan(y1_) || std::isinf(y1_)) y1_ = 0.0f;
        return y1_;
    }

    void reset() { x1_ = x2_ = y1_ = y2_ = 0.0f; }

private:
    Type type_ = LowShelf;
    float b0_ = 1.0f, b1_ = 0.0f, b2_ = 0.0f;
    float a0_ = 1.0f, a1_ = 0.0f, a2_ = 0.0f;
    float x1_ = 0.0f, x2_ = 0.0f, y1_ = 0.0f, y2_ = 0.0f;
};

class AllPassDelay
{
public:
    AllPassDelay() = default;

    void prepare(int delaySamples, float gain)
    {
        size_ = delaySamples + 1;
        if (size_ < 2) size_ = 2;
        buffer_.assign(size_, 0.0f);
        writePos_ = 0;
        g_        = gain;
    }

    float process(float x)
    {
        int readPos = writePos_ - (size_ - 1);
        if (readPos < 0) readPos += size_;
        float delayed      = buffer_[readPos];
        float y            = -g_ * x + delayed;
        buffer_[writePos_] = x + g_ * delayed;

        if (std::isnan(buffer_[writePos_]) || std::isinf(buffer_[writePos_]))
            buffer_[writePos_] = 0.0f;

        if (++writePos_ >= size_) writePos_ = 0;
        return y;
    }

    void reset()
    {
        std::fill(buffer_.begin(), buffer_.end(), 0.0f);
        writePos_ = 0;
    }

private:
    std::vector<float> buffer_;
    int size_     = 2;
    int writePos_ = 0;
    float g_      = 0.5f;
};

class NoiseGen
{
public:
    NoiseGen()
        : rng_(12345) {}

    float next()
    {
        rng_ = (rng_ * 1664525 + 1013904223) & 0xFFFFFFFF;
        return (float)(int)rng_ * 4.6566129e-10f;
    }

    void seed(uint32_t s) { rng_ = s; }

private:
    uint32_t rng_;
};

} // namespace JunoTapeEchoDetail
