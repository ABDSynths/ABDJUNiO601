#include "../Source/Core/SynthEngineCore.h"
#include <array>
#include <cmath>
#include <cstdio>

int main()
{
    constexpr double kSampleRate = 44100.0;
    constexpr int kBlockSize     = 128;
    constexpr int kNumBlocks     = 24;

    abd::junio601::SynthEngineCore engine;
    engine.prepare(kSampleRate, kBlockSize);

    // Trigger Saw + Pulse + Sub, VCF sweep, Chorus I, and 3-note triad + release
    engine.setParam(abd::junio601::FlatParamStore::kSawOn, 1.0f);
    engine.setParam(abd::junio601::FlatParamStore::kPulseOn, 1.0f);
    engine.setParam(abd::junio601::FlatParamStore::kPwm, 0.35f);
    engine.setParam(abd::junio601::FlatParamStore::kSubOsc, 0.4f);
    engine.setParam(abd::junio601::FlatParamStore::kVcfFreq, 0.65f);
    engine.setParam(abd::junio601::FlatParamStore::kResonance, 0.25f);
    engine.setParam(abd::junio601::FlatParamStore::kChorus1, 1.0f);
    engine.setParam(abd::junio601::FlatParamStore::kRelease, 0.35f);

    std::array<float, kBlockSize> outL{};
    std::array<float, kBlockSize> outR{};
    float* channels[2] = {outL.data(), outR.data()};
    abd::synth::AudioBlockView block(channels, 2, kBlockSize);

    double sumSq     = 0.0;
    int totalSamples = 0;

    for (int blk = 0; blk < kNumBlocks; ++blk)
    {
        abd::synth::MidiEvent midi[3]{};
        int numMidi = 0;
        if (blk == 0)
        {
            midi[0] = abd::synth::MidiEvent::noteOn(1, 60, 0.85f);
            midi[1] = abd::synth::MidiEvent::noteOn(1, 64, 0.80f);
            midi[2] = abd::synth::MidiEvent::noteOn(1, 67, 0.80f);
            numMidi = 3;
        }
        else if (blk == 16)
        {
            midi[0] = abd::synth::MidiEvent::noteOff(1, 60, 0.0f);
            midi[1] = abd::synth::MidiEvent::noteOff(1, 64, 0.0f);
            midi[2] = abd::synth::MidiEvent::noteOff(1, 67, 0.0f);
            numMidi = 3;
        }

        engine.processBlock(block, midi, numMidi);

        for (int i = 0; i < kBlockSize; ++i)
        {
            const float l = outL[static_cast<size_t>(i)];
            const float r = outR[static_cast<size_t>(i)];
            if (!std::isfinite(l) || !std::isfinite(r))
            {
                std::fprintf(stderr, "FAIL: non-finite sample at block=%d sample=%d\n", blk, i);
                return 1;
            }
            sumSq += static_cast<double>(l * l) + static_cast<double>(r * r);
            totalSamples += 2;
        }
    }

    const double rms = std::sqrt(sumSq / static_cast<double>(totalSamples));
    if (rms < 1.0e-4)
    {
        std::fprintf(stderr, "FAIL: silent output rms=%.6f\n", rms);
        return 2;
    }

    std::printf("PASS: fx_profile=%d max_voices=%d sizeof(PhaseReal)=%zu sizeof(SynthEngineCore)=%zu rms=%.6f blocks=%d\n",
                ABDJUNIO601_FX_PROFILE,
                ABDJUNIO601_MAX_VOICES,
                sizeof(abd::synth::PhaseReal),
                sizeof(engine),
                rms,
                kNumBlocks);
    return 0;
}
