#include "../Core/CalibrationSettings.h"
#include "../Core/JunoConstants.h"
#include "../Core/SynthParams.h"
#include "J106VCATable.h"
#include "JunoVoice.h"
#include <algorithm>
#include <cmath>

using namespace JunoConstants;

static inline float getVCAMappedGain(float envVal, int curveType, const CalibrationSettings* cal)
{
    if (curveType == 2)
    {
        return envVal;
    }

    float idx  = envVal * 255.f;
    int i0     = static_cast<int>(idx);
    i0         = std::clamp(i0, 0, 254);
    float frac = idx - i0;

    if (curveType == 1)
    {
        return kr106::kVCATable[(size_t)i0] + frac * (kr106::kVCATable[(size_t)i0 + 1] - kr106::kVCATable[(size_t)i0]);
    }

    // curveType == 0 (Default HW)
    if (cal != nullptr)
    {
        return cal->getVcaGain(i0) + frac * (cal->getVcaGain(i0 + 1) - cal->getVcaGain(i0));
    }
    return kr106::kVCATableHW[(size_t)i0] + frac * (kr106::kVCATableHW[(size_t)i0 + 1] - kr106::kVCATableHW[(size_t)i0]);
}

void Voice::renderNextBlock(abd::synth::AudioBlockView buffer, int startSample, int numSamples)
{
    if (!lfoBufferPtr) return;
    renderNextBlock(buffer, startSample, numSamples, lfoBufferPtr, lfoBufferSize, currentNeighborCrosstalk, currentUnisonCount);
}

void Voice::renderNextBlock(abd::synth::AudioBlockView buffer, int startSample, int numSamples,
                            const float* lfoData, int lfoSize, float neighborCrosstalk, int numVoicesInUnison)
{
    if (!(adsr.isActive() || lastOutputLevel > 0.0001f))
    {
        isActive_ = false;
        return;
    }
    isActive_ = true;
    if (numSamples > static_cast<int>(tempBuffer.size()))
        numSamples = static_cast<int>(tempBuffer.size());
    if (numSamples <= 0)
        return;

    updateHPF(params.hpfCyclePos);
    float bendedFrequency = updatePitch(numSamples);
    dco.setFrequency(bendedFrequency);

    float* voiceData = tempBuffer.data();
    renderVoiceCycles(voiceData, numSamples, lfoData, lfoSize, neighborCrosstalk);
    processFinalOutput(buffer, startSample, numSamples, voiceData, numVoicesInUnison);
}

float Voice::updatePitch(int numSamples)
{
    float targetPitch  = 12.0f * std::log2(targetFrequency / 440.0f);
    float currentPitch = 12.0f * std::log2(currentFrequency / 440.0f);

    if (params.portamentoOn && (GET_MODEL_PORTA(params) == 2) && std::abs(currentFrequency - targetFrequency) > 0.1f)
    {
        float t     = params.portamentoTime; // 0..1 slider
        float i_idx = t * 127.0f;
        float coeff = 0.0f;
        if (i_idx > 0.0f)
        {
            if (i_idx <= 25.0f)
            {
                coeff = 255.0f - 8.0f * (i_idx - 1.0f);
            }
            else if (i_idx <= 47.0f)
            {
                coeff = 63.0f - 2.0f * (i_idx - 25.0f);
            }
            else
            {
                coeff = std::round(18.0f * std::pow(0.9625f, i_idx - 48.0f));
            }
        }

        float tickRate   = 1000.0f / std::max(0.5f, params.adsrMcuRate);
        float semiPerSec = coeff * tickRate / 256.0f;
        float glideStep  = (semiPerSec / (float)sr) * numSamples;

        float diff = targetPitch - currentPitch;
        if (glideStep > 0.0f && std::abs(diff) > glideStep)
        {
            currentPitch += (diff > 0.0f) ? glideStep : -glideStep;
            currentFrequency = 440.0f * std::pow(2.0f, currentPitch / 12.0f);
        }
        else
        {
            currentFrequency = targetFrequency;
        }
    }
    else
    {
        currentFrequency = targetFrequency;
    }

    // Update drift walk LFOs
    float dtSeconds                = (float)numSamples / (float)sr;
    constexpr float kWalkRateHz[3] = {0.07f, 0.13f, 0.31f};
    float walkSum                  = 0.0f;
    for (int i = 0; i < 3; ++i)
    {
        mWalkPhase[i] += JunoPure::kTwoPiF * kWalkRateHz[i] * dtSeconds;
        if (mWalkPhase[i] > JunoPure::kTwoPiF)
        {
            mWalkPhase[i] -= JunoPure::kTwoPiF;
        }
        walkSum += std::sin(mWalkPhase[i]);
    }

    // Scale LFOs to driftWalkIntensity cents (driftAmt is global thermalDrift * intensity)
    float driftAmt = params.thermalDrift * 0.01f * params.thermalIntensity;
    mWalkValue     = (walkSum / 3.0f) * driftAmt * params.driftWalkIntensity;

    float staticCents     = mStaticOffsetUnit * driftAmt * 12.0f; // static spread is ±12 cents at max
    float totalDriftCents = staticCents + mWalkValue;

    float bendedFrequency = currentFrequency * std::pow(2.0f, (params.tune + params.masterPitchCents) / 1200.0f);
    if (params.a4Reference != 440.0f) bendedFrequency *= (params.a4Reference / 440.0f);

    if (params.benderValue != 0.0f && params.benderToDCO > 0.0f)
    {
        bendedFrequency *= std::pow(2.0f, params.benderValue * (params.benderToDCO * (float)params.benderRange / 12.0f));
    }

    float driftFactor   = 1.0f - (params.polyMode == 3 ? params.unisonDetune : 0.0f);
    float thermalAmount = totalDriftCents * driftFactor;
    bendedFrequency *= std::pow(2.0f, thermalAmount / 1200.0f); // bendedFrequency is scaled by cents
    return bendedFrequency;
}

void Voice::renderVoiceCycles(float* voiceData, int numSamples, const float* lfoData, int lfoSize, float neighborCrosstalk)
{
    const bool hasLfoBuffer = (lfoData != nullptr && lfoSize >= numSamples);
    const float bleedLin    = std::pow(10.0f, params.vcaBleed / 20.0f);

    float tickRateMs  = std::max(0.5f, params.adsrMcuRate);
    double tickRateHz = 1000.0 / (double)tickRateMs;
    float tickStep    = (float)(tickRateHz / sr);

    for (int i = 0; i < numSamples; ++i)
    {
        // [Fidelity] Staggered CV Update logic
        mFwTickAccum += tickStep;
        if (mFwTickAccum >= 1.0f)
        {
            mFwTickAccum -= 1.0f;
            mVcfDacUpdated = false;
            mVcaDacUpdated = false;
        }

        if (!mVcfDacUpdated && mFwTickAccum >= mVcfPhase)
        {
            mVcfDacNext    = mVcfDacPending;
            mVcfDacUpdated = true;
            smoothedCutoff.setTargetValue(mVcfDacNext);
        }

        if (!mVcaDacUpdated && mFwTickAccum >= mVcaPhase)
        {
            mVcaDacNext    = mVcaDacPending;
            mVcaDacUpdated = true;
            smoothedVCALevel.setTargetValue(mVcaDacNext);
        }

        float envVal = adsr.getNextSample();

        // Un solo LFO para todo el motor (Sprint 18, Fase C): JunoEngine lo genera
        // una vez por bloque y se reparte a las voces. Antes cada voz corria su
        // copia con un acumulador `static`, o sea compartido por las seis: las
        // voces iban desfasadas entre si y el delay se rearmaba por nota.
        float voiceLfoValue = hasLfoBuffer ? lfoData[i] : 0.0f;

        // [Fidelity Build 101] Scaled Mixer with Sub & Noise multipliers
        dco.setSubLevel(params.subOscLevel * params.subGainScale);
        float dcoSample = dco.getNextSample(voiceLfoValue, envVal);

        float rippleNoise = (noiseGen.nextFloat() - 0.5f) * params.vcaRippleDepth * envVal;

        // [Fidelity Build 101] Oscillators + Bleed + Crosstalk
        float signal = dcoSample + (bleedLin * 0.1f) + neighborCrosstalk * params.vcaCrosstalk + rippleNoise;

        // HPF: hardware-accurate (pos 0=BassBoost, 1=Flat, 2=236Hz, 3=754Hz)
        signal = hpf.process(signal);

        // El VCF ya multiplica por envVal: pasarlo tambien aqui hacia env^2 y
        // el recorrido util del ENV se agotaba a la mitad.
        float envMod     = params.envAmount * params.vcfEnvRange;
        bool envInverted = (params.vcfPolarity == 1);
        float lfoVCF     = params.lfoToVCF * params.vcfLfoDepth;

        float activeCutoff = smoothedCutoff.getNextValue();
        signal             = filter.processSample(signal, activeCutoff, params.resonance,
                                                  envMod, envVal, envInverted,
                                                  lfoVCF, voiceLfoValue,
                                                  params.kybdTracking, currentFrequency,
                                                  params.benderValue, params.benderToVCF,
                                                  params.vcfSelfOscThreshold,
                                                  params.vcfSaturation, params.vcfSelfOscInt,
                                                  params.vcfWidth * mVcfWidthTrim, mVcfFrqTrim, calibrationPtr);

        JunoPure::snapToZero(signal);

        // Update VCA CV slew (runs at audio rate)
        float vcaRaw       = (params.vcaMode == 1) ? (isGateOn ? 1.0f : 0.0f) : envVal;
        float vcaSlewCoeff = 1.0f - std::exp(-1.0f / (params.vcaSlewMs * 0.001f * (float)sr));
        mVcaSlew += vcaSlewCoeff * (vcaRaw - mVcaSlew);

        // VCA Mode branching: exponential mapping of slewed CV
        float vcaLevelNorm = std::max(smoothedVCALevel.getNextValue(), 0.0001f);
        float mappedVca    = getVCAMappedGain(mVcaSlew, static_cast<int>(params.vcaCurveType), calibrationPtr);
        float vcaGain      = vcaLevelNorm * std::max(mappedVca, 0.0001f);

        float velScale = std::pow(1.0f - params.velocitySens + (params.velocitySens * velocity), params.vcaVelSensScale);
        vcaGain *= velScale * params.vcaMasterGain * mVcaGainScale;

        // [Sprint 10 Fidelity] Accurate IR3109 Passband Loss Compensation.
        // Resonance in IR3109 reduces passband gain. We COMPENSATE (+) instead of SUBTRACT (-).
        float resComp = 1.0f + (params.resonance * params.resonance * params.vcfResoComp * params.vcfResoCompBoost);

        // Final Output [Build 101]: kVoiceOutputGain (1.5) is now moved to params.vcaMasterGain
        voiceData[i] = (signal + params.vcaDcOffset + params.vcaOffset) * vcaGain * resComp;
    }
}

void Voice::processFinalOutput(abd::synth::AudioBlockView buffer, int startSample, int numSamples, float* voiceData, int numVoicesInUnison)
{
    float pan   = (numVoicesInUnison > 1) ? ((voiceIndex / (float)(numVoicesInUnison - 1)) * 2.0f - 1.0f) : 0.0f;
    float gainL = std::sqrt(0.5f * (1.0f - pan * params.unisonStereoWidth));
    float gainR = std::sqrt(0.5f * (1.0f + pan * params.unisonStereoWidth));

    float currentBlockMax = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        float sample = voiceData[i];

        // [Fidelity Protection] Prevent buffer silencers (NaN/Inf)
        if (std::isnan(sample) || std::isinf(sample))
        {
            sample = 0.0f;
        }

        sample = std::tanh(sample * 1.0f);
        if (std::abs(sample) > currentBlockMax) currentBlockMax = std::abs(sample);
        buffer.addSample(0, startSample + i, sample * gainL);
        if (buffer.getNumChannels() > 1) buffer.addSample(1, startSample + i, sample * gainR);
    }
    lastOutputLevel = currentBlockMax;
    if (!adsr.isActive() && lastOutputLevel < params.vcaKillThreshold)
    {
        currentNote = -1;
        note_       = -1;
        isActive_   = false;
        isGateOn    = false;
    }
}
