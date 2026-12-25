#include "JunoDCO.h"
#include "../Core/JunoConstants.h"
#include <algorithm>
#include <cmath>

using namespace JunoConstants;

JunoDCO::JunoDCO()
    : noiseGen(12345)
{
    masterClockHz = 8000000.0f;
    updateRangeMultiplier();
    reset();
}

void JunoDCO::prepare(double sr, int maxBlockSize)
{
    (void)maxBlockSize;
    sampleRate = sr;

    noiseFilter.setLowPass(sr, 12000.0); // Fast analog-style roll-off
    noiseFilter.reset();
    reset();
}

void JunoDCO::reset()
{
    pulsePhase = 0;
    // [Build 29] Use calibrated voice variance instead of hardcoded kDcoDriftMaxSpreadCents
    staticSpreadCents = (noiseGen.nextFloat() * 2.0f - 1.0f) * voiceVariance;
    voicePhase        = noiseGen.nextFloat() * JunoPure::kTwoPiF;
    voiceRate         = 0.01f + noiseGen.nextFloat() * 0.04f;
    currentPWM        = pwmValue;
    // [Fidelity] Random phase for Sub-Osc (8253 Flip-flop starts in unknown state)
    subFlipFlop = noiseGen.nextBool();
}

void JunoDCO::setFrequency(float hz)
{
    baseFrequency = hz;
}

void JunoDCO::setRange(Range r)
{
    range = r;
    updateRangeMultiplier();
}

void JunoDCO::updateRangeMultiplier()
{
    switch (range)
    {
        case Range::Range16:
            rangeMultiplier = 0.5f;
            break; // -1 octave
        case Range::Range8:
            rangeMultiplier = 1.0f;
            break; // Normal
        case Range::Range4:
            rangeMultiplier = 2.0f;
            break; // +1 octave
    }
}

void JunoDCO::setPulseLevel(float level)
{
    pulseLevel = std::clamp(level, 0.0f, 1.0f);
}

void JunoDCO::setSawLevel(float level)
{
    sawLevel = std::clamp(level, 0.0f, 1.0f);
}

void JunoDCO::setSubLevel(float level)
{
    subLevel = std::clamp(level, 0.0f, 1.0f);
}

void JunoDCO::setNoiseLevel(float level)
{
    noiseLevel = std::clamp(level, 0.0f, 1.0f);
}

void JunoDCO::setPWM(float value)
{
    pwmValue = std::clamp(value, 0.0f, 1.0f);
}

JunoDCO::PWMMode JunoDCO::pwmModeFromPanel(int panelValue) noexcept
{
    switch (panelValue)
    {
        case 0:
            return PWMMode::LFO;
        case 2:
            return PWMMode::Env;
        default:
            return PWMMode::Manual;
    }
}

void JunoDCO::setPWMMode(PWMMode mode)
{
    pwmMode = mode;
}

void JunoDCO::setDrift(float amount)
{
    driftAmount = amount;
}
void JunoDCO::setMixerGain(float gain)
{
    mixerGain = gain;
}
