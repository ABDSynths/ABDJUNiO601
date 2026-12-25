/*
 * ABD JUNiO 601 - JunoTapeEcho
 * Self-contained tape echo DSP engine (RE-201 inspired)
 *
 * DESIGN: This entire module can be deleted to remove all delay
 * functionality from the project. Only connected via:
 *   - PluginProcessor (adds params, calls process())
 *   - CMakeLists.txt (adds source files)
 *
 * To remove: delete this .h/.cpp pair and revert those two files.
 */

#pragma once
#include "../Core/JunoPureUtils.h"
#include "JunoTapeEchoFilters.h"
#include "JunoTapeEchoSpring.h"
#include "SynthCore/EngineTypes.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

// ============================================================================
// JunoTapeEcho - Main delay processor
// ============================================================================
class JunoTapeEcho
{
public:
    JunoTapeEcho()  = default;
    ~JunoTapeEcho() = default;

    // --- Lifecycle ---
    void prepare(double sampleRate, int numChannels, int maxBlockSize);
    void reset();

    // --- Processing ---
    void process(abd::synth::AudioBlockView buffer);

    template <typename AudioBufferLike,
              typename = decltype(std::declval<AudioBufferLike&>().getArrayOfWritePointers()),
              typename = decltype(std::declval<AudioBufferLike&>().getNumChannels()),
              typename = decltype(std::declval<AudioBufferLike&>().getNumSamples())>
    void process(AudioBufferLike& buffer)
    {
        abd::synth::AudioBlockView view(buffer.getArrayOfWritePointers(),
                                        buffer.getNumChannels(),
                                        buffer.getNumSamples());
        process(view);
    }

    // --- Parameters (normalized 0..1) ---
    void setEnabled(bool enabled) noexcept { enabled_ = enabled; }
    void setDelaySetting(int setting) noexcept { delaySetting_ = std::clamp(setting, 0, 11); }
    void setRepeatRate(float rate) noexcept { repeatRate_ = rate; }
    void setIntensity(float intensity) noexcept { intensity_ = intensity; }
    void setBass(float bass) noexcept { bass_ = bass; }
    void setTreble(float treble) noexcept { treble_ = treble; }
    void setReverbVol(float vol) noexcept { reverbVol_ = vol; }
    void setEchoVol(float vol) noexcept { echoVol_ = vol; }
    void setEchoCancel(bool cancel) noexcept { echoCancel_ = cancel; }
    void setSyncEnabled(bool sync) noexcept { syncEnabled_ = sync; }
    void setSyncDivision(int division) noexcept { syncDivision_ = std::clamp(division, 0, 8); }
    void setHostBPM(double bpm) noexcept { hostBPM_ = std::clamp(bpm, 20.0, 300.0); }

    // --- Calibration-linked parameters (from CalibrationSettings) ---
    void setInputLevel(float level) noexcept { inputLevel_ = std::clamp(level, 0.0f, 1.0f); }
    void setWetDry(float wetDry) noexcept { wetDry_ = std::clamp(wetDry, 0.0f, 1.0f); }
    void setReverbType(int type) noexcept { reverbType_ = std::clamp(type, 0, 2); }
    void setWowFlutter(float wowFlutter) noexcept { wowFlutter_ = std::clamp(wowFlutter, 0.0f, 1.0f); }
    void setReverbDecay(float decay) noexcept { reverbDecay_ = std::clamp(decay, 0.0f, 1.0f); }
    void setEchoIsolator(float isolator) noexcept { echoIsolator_ = std::clamp(isolator, 0.0f, 1.0f); }

    void setWowRate(float val) noexcept { wowRate_ = val; }
    void setFlutterRate(float val) noexcept { flutterRate_ = val; }
    void setTapeScrapeRate(float val) noexcept { tapeScrapeRate_ = val; }
    void setWowAmp(float val) noexcept { wowAmp_ = val; }
    void setFlutterAmp(float val) noexcept { flutterAmp_ = val; }
    void setTapeScrapeAmp(float val) noexcept { tapeScrapeAmp_ = val; }
    void setWowFlutterScale(float val) noexcept { wowFlutterScale_ = val; }
    void setSaturationInputGain(float val) noexcept { saturationInputGain_ = val; }
    void setHead2Ratio(float val) noexcept { head2Ratio_ = val; }
    void setHead3Ratio(float val) noexcept { head3Ratio_ = val; }
    void setBassFreq(float val) noexcept { bassFreq_ = val; }
    void setTrebleFreq(float val) noexcept { trebleFreq_ = val; }
    void setFeedbackLpfBase(float val) noexcept { feedbackLpfBase_ = val; }
    void setFeedbackLpfRange(float val) noexcept { feedbackLpfRange_ = val; }
    void setSpringGain(float val) noexcept { springGain_ = val; }
    void setSpringReflectionScale(float val) noexcept { springReflectionScale_ = val; }
    void setSchroederLpf(float val) noexcept { schroederLpf_ = val; }
    void setSchroederGain(float val) noexcept { schroederGain_ = val; }
    void setSchroederSatDrive(float val) noexcept { schroederSatDrive_ = val; }

    bool isEnabled() const noexcept { return enabled_; }
    int getDelaySetting() const noexcept { return delaySetting_; }

    // Authentic RE-201 active heads mapping for unit tests & internal use
    static std::array<bool, 3> getActiveHeads(int setting) noexcept
    {
        switch (setting)
        {
            case 0:
                return {true, false, false}; // 1: Echo Head 1
            case 1:
                return {false, true, false}; // 2: Echo Head 2
            case 2:
                return {false, false, true}; // 3: Echo Head 3
            case 3:
                return {true, true, false}; // 4: Echo H1+H2
            case 4:
                return {true, false, false}; // 5: Echo H1 + Rev
            case 5:
                return {false, true, false}; // 6: Echo H2 + Rev
            case 6:
                return {false, false, true}; // 7: Echo H3 + Rev
            case 7:
                return {true, true, false}; // 8: Echo H1+H2 + Rev
            case 8:
                return {true, false, true}; // 9: Echo H1+H3 + Rev
            case 9:
                return {false, true, true}; // 10: Echo H2+H3 + Rev
            case 10:
                return {true, true, true}; // 11: Echo H1+H2+H3 + Rev
            case 11:
                return {false, false, false}; // 12: Reverb Only
            default:
                return {true, false, false};
        }
    }

private:
    using DelayLine    = JunoTapeEchoDetail::DelayLine;
    using OnePoleLPF   = JunoTapeEchoDetail::OnePoleLPF;
    using Biquad       = JunoTapeEchoDetail::Biquad;
    using AllPassDelay = JunoTapeEchoDetail::AllPassDelay;
    using SpringReverb = JunoTapeEchoDetail::SpringReverb;
    using NoiseGen     = JunoTapeEchoDetail::NoiseGen;

    // --- Member variables ---
    bool enabled_     = false;
    int delaySetting_ = 11; // 0-11, maps to RE-201 preset positions (default=11 REV ONLY)
    float repeatRate_ = 0.5f;
    float intensity_  = 0.5f;
    float bass_       = 0.5f;
    float treble_     = 0.5f;
    float reverbVol_  = 0.5f;
    float echoVol_    = 0.5f;
    bool echoCancel_  = false;
    bool syncEnabled_ = false;
    int syncDivision_ = 3; // 0-8 (kDivBeats index, default 3 = 1/4 note)
    double hostBPM_   = 120.0;

    // Calibration-linked params
    float inputLevel_   = 0.8f;
    float wetDry_       = 0.5f;
    int reverbType_     = 0;
    float wowFlutter_   = 0.5f;
    float reverbDecay_  = 0.5f;
    float echoIsolator_ = 0.5f;

    float wowRate_               = 0.5f;
    float flutterRate_           = 8.0f;
    float tapeScrapeRate_        = 12.0f;
    float wowAmp_                = 0.003f;
    float flutterAmp_            = 0.001f;
    float tapeScrapeAmp_         = 0.0005f;
    float wowFlutterScale_       = 2.0f;
    float saturationInputGain_   = 1.5f;
    float head2Ratio_            = 2.0f;
    float head3Ratio_            = 3.0f;
    float bassFreq_              = 300.0f;
    float trebleFreq_            = 3000.0f;
    float feedbackLpfBase_       = 5000.0f;
    float feedbackLpfRange_      = 10000.0f;
    float springGain_            = 3.0f;
    float springReflectionScale_ = 0.25f;
    float schroederLpf_          = 8000.0f;
    float schroederGain_         = 1.5f;
    float schroederSatDrive_     = 1.5f;

    double sampleRate_ = 44100.0;
    int numChannels_   = 2;

    // Delay line - mono sum for feedback, stereo output
    DelayLine delayLine_;

    // Per-channel filters
    std::vector<OnePoleLPF> feedbackLPFs_;
    std::vector<Biquad> bassFilters_;
    std::vector<Biquad> trebleFilters_;

    // Reverb implementations:
    // 1) Waveguide Spring Reverb
    SpringReverb springReverb_;
    // 2) Original Schroeder-Moorer spring model
    std::vector<DelayLine> reverbDelays_;
    std::vector<OnePoleLPF> reverbLPFs_;

    // Wow/flutter
    NoiseGen noiseGen_;
    float wowPhase_     = 0.0f;
    float flutterPhase_ = 0.0f;
    float dirtPhase_    = 0.0f;

    // Tape saturation state
    float satState_ = 0.0f;

    // Head delay multipliers (RE-201 ratios)
    static constexpr float kHeadRatios[3] = {1.0f, 2.0f, 3.0f};

    // Map delay setting (0-11) to active heads + reverb enable
    struct PresetConfig
    {
        std::array<bool, 3> heads; // H1, H2, H3 active
        bool reverbOn;             // spring reverb enabled
    };
    PresetConfig getPresetConfig(int setting) const;
};

// ============================================================================
// Inline implementation of helper
// ============================================================================
inline JunoTapeEcho::PresetConfig JunoTapeEcho::getPresetConfig(int setting) const
{
    // Authentic RE-201 presets configuration:
    //  0-3: Echo only (1: H1, 2: H2, 3: H3, 4: H1+H2)
    //  4-10: Echo + Reverb (5: H1+R, 6: H2+R, 7: H3+R, 8: H1+H2+R, 9: H1+H3+R, 10: H2+H3+R, 11: H1+H2+H3+R)
    //  11: Reverb Only
    switch (setting)
    {
        case 0:
            return {{true, false, false}, false}; // 1: Echo Head 1
        case 1:
            return {{false, true, false}, false}; // 2: Echo Head 2
        case 2:
            return {{false, false, true}, false}; // 3: Echo Head 3
        case 3:
            return {{true, true, false}, false}; // 4: Echo H1+H2
        case 4:
            return {{true, false, false}, true}; // 5: Echo H1 + Rev
        case 5:
            return {{false, true, false}, true}; // 6: Echo H2 + Rev
        case 6:
            return {{false, false, true}, true}; // 7: Echo H3 + Rev
        case 7:
            return {{true, true, false}, true}; // 8: Echo H1+H2 + Rev
        case 8:
            return {{true, false, true}, true}; // 9: Echo H1+H3 + Rev
        case 9:
            return {{false, true, true}, true}; // 10: Echo H2+H3 + Rev
        case 10:
            return {{true, true, true}, true}; // 11: Echo H1+H2+H3 + Rev
        case 11:
            return {{false, false, false}, true}; // 12: Reverb Only
        default:
            return {{true, false, false}, false};
    }
}
