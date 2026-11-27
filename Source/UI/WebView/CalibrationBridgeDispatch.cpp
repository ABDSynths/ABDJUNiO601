#include "CalibrationBridgeDispatch.h"

namespace BridgeService
{
namespace
{

/** El payload de `onCustomTableCleared`: el codigo de la tabla que se borro. */
juce::var reprKey(juce::String key)
{
    juce::DynamicObject::Ptr obj = new juce::DynamicObject();
    obj->setProperty("table", key);
    return juce::var(obj.get());
}

} // namespace

juce::var calibrationRecoveryStatusPayload(CalibrationSettings& calibrations)
{
    juce::DynamicObject::Ptr obj = new juce::DynamicObject();
    obj->setProperty("pending", calibrations.hasUnreadableProfile());
    return juce::var(obj.get());
}

juce::var calibrationTableStatePayload(CalibrationSettings& calibrations)
{
    juce::DynamicObject::Ptr obj = new juce::DynamicObject();
    obj->setProperty("dacHz", calibrations.hasCustomDacTable);
    obj->setProperty("vcaGain", calibrations.hasCustomVcaTable);
    obj->setProperty("lfoSpeed", calibrations.hasCustomLfoSpeedTable);
    obj->setProperty("lfoRamp", calibrations.hasCustomLfoRampTable);
    obj->setProperty("subLevel", calibrations.hasCustomSubLevelTable);
    return juce::var(obj.get());
}

const CalibrationActionEntry* findCalibrationAction(const juce::String& action) noexcept
{
    for (const auto& entry : calibrationActions)
        if (action == entry.name)
            return &entry;

    return nullptr;
}

bool handleCalibrationAction(CalibrationActionId action,
                             const juce::DynamicObject& args,
                             CalibrationSettings& calibrations,
                             const CalibrationDispatchToJS& dispatchToJS)
{
    switch (action)
    {
        case CalibrationActionId::acceptRecoveredProfile: {
            const bool ok = calibrations.acceptRecoveredProfile();

            juce::Logger::writeToLog(ok ? "[JUNiO] Recovered calibration profile accepted"
                                        : "[JUNiO] Recovered calibration profile could not be saved");

            juce::DynamicObject::Ptr state = new juce::DynamicObject();
            state->setProperty("ok", ok);
            state->setProperty("pending", calibrations.hasUnreadableProfile());
            dispatchToJS("onCalibrationRecoveredProfile", juce::var(state.get()));
            return true;
        }

        case CalibrationActionId::resetToFactory:
            calibrations.resetToDefaults();
            return true;

        case CalibrationActionId::hardResetToProfile:
            calibrations.hardResetToProfile((int)args.getProperty("profile"));
            return true;

        case CalibrationActionId::resetParam:
            calibrations.resetParam(args.getProperty("id").toString().toStdString());
            return true;

        case CalibrationActionId::resetCategory:
            calibrations.resetCategory(args.getProperty("category").toString().toStdString());
            return true;

        case CalibrationActionId::calibrationRecoveryStatus:
            dispatchToJS("onCalibrationRecoveryStatus", calibrationRecoveryStatusPayload(calibrations));
            return true;

        case CalibrationActionId::calibrationTableState:
            dispatchToJS("onCustomTableState", calibrationTableStatePayload(calibrations));
            return true;

        case CalibrationActionId::clearCustomDacTable:
            calibrations.clearCustomDacTable();
            dispatchToJS("onCustomTableCleared", reprKey("dacHz"));
            return true;

        case CalibrationActionId::clearCustomVcaTable:
            calibrations.clearCustomVcaTable();
            dispatchToJS("onCustomTableCleared", reprKey("vcaGain"));
            return true;

        case CalibrationActionId::clearCustomLfoSpeedTable:
            calibrations.clearCustomLfoSpeedTable();
            dispatchToJS("onCustomTableCleared", reprKey("lfoSpeed"));
            return true;

        case CalibrationActionId::clearCustomLfoRampTable:
            calibrations.clearCustomLfoRampTable();
            dispatchToJS("onCustomTableCleared", reprKey("lfoRamp"));
            return true;

        case CalibrationActionId::clearCustomSubLevelTable:
            calibrations.clearCustomSubLevelTable();
            dispatchToJS("onCustomTableCleared", reprKey("subLevel"));
            return true;

        case CalibrationActionId::testVoice:
        case CalibrationActionId::stopVoiceTest:
        case CalibrationActionId::sweepVCF:
        case CalibrationActionId::playTestScale:
        case CalibrationActionId::onTestScaleState:
        case CalibrationActionId::exportCalibration:
        case CalibrationActionId::importCalibration:
        case CalibrationActionId::hpfCycle:
        case CalibrationActionId::chorusCycle:
        case CalibrationActionId::autoTuneVCF:
        case CalibrationActionId::toggleRecord:
        case CalibrationActionId::onRecordingState:
        case CalibrationActionId::importDacTable:
        case CalibrationActionId::exportDacTable:
        case CalibrationActionId::importVcaTable:
        case CalibrationActionId::exportVcaTable:
        case CalibrationActionId::importLfoSpeedTable:
        case CalibrationActionId::exportLfoSpeedTable:
        case CalibrationActionId::importLfoRampTable:
        case CalibrationActionId::exportLfoRampTable:
        case CalibrationActionId::importSubLevelTable:
        case CalibrationActionId::exportSubLevelTable:
        case CalibrationActionId::none:
            break;
    }

    return false;
}

} // namespace BridgeService
