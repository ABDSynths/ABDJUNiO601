// Source/Synth/JunoLFO.h
#pragma once

#include <JuceHeader.h>

#include "JunoLfoProfile.h"
#include "SynthCore/LfoAnalog.h"

/**
 * JunoLFO - Per-voice LFO delay ramp handler
 *
 * NOTE: Currently not used. The LFO phase is generated globally in PluginProcessor
 * and the delay envelope is also applied globally (wasAnyNoteHeld / masterLfoDelayEnvelope).
 * This class is preserved for future restoration of per-voice delay behaviour,
 * where each voice has its own fade-in ramp after noteOn.
 */
class CalibrationSettings;

class JunoLFO
{
public:
    JunoLFO();

    void prepare(double sampleRate, int maxBlockSize);
    void reset();

    void setDepth(float amount);  // 0 - 1
    void setDelay(float seconds); // 0 .. setDelayMax()

    /** Recorrido del mando de delay: el motor lo declara por modelo (2 s en el 6/60). */
    void setDelayMax(float seconds)
    {
        delayMaxSeconds = juce::jlimit(0.001f, 10.0f, seconds);
    }
    void setCalibrationSettings(CalibrationSettings* c) { cal = c; }

    // --- Modelo del LFO (Sprint 18, Fase C) ---
    // 0/1 = Juno-6/60: triangulo analogo gobernado por el perfil compartido.
    // 2   = Juno-106: tabla ROM del firmware, intacta.
    void setModel(int modelIndex) { model = modelIndex; }

    // Solo lo usa la rama analogica: AUTO deja el LFO libre, MAN rearma la fase
    // en cada tecla. En el 106 este estado no interviene.
    void setTriggerMode(abd::synth::LfoTriggerMode mode) { triggerMode = mode; }

    bool isAnalog() const { return model != 2; }

    // Fase del LFO analogico (0..1). Expuesta para poder medir la frecuencia real
    // en los tests sin depender de contar cruces por cero.
    double getAnalogPhase() const { return analog.getPhase(); }

    void noteOn();
    void noteOff();

    // Process block-level gate update
    void updateGateState(bool gated, bool trigger);
    // Integer-accurate tick called at MCU rate (4.2335 ms => 236.2 Hz, FW.4)
    void tick106();

    float process(float sampleRate);

    float getCurrentValue() const { return currentValue; }
    float getLastTri() const { return mLastTri; }
    float getAmpInt() const { return mAmpInt; }

private:
    double sampleRate     = 44100.0;
    float depth           = 1.0f;
    float delay           = 0.0f;
    float delayMaxSeconds = 3.0f; // default historico: el recorrido del ROM del 106
    float currentValue    = 0.0f;

    CalibrationSettings* cal = nullptr;

    // --- J106 integer LFO state (firmware-accurate) ---
    uint16_t mIntAccum = 0;     // LFO accumulator 0x0000-0x1FFF
    uint16_t mIntCoeff = 0;     // speed table coefficient
    bool mIntRising    = true;  // direction
    bool mIntPolarity  = false; // toggles each direction change
    float mIntTri      = 0.f;   // held triangle output [-1,+1]
    float mLastTri     = 0.f;

    // --- J106 two-stage delay state ---
    uint16_t mHoldoffAccum = 0; // holdoff accumulator
    uint16_t mHoldoffInc   = 0; // holdoff rate increment
    uint16_t mRampAccum    = 0; // ramp accumulator
    uint16_t mRampInc      = 0; // ramp table coefficient
    bool mInHoldoff        = false;
    bool mArmed            = true; // armed for reset
    float mAmpInt          = 0.f;  // held onset envelope [0,1]

    bool mWasGated = false;

    // --- Rama analogica J6/J60 (perfil compartido) ---
    int model                              = 2;
    abd::synth::LfoTriggerMode triggerMode = abd::synth::LfoTriggerMode::kAuto;
    abd::synth::LfoAnalog analog;
    double mAnalogTime = 0.0;  // segundos desde el ultimo rearme (delay RC)
    float mAnalogFade  = 0.0f; // 1 - exp(-t/tau)

    float processAnalog(float lfoRateSlider);
};
