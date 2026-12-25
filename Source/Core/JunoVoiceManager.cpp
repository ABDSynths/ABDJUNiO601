#include "JunoVoiceManager.h"

namespace ABD
{
JunoVoiceManager::JunoVoiceManager()
{
    currentActiveVoices.store(std::min(8, MAX_VOICES));
    polyMode = 1;
    for (auto& ts : voiceTimestamps) ts.store(0);
}

void JunoVoiceManager::prepare(double sampleRate, int maxBlockSize)
{
    allocator.prepare(sampleRate, maxBlockSize);
    auto& voices = allocator.getVoices();
    for (int i = 0; i < MAX_VOICES; ++i)
    {
        voices[i].setVoiceIndex(i); // [Fidelidad] Assign physical index for Unison Detune
    }
}

void JunoVoiceManager::updateParams(const SynthParams& params)
{
    int requestedVoices = params.numVoices;

    // [Modern] Logic: If 6+ voices, ensure even count for balanced stereo spread
    if (requestedVoices >= 6 && (requestedVoices % 2 != 0))
    {
        requestedVoices--;
    }

    currentActiveVoices.store(std::clamp(requestedVoices, 1, (int)MAX_VOICES));
    currentModelPoly.store(GET_MODEL_POLY(params));

    // Resolve poly mode and portamento based on model routing
    int resolvedPolyMode      = params.polyMode;
    bool resolvedPortamentoOn = params.portamentoOn;
    setPolyMode(resolvedPolyMode);

    // Make a copy of params to modify and propagate to voices
    SynthParams resolvedParams  = params;
    resolvedParams.polyMode     = resolvedPolyMode;
    resolvedParams.portamentoOn = resolvedPortamentoOn;

    auto& voices = allocator.getVoices();
    for (auto& voice : voices)
    {
        voice.updateParams(resolvedParams);
    }
}

void JunoVoiceManager::forceUpdate()
{
    auto& voices = allocator.getVoices();
    for (auto& voice : voices)
    {
        voice.forceUpdate();
    }
}

void JunoVoiceManager::renderNextBlock(abd::synth::AudioBlockView buffer, int startSample, int numSamples, const float* lfoData, int lfoSize)
{
    std::lock_guard<std::mutex> sl(lock);
    auto& voices = allocator.getVoices();
    int solo     = soloVoice.load();

    // [Fidelity Build 105] Polyphonic Headroom Compensation
    // [Fidelity] Polyphonic headroom calibration.
    // 0.42f provides a safe margin (~ -7.5dB) for heavy bass and resonance.
    const float polyHeadroomGain = 0.42f;

    bool anyActive = false;
    for (int i = 0; i < currentActiveVoices; ++i)
    {
        if (voices[i].isActive())
        {
            // [Service Mode] Skip voice if soloing a different one
            if (solo >= 0 && solo != i) continue;

            float neighborOut = voices[(i + 1) % currentActiveVoices].lastActiveOutputLevel();

            // Set dynamic state for agnostic render
            voices[i].setLfoBuffer(lfoData, lfoSize);
            voices[i].setCrosstalk(neighborOut);
            voices[i].setUnisonCount(currentActiveVoices.load());

            // Render with headroom scaling
            voices[i].renderNextBlock(buffer, startSample, numSamples);
            anyActive = true;
        }
    }
    if (anyActive)
    {
        buffer.applyGainRamp(startSample, numSamples, polyHeadroomGain, polyHeadroomGain);
    }
}

void JunoVoiceManager::setPolyMode(int mode)
{
    if (polyMode != mode)
    {
        polyMode = mode;
        resetAllVoices(); // [Fidelidad] Limpiar todo al cambiar modo
    }
}

void JunoVoiceManager::noteOn(int /*midiChannel*/, int midiNote, float velocity)
{
    std::lock_guard<std::mutex> sl(lock);
    currentTimestamp++;
    auto& voices = allocator.getVoices();

    // UNISON (Mode 3): Trigger all voices within the limit
    if (polyMode == 3)
    {
        bool isLegatoTransition = isAnyNoteHeld();
        for (int i = 0; i < currentActiveVoices; ++i)
        {
            voices[i].noteOn(midiNote, velocity, isLegatoTransition, currentActiveVoices);
            voiceTimestamps[i].store(currentTimestamp.load());
        }
        lastAllocatedVoiceIndex.store(0);
        return;
    }

    // POLY (Mode 1 & 2): Allocation logic for single voice
    // 1. Buscar si la nota ya está sonando para hacer Retrigger
    for (int i = 0; i < currentActiveVoices; ++i)
    {
        if (voices[i].isActive() && voices[i].getCurrentNote() == midiNote)
        {
            voices[i].noteOn(midiNote, velocity, false, 1);
            voiceTimestamps[i].store(currentTimestamp.load());
            lastAllocatedVoiceIndex.store(i);
            return;
        }
    }

    // 2. Buscar una voz libre
    int voiceIndex = findFreeVoiceIndex();

    // 3. Si no hay libres, robar la más antigua (comportamiento fiel a ROM 8049 / 7811)
    if (voiceIndex == -1)
    {
        voiceIndex = findVoiceToSteal();
        if (voiceIndex != -1)
        {
            voices[voiceIndex].prepareForStealing();
            if (polyMode == 1 && currentActiveVoices > 0)
            {
                nextPoly1Index = (nextPoly1Index + 1) % currentActiveVoices;
            }
        }
    }

    if (voiceIndex != -1)
    {
        bool isLegato = (polyMode == 2) && isAnyNoteHeld();
        voices[voiceIndex].noteOn(midiNote, velocity, isLegato, 1);
        voiceTimestamps[voiceIndex].store(currentTimestamp.load());
        lastAllocatedVoiceIndex.store(voiceIndex);
    }
}

void JunoVoiceManager::noteOff(int /*midiChannel*/, int midiNote, float /*velocity*/)
{
    std::lock_guard<std::mutex> sl(lock);
    auto& voices = allocator.getVoices();

    if (polyMode == 3)
    { // UNISON
        for (int i = 0; i < currentActiveVoices; ++i)
        {
            if (voices[i].getCurrentNote() == midiNote) voices[i].noteOff();
        }
        return;
    }

    for (int i = 0; i < currentActiveVoices; ++i)
    {
        if (voices[i].isActive() && voices[i].getCurrentNote() == midiNote)
        {
            voices[i].noteOff();
        }
    }
}

} // namespace ABD
