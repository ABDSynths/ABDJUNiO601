#include "../Core/JunoConstants.h"
#include "JunoADSR.h"
#include <algorithm>
#include <cmath>

uint16_t JunoADSR::calcDecay(uint16_t value, uint16_t coeff)
{
    uint8_t vh = value >> 8;
    uint8_t vl = value & 0xFF;
    uint8_t ch = coeff >> 8;
    uint8_t cl = coeff & 0xFF;
    return static_cast<uint16_t>(vh * ch) + static_cast<uint16_t>((vh * cl) >> 8) + static_cast<uint16_t>((vl * ch) >> 8);
}

void JunoADSR::tick106()
{
    switch (stage)
    {
        case Stage::Attack: {
            uint32_t sum = static_cast<uint32_t>(mEnvInt) + mAtkInc;
            if (sum >= JunoADSR::kEnvMax)
            {
                mEnvInt = JunoADSR::kEnvMax;
                stage   = Stage::Decay;
            }
            else
                mEnvInt = static_cast<uint16_t>(sum);
            break;
        }
        case Stage::Decay:
            if (mEnvInt > mSusInt)
            {
                uint16_t diff = mEnvInt - mSusInt;
                // La tabla del firmware se aplica dos veces por tick: con una
                // sola el tope del mando daba 25.6 s y el hardware especifica
                // 12 s. Asi el recorrido sigue siendo el de la tabla original.
                diff    = calcDecay(calcDecay(diff, mDecMul), mDecMul);
                mEnvInt = static_cast<uint16_t>(diff + mSusInt);
            }
            else
                mEnvInt = mSusInt;
            break;
        case Stage::Release:
            mEnvInt = calcDecay(calcDecay(mEnvInt, mRelMul), mRelMul);
            if (mEnvInt == 0)
                stage = Stage::Idle;
            break;
        case Stage::Idle:
        default:
            break;
    }
}

float JunoADSR::getNextSample()
{
    if (gateMode)
    {
        float target = (stage == Stage::Release || stage == Stage::Idle) ? 0.0f : 0.97f;
        currentValue += (target - currentValue) * 0.03f;
        if (stage == Stage::Release && currentValue < 0.0001f)
        {
            currentValue = 0.0f;
            stage        = Stage::Idle;
        }
        return currentValue;
    }

    if (mode == ADSRMode::kJ106)
    {
        mTickAccum += mTickStep;
        while (mTickAccum >= 1.f)
        {
            mTickAccum -= 1.f;
            mEnvPrev = mEnvNext;
            tick106();
            mEnvNext = static_cast<float>(mEnvInt) / JunoADSR::kEnvMax;
        }
        currentValue = mEnvPrev + (mEnvNext - mEnvPrev) * mTickAccum;
    }
    else // kJ6 or kJ60
    {
        switch (stage)
        {
            case Stage::Attack:
                currentValue += (kAttackTarget - currentValue) * mAttackCoeff;
                gateEnv += kGateSlope;
                if (currentValue >= 1.0f)
                {
                    currentValue = 1.0f;
                    stage        = Stage::Decay;
                }
                break;

            case Stage::Decay:
                currentValue += (sustainLevel - currentValue) * mDecayCoeff;
                gateEnv += kGateSlope;
                break;

            case Stage::Release:
                gateEnv -= kGateSlope;
                currentValue += (kReleaseTarget - currentValue) * mReleaseCoeff;
                if (currentValue < kSilence)
                {
                    currentValue = 0.0f;
                    stage        = Stage::Idle;
                }
                break;

            case Stage::Idle:
            default:
                gateEnv -= kGateSlope;
                currentValue = 0.0f;
                break;
        }
        gateEnv = std::clamp(gateEnv, 0.0f, 1.0f);
    }

    float quantized = currentValue;
    if (dacSteps > 0.0f)
    {
        quantized = std::floor(currentValue * (dacSteps - 0.01f)) / (dacSteps - 1.0f);
    }

    if (slewMs > 0.1f)
    {
        float alpha = 1.0f - std::exp(-1.0f / (slewMs * 0.001f * (float)sampleRate));
        smoothedValue += (quantized - smoothedValue) * alpha;
        return smoothedValue;
    }

    smoothedValue = quantized;
    return quantized;
}
