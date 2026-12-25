#include "../Synth/J106DACHzTable.h"
#include "../Synth/J106VCATable.h"
#include "CalibrationSettings.h"
#include "LfoTables.h"
#include <algorithm>
#include <cstring>

CalibrationSettings::CalibrationSettings(bool /*loadUserConfig*/, bool /*persistOnDestroy*/)
{
    customDacTable.fill(0.0f);
    customVcaTable.fill(0.0f);
    customLfoSpeedTable.fill(0);
    customLfoRampTable.fill(0);
    customSubLevelTable.fill(0.0f);
}

CalibrationSettings::~CalibrationSettings() = default;

std::string CalibrationSettings::getConfigFile() const
{
    return {};
}

float CalibrationSettings::getValue(std::string_view id) const
{
    if (id == "sawMixAmp") return 0.60f;
    if (id == "pulseMixAmp") return 0.50f;
    if (id == "subMixAmp") return 0.75f;
    if (id == "noiseMixAmp") return 1.20f;
    if (id == "audioTaperScale") return 3.0f;
    if (id == "oscSwitchRampMs") return 1.45f;
    if (id == "dcoSawCurvature") return 0.15f;
    if (id == "lfoAccumMax") return 8191.0f;
    if (id == "lfoHoldoffThresh") return 16384.0f;
    if (id == "vcfEnvRange") return 2.0f;
    if (id == "vcfResPolK") return 1.24f;
    if (id == "chorusFilterCutoff") return 8000.0f;
    return 0.0f;
}

float CalibrationSettings::getDacHz(int index) const
{
    const int idx = std::clamp(index, 0, 4095);
    if (hasCustomDacTable)
        return customDacTable[static_cast<size_t>(idx)];
    return static_cast<float>(kr106::kV4Hz[static_cast<size_t>(idx)]);
}

float CalibrationSettings::getVcaGain(int index) const
{
    const int idx = std::clamp(index, 0, 255);
    if (hasCustomVcaTable)
        return customVcaTable[static_cast<size_t>(idx)];
    return kr106::kVCATableHW[static_cast<size_t>(idx)];
}

uint16_t CalibrationSettings::getLfoSpeedCoeff(int index) const
{
    const int idx = std::clamp(index, 0, LfoTables::kLfoSpeedTableSize - 1);
    if (hasCustomLfoSpeedTable)
        return customLfoSpeedTable[static_cast<size_t>(idx)];
    return LfoTables::getLfoSpeedCoeff(idx);
}

uint16_t CalibrationSettings::getLfoRampIncrement(int index) const
{
    const int idx = std::clamp(index, 0, LfoTables::kLfoRampTableSize - 1);
    if (hasCustomLfoRampTable)
        return customLfoRampTable[static_cast<size_t>(idx)];
    return LfoTables::getLfoRampIncrement(idx);
}

float CalibrationSettings::getSubLevel(int index) const
{
    const int idx = std::clamp(index, 0, 10);
    if (hasCustomSubLevelTable)
        return customSubLevelTable[static_cast<size_t>(idx)];
    return static_cast<float>(idx) * 0.1f;
}
