#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

namespace JunoPure
{
inline constexpr float kPiF     = 3.14159265358979323846f;
inline constexpr float kTwoPiF  = 6.28318530717958647692f;
inline constexpr double kPiD    = 3.14159265358979323846;
inline constexpr double kTwoPiD = 6.28318530717958647692;

[[nodiscard]] inline int nextPowerOfTwo(int value) noexcept
{
    if (value <= 1)
        return 1;
    unsigned int v = static_cast<unsigned int>(value - 1);
    v |= v >> 1;
    v |= v >> 2;
    v |= v >> 4;
    v |= v >> 8;
    v |= v >> 16;
    return static_cast<int>(v + 1u);
}

inline void snapToZero(float& sample) noexcept
{
    if (!(sample < -1.0e-8f || sample > 1.0e-8f))
        sample = 0.0f;
}

/**
 * Pure C++20 48-bit LCG RNG matching juce::Random's sequence.
 */
struct JunoFastRng
{
    int64_t seed = 1;

    explicit JunoFastRng(int64_t initialSeed = 1) noexcept
        : seed(initialSeed)
    {
    }

    void setSeed(int64_t newSeed) noexcept
    {
        seed = newSeed;
    }

    int32_t nextInt() noexcept
    {
        seed = static_cast<int64_t>(((static_cast<uint64_t>(seed) * 0x5deece66dULL) + 11ULL) & 0xffffffffffffULL);
        return static_cast<int32_t>(seed >> 16);
    }

    bool nextBool() noexcept
    {
        return (nextInt() & 0x40000000) != 0;
    }

    float nextFloat() noexcept
    {
        const float result = static_cast<float>(static_cast<uint32_t>(nextInt())) / 4294967296.0f;
        return std::min(result, 1.0f - std::numeric_limits<float>::epsilon());
    }
};

/**
 * Pure 2nd-order Transposed Direct Form II biquad matching JUCE IIR::Filter Butterworth coefficients.
 */
struct JunoBiquad2
{
    float b0 = 1.0f;
    float b1 = 0.0f;
    float b2 = 0.0f;
    float a1 = 0.0f;
    float a2 = 0.0f;
    float s0 = 0.0f;
    float s1 = 0.0f;

    void reset() noexcept
    {
        s0 = 0.0f;
        s1 = 0.0f;
    }

    void setLowPass(double sampleRate, double frequencyHz) noexcept
    {
        if (sampleRate <= 0.0 || frequencyHz <= 0.0)
            return;
        const float sr             = static_cast<float>(sampleRate);
        const float clampedFreq    = static_cast<float>(std::min(frequencyHz, sampleRate * 0.499));
        const float piF            = static_cast<float>(kPiD);
        const float n              = 1.0f / std::tan(piF * clampedFreq / sr);
        const float nSquared       = n * n;
        const float inverseRootTwo = 1.0f / std::sqrt(2.0f);
        const float invQ           = 1.0f / inverseRootTwo;
        const float c1             = 1.0f / (1.0f + invQ * n + nSquared);

        b0 = c1;
        b1 = c1 * 2.0f;
        b2 = c1;
        a1 = c1 * 2.0f * (1.0f - nSquared);
        a2 = c1 * (1.0f - invQ * n + nSquared);
    }

    void setHighPass(double sampleRate, double frequencyHz) noexcept
    {
        if (sampleRate <= 0.0 || frequencyHz <= 0.0)
            return;
        const float sr             = static_cast<float>(sampleRate);
        const float clampedFreq    = static_cast<float>(std::min(frequencyHz, sampleRate * 0.499));
        const float piF            = static_cast<float>(kPiD);
        const float n              = std::tan(piF * clampedFreq / sr);
        const float nSquared       = n * n;
        const float inverseRootTwo = 1.0f / std::sqrt(2.0f);
        const float invQ           = 1.0f / inverseRootTwo;
        const float c1             = 1.0f / (1.0f + invQ * n + nSquared);

        b0 = c1;
        b1 = c1 * -2.0f;
        b2 = c1;
        a1 = c1 * 2.0f * (nSquared - 1.0f);
        a2 = c1 * (1.0f - invQ * n + nSquared);
    }

    float processSample(float sample) noexcept
    {
        const float y = b0 * sample + s0;
        s0            = b1 * sample - a1 * y + s1;
        s1            = b2 * sample - a2 * y;
        return y;
    }

    void processBlock(float* data, int numSamples) noexcept
    {
        if (!data || numSamples <= 0)
            return;
        float lv1 = s0;
        float lv2 = s1;
        for (int i = 0; i < numSamples; ++i)
        {
            const float x = data[i];
            const float y = b0 * x + lv1;
            data[i]       = y;
            lv1           = b1 * x - a1 * y + lv2;
            lv2           = b2 * x - a2 * y;
        }
        snapToZero(lv1);
        snapToZero(lv2);
        s0 = lv1;
        s1 = lv2;
    }
};

/**
 * Pure C++20 AbstractFifo drop-in replacement (lock-free SPSC ring indices).
 */
class JunoSimpleFifo
{
public:
    explicit JunoSimpleFifo(int capacity = 256) noexcept
        : bufferSize(std::max(1, capacity))
    {
    }

    void setTotalSize(int newCapacity) noexcept
    {
        bufferSize = std::max(1, newCapacity);
        reset();
    }

    int getTotalSize() const noexcept { return bufferSize; }

    void reset() noexcept
    {
        validStart.store(0, std::memory_order_relaxed);
        validEnd.store(0, std::memory_order_release);
    }

    int getNumReady() const noexcept
    {
        const int vs = validStart.load(std::memory_order_acquire);
        const int ve = validEnd.load(std::memory_order_acquire);
        return (ve >= vs) ? (ve - vs) : (bufferSize - (vs - ve));
    }

    int getFreeSpace() const noexcept
    {
        return bufferSize - getNumReady() - 1;
    }

    void prepareToWrite(int numToWrite, int& startIndex1, int& blockSize1, int& startIndex2, int& blockSize2) const noexcept
    {
        const int vs   = validStart.load(std::memory_order_acquire);
        const int ve   = validEnd.load(std::memory_order_acquire);
        const int free = (ve >= vs) ? (bufferSize - (ve - vs) - 1) : (vs - ve - 1);
        const int n    = std::clamp(numToWrite, 0, std::max(0, free));

        if (n <= 0)
        {
            startIndex1 = 0;
            blockSize1  = 0;
            startIndex2 = 0;
            blockSize2  = 0;
            return;
        }

        startIndex1   = ve;
        blockSize1    = std::min(n, bufferSize - ve);
        const int rem = n - blockSize1;
        startIndex2   = (rem > 0) ? 0 : 0;
        blockSize2    = rem;
    }

    void finishedWrite(int numWritten) noexcept
    {
        if (numWritten <= 0)
            return;
        int ve = validEnd.load(std::memory_order_relaxed);
        ve     = (ve + numWritten) % bufferSize;
        validEnd.store(ve, std::memory_order_release);
    }

    void prepareToRead(int numWanted, int& startIndex1, int& blockSize1, int& startIndex2, int& blockSize2) const noexcept
    {
        const int vs    = validStart.load(std::memory_order_acquire);
        const int ve    = validEnd.load(std::memory_order_acquire);
        const int ready = (ve >= vs) ? (ve - vs) : (bufferSize - (vs - ve));
        const int n     = std::clamp(numWanted, 0, std::max(0, ready));

        if (n <= 0)
        {
            startIndex1 = 0;
            blockSize1  = 0;
            startIndex2 = 0;
            blockSize2  = 0;
            return;
        }

        startIndex1   = vs;
        blockSize1    = std::min(n, bufferSize - vs);
        const int rem = n - blockSize1;
        startIndex2   = 0;
        blockSize2    = rem;
    }

    void finishedRead(int numRead) noexcept
    {
        if (numRead <= 0)
            return;
        int vs = validStart.load(std::memory_order_relaxed);
        vs     = (vs + numRead) % bufferSize;
        validStart.store(vs, std::memory_order_release);
    }

private:
    int bufferSize = 256;
    std::atomic<int> validStart{0};
    std::atomic<int> validEnd{0};
};

} // namespace JunoPure

#include "SynthString.h"
