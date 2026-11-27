// Juno-6/Juno-60/Juno-106 APVTS layout, shared by the plugin and the tests.
//
// The conformance test in Source/Core/Tests/ParameterLayoutTests.cpp checks that this layout
// declares exactly the 84 parameter IDs, in the order fixed by INFORME_AUDITORIA_J60_J6.md §11.4,
// and the 27 Juno-60 patch parameters. Do not add, remove, swap or reorder parameters here
// without updating that contract and the report.
#pragma once

#include "PwmModelRules.h"
#include <JuceHeader.h>
#include <memory>
#include <vector>

namespace JunoParameters
{
inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    auto makeParam = [](juce::String id, juce::String name, float min, float max, float def) {
        return std::make_unique<juce::AudioParameterFloat>(id, name, min, max, def);
    };
    auto makeIntParam = [](juce::String id, juce::String name, int min, int max, int def) {
        return std::make_unique<juce::AudioParameterInt>(id, name, min, max, def);
    };
    auto makeBool = [](juce::String id, juce::String name, bool def) {
        return std::make_unique<juce::AudioParameterBool>(id, name, def);
    };
    params.push_back(makeIntParam("dcoRange", "DCO Range", 0, 2, 1));
    params.push_back(makeBool("sawOn", "DCO Saw", true));
    params.push_back(makeBool("pulseOn", "DCO Pulse", false));
    params.push_back(makeParam("pwm", "PWM Level", 0.0f, 1.0f, 0.0f));
    // Vocabulario del panel: 0 = LFO, 1 = MAN, 2 = ENV. La UI manda el valor
    // normalizado (0 / 0,5 / 1), asi que el rango tiene que llegar a 2 o la
    // tercera posicion se pierde al redondear; el 106 lo recorta en PwmModelRules.
    params.push_back(makeIntParam("pwmMode", "PWM Mode", 0, 2, PwmModelRules::kDefaultMode));
    params.push_back(makeParam("subOsc", "Sub Osc Level", 0.0f, 1.0f, 0.0f));
    params.push_back(makeParam("noise", "Noise Level", 0.0f, 1.0f, 0.0f));
    params.push_back(makeParam("lfoToDCO", "LFO to DCO", 0.0f, 1.0f, 0.0f));
    params.push_back(makeIntParam("hpfFreq", "HPF Freq", 0, 3, 0));
    // Solo Juno-6: fraccion dentro del escalon de hpfFreq (potenciometro continuo).
    // En el 60 y el 106 se queda en 0 y manda el conmutador de cuatro posiciones.
    params.push_back(makeParam("hpfFreqFine", "HPF Fine", 0.0f, 1.0f, 0.0f));
    params.push_back(makeParam("vcfFreq", "VCF Freq", 0.0f, 1.0f, 1.0f));
    params.push_back(makeParam("resonance", "Resonance", 0.0f, 1.0f, 0.0f));
    params.push_back(makeParam("thermalDrift", "Thermal Drift", 0.0f, 1.0f, 0.0f));
    params.push_back(makeParam("unisonWidth", "Unison Width", 0.0f, 1.0f, 0.0f));
    params.push_back(makeParam("unisonDetune", "Unison Detune", 0.0f, 1.0f, 0.15f));
    params.push_back(makeParam("chorusMix", "Chorus Mix", 0.0f, 1.0f, 1.0f));
    params.push_back(makeIntParam("vcfPolarity", "VCF Polarity", 0, 1, 0));
    params.push_back(makeParam("kybdTracking", "VCF Kybd Track", 0.0f, 1.0f, 0.0f));
    params.push_back(makeParam("envAmount", "VCF Env Amount", 0.0f, 1.0f, 0.5f));
    params.push_back(makeParam("lfoToVCF", "LFO to VCF", 0.0f, 1.0f, 0.0f));
    params.push_back(makeIntParam("vcaMode", "VCA Mode", 0, 1, 0));
    params.push_back(makeParam("vcaLevel", "VCA Level", 0.0f, 1.0f, 1.0f));
    params.push_back(makeParam("attack", "Attack", 0.0f, 1.0f, 0.0f));
    params.push_back(makeParam("decay", "Decay", 0.0f, 1.0f, 0.0f));
    params.push_back(makeParam("sustain", "Sustain", 0.0f, 1.0f, 1.0f));
    params.push_back(makeParam("release", "Release", 0.0f, 1.0f, 0.0f));
    params.push_back(makeParam("lfoRate", "LFO Rate", 0.0f, 1.0f, 0.5f));
    params.push_back(makeParam("lfoDelay", "LFO Delay", 0.0f, 1.0f, 0.0f));
    params.push_back(makeBool("chorus1", "Chorus I", false));
    params.push_back(makeBool("chorus2", "Chorus II", false));
    params.push_back(makeIntParam("polyMode", "Poly Mode", 1, 3, 1));
    params.push_back(makeParam("portamentoTime", "Portamento Time", 0.0f, 1.0f, 0.0f));
    params.push_back(makeBool("portamentoOn", "Portamento On", false));
    params.push_back(makeBool("portamentoLegato", "Portamento Legato", false));
    params.push_back(makeParam("bender", "Bender", -1.0f, 1.0f, 0.0f));
    params.push_back(makeParam("benderToDCO", "Bender to DCO", 0.0f, 1.0f, 0.0f));
    params.push_back(makeParam("benderToVCF", "Bender to VCF", 0.0f, 1.0f, 0.0f));
    params.push_back(makeParam("benderToLFO", "Bender to LFO", 0.0f, 1.0f, 0.0f));
    params.push_back(makeParam("tune", "Master Tune", -50.0f, 50.0f, 0.0f));
    params.push_back(makeBool("midiOut", "MIDI Out Enabled", false));
    params.push_back(makeBool("memoryProtect", "Memory Protect", false));
    params.push_back(makeParam("masterVolume", "Master Volume", 0.0f, 1.0f, 1.0f));
    params.push_back(makeBool("lfoTrig", "LFO Trigger", false));

    params.push_back(makeIntParam("midiChannel", "MIDI Channel", 1, 16, 1));
    params.push_back(makeIntParam("benderRange", "Bender Range", 1, 12, 2));
    params.push_back(makeParam("velocitySens", "Velocity Sens", 0.0f, 1.0f, 0.5f));
    params.push_back(makeParam("lcdBrightness", "LCD Brightness", 0.0f, 1.0f, 0.8f));
    params.push_back(makeIntParam("numVoices", "Voice Limit", 1, 16, 6));
    params.push_back(makeBool("sustainInverted", "Sustain Inverted", false));
    params.push_back(makeBool("arpHold", "Arp Hold", false));
    params.push_back(makeParam("chorusHiss", "Chorus Hiss", 0.0f, 2.0f, 1.0f));
    params.push_back(makeIntParam("midiFunction", "MIDI Function", 0, 2, 2));
    params.push_back(makeParam("aftertouchToVCF", "Aftertouch -> VCF", 0.0f, 1.0f, 0.5f));
    params.push_back(makeBool("lowCpuMode", "Low CPU Mode", false));

    // Model Routing / Selección de Modelos (0 = J6, 1 = J60, 2 = J106)
    params.push_back(makeIntParam("modelDCO", "Model DCO", 0, 2, 2));
    params.push_back(makeIntParam("modelHPF", "Model HPF", 0, 2, 2));
    params.push_back(makeIntParam("modelVCF", "Model VCF", 0, 2, 2));
    params.push_back(makeIntParam("modelADSR", "Model ADSR", 0, 2, 2));
    params.push_back(makeIntParam("modelChorus", "Model Chorus", 0, 2, 2));
    params.push_back(makeIntParam("modelArp", "Model Arp", 0, 2, 0));
    params.push_back(makeIntParam("modelPoly", "Model Poly", 0, 2, 2));
    params.push_back(makeIntParam("modelPorta", "Model Portamento", 0, 2, 2));
    params.push_back(makeIntParam("modelUnison", "Model Unison", 0, 2, 2));

    // Arpeggiator Settings
    params.push_back(makeBool("arpEnabled", "Arpeggiator Enable", false));
    params.push_back(makeIntParam("arpMode", "Arpeggiator Mode", 0, 2, 0));
    params.push_back(makeIntParam("arpRange", "Arpeggiator Range", 0, 2, 0));
    params.push_back(makeParam("arpRate", "Arpeggiator Rate", 0.0f, 1.0f, 0.5f));
    params.push_back(makeBool("arpSync", "Arpeggiator Sync", false));
    params.push_back(makeIntParam("arpDivision", "Arpeggiator Division", 0, 8, 6));

    // Tape Echo / Delay Settings (Super Six only)
    params.push_back(makeBool("delayEnabled", "Delay Enable", false));
    params.push_back(makeIntParam("delaySetting", "Delay Setting", 0, 11, 11)); // default=REV ONLY
    params.push_back(makeParam("delayRepeatRate", "Delay Repeat Rate", 0.0f, 1.0f, 0.5f));
    params.push_back(makeParam("delayIntensity", "Delay Intensity", 0.0f, 1.0f, 0.5f));
    params.push_back(makeParam("delayBass", "Delay Bass", 0.0f, 1.0f, 0.5f));
    params.push_back(makeParam("delayTreble", "Delay Treble", 0.0f, 1.0f, 0.5f));
    params.push_back(makeParam("delayReverbVol", "Delay Reverb Vol", 0.0f, 1.0f, 0.5f));
    params.push_back(makeParam("delayEchoVol", "Delay Echo Vol", 0.0f, 1.0f, 0.5f));
    params.push_back(makeBool("delayEchoCancel", "Delay Echo Cancel", false));
    params.push_back(makeBool("delaySyncEnabled", "Delay Sync", false));
    params.push_back(makeIntParam("delaySyncDivision", "Delay Sync Division", 0, 8, 2)); // default=1/4 note
    params.push_back(makeIntParam("delayReverbType", "Delay Reverb Type", 0, 2, 0));
    params.push_back(makeParam("delayWowFlutter", "Delay Wow Flutter", 0.0f, 1.0f, 0.5f));
    params.push_back(makeParam("delayReverbDecay", "Delay Reverb Decay", 0.0f, 1.0f, 0.5f));
    params.push_back(makeParam("delayEchoIsolator", "Delay Echo Isolator", 0.0f, 1.0f, 0.5f));

    return {params.begin(), params.end()};
}
} // namespace JunoParameters
