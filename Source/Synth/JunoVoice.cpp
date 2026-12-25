#include "JunoVoice.h"
#include "../Core/CalibrationSettings.h"
#include "../Core/JunoConstants.h"
#include "../Core/SynthParams.h"
#include <algorithm>
#include <cmath>

using namespace JunoConstants;

Voice::Voice()
    : ABD::VoiceBase(), noiseGen(54321)
{
    lastOutputLevel = 0.0f;
}

void Voice::onPrepare()
{
    int maxBlockSize = getBlockSize();
    dco.prepare(sr, maxBlockSize);

    adsr.setSampleRate(sr);
    filter.setSampleRate(sr);
    filter.reset();
    smoothedVCALevel.reset(sr, 0.005);
    smoothedGate.reset(sr, 32.0f / (float)sr); // [Fidelity] 32-sample linear ramp (approx 0.7ms) to prevent clicks

    hpf.prepare((float)sr);
    hpf.setPosition(params.hpfFreq, params.hpfFreq1, params.hpfFreq2, params.hpfFreq3, params.hpfBassBoostGain);

    smoothedCutoff.reset(sr, params.vcfSlewMs * 0.001);
    smoothedCutoff.setCurrentAndTargetValue(0.5f);
    smoothedResonance.reset(sr, 0.02);
    smoothedVCALevel.reset(sr, params.vcaSlewMs * 0.001);
    smoothedVCALevel.setCurrentAndTargetValue(0.5f);

    mVcfPhase      = 0.0f;
    mVcaPhase      = 0.0f;
    mFwTickAccum   = 0.0f;
    mVcfDacUpdated = false;
    mVcaDacUpdated = false;

#if defined(ABD_EMBEDDED_STATIC)
    std::fill(tempBuffer.begin(), tempBuffer.end(), 0.0f);
#else
    tempBuffer.assign(static_cast<size_t>(std::max(1, maxBlockSize)), 0.0f);
#endif
}

void Voice::onNoteOn(int midiNote, float vel)
{
    noteOn(midiNote, vel, false, currentUnisonCount);
}

void Voice::noteOn(int midiNote, float vel, bool isLegato, int numVoicesInUnison)
{
    bool wasIdle    = (currentNote == -1);
    currentNote     = midiNote;
    velocity        = vel;
    isGateOn        = true;
    lastOutputLevel = 1.0f;

    if (tuningTable)
    {
        targetFrequency = tuningTable[std::clamp(midiNote, 0, 127)];
    }
    else
    {
        targetFrequency = 440.0f * std::pow(2.0f, (midiNote - 69) / 12.0f);
    }

    if (GET_MODEL_UNISON(params) == 2 && params.polyMode == 3 && numVoicesInUnison > 1)
    {
        float spreadAmt       = params.unisonDetune * kUnisonDetuneMaxSemitones * params.unisonSpread;
        float center          = (numVoicesInUnison - 1) * 0.5f;
        float detuneSemitones = (voiceIndex - center) * spreadAmt;
        targetFrequency *= std::pow(2.0f, detuneSemitones / 12.0f);
    }

    bool runGlide = params.portamentoOn && (GET_MODEL_PORTA(params) == 2) && !wasIdle;
    if (params.portamentoLegato) runGlide = runGlide && isLegato;

    adsr.setAttackRaw(params.attack);
    adsr.setDecayRaw(params.decay);
    adsr.setSustain(std::max(params.sustain, 0.0001f));
    adsr.setReleaseRaw(params.release);

    float adsrVar     = params.adsrVariance;
    float voiceOffset = (static_cast<float>(voiceIndex) - 2.5f) / 2.5f;
    adsr.setTimeScale(1.0f + adsrVar * voiceOffset);

    stealPending = false;

    if (!isLegato)
    {
        adsr.reset();
        adsr.noteOn();
        dco.reset();
        if (wasIdle)
        {
            filter.reset();
            hpf.reset();
        }
    }

    if (!runGlide) currentFrequency = targetFrequency;
    dco.setFrequency(currentFrequency);
    smoothedGate.setTargetValue(1.0f);
}

void Voice::onNoteOff(float)
{
    noteOff();
}

void Voice::onReset()
{
    filter.reset();
    forceStop();
}

void Voice::forceStop()
{
    adsr.reset();
    currentNote      = -1;
    note_            = -1;
    isActive_        = false;
    lastOutputLevel  = 0.0f;
    currentFrequency = targetFrequency;
    smoothedGate.setCurrentAndTargetValue(0.0f);
}

void Voice::noteOff()
{
    isGateOn = false;
    adsr.noteOff();
    smoothedGate.setTargetValue(0.0f);
    stealPending = false;
}

void Voice::prepareForStealing()
{
    adsr.setRelease(0.003f);
    adsr.noteOff();
    smoothedGate.setTargetValue(0.0f);
    stealPending = true;
}

void Voice::setBender(float v)
{
    params.benderValue = v;
}
void Voice::setPortamentoEnabled(bool b)
{
    params.portamentoOn = b;
}
void Voice::setPortamentoTime(float v)
{
    params.portamentoTime = v;
}
void Voice::setPortamentoLegato(bool b)
{
    params.portamentoLegato = b;
}

void Voice::setVoiceIndex(int i)
{
    voiceIndex = i;
    initVoiceVariance();
}

void Voice::initVoiceVariance()
{
    uint32_t seed = static_cast<uint32_t>(voiceIndex) * 2654435761u + 0x46756E6Bu;
    auto rng      = [&seed]() -> float {
        seed = seed * 196314165u + 907633515u;
        return static_cast<float>(seed) / static_cast<float>(0xFFFFFFFF) * 2.0f - 1.0f;
    };
    rng(); // skip uFrq
    rng(); // skip uWidth
    rng(); // skip uGain
    mStaticOffsetUnit = rng() + rng() + rng();
    for (int i = 0; i < 3; ++i)
    {
        mWalkPhase[i] = (rng() + 1.0f) * JunoPure::kPiF;
    }
}
