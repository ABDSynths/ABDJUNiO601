#pragma once

#include "../Core/BaseClass/LFOGeneric.h"
#include "../Core/BaseClass/VoiceBase.h"
#include "../Core/JunoPureUtils.h"
#include "../Core/SynthParams.h"
#include "JunoADSR.h"
#include "JunoDCO.h"
#include "JunoHPF.h"
#include "JunoLFO.h"
#include "JunoVCF.h"
#include "SynthCore/EngineTypes.h"
#include "SynthCore/LinearSmoother.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#if !defined(ABD_EMBEDDED_STATIC)
#include <vector>
#endif

class CalibrationSettings; // Forward declaration for DAC table access

/**
 * Voice - A single 106 voice instance.
 *
 * Manages the complete signal chain for one voice:
 * DCO -> HPF -> VCF -> VCA -> Outputs.
 * Integrates independent LFO, ADSR, and Thermal Drift logic.
 */
class Voice : public ABD::VoiceBase
{
public:
    Voice();

    // ABD::VoiceBase Overrides
    using VoiceBase::noteOff;
    using VoiceBase::noteOn;
    void onPrepare() override;
    void onReset() override;
    void onNoteOn(int midiNote, float velocity) override;
    void onNoteOff(float velocity) override;

    /**
     * Renders the next block of audio for this voice.
     *
     * @param buffer      The output audio buffer to render into.
     * @param startSample The starting sample index in the buffer.
     * @param numSamples  The number of samples to process.
     */
    void renderNextBlock(abd::synth::AudioBlockView buffer, int startSample, int numSamples) override;
    using VoiceBase::renderNextBlock;

    // Setters for dynamic render state (called by VoiceAllocator or Manager)
    void setLfoBuffer(const float* data, int size) noexcept
    {
        lfoBufferPtr  = data;
        lfoBufferSize = size;
    }
#if !defined(ABD_EMBEDDED_STATIC)
    void setLfoBuffer(const std::vector<float>* buffer) noexcept
    {
        lfoBufferPtr  = buffer ? buffer->data() : nullptr;
        lfoBufferSize = buffer ? static_cast<int>(buffer->size()) : 0;
    }
#endif
    void setCrosstalk(float crosstalk) { currentNeighborCrosstalk = crosstalk; }
    void setUnisonCount(int count) { currentUnisonCount = count; }

    // Legacy noteOn wrapper for compatibility if needed (but we should move to VoiceAllocator)
    void noteOn(int midiNote, float velocity, bool isLegato, int numVoicesInUnison);
    void noteOff();
    void forceStop();
    void prepareForStealing();

    bool isActive() const { return currentNote != -1; }
    int getCurrentNote() const { return currentNote; }
    bool isGateOnActive() const { return isGateOn; }
    float lastActiveOutputLevel() const { return lastOutputLevel; }

    void updateParams(const SynthParams& params);
    void forceUpdate(); // [Fix] Instant parameter update (no smoothing) for patch load
    void updateHPF(int position = -1);

    /** Frecuencia de corte actual del HPF en Hz (diagnostico y tests). */
    float getHpfFreqHz() const { return hpf.currentFreqHz; }

    void setBender(float v);
    void setPortamentoEnabled(bool b);
    void setPortamentoTime(float v);
    void setPortamentoLegato(bool b);
    void setVoiceIndex(int i);
    void setTuningTable(const float* table) { tuningTable = table; }
    void setCalibrationSettings(CalibrationSettings* cal) { calibrationPtr = cal; }

private:
    void initVoiceVariance();
    float updatePitch(int numSamples);
    void renderVoiceCycles(float* voiceData, int numSamples, const float* lfoData, int lfoSize, float neighborCrosstalk);
    void processFinalOutput(abd::synth::AudioBlockView buffer, int startSample, int numSamples, float* voiceData, int numVoicesInUnison);

    // New helper for modular rendering
    void renderNextBlock(abd::synth::AudioBlockView buffer, int startSample, int numSamples,
                         const float* lfoData, int lfoSize, float neighborCrosstalk, int numVoicesInUnison);

    // Components
    JunoDCO dco;
    JunoADSR adsr;
    // El LFO ya no es de voz: lo genera JunoEngine y llega por lfoBuffer.

    JunoVCF filter;
    JunoHPF hpf; // Hardware-accurate HPF (pos 0-3)

    // Smoothing
    abd::synth::LinearSmoother<float> smoothedCutoff;
    abd::synth::LinearSmoother<float> smoothedResonance;
    abd::synth::LinearSmoother<float> smoothedVCALevel;
    abd::synth::LinearSmoother<float> smoothedGate;

    // [Fidelity] Staggered CV update — simulates MCU round-robin DAC multiplexing.
    float mVcfPhase    = 0.0f; // Normalized phase within tick (0.0 to 1.0)
    float mVcaPhase    = 0.0f;
    float mFwTickAccum = 0.0f; // Tick accumulator [0.0, 1.0]

    float mVcfDacPending = 0.0f; // Calculated VCF target at tick boundary
    float mVcfDacNext    = 0.5f; // Latched VCF target (after passing mVcfPhase)

    float mVcaDacPending = 0.0f; // Calculated VCA target at tick boundary
    float mVcaDacNext    = 0.0f; // Latched VCA target (after passing mVcaPhase)

    bool mVcfDacUpdated = false; // Trigger flags per tick
    bool mVcaDacUpdated = false;

    // [New Phase 3 Calibration State]
    float mVcaSlew          = 0.0f;
    float mVcaGainScale     = 1.0f;
    float mVcfFrqTrim       = 0.0f;
    float mVcfWidthTrim     = 1.0f;
    float mStaticOffsetUnit = 0.0f;
    float mWalkPhase[3]     = {0.0f, 0.0f, 0.0f};
    float mWalkValue        = 0.0f;

    // State
    int currentNote        = -1;
    float velocity         = 0.0f;
    float currentFrequency = 440.0f;
    float targetFrequency  = 440.0f;
    float currentNoteSlew  = 0.0f; // For portamento
    float targetNote       = 0.0f; // For portamento

    bool isGateOn         = false;
    float lastOutputLevel = 0.0f;
    uint8_t lastEnvByte   = 0;
    JunoPure::JunoFastRng noiseGen;
    float lastNoise = 0.0f;

    float thermalDrift  = 0.0f; // [Fidelidad] Independent voice heat
    float thermalTarget = 0.0f;
    int thermalCounter  = 0;

    // [Fidelidad] Unison Detune requires index knowledge
    // State from Manager set every block
    const float* lfoBufferPtr      = nullptr;
    int lfoBufferSize              = 0;
    float currentNeighborCrosstalk = 0.0f;
    int currentUnisonCount         = 1;

    int voiceIndex                      = 0;
    const float* tuningTable            = nullptr;
    CalibrationSettings* calibrationPtr = nullptr;

    SynthParams params;
#if defined(ABD_EMBEDDED_STATIC)
    std::array<float, ABD_EMBEDDED_MAX_BLOCK_SIZE> tempBuffer{};
#else
    std::vector<float> tempBuffer;
#endif
    bool stealPending = false;

    Voice(const Voice&)            = delete;
    Voice& operator=(const Voice&) = delete;
};
