#include "JunoEngine.h"
#include "../Synth/JunoDcoLfoDepth.h"
#include "ArpModelGate.h"
#include "CalibrationSettings.h"
#include "JunoConstants.h"

using namespace JunoConstants;

JunoEngine::JunoEngine()
    : chorusNoiseGen(6789),
      masterNoiseGen(9876)
{
    for (auto& d : dcBlocker)
        d.setHighPass(44100.0, 10.0);
}

void JunoEngine::prepare(double sr, int maxBlockSize)
{
    sampleRate = sr;

    voiceManager.prepare(sr, maxBlockSize);
    arpeggiator.SetSampleRate((float)sr);
    arpeggiator.Reset();

    chorus.prepare(sr, maxBlockSize);

    for (auto& d : dcBlocker)
        d.reset();

#if defined(ABD_EMBEDDED_STATIC)
    std::fill(lfoBuffer.begin(), lfoBuffer.end(), 0.0f);
#else
    lfoBuffer.assign(static_cast<size_t>(std::max(1, maxBlockSize) + 128), 0.0f);
#endif

    smoothedSagGain.reset(sr, 0.02);
    smoothedSagGain.setCurrentAndTargetValue(1.0f);

    masterLFO.prepare(sr, maxBlockSize);
    wasAnyNoteHeld     = false;
    lfoTimeAccumulator = 0;

    dryNoise.Init((float)sr);
    dryNoise.mPinkEnabled = true;
    dryNoise.SetHighShelf(500.0f, -16.0f, (float)sr);
    dryRipple.SetMainsHz(60.0f, (float)sr);
    dryRipple.SetAmplitudes(1.8e-5f, 8.9e-6f, 6.3e-6f);

#if ABDJUNIO601_FX_PROFILE >= 1
    if (isSuperSix())
        tapeEcho.prepare(sr, 2, 512);
#endif
}

void JunoEngine::reset()
{
    voiceManager.resetAllVoices();
    chorus.reset();
    performanceState.noteOffFifo.reset();
    performanceState.noteOffBuffer.fill(0);
    for (auto& d : dcBlocker)
        d.reset();
    smoothedSagGain.setCurrentAndTargetValue(1.0f);
    powerOnDelaySamples       = 0;
    wasAnyNoteHeld            = false;
    noteStartedSinceLastBlock = false;
    globalDriftAudible        = 0.0f;
    thermalCounter            = 0;
    thermalTarget             = 0.0f;
    lfoTimeAccumulator        = 0;
    chorusLfoPhaseI           = 0.0f;
    chorusLfoPhaseII          = 0.0f;
    arpEnabledCache           = false;
}

void JunoEngine::panic()
{
    voiceManager.resetAllVoices();
    chorus.reset();
    performanceState.noteOffFifo.reset();
    performanceState.noteOffBuffer.fill(0);
}

void JunoEngine::setCalibrationSettings(CalibrationSettings* cal)
{
    masterLFO.setCalibrationSettings(cal);
    voiceManager.setCalibrationSettings(cal);

    // El coro lee chorusFilterCutoff dentro de prepare(), y la calibracion llega
    // despues (prepareToPlay corre antes de cargarla). Se re-aplica aqui, que es
    // hilo de mensajes y puede reasignar las lineas de retardo sin glitches.
    if (cal != nullptr)
        chorus.setFilterCutoff(cal->getValue("chorusFilterCutoff"));
}

void JunoEngine::setLfoCalibration(CalibrationSettings* cal)
{
    setCalibrationSettings(cal);
}

void JunoEngine::setTargetModel(int model)
{
    targetModel = model;
}

void JunoEngine::setHostInfo(double bpm, bool playing, double ppqPosition)
{
    hostBPM     = bpm;
    hostPlaying = playing;
    hostBeatPos = ppqPosition;
}

void JunoEngine::setPortamentoEnabled(bool enabled)
{
    voiceManager.setPortamentoEnabled(enabled);
}

void JunoEngine::setPortamentoTime(float time)
{
    voiceManager.setPortamentoTime(time);
}

void JunoEngine::setPortamentoLegato(bool legato)
{
    voiceManager.setPortamentoLegato(legato);
}

void JunoEngine::setBenderAmount(float amount)
{
    voiceManager.setBenderAmount(amount);
}

void JunoEngine::triggerLfo()
{
}

void JunoEngine::noteOn(int channel, int midiNote, float velocity)
{
    performanceState.handleNoteOn(midiNote);

    if (arpEnabledCache)
    {
        arpeggiator.NoteOn(midiNote);
    }
    else
    {
        startVoice(channel, midiNote, velocity);
    }
}

void JunoEngine::startVoice(int channel, int midiNote, float velocity)
{
    // Marca la tecla para que MAN rearme la fase del LFO en el siguiente bloque,
    // aunque ya hubiera notas sonando: no hay flanco de gate que lo delate.
    noteStartedSinceLastBlock = true;
    voiceManager.noteOn(channel, midiNote, velocity);
}

void JunoEngine::noteOff(int channel, int midiNote, float velocity)
{
    (void)channel;
    (void)velocity;
    if (arpEnabledCache)
    {
        arpeggiator.NoteOff(midiNote);
    }
    else
    {
        performanceState.handleNoteOff(midiNote, voiceManager);
    }
}

void JunoEngine::handleSustain(int value, bool inverted)
{
    if (inverted) value = 127 - value;
    performanceState.handleSustain(value);
}

void JunoEngine::flushSustain()
{
    performanceState.flushSustain(voiceManager);
}

float JunoEngine::getTotalEnvelopeLevel() const
{
    return voiceManager.getTotalEnvelopeLevel();
}

float JunoEngine::getChorusLfoPhase(int mode) const
{
    return (mode == 1) ? chorusLfoPhaseI : chorusLfoPhaseII;
}

bool JunoEngine::isAnyNoteHeld() const
{
    return voiceManager.isAnyNoteHeld();
}

void JunoEngine::setTapeEchoCalibration(const TapeEchoCal& cal)
{
    tapeEchoCal = cal;
}

void JunoEngine::updateThermalDrift(SynthParams& params)
{
    if (++thermalCounter > params.thermalInertia)
    {
        thermalCounter = 0;
        thermalTarget  = (chorusNoiseGen.nextFloat() * 2.0f - 1.0f) * params.thermalIntensity;
    }
    globalDriftAudible += (thermalTarget - globalDriftAudible) * params.thermalMigration;
    params.thermalDrift = globalDriftAudible;
}

void JunoEngine::updateArpFromParams(const SynthParams& params)
{
    // El 106 no tiene arpegiador: se mira el modelo de destino ademas del
    // parametro (G3). Un preset con modelArp 1 no lo resucita en un 106.
    arpEnabledCache         = params.arpEnabled && abd::model::arpAllowed(targetModel, params.modelArp);
    arpeggiator.mEnabled    = arpEnabledCache;
    arpeggiator.mMode       = params.arpMode;
    arpeggiator.mRange      = params.arpRange;
    arpeggiator.mRate       = JunoArpeggiator::arpRate(params.arpRate);
    arpeggiator.mSyncToHost = params.arpSync;
    arpeggiator.SetHold(params.arpHold);
    if (params.arpSync)
    {
        arpeggiator.mHostPlaying = hostPlaying;
        arpeggiator.mHostBPM     = hostBPM;
        arpeggiator.mHostBeatPos = hostBeatPos;
        arpeggiator.mDivision    = params.arpDivision;
    }
}

void JunoEngine::processArpeggiator(int numSamples)
{
    arpeggiator.Process(numSamples, [this](int note, int) { startVoice(0, note, 0.8f); }, [this](int note, int) { voiceManager.noteOff(0, note, 0.0f); });
}

void JunoEngine::process(SynthParams& params, abd::synth::AudioBlockView buffer, int numSamples,
                         bool lfoTriggerPulse, abd::synth::LfoTriggerMode lfoMode)
{
    if (numSamples <= 0)
        return;

    updateThermalDrift(params);

    voiceManager.updateParams(params);
    performanceState.setMode(static_cast<int>(params.sustainMode));

    voiceManager.setPortamentoEnabled(params.portamentoOn);
    voiceManager.setPortamentoTime(params.portamentoTime);
    voiceManager.setPortamentoLegato(params.portamentoLegato);
    voiceManager.setBenderAmount(params.benderValue);

    updateArpFromParams(params);
    processArpeggiator(numSamples);

    renderAudio(params, buffer, numSamples, lfoTriggerPulse, lfoMode);
    applyChorus(params, buffer, numSamples);
    // El siseo va ANTES del volumen maestro: en el hardware sale del mismo
    // amplificador de salida, asi que tiene que escalar con el y pasar por el
    // saturador. Antes se sumaba despues de todo y no lo hacia.
    applyNoiseFloor(params, buffer, numSamples);
    processMasterEffects(params, buffer, numSamples);
    applyTapeEcho(params, buffer, numSamples);
}
