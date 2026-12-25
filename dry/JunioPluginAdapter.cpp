#include "PluginWrapper/IPluginEngine.h"
#include "PluginWrapper/SpscQueue.h"
#include <choc/text/choc_JSON.h>

#include "Core/CalibrationSettings.h"
#include "Core/FactoryPresets.h"
#include "Core/FlatParamStore.h"
#include "Core/JunoTapeDecoder.h"
#include "Core/SynthEngineCore.h"
#include "JunioTapeImportHelper.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace
{

using abd::junio601::FlatParamStore;
using abd::junio601::SynthEngineCore;

void writeDiagLog(std::string_view tag, std::string_view message)
{
    try
    {
        static std::mutex logMutex;
        std::lock_guard<std::mutex> lock(logMutex);
        const auto logPath = std::filesystem::temp_directory_path() / "ABDJUNiO601_dry.log";
        std::ofstream ofs(logPath, std::ios::app);
        if (ofs)
            ofs << "[" << tag << "] " << message << "\n";
    }
    catch (...)
    {
    }
}

std::string jsonEscape(std::string_view s)
{
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s)
    {
        switch (c)
        {
            case '"':
                out += "\\\"";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\r':
                out += "\\r";
                break;
            case '\t':
                out += "\\t";
                break;
            default:
                out += c;
                break;
        }
    }
    return out;
}

struct PresetEntry
{
    std::string name;
    std::string category{"Factory"};
    std::string author{"Roland"};
    std::string tags;
    std::string notes;
    bool favorite{false};
    std::array<float, FlatParamStore::kNumParams> normValues{};
    std::array<std::uint8_t, 18> rawBytes{};
    bool isJuno60{false};
};

struct PresetLibrary
{
    std::string name;
    std::vector<PresetEntry> patches;
};

struct CalParamDef
{
    const char* id;
    const char* label;
    const char* category;
    const char* unit;
    const char* tooltip;
    float defaultValue;
    float minValue;
    float maxValue;
    float stepSize;
};

constexpr std::array<CalParamDef, 17> kCalibrationDefs = {{
    {"calibrationProfile", "Hardware Profile", "GENERAL", "", "Emulated Juno hardware profile (0=J6, 1=J60, 2=J106, 3=SuperSix)", 3.0f, 0.0f, 3.0f, 1.0f},
    {"skinType", "Panel Theme", "GENERAL", "", "Visual panel skin theme", 0.0f, 0.0f, 9.0f, 1.0f},
    {"numVoices", "Polyphony Voices", "GENERAL", "v", "Active voice allocation count", 6.0f, 1.0f, 16.0f, 1.0f},
    {"midiChannel", "MIDI Rx Channel", "GENERAL", "", "MIDI receive channel (0=Omni)", 0.0f, 0.0f, 16.0f, 1.0f},
    {"benderRange", "Pitch Bender Range", "GENERAL", "st", "Bender semitone range", 2.0f, 1.0f, 12.0f, 1.0f},
    {"midiFunction", "MIDI Function Mode", "GENERAL", "", "Roland MIDI function I/II/III", 2.0f, 0.0f, 2.0f, 1.0f},
    {"sustainPedalInvert", "Sustain Polarity", "GENERAL", "", "Normal or inverted sustain pedal polarity", 0.0f, 0.0f, 1.0f, 1.0f},
    {"enableLogging", "Diagnostic Logging", "GENERAL", "", "Write diagnostic trace to TEMP/ABDJUNiO601_dry.log", 1.0f, 0.0f, 1.0f, 1.0f},
    {"sawMixAmp", "DCO Saw Gain", "DCO", "x", "Sawtooth mixer calibration trim", 0.60f, 0.1f, 2.0f, 0.01f},
    {"pulseMixAmp", "DCO Pulse Gain", "DCO", "x", "Pulse mixer calibration trim", 0.50f, 0.1f, 2.0f, 0.01f},
    {"subMixAmp", "Sub Osc Gain", "DCO", "x", "Sub oscillator mixer calibration trim", 0.75f, 0.1f, 2.0f, 0.01f},
    {"noiseMixAmp", "Noise Generator Gain", "DCO", "x", "Noise source calibration trim", 1.20f, 0.1f, 3.0f, 0.01f},
    {"dcoSawCurvature", "DCO Saw Curvature", "DCO", "", "Analog integrator reset curvature", 0.15f, 0.0f, 1.0f, 0.01f},
    {"vcfEnvRange", "VCF Env Range", "VCF", "x", "Filter envelope modulation span", 2.0f, 0.5f, 4.0f, 0.01f},
    {"vcfResPolK", "IR3109 Feedback K", "VCF", "", "Filter self-oscillation feedback gain", 1.24f, 0.8f, 1.6f, 0.01f},
    {"audioTaperScale", "VCA Taper Scale", "VCA", "", "Exponential VCA response scale", 3.0f, 1.0f, 6.0f, 0.05f},
    {"chorusFilterCutoff", "Chorus BBD Clock LPF", "CHORUS", "Hz", "Anti-aliasing cutoff on BBD wet stage", 8000.0f, 3000.0f, 16000.0f, 50.0f},
}};

float getNormValue(const FlatParamStore& store, int idx) noexcept
{
    if (idx < 0 || idx >= FlatParamStore::kNumParams)
        return 0.0f;
    const auto& m = FlatParamStore::kMeta[static_cast<std::size_t>(idx)];
    if (m.maxVal <= m.minVal)
        return 0.0f;
    return std::clamp((store.getRaw(idx) - m.minVal) / (m.maxVal - m.minVal), 0.0f, 1.0f);
}

int findParamIndex(std::string_view key) noexcept
{
    // Accept legacy WebUI aliases alongside canonical IDs from FlatParamStore
    if (key == "subOscLevel")
        key = "subOsc";
    else if (key == "hpfCutoff")
        key = "hpfFreq";
    else if (key == "pwmAmount")
        key = "pwm";
    else if (key == "noiseLevel")
        key = "noise";
    else if (key == "masterVol")
        key = "masterVolume";

    for (int i = 0; i < FlatParamStore::kNumParams; ++i)
    {
        if (key == FlatParamStore::kMeta[static_cast<std::size_t>(i)].id)
            return i;
    }
    return -1;
}

const char* moduleForParamId(int idx) noexcept
{
    if (idx <= FlatParamStore::kLfoToDCO) return "DCO";
    if (idx <= FlatParamStore::kHpfFreqFine) return "HPF";
    if (idx <= FlatParamStore::kLfoToVCF) return "VCF";
    if (idx <= FlatParamStore::kVcaLevel) return "VCA";
    if (idx <= FlatParamStore::kRelease) return "ENV";
    if (idx <= FlatParamStore::kLfoDelay) return "LFO";
    if (idx <= FlatParamStore::kChorus2) return "CHORUS";
    if (idx <= FlatParamStore::kPortamentoLegato) return "PERF";
    if (idx <= FlatParamStore::kBenderToLFO) return "BENDER";
    if (idx <= FlatParamStore::kLowCpuMode) return "SYSTEM";
    if (idx <= FlatParamStore::kModelUnison) return "ROUTING";
    if (idx <= FlatParamStore::kArpDivision) return "ARP";
    return "DELAY";
}

const std::vector<abd::plugin::ParamDescriptor>& buildJunioDescriptors()
{
    static const std::vector<abd::plugin::ParamDescriptor> descs = []() {
        std::vector<abd::plugin::ParamDescriptor> v;
        v.reserve(FlatParamStore::kNumParams);
        for (int i = 0; i < FlatParamStore::kNumParams; ++i)
        {
            const auto& m       = FlatParamStore::kMeta[static_cast<std::size_t>(i)];
            std::uint32_t flags = abd::plugin::kParamAutomatable;
            if (m.isDiscrete)
            {
                flags |= abd::plugin::kParamStepped;
                if (m.minVal == 0.0f && m.maxVal == 1.0f)
                    flags |= abd::plugin::kParamBoolean;
            }
            v.push_back(abd::plugin::ParamDescriptor{
                static_cast<std::uint32_t>(i),
                m.id,
                m.id,
                moduleForParamId(i),
                m.minVal,
                m.maxVal,
                m.defaultVal,
                flags});
        }
        return v;
    }();
    return descs;
}

PresetEntry decodeJunoPatch(const JunoPatch& raw, std::string displayName, std::string cat, std::string author, std::string tags, bool isJuno60)
{
    PresetEntry entry;
    entry.name     = std::move(displayName);
    entry.category = std::move(cat);
    entry.author   = std::move(author);
    entry.tags     = std::move(tags);
    entry.isJuno60 = isJuno60;

    // Seed with store defaults (so routing, performance, arp, delay keep sane defaults)
    for (int i = 0; i < FlatParamStore::kNumParams; ++i)
    {
        const auto& m = FlatParamStore::kMeta[static_cast<std::size_t>(i)];
        entry.normValues[static_cast<std::size_t>(i)] =
            (m.maxVal > m.minVal) ? std::clamp((m.defaultVal - m.minVal) / (m.maxVal - m.minVal), 0.0f, 1.0f) : 0.0f;
    }

    auto setNorm = [&](int id, float n) {
        entry.normValues[static_cast<std::size_t>(id)] = std::clamp(n, 0.0f, 1.0f);
    };

    setNorm(FlatParamStore::kLfoRate, raw.lfoRate / 127.0f);
    setNorm(FlatParamStore::kLfoDelay, raw.lfoDelay / 127.0f);
    setNorm(FlatParamStore::kLfoToDCO, raw.lfoToDCO / 127.0f);
    setNorm(FlatParamStore::kPwm, raw.pwm / 127.0f);
    setNorm(FlatParamStore::kNoise, raw.noise / 127.0f);
    setNorm(FlatParamStore::kVcfFreq, raw.vcfFreq / 127.0f);
    setNorm(FlatParamStore::kResonance, raw.resonance / 127.0f);
    setNorm(FlatParamStore::kEnvAmount, raw.envAmount / 127.0f);
    setNorm(FlatParamStore::kLfoToVCF, raw.lfoToVCF / 127.0f);
    setNorm(FlatParamStore::kKybdTracking, raw.kybdTracking / 127.0f);
    setNorm(FlatParamStore::kVcaLevel, raw.vcaLevel / 127.0f);
    setNorm(FlatParamStore::kAttack, raw.attack / 127.0f);
    setNorm(FlatParamStore::kDecay, raw.decay / 127.0f);
    setNorm(FlatParamStore::kSustain, raw.sustain / 127.0f);
    setNorm(FlatParamStore::kRelease, raw.release / 127.0f);
    setNorm(FlatParamStore::kSubOsc, raw.subOsc / 127.0f);
    setNorm(FlatParamStore::kMasterVolume, 1.0f);

    const std::uint8_t sw1 = raw.sw1;
    const std::uint8_t sw2 = raw.sw2;

    const float dcoRangeNorm = (sw1 & 0x01u) ? 0.0f : ((sw1 & 0x02u) ? 0.5f : ((sw1 & 0x04u) ? 1.0f : 0.5f));
    setNorm(FlatParamStore::kDcoRange, dcoRangeNorm);
    setNorm(FlatParamStore::kHpfFreq, static_cast<float>(3 - ((sw2 >> 3) & 0x03u)) / 3.0f);

    if (isJuno60)
    {
        if ((sw1 & 0x40u) == 0u) setNorm(FlatParamStore::kPwm, 0.0f);
        if ((sw1 & 0x20u) == 0u) setNorm(FlatParamStore::kSubOsc, 0.0f);
        setNorm(FlatParamStore::kSawOn, (sw1 & 0x08u) ? 1.0f : 0.0f);
        setNorm(FlatParamStore::kPulseOn, (sw1 & 0x10u) ? 1.0f : 0.0f);
        setNorm(FlatParamStore::kChorus1, 0.0f);
        setNorm(FlatParamStore::kChorus2, 0.0f);
        setNorm(FlatParamStore::kPwmMode, (sw1 & 0x80u) ? 0.5f : 0.0f);
        setNorm(FlatParamStore::kVcfPolarity, (sw2 & 0x02u) ? 1.0f : 0.0f);
        setNorm(FlatParamStore::kVcaMode, (sw2 & 0x01u) ? 1.0f : 0.0f);
    }
    else
    {
        setNorm(FlatParamStore::kPulseOn, (sw1 & 0x08u) ? 1.0f : 0.0f);
        setNorm(FlatParamStore::kSawOn, (sw1 & 0x10u) ? 1.0f : 0.0f);
        const bool chorusOn = (sw1 & 0x20u) == 0u;
        setNorm(FlatParamStore::kChorus1, (chorusOn && (sw1 & 0x40u)) ? 1.0f : 0.0f);
        setNorm(FlatParamStore::kChorus2, (chorusOn && !(sw1 & 0x40u)) ? 1.0f : 0.0f);
        setNorm(FlatParamStore::kPwmMode, (sw2 & 0x01u) ? 0.5f : 0.0f);
        setNorm(FlatParamStore::kVcfPolarity, (sw2 & 0x02u) ? 1.0f : 0.0f);
        setNorm(FlatParamStore::kVcaMode, (sw2 & 0x04u) ? 1.0f : 0.0f);
    }

    entry.rawBytes = {
        raw.lfoRate, raw.lfoDelay, raw.lfoToDCO, raw.pwm, raw.noise,
        raw.vcfFreq, raw.resonance, raw.envAmount, raw.lfoToVCF, raw.kybdTracking,
        raw.vcaLevel, raw.attack, raw.decay, raw.sustain, raw.release,
        raw.subOsc, raw.sw1, raw.sw2};
    return entry;
}

std::string productNameForModel(int targetModel)
{
    switch (targetModel)
    {
        case 1:
            return "ABD JUNiO 601";
        case 2:
            return "ABD JUNiO 06";
        case 3:
            return "ABD JUNiO SIX";
        default:
            return "ABD JUNiO SUPER SIX";
    }
}

} // namespace

namespace
{

class JunioPluginEngine final : public abd::plugin::IPluginEngine
{
public:
    JunioPluginEngine()
    {
        core_.setCalibrationSettings(&calSettings_);
        initLibraries();
        applyPresetFromLibrary(0, 0);
        writeDiagLog("init", "JunioPluginEngine initialized with 84 parameters and factory banks");
    }

    ~JunioPluginEngine() override = default;

    void prepare(double sampleRate, int maxBlockSize) noexcept override
    {
        sampleRate_ = sampleRate > 0.0 ? sampleRate : 48000.0;
        blockSize_  = maxBlockSize > 0 ? maxBlockSize : 512;
        core_.prepare(sampleRate_, blockSize_);
    }

    void reset() noexcept override
    {
        core_.reset();
    }

    const char* getEngineTypeId() const noexcept override { return "abdjunio601"; }
    const char* getEngineDisplayName() const noexcept override { return "ABDJUNiO601"; }
    bool supportsDrumMode() const noexcept override { return false; }

    const abd::engines::EngineControlInputDescriptor* getControlInputDescriptors(std::size_t& outCount) const noexcept override
    {
        outCount = 0;
        return nullptr;
    }

    void setControlInputs(const float*, std::size_t) noexcept override {}
    void clearControlInputs() noexcept override {}

    void setTransportContext(const abd::engines::EngineTransportContext& ctx) noexcept override
    {
        if (ctx.bpm > 10.0)
        {
            hostBpm_.store(ctx.bpm, std::memory_order_relaxed);
            core_.setHostInfo(ctx.bpm, false, 0.0);
        }
    }

    void noteOn(int midiNote, float velocity01, float /*accent01*/ = 0.0f) noexcept override
    {
        midiQueue_.push(abd::synth::MidiEvent::noteOn(
            1, std::clamp(midiNote, 0, 127), std::clamp(velocity01, 0.0f, 1.0f)));
    }

    void noteOff(int midiNote) noexcept override
    {
        midiQueue_.push(abd::synth::MidiEvent::noteOff(1, std::clamp(midiNote, 0, 127), 0.0f));
    }

    void allNotesOff() noexcept override
    {
        core_.panic();
    }

    void setSustainPedal(bool down) noexcept override
    {
        abd::synth::MidiEvent ev{};
        ev.data[0] = 0xB0u;
        ev.data[1] = 64u;
        ev.data[2] = down ? 127u : 0u;
        ev.size    = 3;
        midiQueue_.push(ev);
    }

    void handleRawMidi(const std::uint8_t* data, std::size_t size) noexcept override
    {
        if (data == nullptr || size == 0)
            return;
        if (size <= 3)
        {
            abd::synth::MidiEvent ev{};
            std::memcpy(ev.data, data, size);
            ev.size = static_cast<std::uint8_t>(size);
            midiQueue_.push(ev);
        }
    }

    bool renderBlock(float* outL, float* outR, int numSamples) noexcept override
    {
        if (outL == nullptr || numSamples <= 0)
            return true;

        std::array<abd::synth::MidiEvent, 128> batch{};
        int count = 0;
        while (count < 128 && midiQueue_.pop(batch[static_cast<std::size_t>(count)]))
            ++count;

        float* chans[2] = {outL, outR ? outR : outL};
        abd::synth::AudioBlockView view(chans, outR ? 2 : 1, numSamples);
        core_.processBlock(view, batch.data(), count);
        return true;
    }

    std::size_t getParamCount() const noexcept override
    {
        return buildJunioDescriptors().size();
    }

    const abd::plugin::ParamDescriptor* getParamDescriptors() const noexcept override
    {
        return buildJunioDescriptors().data();
    }

    float getParamByIndex(std::uint32_t index) const noexcept override
    {
        if (index >= static_cast<std::uint32_t>(FlatParamStore::kNumParams))
            return 0.0f;
        return core_.getParam(static_cast<int>(index));
    }

    void setParamByIndex(std::uint32_t index, float plainValue) noexcept override
    {
        if (index >= static_cast<std::uint32_t>(FlatParamStore::kNumParams))
            return;
        core_.setParam(static_cast<int>(index), plainValue);
    }

    bool setParamByKey(std::string_view key, float plainValue) noexcept override
    {
        const int idx = findParamIndex(key);
        if (idx < 0) return false;
        core_.setParam(idx, plainValue);
        return true;
    }

    bool getParamByKey(std::string_view key, float& outValue) const noexcept override
    {
        const int idx = findParamIndex(key);
        if (idx < 0) return false;
        outValue = core_.getParam(idx);
        return true;
    }

    std::string serializeStateJson() const override
    {
        return buildNormalizedStateJson(true);
    }

    bool deserializeStateJson(std::string_view jsonText) override
    {
        try
        {
            const auto root = choc::json::parse(jsonText);
            if (!root.isObject())
                return false;

            if (root.hasObjectMember("_targetModel"))
            {
                const int model = std::clamp(root["_targetModel"].getWithDefault<int>(0), 0, 3);
                applyTargetModel(model);
            }

            const auto& store = core_.getParamStore();
            for (int i = 0; i < FlatParamStore::kNumParams; ++i)
            {
                const char* id = FlatParamStore::kMeta[static_cast<std::size_t>(i)].id;
                if (root.hasObjectMember(id))
                {
                    const float norm = static_cast<float>(
                        root[id].getWithDefault<double>(static_cast<double>(getNormValue(store, i))));
                    core_.setParamNormalized(i, norm);
                }
            }
            return true;
        }
        catch (...)
        {
            return false;
        }
    }

    std::string handleCustomBridgeCall(std::string_view method, std::string_view argsJson) override
    {
        writeDiagLog(method, argsJson);

        choc::value::Value args;
        try
        {
            if (!argsJson.empty())
                args = choc::json::parse(argsJson);
        }
        catch (...)
        {
        }

        if (method == "uiReady")
        {
            return wrapWithEvents(buildFullSyncEvents(), "true");
        }

        if (method == "getSynthState")
        {
            return buildNormalizedStateJson(false);
        }

        if (method == "getCalibrationParams")
        {
            return buildCalibrationParamsJson();
        }

        if (method == "setCalibrationParam")
        {
            std::string calId;
            float calVal = 0.0f;
            if (args.isArray() && args.size() >= 2)
            {
                calId  = args[0].getWithDefault<std::string>("");
                calVal = static_cast<float>(args[1].getWithDefault<double>(0.0));
            }
            calValues_[calId] = calVal;
            if (calId == "numVoices")
                core_.setParam(FlatParamStore::kNumVoices, calVal);
            else if (calId == "midiChannel")
                core_.setParam(FlatParamStore::kMidiChannel, std::max(1.0f, calVal));
            else if (calId == "benderRange")
                core_.setParam(FlatParamStore::kBenderRange, calVal);
            else if (calId == "midiFunction")
                core_.setParam(FlatParamStore::kMidiFunction, calVal);
            else if (calId == "sustainPedalInvert")
                core_.setParam(FlatParamStore::kSustainInverted, calVal);
            else if (calId == "calibrationProfile")
                applyProfileRouting(static_cast<int>(std::lround(calVal)));

            std::vector<std::string> evs;
            evs.push_back(makeEventJson("parameterSetUpdate", buildNormalizedStateJson(false)));
            return wrapWithEvents(evs, "true");
        }

        if (method == "serviceAction")
        {
            if (argsJson.find("calibrationTableState") != std::string_view::npos)
            {
                return wrapWithEvents(
                    {makeEventJson("onCustomTableState", "{\"dacHz\":false,\"vcaGain\":false,\"lfoSpeed\":false,\"lfoRamp\":false,\"subLevel\":false}")},
                    "{\"ok\":true}");
            }
            return R"({"ok":true})";
        }

        if (method == "setTargetModel")
        {
            int model = 0;
            if (args.isArray() && args.size() >= 1)
                model = args[0].getWithDefault<int>(0);
            else if (args.isInt32() || args.isInt64() || args.isFloat32() || args.isFloat64())
                model = args.getWithDefault<int>(0);

            applyTargetModel(model);
            std::vector<std::string> evs;
            evs.push_back(makeEventJson(
                "onProductNameUpdate",
                "{\"name\":\"" + jsonEscape(productNameForModel(targetModel_)) + "\",\"targetModel\":" + std::to_string(targetModel_) + "}"));
            evs.push_back(makeEventJson("parameterSetUpdate", buildNormalizedStateJson(false)));
            return wrapWithEvents(evs, "true");
        }

        if (method == "loadPreset")
        {
            int idx = 0;
            if (args.isArray() && args.size() >= 1)
                idx = args[0].getWithDefault<int>(0);

            const int groupIdx = std::max(0, idx / 64) % static_cast<int>(libraries_.size());
            const int patchIdx = std::max(0, idx % 64);
            applyPresetFromLibrary(groupIdx, patchIdx);
            return wrapWithEvents(buildPatchSyncEvents(), "true");
        }

        if (method == "loadLibraryPreset")
        {
            int libIdx  = 0;
            int prstIdx = 0;
            if (args.isArray() && args.size() >= 2)
            {
                libIdx  = args[0].getWithDefault<int>(0);
                prstIdx = args[1].getWithDefault<int>(0);
            }
            applyPresetFromLibrary(libIdx, prstIdx);
            return wrapWithEvents(buildPatchSyncEvents(), "true");
        }

        if (method == "selectLibrary")
        {
            int libIdx = 0;
            if (args.isArray() && args.size() >= 1)
                libIdx = args[0].getWithDefault<int>(0);
            if (libIdx >= 0 && libIdx < static_cast<int>(libraries_.size()))
                currentLib_ = libIdx;
            return R"({"ok":true})";
        }

        if (method == "getBrowserData")
        {
            return buildBrowserDataJson();
        }

        if (method == "setFavorite")
        {
            if (args.isArray() && args.size() >= 3)
            {
                const int libIdx  = args[0].getWithDefault<int>(-1);
                const int prstIdx = args[1].getWithDefault<int>(-1);
                const bool fav    = args[2].getWithDefault<bool>(false);
                if (libIdx >= 0 && libIdx < static_cast<int>(libraries_.size()) &&
                    prstIdx >= 0 && prstIdx < static_cast<int>(libraries_[libIdx].patches.size()))
                {
                    libraries_[libIdx].patches[prstIdx].favorite = fav;
                }
            }
            return "true";
        }

        if (method == "updateMetadata")
        {
            if (args.isArray() && args.size() >= 6)
            {
                const int libIdx  = args[0].getWithDefault<int>(-1);
                const int prstIdx = args[1].getWithDefault<int>(-1);
                if (libIdx >= 0 && libIdx < static_cast<int>(libraries_.size()) &&
                    prstIdx >= 0 && prstIdx < static_cast<int>(libraries_[libIdx].patches.size()))
                {
                    auto& p  = libraries_[libIdx].patches[prstIdx];
                    p.name   = args[2].getWithDefault<std::string>(p.name);
                    p.author = args[3].getWithDefault<std::string>(p.author);
                    p.tags   = args[4].getWithDefault<std::string>(p.tags);
                    p.notes  = args[5].getWithDefault<std::string>(p.notes);
                }
            }
            return "true";
        }

        if (method == "savePresetDetailed")
        {
            if (args.isArray() && args.size() >= 2)
            {
                const int libIdx  = args[0].getWithDefault<int>(currentLib_);
                const int prstIdx = args[1].getWithDefault<int>(currentPatch_);
                saveCurrentIntoSlot(libIdx, prstIdx, "");
            }
            return "true";
        }

        if (method == "saveAsNewPresetDetailed")
        {
            const int userLib        = static_cast<int>(libraries_.size()) - 1;
            const std::string name   = (args.isArray() && args.size() >= 1) ? args[0].getWithDefault<std::string>("User Patch") : "User Patch";
            const std::string cat    = (args.isArray() && args.size() >= 2) ? args[1].getWithDefault<std::string>("User") : "User";
            const std::string author = (args.isArray() && args.size() >= 3) ? args[2].getWithDefault<std::string>("ABD USER") : "ABD USER";
            const std::string tags   = (args.isArray() && args.size() >= 4) ? args[3].getWithDefault<std::string>("") : "";
            const std::string notes  = (args.isArray() && args.size() >= 5) ? args[4].getWithDefault<std::string>("") : "";
            PresetEntry entry;
            entry.name     = name;
            entry.category = cat;
            entry.author   = author;
            entry.tags     = tags;
            entry.notes    = notes;
            captureStoreIntoEntry(entry);
            libraries_[userLib].patches.push_back(entry);
            currentLib_   = userLib;
            currentPatch_ = static_cast<int>(libraries_[userLib].patches.size()) - 1;
            return wrapWithEvents(buildPatchSyncEvents(), "true");
        }

        if (method == "switchAB")
        {
            const std::string nextSlot = (args.isArray() && args.size() >= 1) ? args[0].getWithDefault<std::string>("A") : (slotAB_ == "A" ? "B" : "A");
            if (nextSlot != slotAB_)
            {
                captureStoreIntoEntry(abSlots_[slotAB_ == "A" ? 0 : 1]);
                slotAB_ = nextSlot;
                applyEntryToStore(abSlots_[slotAB_ == "A" ? 0 : 1]);
            }
            return wrapWithEvents(buildPatchSyncEvents(), "true");
        }

        if (method == "copyAB")
        {
            const int src = (slotAB_ == "A") ? 0 : 1;
            const int dst = 1 - src;
            captureStoreIntoEntry(abSlots_[src]);
            abSlots_[dst] = abSlots_[src];
            return wrapWithEvents({makeEventJson("onLCDUpdate", "\"COPIED " + slotAB_ + " TO " + (src == 0 ? "B" : "A") + "\"")}, "true");
        }

        if (method == "menuAction")
        {
            const std::string action = (args.isArray() && args.size() >= 1) ? args[0].getWithDefault<std::string>("") : "";
            return handleMenuAction(action);
        }

        if (method == "getLibraryPath")
        {
            return "\"\"";
        }

        if (method == "analyzeTapeWavBase64")
        {
            const std::string fileName   = (args.isArray() && args.size() >= 1) ? args[0].getWithDefault<std::string>("tape.wav") : "tape.wav";
            const std::string b64        = (args.isArray() && args.size() >= 2) ? args[1].getWithDefault<std::string>("") : "";
            const auto bytes             = abd::junio601::tape_helper::decodeBase64(b64);
            lastTapeFileName_            = fileName;
            lastTapeReport_              = JunoTapeDecoder::analyzeWavBytes(bytes.data(), bytes.size());
            const std::string reportJson = JunoTapeDecoder::reportToSmartImportJson(lastTapeReport_, lastTapeFileName_);
            return wrapWithEvents({makeEventJson("onSmartImportResult", reportJson)}, reportJson);
        }

        if (method == "confirmTapeImport")
        {
            const int requestedIdx = (args.isArray() && args.size() >= 1) ? args[0].getWithDefault<int>(lastTapeReport_.winnerIndex) : lastTapeReport_.winnerIndex;
            if (!lastTapeReport_.success || lastTapeReport_.candidates.empty())
                return R"({"success":false,"message":"No decoded tape data available."})";
            const int cIdx   = std::clamp(requestedIdx, 0, static_cast<int>(lastTapeReport_.candidates.size()) - 1);
            const auto& cand = lastTapeReport_.candidates[static_cast<std::size_t>(cIdx)];
            if (cand.patches.empty())
                return R"({"success":false,"message":"Selected tape decoder found 0 patches."})";

            PresetLibrary importedLib;
            importedLib.name = "Tape - " + std::filesystem::path(lastTapeFileName_).stem().string();
            for (std::size_t i = 0; i < cand.patches.size(); ++i)
            {
                const std::string pName = "TAPE " + std::to_string((i / 8) + 1) + std::to_string((i % 8) + 1);
                const auto raw          = abd::junio601::tape_helper::toJunoPatch(cand.patches[i], pName.c_str());
                importedLib.patches.push_back(decodeJunoPatch(raw, pName, "Tape Import", "Cassette FSK", cand.isJuno60 ? "Juno-60" : "Juno-106", cand.isJuno60));
            }
            const int newLibIdx = static_cast<int>(libraries_.size());
            libraries_.push_back(std::move(importedLib));
            applyPresetFromLibrary(newLibIdx, 0);
            auto evs                  = buildPatchSyncEvents();
            const std::string resJson = "{\"success\":true,\"message\":\"Imported " + std::to_string(cand.patches.size()) + " patches from tape.\"}";
            evs.push_back(makeEventJson("onImportResult", resJson));
            return wrapWithEvents(evs, resJson);
        }

        return "{}";
    }

private:
    void initLibraries()
    {
        libraries_.clear();

        // Group A (0): Juno-106 Factory A (slots 0..63)
        PresetLibrary libA;
        libA.name = "A - Juno 106 Factory A";
        for (int i = 0; i < 64; ++i)
        {
            const auto& raw = junoFactoryPatches[i];
            libA.patches.push_back(decodeJunoPatch(raw, raw.name, "Factory 106", "Roland", "Juno-106", false));
        }
        libraries_.push_back(std::move(libA));

        // Group B (1): Juno-106 Factory B (slots 64..127)
        PresetLibrary libB;
        libB.name = "B - Juno 106 Factory B";
        for (int i = 0; i < 64; ++i)
        {
            const auto& raw = junoFactoryPatches[64 + i];
            libB.patches.push_back(decodeJunoPatch(raw, raw.name, "Factory 106", "Roland", "Juno-106", false));
        }
        libraries_.push_back(std::move(libB));

        // Group C (2): Juno-60 Factory (56 patches padded to 64)
        PresetLibrary lib60;
        lib60.name = "C - Juno 60 Factory";
        for (int i = 0; i < kNumJuno60FactoryPatches; ++i)
        {
            const auto& raw = juno60FactoryPatches[i];
            lib60.patches.push_back(decodeJunoPatch(raw, raw.name, "Factory 60", "Roland", "Juno-60", true));
        }
        libraries_.push_back(std::move(lib60));

        // Group D (3): David Churcher Custom Collection (83 patches)
        PresetLibrary libDc;
        libDc.name = "D - David Churcher";
        for (int i = 0; i < kNumDavidChurcherPatches; ++i)
        {
            const auto& raw = davidChurcherPatches[i];
            libDc.patches.push_back(decodeJunoPatch(raw, raw.name, "Custom", "David Churcher", "Classic", false));
        }
        libraries_.push_back(std::move(libDc));

        // Group E (4): User Library
        PresetLibrary libUser;
        libUser.name = "User";
        for (int i = 0; i < 8; ++i)
        {
            const auto& raw = junoFactoryPatches[i];
            libUser.patches.push_back(decodeJunoPatch(raw, "User " + std::to_string(i + 1), "User", "ABD USER", "User", false));
        }
        libraries_.push_back(std::move(libUser));

        for (const auto& def : kCalibrationDefs)
            calValues_[def.id] = def.defaultValue;
    }

    void captureStoreIntoEntry(PresetEntry& entry) const
    {
        const auto& store = core_.getParamStore();
        for (int i = 0; i < FlatParamStore::kNumParams; ++i)
            entry.normValues[static_cast<std::size_t>(i)] = getNormValue(store, i);
    }

    void applyEntryToStore(const PresetEntry& entry)
    {
        for (int i = 0; i < FlatParamStore::kNumParams; ++i)
            core_.setParamNormalized(i, entry.normValues[static_cast<std::size_t>(i)]);
        lastPresetName_ = entry.name;
    }

    void applyPresetFromLibrary(int libIdx, int prstIdx)
    {
        if (libraries_.empty())
            return;
        currentLib_         = std::clamp(libIdx, 0, static_cast<int>(libraries_.size()) - 1);
        const auto& patches = libraries_[static_cast<std::size_t>(currentLib_)].patches;
        if (patches.empty())
            return;
        currentPatch_ = std::clamp(prstIdx, 0, static_cast<int>(patches.size()) - 1);
        applyEntryToStore(patches[static_cast<std::size_t>(currentPatch_)]);
        abSlots_[slotAB_ == "A" ? 0 : 1] = patches[static_cast<std::size_t>(currentPatch_)];
    }

    void saveCurrentIntoSlot(int libIdx, int prstIdx, const std::string& overrideName)
    {
        if (libIdx < 0 || libIdx >= static_cast<int>(libraries_.size()))
            return;
        auto& patches = libraries_[static_cast<std::size_t>(libIdx)].patches;
        if (prstIdx < 0 || prstIdx >= static_cast<int>(patches.size()))
            return;
        captureStoreIntoEntry(patches[static_cast<std::size_t>(prstIdx)]);
        if (!overrideName.empty())
            patches[static_cast<std::size_t>(prstIdx)].name = overrideName;
        lastPresetName_ = patches[static_cast<std::size_t>(prstIdx)].name;
    }

    void applyProfileRouting(int profile)
    {
        // 0=J6, 1=J60, 2=J106, 3=SuperSix
        calValues_["calibrationProfile"] = static_cast<float>(std::clamp(profile, 0, 3));
        const float routingNorm          = (profile == 0) ? 0.0f : (profile == 1 ? 0.5f : 1.0f);
        core_.setParamNormalized(FlatParamStore::kModelDCO, routingNorm);
        core_.setParamNormalized(FlatParamStore::kModelHPF, routingNorm);
        core_.setParamNormalized(FlatParamStore::kModelVCF, routingNorm);
        core_.setParamNormalized(FlatParamStore::kModelADSR, routingNorm);
        core_.setParamNormalized(FlatParamStore::kModelChorus, routingNorm);
        core_.setParamNormalized(FlatParamStore::kModelArp, (profile == 3) ? 0.5f : routingNorm);
        core_.setParamNormalized(FlatParamStore::kModelPoly, routingNorm);
        core_.setParamNormalized(FlatParamStore::kModelPorta, routingNorm);
        core_.setParamNormalized(FlatParamStore::kModelUnison, routingNorm);
    }

    void applyTargetModel(int model)
    {
        targetModel_ = std::clamp(model, 0, 3);
        core_.setTargetModel(targetModel_);
        if (targetModel_ == 0)
            applyProfileRouting(3);
        else if (targetModel_ == 1)
            applyProfileRouting(2);
        else if (targetModel_ == 2)
            applyProfileRouting(1);
        else
            applyProfileRouting(0);
    }

    std::string buildNormalizedStateJson(bool includeMeta) const
    {
        const auto& store = core_.getParamStore();
        std::ostringstream os;
        os << "{";
        for (int i = 0; i < FlatParamStore::kNumParams; ++i)
        {
            if (i > 0) os << ",";
            const char* id = FlatParamStore::kMeta[static_cast<std::size_t>(i)].id;
            os << "\"" << id << "\":" << getNormValue(store, i);
        }
        // Provide legacy UI alias mirrors so syncUI() updates legacy widgets too
        os << ",\"subOscLevel\":" << getNormValue(store, FlatParamStore::kSubOsc);
        os << ",\"hpfCutoff\":" << getNormValue(store, FlatParamStore::kHpfFreq);
        os << ",\"pwmAmount\":" << getNormValue(store, FlatParamStore::kPwm);
        if (includeMeta)
        {
            os << ",\"_targetModel\":" << targetModel_
               << ",\"_library\":" << currentLib_
               << ",\"_preset\":" << currentPatch_;
        }
        os << "}";
        return os.str();
    }

    std::string buildSysExHex() const
    {
        const auto& store = core_.getParamStore();
        auto to7Bit       = [&](int id) -> std::uint8_t {
            return static_cast<std::uint8_t>(std::clamp(static_cast<int>(std::lround(getNormValue(store, id) * 127.0f)), 0, 127));
        };

        std::array<std::uint8_t, 23> syx{};
        syx[0]  = 0xF0;
        syx[1]  = 0x41;
        syx[2]  = 0x30;
        syx[3]  = 0x00;
        syx[4]  = to7Bit(FlatParamStore::kLfoRate);
        syx[5]  = to7Bit(FlatParamStore::kLfoDelay);
        syx[6]  = to7Bit(FlatParamStore::kLfoToDCO);
        syx[7]  = to7Bit(FlatParamStore::kPwm);
        syx[8]  = to7Bit(FlatParamStore::kNoise);
        syx[9]  = to7Bit(FlatParamStore::kVcfFreq);
        syx[10] = to7Bit(FlatParamStore::kResonance);
        syx[11] = to7Bit(FlatParamStore::kEnvAmount);
        syx[12] = to7Bit(FlatParamStore::kLfoToVCF);
        syx[13] = to7Bit(FlatParamStore::kKybdTracking);
        syx[14] = to7Bit(FlatParamStore::kVcaLevel);
        syx[15] = to7Bit(FlatParamStore::kAttack);
        syx[16] = to7Bit(FlatParamStore::kDecay);
        syx[17] = to7Bit(FlatParamStore::kSustain);
        syx[18] = to7Bit(FlatParamStore::kRelease);
        syx[19] = to7Bit(FlatParamStore::kSubOsc);

        std::uint8_t sw1 = 0;
        const int rng    = static_cast<int>(std::lround(core_.getParam(FlatParamStore::kDcoRange)));
        sw1 |= (rng == 0) ? 0x01u : (rng == 1 ? 0x02u : 0x04u);
        if (core_.getParam(FlatParamStore::kPulseOn) > 0.5f) sw1 |= 0x08u;
        if (core_.getParam(FlatParamStore::kSawOn) > 0.5f) sw1 |= 0x10u;
        const bool c1 = core_.getParam(FlatParamStore::kChorus1) > 0.5f;
        const bool c2 = core_.getParam(FlatParamStore::kChorus2) > 0.5f;
        if (!c1 && !c2)
            sw1 |= 0x20u;
        else if (c1)
            sw1 |= 0x40u;

        std::uint8_t sw2 = 0;
        if (static_cast<int>(std::lround(core_.getParam(FlatParamStore::kPwmMode))) >= 1) sw2 |= 0x01u;
        if (core_.getParam(FlatParamStore::kVcfPolarity) > 0.5f) sw2 |= 0x02u;
        if (core_.getParam(FlatParamStore::kVcaMode) > 0.5f) sw2 |= 0x04u;
        const int hpfBits = std::clamp(3 - static_cast<int>(std::lround(core_.getParam(FlatParamStore::kHpfFreq))), 0, 3);
        sw2 |= static_cast<std::uint8_t>(hpfBits << 3);

        syx[20] = sw1;
        syx[21] = sw2;
        syx[22] = 0xF7;

        std::ostringstream os;
        os << std::hex << std::uppercase << std::setfill('0');
        for (std::size_t i = 0; i < syx.size(); ++i)
        {
            if (i > 0) os << ' ';
            os << std::setw(2) << static_cast<int>(syx[i]);
        }
        return os.str();
    }

    std::string buildCalibrationParamsJson() const
    {
        std::ostringstream os;
        os << "[";
        for (std::size_t i = 0; i < kCalibrationDefs.size(); ++i)
        {
            const auto& d      = kCalibrationDefs[i];
            auto it            = calValues_.find(d.id);
            const float curVal = (it != calValues_.end()) ? it->second : d.defaultValue;
            if (i > 0) os << ",";
            os << "{"
               << "\"id\":\"" << jsonEscape(d.id) << "\","
               << "\"label\":\"" << jsonEscape(d.label) << "\","
               << "\"category\":\"" << jsonEscape(d.category) << "\","
               << "\"unit\":\"" << jsonEscape(d.unit) << "\","
               << "\"tooltip\":\"" << jsonEscape(d.tooltip) << "\","
               << "\"defaultValue\":" << d.defaultValue << ","
               << "\"currentValue\":" << curVal << ","
               << "\"minValue\":" << d.minValue << ","
               << "\"maxValue\":" << d.maxValue << ","
               << "\"stepSize\":" << d.stepSize
               << "}";
        }
        os << "]";
        return os.str();
    }

    std::string buildBrowserDataJson() const
    {
        std::ostringstream os;
        os << "{\"libraries\":[";
        for (std::size_t li = 0; li < libraries_.size(); ++li)
        {
            const auto& lib = libraries_[li];
            if (li > 0) os << ",";
            os << "{\"name\":\"" << jsonEscape(lib.name) << "\",\"index\":" << li << ",\"patches\":[";
            for (std::size_t pi = 0; pi < lib.patches.size(); ++pi)
            {
                const auto& p = lib.patches[pi];
                if (pi > 0) os << ",";
                os << "{\"name\":\"" << jsonEscape(p.name) << "\","
                   << "\"category\":\"" << jsonEscape(p.category) << "\","
                   << "\"author\":\"" << jsonEscape(p.author) << "\","
                   << "\"tags\":\"" << jsonEscape(p.tags) << "\","
                   << "\"notes\":\"" << jsonEscape(p.notes) << "\","
                   << "\"favorite\":" << (p.favorite ? "true" : "false") << ","
                   << "\"index\":" << pi << ",\"data\":{";
                for (int k = 0; k < FlatParamStore::kNumParams; ++k)
                {
                    if (k > 0) os << ",";
                    os << "\"" << FlatParamStore::kMeta[static_cast<std::size_t>(k)].id << "\":"
                       << p.normValues[static_cast<std::size_t>(k)];
                }
                os << "}}";
            }
            os << "]}";
        }
        os << "],\"categories\":[\"All\",\"Factory 106\",\"Factory 60\",\"Custom\",\"User\"]}";
        return os.str();
    }

    static std::string makeEventJson(std::string_view eventName, std::string_view dataJson)
    {
        return "{\"event\":\"" + jsonEscape(eventName) + "\",\"data\":" + std::string(dataJson) + "}";
    }

    static std::string wrapWithEvents(const std::vector<std::string>& events, std::string_view resultJson)
    {
        std::ostringstream os;
        os << "{\"__abdEvents\":[";
        for (std::size_t i = 0; i < events.size(); ++i)
        {
            if (i > 0) os << ",";
            os << events[i];
        }
        os << "],\"result\":" << resultJson << "}";
        return os.str();
    }

    std::vector<std::string> buildPatchSyncEvents() const
    {
        const int bank  = (currentPatch_ / 8) + 1;
        const int patch = (currentPatch_ % 8) + 1;
        std::vector<std::string> evs;
        evs.push_back(makeEventJson(
            "onBankPatchUpdate",
            "{\"group\":" + std::to_string(currentLib_) + ",\"bank\":" + std::to_string(bank) + ",\"patch\":" + std::to_string(patch) + "}"));
        evs.push_back(makeEventJson("onLCDUpdate", "\"" + jsonEscape(lastPresetName_) + "\""));
        evs.push_back(makeEventJson("parameterSetUpdate", buildNormalizedStateJson(false)));
        evs.push_back(makeEventJson("onSysExUpdate", "\"" + jsonEscape(buildSysExHex()) + "\""));
        evs.push_back(makeEventJson("onLCDStatusUpdate", "{\"lc\":false,\"ab\":\"" + slotAB_ + "\",\"wip\":0}"));
        return evs;
    }

    std::vector<std::string> buildFullSyncEvents() const
    {
        auto evs = buildPatchSyncEvents();
        evs.push_back(makeEventJson("onVersionUpdate", "\"1.3.0 (Native Dry C++20)\""));
        evs.push_back(makeEventJson(
            "onProductNameUpdate",
            "{\"name\":\"" + jsonEscape(productNameForModel(targetModel_)) + "\",\"targetModel\":" + std::to_string(targetModel_) + "}"));
        evs.push_back(makeEventJson("onDelayBPMUpdate", std::to_string(hostBpm_.load(std::memory_order_relaxed))));
        return evs;
    }

    std::string handleMenuAction(std::string_view action)
    {
        const int libSize = libraries_.empty() ? 1 : static_cast<int>(libraries_[static_cast<std::size_t>(currentLib_)].patches.size());
        if (action == "handleBankInc")
        {
            applyPresetFromLibrary(currentLib_, (currentPatch_ + 8) % libSize);
            return wrapWithEvents(buildPatchSyncEvents(), "true");
        }
        if (action == "handleBankDec")
        {
            applyPresetFromLibrary(currentLib_, (currentPatch_ - 8 + libSize) % libSize);
            return wrapWithEvents(buildPatchSyncEvents(), "true");
        }
        if (action == "handlePatchInc")
        {
            applyPresetFromLibrary(currentLib_, (currentPatch_ + 1) % libSize);
            return wrapWithEvents(buildPatchSyncEvents(), "true");
        }
        if (action == "handlePatchDec")
        {
            applyPresetFromLibrary(currentLib_, (currentPatch_ - 1 + libSize) % libSize);
            return wrapWithEvents(buildPatchSyncEvents(), "true");
        }
        if (action == "handleManual")
        {
            applyPresetFromLibrary(currentLib_, 0);
            return wrapWithEvents(buildPatchSyncEvents(), "true");
        }
        if (action == "handleRandomize")
        {
            static std::uint32_t rng = 0x6010106u;
            auto nextRand01          = [&]() -> float {
                rng = rng * 1664525u + 1013904223u;
                return static_cast<float>((rng >> 8) & 0xFFFFu) / 65535.0f;
            };
            constexpr int kRandIds[] = {
                FlatParamStore::kLfoRate, FlatParamStore::kLfoDelay, FlatParamStore::kLfoToDCO,
                FlatParamStore::kPwm, FlatParamStore::kSubOsc, FlatParamStore::kNoise,
                FlatParamStore::kVcfFreq, FlatParamStore::kResonance, FlatParamStore::kEnvAmount,
                FlatParamStore::kLfoToVCF, FlatParamStore::kKybdTracking, FlatParamStore::kAttack,
                FlatParamStore::kDecay, FlatParamStore::kSustain, FlatParamStore::kRelease};
            for (int id : kRandIds)
                core_.setParamNormalized(id, nextRand01());
            core_.setParamNormalized(FlatParamStore::kSawOn, nextRand01() > 0.35f ? 1.0f : 0.0f);
            core_.setParamNormalized(FlatParamStore::kPulseOn, nextRand01() > 0.35f ? 1.0f : 0.0f);
            lastPresetName_ = "RANDOMIZED";
            return wrapWithEvents(buildPatchSyncEvents(), "true");
        }
        if (action == "panic")
        {
            allNotesOff();
            return wrapWithEvents({makeEventJson("onLCDUpdate", "\"PANIC: ALL NOTES OFF\"")}, "true");
        }
        if (action == "handleTest")
        {
            noteOn(60, 0.85f);
            noteOn(64, 0.85f);
            noteOn(67, 0.85f);
            return wrapWithEvents({makeEventJson("onLCDUpdate", "\"TEST CHORD C-E-G\"")}, "true");
        }
        if (action == "getUserName")
        {
            return "\"ABD USER\"";
        }
        if (action == "showBrowser")
        {
            return wrapWithEvents({makeEventJson("showModal", "\"browser\"")}, "true");
        }
        if (action == "handleAbout")
        {
            return wrapWithEvents({makeEventJson("showModal", "\"about\"")}, "true");
        }
        if (action == "handleLoadTape")
        {
            return wrapWithEvents({makeEventJson("onRequestTapeFilePicker", "true")}, "true");
        }
        return R"({"ok":true})";
    }

    CalibrationSettings calSettings_{false, false};
    SynthEngineCore core_;
    abd::plugin::SpscQueue<abd::synth::MidiEvent, 1024> midiQueue_;
    double sampleRate_{48000.0};
    int blockSize_{512};
    std::atomic<double> hostBpm_{120.0};

    int targetModel_{0};
    int currentLib_{0};
    int currentPatch_{0};
    std::string slotAB_{"A"};
    std::string lastPresetName_{"A11 Brass Set 1"};
    std::vector<PresetLibrary> libraries_;
    std::array<PresetEntry, 2> abSlots_{};
    std::map<std::string, float> calValues_;
    abd::tape::TapeAnalysisReport lastTapeReport_{};
    std::string lastTapeFileName_{"tape.wav"};
};

} // namespace

namespace abd::plugin
{

const PluginDescriptor& getPluginDescriptor()
{
    static const PluginDescriptor desc{
        "com.abdsynths.abdjunio601",
        "ABDJUNiO601",
        "ABD Synths",
        "https://abdsynths.com",
        "1.3.0",
        "ABDJUNiO601 Polyphonic Synthesizer",
        'JUNO',
        1280,
        800,
        true,
        true};
    return desc;
}

std::unique_ptr<IPluginEngine> createPluginEngine()
{
    return std::make_unique<JunioPluginEngine>();
}

} // namespace abd::plugin
