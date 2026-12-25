#include "../Synth/JunoDcoLfoDepth.h"
#include "CalibrationSettings.h"
#include "JunoConstants.h"
#include "JunoEngine.h"

using namespace JunoConstants;

void JunoEngine::renderAudio(SynthParams& params, abd::synth::AudioBlockView buffer, int numSamples,
                             bool lfoTriggerPulse, abd::synth::LfoTriggerMode lfoMode)
{
    using namespace JunoConstants;
    const double sr = sampleRate;

    bool anyHeld = voiceManager.isAnyNoteHeld();

    // Una tecla nueva se consume en este bloque: en MAN rearma la fase del LFO
    // aunque ya hubiera notas sonando (no hay flanco de gate que lo delate).
    const bool keyStarted     = noteStartedSinceLastBlock;
    noteStartedSinceLastBlock = false;

    // Profundidad LFO -> DCO derivada del deslizador UNA sola vez, por modelo
    // (ABDShared/JunoDcoLfoDepth.h). Se hace aqui y no en el processor para que
    // cualquier llamador del motor (plugin, tests offline) vea lo mismo.
    params.dcoLfoPitchDepth = abd::synth::junoDcoLfoDepthSemitones(GET_MODEL_DCO(params),
                                                                   params.lfoToDCO,
                                                                   params.dcoLfoMaxSemitones,
                                                                   params.dcoLfoShuntK);

    // Un solo LFO para todo el motor (Sprint 18, Fase C): el 106 con su tabla ROM
    // de firmware y el 6/60 con el perfil analogo compartido (ABDShared).
    masterLFO.setModel(GET_MODEL_DCO(params));
    // Modo y pulsador, separados: `lfoMode` es el estado sostenido del switch
    // AUTO/MAN del 6/60; el pulso es el boton del 106 o una tecla nueva en MAN.
    masterLFO.setTriggerMode(lfoMode);

    masterLFO.setDepth(1.0f);
    masterLFO.setDelayMax(params.lfoDelayMax);
    masterLFO.setDelay(params.lfoDelay * params.lfoDelayMax);

    // --- Capacidades LFO Modernizadas (SuperSix / ABDShared) ---
    masterLFO.setTempoSync(params.lfoTempoSync > 0.5f);
    if (params.lfoTempoSync > 0.5f)
    {
        int divIdx = std::clamp(static_cast<int>(params.lfoSyncDivision + 0.5f), 0,
                                static_cast<int>(abd::synth::LfoAnalog::SyncDivision::Count) - 1);
        masterLFO.setSyncDivision(static_cast<abd::synth::LfoAnalog::SyncDivision>(divIdx));
        masterLFO.setBpm(hostBPM);
        if (masterLFO.getKeySyncMode() == abd::synth::LfoAnalog::KeySyncMode::Beat)
            masterLFO.syncToSongPosition(hostBeatPos);
    }
    int keySyncIdx = std::clamp(static_cast<int>(params.lfoKeySyncMode + 0.5f), 0, 2);
    masterLFO.setKeySyncMode(static_cast<abd::synth::LfoAnalog::KeySyncMode>(keySyncIdx));

    int shapeIdx = std::clamp(static_cast<int>(params.lfoWaveform + 0.5f), 0, 7);
    masterLFO.setWaveform(static_cast<abd::synth::LfoAnalog::Shape>(shapeIdx));

    masterLFO.setBipolar(params.lfoBipolar > 0.5f);

    masterLFO.updateGateState(anyHeld, lfoTriggerPulse || keyStarted);

    float tickRateMs                     = params.lfoTickRateMs;
    abd::synth::PhaseReal tickRateHz     = abd::synth::PhaseReal(1000) / static_cast<abd::synth::PhaseReal>(tickRateMs);
    abd::synth::PhaseReal samplesPerTick = static_cast<abd::synth::PhaseReal>(sr) / tickRateHz;

    const int lfoCount = std::min(numSamples, static_cast<int>(lfoBuffer.size()));
    for (int i = 0; i < lfoCount; ++i)
    {
        lfoTimeAccumulator += abd::synth::PhaseReal(1);
        if (lfoTimeAccumulator >= samplesPerTick)
        {
            lfoTimeAccumulator -= samplesPerTick;
            masterLFO.tick106();
        }

        float lfoVal = masterLFO.process(params.lfoRate);

        float res = params.lfoResolution;
        if (res > 1.0f)
        {
            lfoVal = std::round(lfoVal * res) / res;
        }

        lfoBuffer[static_cast<size_t>(i)] = lfoVal;
    }

    voiceManager.renderNextBlock(buffer, 0, numSamples, lfoBuffer.data(), lfoCount);
}

void JunoEngine::applyChorus(const SynthParams& params, abd::synth::AudioBlockView buffer, int /*numSamples*/)
{
    // J6, J60 y J106 tienen chorus hardware: el modelo no lo desactiva.
    // (Off se gestiona con el propio modo, mas abajo).
    (void)GET_MODEL_CHORUS(params);

    int activeMode       = (params.chorusCycleMode >= 0) ? params.chorusCycleMode : params.chorusMode;
    ChorusBBD::Mode mode = static_cast<ChorusBBD::Mode>(activeMode);

    chorus.setMode(mode);
    chorus.setHissLevel(params.chorusHissLvl);
    chorus.setHissMultiplier(params.chorusHiss);
    chorus.setHissColor(params.chorusHissColor);

    if (mode == ChorusBBD::Mode::Off)
        return;

    chorus.setCalibrationParams(params.chorusDelayI,
                                params.chorusDelayII,
                                params.chorusGainDry,
                                params.chorusGainWet,
                                params.chorusModDepth,
                                params.chorusSatBoost,
                                params.chorusFilterCutoff,
                                params.chorusBothRate);

    // I y II leen `lfoRate`. En I+II `process()` usa `calBothRate`, que ya entro
    // por setCalibrationParams: pasarle aqui la tasa no cambiaria nada.
    chorus.setRate((mode == ChorusBBD::Mode::ChorusII) ? params.chorusLfoRateII
                                                       : params.chorusLfoRate);
    chorus.setDepth(1.0f);
    chorus.setMix(params.chorusMix);

    chorus.process(buffer);
}

void JunoEngine::processMasterEffects(SynthParams& params, abd::synth::AudioBlockView buffer, int numSamples)
{
    const int nSamples = std::min(numSamples, buffer.getNumSamples());
    float masterVol    = params.masterVolume * params.masterOutputGain;
    float envSum       = voiceManager.getTotalEnvelopeLevel();
    float finalSag     = 1.0f - (envSum * params.vcaSagAmt);
    finalSag           = std::clamp(finalSag, 0.7f, 1.0f);
    smoothedSagGain.setTargetValue(finalSag);

    const float sagGain = smoothedSagGain.getNextValue() * masterVol;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        if (float* p = buffer.getWritePointer(ch))
        {
            for (int i = 0; i < nSamples; ++i)
                p[i] *= sagGain;
        }
    }

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        float* d = buffer.getWritePointer(ch);
        if (params.lowCpuMode)
        {
            for (int i = 0; i < nSamples; ++i)
            {
                float x = std::clamp(d[i] * 1.1f, -1.5f, 1.5f);
                d[i]    = x - (x * x * x) * 0.333333f;
            }
        }
        else
        {
            for (int i = 0; i < nSamples; ++i)
            {
                d[i] = std::tanh(d[i] * 1.1f);
            }
        }
    }

    if (buffer.getNumChannels() > 1)
    {
        float* l    = buffer.getWritePointer(0);
        float* r    = buffer.getWritePointer(1);
        float bleed = params.stereoBleed;
        for (int i = 0; i < nSamples; ++i)
        {
            float vL = l[i], vR = r[i];
            l[i] = vL + vR * bleed;
            r[i] = vR + vL * bleed;
        }
    }

    if (powerOnDelaySamples < (int)(0.080f * sampleRate))
    {
        if (powerOnDelaySamples == 0)
        {
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.addSample(ch, 0, 4.0f);
        }
        powerOnDelaySamples += nSamples;
    }

    const int dcCh = std::min(buffer.getNumChannels(), 2);
    for (int ch = 0; ch < dcCh; ++ch)
    {
        float* d = buffer.getWritePointer(ch);
        if (!d) continue;
        dcBlocker[static_cast<size_t>(ch)].processBlock(d, nSamples);
    }
}

void JunoEngine::applyTapeEcho(SynthParams& params, abd::synth::AudioBlockView buffer, int /*numSamples*/)
{
#if ABDJUNIO601_FX_PROFILE >= 1
    if (!isSuperSix())
        return;

    if (params.delayEnabled)
    {
        tapeEcho.setEnabled(true);
        tapeEcho.setDelaySetting(params.delaySetting);
        tapeEcho.setRepeatRate(params.delayRepeatRate);
        tapeEcho.setIntensity(params.delayIntensity);
        tapeEcho.setBass(params.delayBass);
        tapeEcho.setTreble(params.delayTreble);
        tapeEcho.setReverbVol(params.delayReverbVol);
        tapeEcho.setEchoVol(params.delayEchoVol);
        tapeEcho.setEchoCancel(params.delayEchoCancel);
        tapeEcho.setSyncEnabled(params.delaySyncEnabled);
        tapeEcho.setSyncDivision(params.delaySyncDivision);

        if (params.delaySyncEnabled)
        {
            tapeEcho.setHostBPM(hostBPM);
        }

        tapeEcho.setInputLevel(tapeEchoCal.delayInputLevel);
        tapeEcho.setWetDry(tapeEchoCal.delayWetDry);
        tapeEcho.setReverbType(params.delayReverbType);
        tapeEcho.setWowFlutter(params.delayWowFlutter);
        tapeEcho.setReverbDecay(params.delayReverbDecay);
        tapeEcho.setEchoIsolator(params.delayEchoIsolator);

        tapeEcho.setWowRate(tapeEchoCal.delayWowRate);
        tapeEcho.setFlutterRate(tapeEchoCal.delayFlutterRate);
        tapeEcho.setTapeScrapeRate(tapeEchoCal.delayTapeScrapeRate);
        tapeEcho.setWowAmp(tapeEchoCal.delayWowAmp);
        tapeEcho.setFlutterAmp(tapeEchoCal.delayFlutterAmp);
        tapeEcho.setTapeScrapeAmp(tapeEchoCal.delayTapeScrapeAmp);
        tapeEcho.setWowFlutterScale(tapeEchoCal.delayWowFlutterScale);
        tapeEcho.setSaturationInputGain(tapeEchoCal.delaySaturationInputGain);
        tapeEcho.setHead2Ratio(tapeEchoCal.delayHead2Ratio);
        tapeEcho.setHead3Ratio(tapeEchoCal.delayHead3Ratio);
        tapeEcho.setBassFreq(tapeEchoCal.delayBassFreq);
        tapeEcho.setTrebleFreq(tapeEchoCal.delayTrebleFreq);
        tapeEcho.setFeedbackLpfBase(tapeEchoCal.delayFeedbackLpfBase);
        tapeEcho.setFeedbackLpfRange(tapeEchoCal.delayFeedbackLpfRange);
        tapeEcho.setSpringGain(tapeEchoCal.delaySpringGain);
        tapeEcho.setSpringReflectionScale(tapeEchoCal.delaySpringReflectionScale);
        tapeEcho.setSchroederLpf(tapeEchoCal.delaySchroederLpf);
        tapeEcho.setSchroederGain(tapeEchoCal.delaySchroederGain);
        tapeEcho.setSchroederSatDrive(tapeEchoCal.delaySchroederSatDrive);

        tapeEcho.process(buffer);
    }
    else
    {
        tapeEcho.setEnabled(false);
    }
#else
    (void)params;
    (void)buffer;
#endif
}

void JunoEngine::applyNoiseFloor(const SynthParams& params, abd::synth::AudioBlockView buffer, int numSamples)
{
    float dbScale     = std::pow(10.0f, (params.masterNoise + 80.0f) / 20.0f);
    float dryNoiseVol = 0.0015f * params.noiseFloorMul * dbScale;
    float rippleVol   = params.mainsRippleMul;

    for (int i = 0; i < numSamples; ++i)
    {
        float n = dryNoise.Process() * dryNoiseVol;
        n += dryRipple.Process() * rippleVol;

        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        {
            buffer.getWritePointer(ch)[i] += n;
        }
    }
}
