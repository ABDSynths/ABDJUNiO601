#pragma once

#include "FlatParamStore.h"
#include "JunoEngine.h"
#include "SynthCore/EngineTypes.h"

namespace abd::junio601
{

/**
 * Pure C++20 runtime facade over JunoEngine + FlatParamStore (0 JUCE).
 * Target host contract for Desktop, WASM, Raspberry Pi ARM64 and M-VAVE FM-1.
 */
class SynthEngineCore
{
public:
    SynthEngineCore()  = default;
    ~SynthEngineCore() = default;

    void prepare(double sampleRate, int maxBlockSize);
    void reset();
    void panic();

    void setTargetModel(int model);
    void setHostInfo(double bpm, bool playing, double beatPos);
    void setCalibrationSettings(CalibrationSettings* cal);

    void setParam(int idx, float rawValue) noexcept;
    void setParamNormalized(int idx, float norm01) noexcept;
    [[nodiscard]] float getParam(int idx) const noexcept;

    [[nodiscard]] FlatParamStore& getParamStore() noexcept { return paramStore_; }
    [[nodiscard]] const FlatParamStore& getParamStore() const noexcept { return paramStore_; }
    [[nodiscard]] SynthParams& getParams() noexcept { return params_; }
    [[nodiscard]] const SynthParams& getParams() const noexcept { return params_; }
    [[nodiscard]] JunoEngine& getEngine() noexcept { return engine_; }
    [[nodiscard]] const JunoEngine& getEngine() const noexcept { return engine_; }

    void processBlock(abd::synth::AudioBlockView audio,
                      const abd::synth::MidiEvent* midiEvents,
                      int numMidiEvents);

private:
    void handleMidiEvent(const abd::synth::MidiEvent& ev);

    JunoEngine engine_;
    FlatParamStore paramStore_;
    SynthParams params_;
    abd::synth::LfoTriggerMode lfoMode_{abd::synth::LfoTriggerMode::kAuto};
};

} // namespace abd::junio601
