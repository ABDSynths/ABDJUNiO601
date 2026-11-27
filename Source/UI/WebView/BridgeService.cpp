#include "BridgeService.h"
#include "../../Core/ABDSimpleJuno106AudioProcessor.h"
#include "../../Core/CalibrationSettings.h"
#include "../../Core/ServiceModeManager.h"
#include "CalibrationBridgeAction.h"

namespace
{

juce::var reprKey(juce::String key)
{
    juce::DynamicObject::Ptr obj = new juce::DynamicObject();
    obj->setProperty("table", key);
    return juce::var(obj.get());
}

juce::String describeImport(const Cal::ProfileImportResult& result)
{
    auto text = juce::String(Cal::toString(result.code));

    if (!result.table.empty())
    {
        text += " (" + juce::String(result.table);
        if (result.index >= 0)
            text += "[" + juce::String(result.index) + "]";
        text += ")";
    }

    if (!result.detail.empty())
        text += ": " + juce::String(result.detail);

    return text;
}

/** El bool no explica nada: la UI recibe el codigo, la tabla y el indice. */
juce::var importDiagnostic(const Cal::ProfileImportResult& result)
{
    juce::DynamicObject::Ptr obj = new juce::DynamicObject();
    obj->setProperty("ok", result.ok());
    obj->setProperty("code", juce::String(Cal::toString(result.code)));
    obj->setProperty("table", juce::String(result.table));
    obj->setProperty("index", result.index);
    obj->setProperty("message", juce::String(result.detail));
    return juce::var(obj.get());
}

} // namespace

namespace BridgeService
{

juce::var calibrationRecoveryStatus(ABDSimpleJuno106AudioProcessor& audioProcessor)
{
    juce::DynamicObject::Ptr obj = new juce::DynamicObject();
    obj->setProperty("pending",
                     audioProcessor.getCalibrationSettings().hasUnreadableProfile());
    return juce::var(obj.get());
}

juce::var calibrationTableState(ABDSimpleJuno106AudioProcessor& audioProcessor)
{
    auto& cal = audioProcessor.getCalibrationSettings();

    juce::DynamicObject::Ptr obj = new juce::DynamicObject();
    obj->setProperty("dacHz", cal.hasCustomDacTable);
    obj->setProperty("vcaGain", cal.hasCustomVcaTable);
    obj->setProperty("lfoSpeed", cal.hasCustomLfoSpeedTable);
    obj->setProperty("lfoRamp", cal.hasCustomLfoRampTable);
    obj->setProperty("subLevel", cal.hasCustomSubLevelTable);
    return juce::var(obj.get());
}

void serviceAction(
    ABDSimpleJuno106AudioProcessor& audioProcessor,
    std::unique_ptr<juce::FileChooser>& fileChooser,
    const juce::Array<juce::var>& args,
    const std::function<void(const juce::String&, const juce::var&)>& dispatchToJS,
    juce::WebBrowserComponent::NativeFunctionCompletion completion)
{
    if (args.size() >= 1)
    {
        auto obj = args[0].getDynamicObject();
        if (obj != nullptr)
        {
            juce::String action = obj->getProperty("action").toString();
            auto& smm           = audioProcessor.getServiceModeManager();

            // La recuperacion del perfil se atiende antes de la cadena: la
            // funcion reconoce el nombre de la accion y despacha su evento.
            if (handleAcceptRecoveredProfile(action,
                                             audioProcessor.getCalibrationSettings(),
                                             dispatchToJS))
            {
                completion({});
                return;
            }

            if (action == "testVoice")
                smm.setVoiceSolo((int)obj->getProperty("voice"));
            else if (action == "stopVoiceTest")
                smm.clearVoiceSolo();
            else if (action == "sweepVCF")
                smm.startVCFSweep();
            else if (action == "playTestScale")
            {
                if (smm.isTestScaleActive())
                    smm.stopAllTests();
                else
                    smm.startTestScale();
            }
            else if (action == "resetToFactory")
                audioProcessor.getCalibrationSettings().resetToDefaults();
            else if (action == "hardResetToProfile")
            {
                int profile = (int)obj->getProperty("profile");
                audioProcessor.getCalibrationSettings().hardResetToProfile(profile);
            }
            else if (action == "resetParam")
                audioProcessor.getCalibrationSettings().resetParam(obj->getProperty("id").toString().toStdString());
            else if (action == "resetCategory")
                audioProcessor.getCalibrationSettings().resetCategory(obj->getProperty("category").toString().toStdString());
            else if (action == "calibrationRecoveryStatus")
            {
                dispatchToJS("onCalibrationRecoveryStatus",
                             calibrationRecoveryStatus(audioProcessor));
            }
            else if (action == "calibrationTableState")
            {
                dispatchToJS("onCustomTableState", calibrationTableState(audioProcessor));
            }
            else if (action == "clearCustomDacTable")
            {
                audioProcessor.getCalibrationSettings().clearCustomDacTable();
                dispatchToJS("onCustomTableCleared", juce::var(reprKey("dacHz")));
            }
            else if (action == "clearCustomVcaTable")
            {
                audioProcessor.getCalibrationSettings().clearCustomVcaTable();
                dispatchToJS("onCustomTableCleared", juce::var(reprKey("vcaGain")));
            }
            else if (action == "clearCustomLfoSpeedTable")
            {
                audioProcessor.getCalibrationSettings().clearCustomLfoSpeedTable();
                dispatchToJS("onCustomTableCleared", juce::var(reprKey("lfoSpeed")));
            }
            else if (action == "clearCustomLfoRampTable")
            {
                audioProcessor.getCalibrationSettings().clearCustomLfoRampTable();
                dispatchToJS("onCustomTableCleared", juce::var(reprKey("lfoRamp")));
            }
            else if (action == "clearCustomSubLevelTable")
            {
                audioProcessor.getCalibrationSettings().clearCustomSubLevelTable();
                dispatchToJS("onCustomTableCleared", juce::var(reprKey("subLevel")));
            }
            else if (action == "exportCalibration")
            {
                fileChooser = std::make_unique<juce::FileChooser>("Export Calibration JSON",
                                                                  juce::File::getSpecialLocation(juce::File::userHomeDirectory),
                                                                  "*.json");
                fileChooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                                         [&audioProcessor](const juce::FileChooser& fc) {
                                             auto result = fc.getResult();
                                             if (result.existsAsFile() || !result.exists())
                                             {
                                                 if (audioProcessor.getCalibrationSettings().saveToPath(result.getFullPathName().toStdString()))
                                                     juce::Logger::writeToLog("[JUNiO] Calibration Exported successfully to: " + result.getFullPathName());
                                                 else
                                                     juce::Logger::writeToLog("[JUNiO] Calibration export failed: " + result.getFullPathName());
                                             }
                                         });
            }
            else if (action == "importCalibration")
            {
                fileChooser = std::make_unique<juce::FileChooser>("Import Calibration JSON",
                                                                  juce::File::getSpecialLocation(juce::File::userHomeDirectory),
                                                                  "*.json");
                fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                         [&audioProcessor, dispatchToJS](const juce::FileChooser& fc) {
                                             auto result = fc.getResult();
                                             if (result.existsAsFile())
                                             {
                                                 const auto diagnostic = audioProcessor.getCalibrationSettings()
                                                                             .importProfile(result.getFullPathName().toStdString());

                                                 juce::Logger::writeToLog((diagnostic.ok()
                                                                               ? juce::String("[JUNiO] Calibration imported from: ")
                                                                               : juce::String("[JUNiO] Calibration import rejected: ")) +
                                                                          result.getFullPathName() + " -> " + describeImport(diagnostic));

                                                 dispatchToJS("onCalibrationImport", importDiagnostic(diagnostic));
                                             }
                                         });
            }
            else if (action == "hpfCycle")
            {
                smm.startHpfCycle();
            }
            else if (action == "chorusCycle")
            {
                smm.startChorusCycle();
            }
            else if (action == "autoTuneVCF")
            {
                smm.startAutoVcfTune();
            }
            else if (action == "toggleRecord")
            {
                audioProcessor.toggleRecording();
            }
            // DAC Hz Table CSV import/export
            else if (action == "importDacTable")
            {
                fileChooser = std::make_unique<juce::FileChooser>("Import DAC Hz Table (.csv)...",
                                                                  juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.csv");
                fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                         [&audioProcessor, dispatchToJS](const juce::FileChooser& fc) {
                                             auto result = fc.getResult();
                                             if (result.existsAsFile())
                                             {
                                                 bool ok = audioProcessor.getCalibrationSettings().importDacTableCsv(result.getFullPathName().toStdString());
                                                 dispatchToJS("onDacTableImport", juce::var(ok));
                                             }
                                         });
            }
            else if (action == "exportDacTable")
            {
                fileChooser = std::make_unique<juce::FileChooser>("Export DAC Hz Table (.csv)...",
                                                                  juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("J106DACHzTable.csv"), "*.csv");
                fileChooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                                         [&audioProcessor](const juce::FileChooser& fc) {
                                             auto result = fc.getResult();
                                             if (result != juce::File())
                                             {
                                                 if (!audioProcessor.getCalibrationSettings().exportDacTableCsv(result.withFileExtension(".csv").getFullPathName().toStdString()))
                                                     juce::Logger::writeToLog("[JUNiO] DAC table export failed: " + result.getFullPathName());
                                             }
                                         });
            }
            else if (action == "importVcaTable")
            {
                fileChooser = std::make_unique<juce::FileChooser>("Import VCA Gain Table (.csv)...",
                                                                  juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.csv");
                fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                         [&audioProcessor, dispatchToJS](const juce::FileChooser& fc) {
                                             auto result = fc.getResult();
                                             if (result.existsAsFile())
                                             {
                                                 bool ok = audioProcessor.getCalibrationSettings().importVcaTableCsv(result.getFullPathName().toStdString());
                                                 dispatchToJS("onVcaTableImport", juce::var(ok));
                                             }
                                         });
            }
            else if (action == "exportVcaTable")
            {
                fileChooser = std::make_unique<juce::FileChooser>("Export VCA Gain Table (.csv)...",
                                                                  juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("J106VCAGainTable.csv"), "*.csv");
                fileChooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                                         [&audioProcessor](const juce::FileChooser& fc) {
                                             auto result = fc.getResult();
                                             if (result != juce::File())
                                             {
                                                 if (!audioProcessor.getCalibrationSettings().exportVcaTableCsv(result.withFileExtension(".csv").getFullPathName().toStdString()))
                                                     juce::Logger::writeToLog("[JUNiO] VCA table export failed: " + result.getFullPathName());
                                             }
                                         });
            }
            else if (action == "importLfoSpeedTable")
            {
                fileChooser = std::make_unique<juce::FileChooser>("Import LFO Speed Table (.csv)...",
                                                                  juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.csv");
                fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                         [&audioProcessor, dispatchToJS](const juce::FileChooser& fc) {
                                             auto result = fc.getResult();
                                             if (result.existsAsFile())
                                             {
                                                 bool ok = audioProcessor.getCalibrationSettings().importLfoSpeedTableCsv(result.getFullPathName().toStdString());
                                                 dispatchToJS("onLfoSpeedTableImport", juce::var(ok));
                                             }
                                         });
            }
            else if (action == "exportLfoSpeedTable")
            {
                fileChooser = std::make_unique<juce::FileChooser>("Export LFO Speed Table (.csv)...",
                                                                  juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("J106LFOSpeedTable.csv"), "*.csv");
                fileChooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                                         [&audioProcessor](const juce::FileChooser& fc) {
                                             auto result = fc.getResult();
                                             if (result != juce::File())
                                             {
                                                 if (!audioProcessor.getCalibrationSettings().exportLfoSpeedTableCsv(result.withFileExtension(".csv").getFullPathName().toStdString()))
                                                     juce::Logger::writeToLog("[JUNiO] LFO speed table export failed: " + result.getFullPathName());
                                             }
                                         });
            }
            else if (action == "importLfoRampTable")
            {
                fileChooser = std::make_unique<juce::FileChooser>("Import LFO Ramp Table (.csv)...",
                                                                  juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.csv");
                fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                         [&audioProcessor, dispatchToJS](const juce::FileChooser& fc) {
                                             auto result = fc.getResult();
                                             if (result.existsAsFile())
                                             {
                                                 bool ok = audioProcessor.getCalibrationSettings().importLfoRampTableCsv(result.getFullPathName().toStdString());
                                                 dispatchToJS("onLfoRampTableImport", juce::var(ok));
                                             }
                                         });
            }
            else if (action == "exportLfoRampTable")
            {
                fileChooser = std::make_unique<juce::FileChooser>("Export LFO Ramp Table (.csv)...",
                                                                  juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("J106LFORampTable.csv"), "*.csv");
                fileChooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                                         [&audioProcessor](const juce::FileChooser& fc) {
                                             auto result = fc.getResult();
                                             if (result != juce::File())
                                             {
                                                 if (!audioProcessor.getCalibrationSettings().exportLfoRampTableCsv(result.withFileExtension(".csv").getFullPathName().toStdString()))
                                                     juce::Logger::writeToLog("[JUNiO] LFO ramp table export failed: " + result.getFullPathName());
                                             }
                                         });
            }
            else if (action == "importSubLevelTable")
            {
                fileChooser = std::make_unique<juce::FileChooser>("Import Sub Level Table (.csv)...",
                                                                  juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.csv");
                fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                         [&audioProcessor, dispatchToJS](const juce::FileChooser& fc) {
                                             auto result = fc.getResult();
                                             if (result.existsAsFile())
                                             {
                                                 bool ok = audioProcessor.getCalibrationSettings().importSubLevelTableCsv(result.getFullPathName().toStdString());
                                                 dispatchToJS("onSubLevelTableImport", juce::var(ok));
                                             }
                                         });
            }
            else if (action == "exportSubLevelTable")
            {
                fileChooser = std::make_unique<juce::FileChooser>("Export Sub Level Table (.csv)...",
                                                                  juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("J106SubLevelTable.csv"), "*.csv");
                fileChooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                                         [&audioProcessor](const juce::FileChooser& fc) {
                                             auto result = fc.getResult();
                                             if (result != juce::File())
                                             {
                                                 if (!audioProcessor.getCalibrationSettings().exportSubLevelTableCsv(result.withFileExtension(".csv").getFullPathName().toStdString()))
                                                     juce::Logger::writeToLog("[JUNiO] Sub level table export failed: " + result.getFullPathName());
                                             }
                                         });
            }
        }
    }
    completion({});
}

} // namespace BridgeService
