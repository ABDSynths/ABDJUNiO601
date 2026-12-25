#pragma once

#include "../Synth/ChorusBBD.h"
#include "../Synth/JunoArpeggiator.h"
#include "../Synth/JunoLFO.h"
#include "JunoModelConfig.h"
#include "JunoPureUtils.h"
#include "JunoVoiceManager.h"
#include "PerformanceState.h"
#include "SynthCore/EngineTypes.h"
#include "SynthCore/LinearSmoother.h"
#include "SynthParams.h"
#include <algorithm>
#include <array>
#include <utility>
#if !defined(ABD_EMBEDDED_STATIC)
#include <vector>
#endif

#ifndef ABDJUNIO601_FX_PROFILE
#define ABDJUNIO601_FX_PROFILE 1
#endif

#if ABDJUNIO601_FX_PROFILE >= 1
#include "../Synth/JunoTapeEcho.h"
#endif

class CalibrationSettings;

class JunoEngine
{
public:
    struct TapeEchoCal
    {
        float delayInputLevel            = 1.0f;
        float delayWetDry                = 1.0f;
        float delayWowRate               = 5.0f;
        float delayFlutterRate           = 15.0f;
        float delayTapeScrapeRate        = 100.0f;
        float delayWowAmp                = 0.02f;
        float delayFlutterAmp            = 0.005f;
        float delayTapeScrapeAmp         = 0.001f;
        float delayWowFlutterScale       = 1.0f;
        float delaySaturationInputGain   = 1.0f;
        float delayHead2Ratio            = 0.8f;
        float delayHead3Ratio            = 0.6f;
        float delayBassFreq              = 500.0f;
        float delayTrebleFreq            = 3000.0f;
        float delayFeedbackLpfBase       = 8000.0f;
        float delayFeedbackLpfRange      = 4000.0f;
        float delaySpringGain            = 0.5f;
        float delaySpringReflectionScale = 0.3f;
        float delaySchroederLpf          = 0.6f;
        float delaySchroederGain         = 0.5f;
        float delaySchroederSatDrive     = 0.3f;
    };

    JunoEngine();
    ~JunoEngine() = default;

    void prepare(double sampleRate, int maxBlockSize);
    void reset();
    void panic();

    // `lfoTriggerPulse` es un pulso momentaneo (boton del 106, o una tecla nueva
    // en MAN); `lfoMode` es el estado sostenido AUTO/MAN del 6/60. Van separados
    // porque el switch no es un pulsador: el processor entrega uno u otro segun
    // el modelo.
    void process(SynthParams& params, abd::synth::AudioBlockView buffer, int numSamples,
                 bool lfoTriggerPulse, abd::synth::LfoTriggerMode lfoMode);

    template <typename AudioBufferLike,
              typename = decltype(std::declval<AudioBufferLike&>().getArrayOfWritePointers()),
              typename = decltype(std::declval<AudioBufferLike&>().getNumChannels()),
              typename = decltype(std::declval<AudioBufferLike&>().getNumSamples())>
    void process(SynthParams& params, AudioBufferLike& buffer, int numSamples,
                 bool lfoTriggerPulse, abd::synth::LfoTriggerMode lfoMode)
    {
        abd::synth::AudioBlockView view(buffer.getArrayOfWritePointers(),
                                        buffer.getNumChannels(),
                                        buffer.getNumSamples());
        process(params, view, numSamples, lfoTriggerPulse, lfoMode);
    }

    void noteOn(int channel, int midiNote, float velocity);
    void noteOff(int channel, int midiNote, float velocity);
    void handleSustain(int value, bool inverted);
    void flushSustain();

    void setHostInfo(double bpm, bool playing, double ppqPosition);

    void setPortamentoEnabled(bool enabled);
    void setPortamentoTime(float time);
    void setPortamentoLegato(bool legato);
    void setBenderAmount(float amount);

    void triggerLfo();

    float getTotalEnvelopeLevel() const;
    float getChorusLfoPhase(int mode) const;
    bool isAnyNoteHeld() const;

    // Solo lectura para tests: fade RC del delay del LFO analogico (6/60).
    float getMasterLfoDelayEnvelope() const { return masterLFO.getAnalogDelayFade(); }
    // Solo lectura para tests: fase del LFO analogico (0..1).
    float getMasterLfoPhase() const { return (float)masterLFO.getAnalogPhase(); }

    void setTapeEchoCalibration(const TapeEchoCal& cal);
    void setLfoCalibration(CalibrationSettings* cal);
    // [FIX] La calibracion tambien debe llegar al VCF/VCA/DCO de cada voz:
    // sin esto JunoVCF::computeCutoffHz se queda en 1000 Hz fijos y el
    // cutoff no responde (todos los presets suenan igual).
    void setCalibrationSettings(CalibrationSettings* cal);
    void setTargetModel(int model);
    int getTargetModel() const { return targetModel; }
    bool isSuperSix() const { return targetModel == 0; }

    ABD::JunoVoiceManager& getVoiceManager() { return voiceManager; }
    ABD::PerformanceState& getPerformanceState() { return performanceState; }

private:
    void updateThermalDrift(SynthParams& params);
    void renderAudio(SynthParams& params, abd::synth::AudioBlockView buffer, int numSamples,
                     bool lfoTriggerPulse, abd::synth::LfoTriggerMode lfoMode);
    void startVoice(int channel, int midiNote, float velocity);
    void applyChorus(const SynthParams& params, abd::synth::AudioBlockView buffer, int numSamples);
    void processMasterEffects(SynthParams& params, abd::synth::AudioBlockView buffer, int numSamples);
    void applyTapeEcho(SynthParams& params, abd::synth::AudioBlockView buffer, int numSamples);
    void applyNoiseFloor(const SynthParams& params, abd::synth::AudioBlockView buffer, int numSamples);
    void updateArpFromParams(const SynthParams& params);
    void processArpeggiator(int numSamples);

    ABD::JunoVoiceManager voiceManager;
    ABD::PerformanceState performanceState;
    ChorusBBD chorus;
    JunoLFO masterLFO;
    JunoArpeggiator arpeggiator;
#if ABDJUNIO601_FX_PROFILE >= 1
    JunoTapeEcho tapeEcho;
#endif
    AnalogFloorNoise dryNoise;
    RailRipple dryRipple;

    std::array<JunoPure::JunoBiquad2, 2> dcBlocker;
#if defined(ABD_EMBEDDED_STATIC)
    std::array<float, ABD_EMBEDDED_MAX_BLOCK_SIZE + 128> lfoBuffer{};
#else
    std::vector<float> lfoBuffer;
#endif
    abd::synth::LinearSmoother<float> smoothedSagGain;

    JunoPure::JunoFastRng chorusNoiseGen;
    JunoPure::JunoFastRng masterNoiseGen;

    float chorusLfoPhaseI                    = 0.0f;
    float chorusLfoPhaseII                   = 0.0f;
    int powerOnDelaySamples                  = 0;
    bool wasAnyNoteHeld                      = false;
    bool noteStartedSinceLastBlock           = false;
    float globalDriftAudible                 = 0.0f;
    int thermalCounter                       = 0;
    float thermalTarget                      = 0.0f;
    abd::synth::PhaseReal lfoTimeAccumulator = 0;

    double sampleRate    = 44100.0;
    int targetModel      = JUNO_TARGET_MODEL;
    bool arpEnabledCache = false;

    double hostBPM     = 120.0;
    bool hostPlaying   = false;
    double hostBeatPos = 0.0;

    TapeEchoCal tapeEchoCal;

    JunoEngine(const JunoEngine&)            = delete;
    JunoEngine& operator=(const JunoEngine&) = delete;
};
