// Source/Synth/JunoDCO.h
#pragma once

#include "../Core/CalibrationSettings.h"
#include "../Core/JunoPureUtils.h"
#include "../Core/PwmModelRules.h"
#include "SynthCore/EngineTypes.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

/**
 * JunoDCO - Complete Authentic Juno-106 Digitally Controlled Oscillator
 *
 * Supports authentic Juno-106 behavior:
 * - Multi-waveform mixing (Pulse + Saw + Sub + Noise).
 * - Authentic 16', 8', 4' range selection.
 * - Software-calibrated pitch drift and voice variance.
 * - Hardware-accurate PWM and Sub-oscillator logic.
 */
class CalibrationSettings;

class JunoDCO
{
public:
    enum class Range
    {
        Range16 = 0, // -1 octave (×0.5)
        Range8  = 1, // Normal (×1.0) - DEFAULT
        Range4  = 2  // +1 octave (×2.0)
    };

    // OJO: este enum NO sigue el orden del panel. `SynthParams::pwmMode` usa
    // 0 = LFO, 1 = MAN, 2 = ENV; aqui Manual es 0. Nunca se convierte con un
    // static_cast: se mapea con pwmModeFromPanel() (F1 del Sprint 18).
    enum class PWMMode
    {
        Manual = 0, // PWM slider = pulse width directly
        LFO    = 1, // PWM slider = LFO modulation depth
        Env    = 2  // PWM slider = envelope depth (KR-106: pw = pwm * env)
    };

    /** Traduce el vocabulario del panel (0=LFO, 1=MAN, 2=ENV) al enum del DSP. */
    static PWMMode pwmModeFromPanel(int panelValue) noexcept;

    JunoDCO();

    void prepare(double sampleRate, int maxBlockSize);
    void reset();

    // Frequency
    void setFrequency(float hz);

    // RANGE (16', 8', 4')
    void setRange(Range range);

    // Waveform levels (0-1)
    void setPulseLevel(float level);
    void setSawLevel(float level);
    void setSubLevel(float level);
    void setNoiseLevel(float level);

    // PWM
    void setPWM(float value);      // 0-1 (slider value)
    void setPWMMode(PWMMode mode); // LFO, MAN o ENV (el enum no sigue el panel)

    // LFO to DCO
    // (El deslizador LFO no entra aqui: ProcessorState ya lo convierte en
    //  semitonos y se pasa por setLfoPitchDepth. Aplicarlo tambien aqui era
    //  la doble aplicacion F3.)

    // character
    void setDrift(float amount); // 0-1 (analog drift)
    void setDriftRate(float rate) { driftRate = rate; }
    void setLfoPitchDepth(float depth) { dcoLfoPitchDepth = depth; }

    // [Calibration]
    void setCalibration(CalibrationSettings* c) { cal = c; }
    void setMixerGain(float gain); // Master DCO gain (default 0.7)
    void setPWMOffset(float offset) { pwmOffset = offset; }
    void setNoiseGain(float gain) { noiseGain = gain; }
    void setVoiceVariance(float cents) { voiceVariance = cents; }
    void setGlobalDriftScale(float cents) { globalDriftScale = cents; }
    void setVoiceDriftScale(float cents) { voiceDriftScale = cents; }
    void setMasterClock(float hz) { masterClockHz = hz; }

    void setPwmCalibration(float min, float max, float center, float threshold)
    {
        pwmMinDuty      = min;
        pwmMaxDuty      = max;
        pwmCenterDuty   = center;
        pwmOffThreshold = threshold;
    }
    void setPwmSlew(float manual, float lfo)
    {
        pwmSlewRateManual = manual;
        pwmSlewRateLFO    = lfo;
    }
    void setNoiseGainScale(float scale) { noiseGainScale = scale; }

    // Model selection (0=J6, 1=J60, 2=J106)
    void setModel(int model) { dcoModel = model; }

    /**
     * Processes the next audio sample for this DCO.
     *
     * @param lfoValue The current normalized value from the master LFO (-1.0 to 1.0).
     * @return The combined output of all active waveforms.
     */
    // envValue: nivel de la envolvente de la voz (0..1), solo lo usa PWMMode::Env.
    float getNextSample(float lfoValue, float envValue = 0.0f);

private:
    CalibrationSettings* cal = nullptr;
    float mSawGain           = 0.0f;
    float mPulseGain         = 0.0f;
    float mSubGain           = 0.0f;
    float mSwitchRamp        = 0.0001f;

    float globalDriftPhase = 0.0f; // [Fix] Thread-safe per-instance drift phase
    JunoPure::JunoFastRng noiseGen;

    // Manual oscillators
    abd::synth::PhaseReal pulsePhase = 0;

    // Spec
    double sampleRate   = 44100.0;
    float baseFrequency = 440.0f;

    // RANGE
    Range range           = Range::Range8;
    float rangeMultiplier = 1.0f;

    // Waveform levels
    float pulseLevel = 0.5f;
    float sawLevel   = 0.5f;
    float subLevel   = 0.0f;
    float noiseLevel = 0.0f;

    // [Calibration]
    float mixerGain        = 0.7f;
    float pwmOffset        = 0.0f;
    float noiseGain        = 1.0f;
    float voiceVariance    = 2.0f;
    float globalDriftScale = 0.5f;
    float voiceDriftScale  = 0.3f;
    float driftRate        = 0.008f;
    float dcoLfoPitchDepth = 0.4f;
    float masterClockHz    = 8000000.0f;

    // PWM
    float pwmValue  = 0.5f;
    PWMMode pwmMode = PWMMode::Manual;

    float currentPWM = 0.5f; // Slewed
    // Recorrido de duty: defaults de PwmModelRules (unica fuente).
    // setPwmCalibration() sigue sobrescribiendo con la calibracion resuelta.
    float pwmMinDuty        = PwmModelRules::kDutyMin;
    float pwmMaxDuty        = PwmModelRules::kDutyMax;
    float pwmCenterDuty     = PwmModelRules::kDutyCenter;
    float pwmOffThreshold   = PwmModelRules::kOffThreshold;
    float pwmSlewRateManual = 0.05f;
    float pwmSlewRateLFO    = 0.1f;
    float noiseGainScale    = 0.45f;
    int dcoModel            = 2; // 0=J6, 1=J60, 2=J106

    // Drift (Multi-level authenticity)
    float driftAmount       = 0.0f;
    float staticSpreadCents = 0.0f;
    float globalDriftCents  = 0.0f;
    float voiceDriftCents   = 0.0f;
    float voicePhase        = 0.0f;
    float voiceRate         = 0.02f;

    // Sub-osc flip-flop (authentic)
    bool subFlipFlop = false;
    JunoPure::JunoBiquad2 noiseFilter;

    // Helpers
    void updateRangeMultiplier();

    JunoDCO(const JunoDCO&)            = delete;
    JunoDCO& operator=(const JunoDCO&) = delete;
};
