#include "JunoVCF.h"
#include "../Core/CalibrationSettings.h"
#include "../Core/JunoPureUtils.h"
#include "DacHzTable.h"
#include <algorithm>
#include <cassert>
#include <cmath>

static constexpr double kResamplerCoefs2x[12] = {
    0.036681502163648017, 0.13654762463195794, 0.27463175937945444,
    0.42313861743656711, 0.56109869787919531, 0.67754004997416184,
    0.76974183386322703, 0.83988962484963892, 0.89226081800387902,
    0.9315419599631839, 0.96209454837808417, 0.98781637073289585};

JunoVCF::JunoVCF()
{
    mUp1.set_coefs(kResamplerCoefs2x);
    mUp2.set_coefs(kResamplerCoefs2x);
    mDown1.set_coefs(kResamplerCoefs2x);
    mDown2.set_coefs(kResamplerCoefs2x);
    reset();
}

void JunoVCF::reset()
{
    s.fill(0.0f);
    lastOutput = 0.0f;
    mUp1.clear_buffers();
    mUp2.clear_buffers();
    mDown1.clear_buffers();
    mDown2.clear_buffers();
    mInputEnv = 0.0f;
}

void JunoVCF::setSampleRate(double sr)
{
    assert(sr > 0.0);
    sampleRate    = sr;
    invSampleRate = 1.0f / (float)sr;
    mEnvDecay     = std::exp(-1.f / (0.022f * (float)sampleRate * static_cast<float>(mOversample)));
}

void JunoVCF::setOversample(int factor)
{
    int prev    = mOversample;
    mOversample = (factor <= 1) ? 1 : (factor == 2) ? 2
                                                    : 4;
    mEnvDecay   = std::exp(-1.f / (0.022f * (float)sampleRate * static_cast<float>(mOversample)));
    if (mOversample == 4 && prev == 2)
    {
        mUp2.clear_buffers();
        mDown2.clear_buffers();
    }
}

void JunoVCF::setModelAndResCurve(bool j106Res, bool otaSaturation)
{
    mJ106Res       = j106Res;
    mOTASaturation = otaSaturation;
}

// ------------------------------------------------------------
// Curva de cutoff: MCU Aritmética 14-bits y tabla J106DACHzTable
// ------------------------------------------------------------
float JunoVCF::computeCutoffHz(float cutoff01,
                               float envAmount,
                               float envVal,
                               bool envInverted,
                               float lfoAmount,
                               float lfoVal,
                               float kybdTrack,
                               float currentFreqHz,
                               float benderValue,
                               float benderToVCF,
                               float vcfWidth,
                               float vcfFrqTrim,
                               CalibrationSettings* cal) const
{
    uint16_t vcfCutoff = static_cast<uint16_t>(cutoff01 * 16256.0f); // 0x0000 - 0x3F80

    float lfoMod          = lfoAmount * lfoVal;
    bool lfoPolarity      = lfoMod < 0.0f;
    uint16_t vcfLfoSignal = static_cast<uint16_t>(std::abs(lfoMod) * 16383.0f);

    uint8_t vcfBendSens = static_cast<uint8_t>(std::clamp(benderToVCF, 0.0f, 1.0f) * 255.0f);
    uint8_t bendVal     = static_cast<uint8_t>(std::abs(benderValue) * 255.0f);
    uint16_t vcfBendAmt = static_cast<uint16_t>((static_cast<uint16_t>(vcfBendSens) * bendVal) >> 4);
    bool bendPolarity   = benderValue < 0.0f;

    float envRange        = cal != nullptr ? cal->getValue("vcfEnvRange") : 2.0f;
    float sliderEnvAmount = envAmount / (envRange > 0.0f ? envRange : 2.0f);
    uint8_t vcfEnvMod     = static_cast<uint8_t>(std::clamp(sliderEnvAmount, 0.0f, 1.0f) * 254.0f);
    uint16_t envelope     = static_cast<uint16_t>(std::clamp(envVal, 0.0f, 1.0f) * 16383.0f);

    uint8_t vcfKeyTrack = static_cast<uint8_t>(std::clamp(kybdTrack, 0.0f, 1.0f) * 254.0f);

    float midiNote = std::log2(std::max(1.0f, currentFreqHz) / 440.0f) * 12.0f + 69.0f;
    uint16_t pitch = static_cast<uint16_t>(std::max(0.0f, midiNote) * 256.0f);

    uint16_t ea   = vcfCutoff;
    bool overflow = false;

    if (!lfoPolarity)
        ea = vcf_add(ea, vcfLfoSignal, overflow);
    else
        ea = vcf_sub(ea, vcfLfoSignal, overflow);

    if (!bendPolarity)
        ea = vcf_add(ea, vcfBendAmt, overflow);
    else
        ea = vcf_sub(ea, vcfBendAmt, overflow);

    uint16_t scaledEnv = mul8x16_hi(vcfEnvMod, envelope);
    // envRange = rango maximo del barrido (2.0 = recorrido completo a fondo de escala).
    scaledEnv = static_cast<uint16_t>(std::clamp((float)scaledEnv * (envRange * 0.5f), 0.0f, 65535.0f));
    if (!envInverted)
        ea = vcf_add(ea, scaledEnv, overflow);
    else
        ea = vcf_sub(ea, scaledEnv, overflow);

    uint16_t pScaled                          = (pitch >> 2) + (pitch >> 3); // pitch * 0.375
    static constexpr uint16_t MIDDLE_C_SCALED = 0x1680;                      // MIDI 60 * 256 * 0.375

    if (pScaled > MIDDLE_C_SCALED)
    {
        uint16_t keyDelta = mul8x16_hi(vcfKeyTrack, pScaled - MIDDLE_C_SCALED);
        ea                = vcf_add(ea, keyDelta, overflow);
    }
    else
    {
        uint16_t keyDelta = mul8x16_hi(vcfKeyTrack, MIDDLE_C_SCALED - pScaled);
        ea                = vcf_sub(ea, keyDelta, overflow);
    }

    ea = vcf_clamp(ea, overflow);

    float cv_lin    = static_cast<float>(ea) * vcfWidth + vcfFrqTrim;
    int internal_cv = static_cast<int>(cv_lin + 0.5f);
    if (internal_cv < 0) internal_cv = 0;
    if (internal_cv > 16383) internal_cv = 16383;

    int code = internal_cv >> 2; // 12-bit DAC chip code (0..4095)

    // Sin calibracion hay que usar la tabla DAC del firmware: un valor fijo
    // aqui dejaria el cutoff muerto en todos los presets (1000 Hz siempre).
    float cutoffHz = cal != nullptr ? cal->getDacHz(code)
                                    : static_cast<float>(getDacHzTable()[code]);

    return cutoffHz;
}

// ------------------------------------------------------------
// Feedback de resonancia con autooscilación suave
// ------------------------------------------------------------
float JunoVCF::computeResonanceFeedback(float res01, float selfOscThreshold, float selfOscInt) const
{
    if (res01 < selfOscThreshold)
    {
        return res01 * (4.0f / selfOscThreshold);
    }

    const float excess = (res01 - selfOscThreshold) / (1.0f - selfOscThreshold);
    return 4.0f + excess * selfOscInt;
}
