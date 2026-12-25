#include "SynthEngineCore.h"
#include "MidiChannelFilter.h"
#include <algorithm>
#include <cmath>

namespace abd::junio601
{

void SynthEngineCore::prepare(double sampleRate, int maxBlockSize)
{
    engine_.prepare(sampleRate, maxBlockSize);
}

void SynthEngineCore::reset()
{
    engine_.reset();
}

void SynthEngineCore::panic()
{
    engine_.panic();
}

void SynthEngineCore::setTargetModel(int model)
{
    engine_.setTargetModel(model);
}

void SynthEngineCore::setHostInfo(double bpm, bool playing, double beatPos)
{
    engine_.setHostInfo(bpm, playing, beatPos);
}

void SynthEngineCore::setCalibrationSettings(CalibrationSettings* cal)
{
    engine_.setCalibrationSettings(cal);
}

void SynthEngineCore::setParam(int idx, float rawValue) noexcept
{
    paramStore_.setRaw(idx, rawValue);
}

void SynthEngineCore::setParamNormalized(int idx, float norm01) noexcept
{
    paramStore_.setNormalized(idx, norm01);
}

float SynthEngineCore::getParam(int idx) const noexcept
{
    return paramStore_.getRaw(idx);
}

void SynthEngineCore::handleMidiEvent(const abd::synth::MidiEvent& ev)
{
    if (!abd::midi::acceptsChannel(params_.midiChannel, ev.getChannel()))
        return;

    if (ev.isController())
    {
        const int cc  = ev.getControllerNumber();
        const int val = ev.getControllerValue();
        if (cc == 1)
        {
            const float modVal = static_cast<float>(val) / 127.0f;
            engine_.setBenderAmount(modVal);
        }
        else if (cc == 64)
        {
            engine_.handleSustain(val, params_.sustainInverted);
        }
        else if (ev.isAllNotesOff() || ev.isAllSoundOff())
        {
            engine_.panic();
        }
        return;
    }

    if (ev.isPitchWheel())
    {
        const float wheel = (static_cast<float>(ev.getPitchWheelValue()) - 8192.0f) / 8192.0f;
        paramStore_.setRaw(FlatParamStore::kBender, std::clamp(wheel, -1.0f, 1.0f));
        params_.benderValue = paramStore_.getRaw(FlatParamStore::kBender);
        engine_.setBenderAmount(params_.benderValue);
        return;
    }

    if (ev.isChannelPressure())
    {
        params_.currentAftertouch = static_cast<float>(ev.getChannelPressureValue()) / 127.0f;
        return;
    }

    if (ev.isNoteOn())
    {
        engine_.noteOn(ev.getChannel(), ev.getNoteNumber(), ev.getFloatVelocity());
        return;
    }

    if (ev.isNoteOff())
    {
        engine_.noteOff(ev.getChannel(), ev.getNoteNumber(), ev.getFloatVelocity());
    }
}

void SynthEngineCore::processBlock(abd::synth::AudioBlockView audio,
                                   const abd::synth::MidiEvent* midiEvents,
                                   int numMidiEvents)
{
    const int numSamples = audio.getNumSamples();
    if (audio.getNumChannels() <= 0 || numSamples <= 0)
        return;

    audio.clear();
    paramStore_.applyTo(params_);

    if (midiEvents != nullptr && numMidiEvents > 0)
    {
        for (int i = 0; i < numMidiEvents; ++i)
            handleMidiEvent(midiEvents[i]);
    }

    const bool lfoTriggerPulse = paramStore_.getRaw(FlatParamStore::kLfoTrig) > 0.5f;
    engine_.process(params_, audio, numSamples, lfoTriggerPulse, lfoMode_);
    engine_.flushSustain();
}

} // namespace abd::junio601
