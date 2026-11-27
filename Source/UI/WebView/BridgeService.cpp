#include "BridgeService.h"
#include "../../Core/ABDSimpleJuno106AudioProcessor.h"
#include "../../Core/CalibrationSettings.h"
#include "../../Core/ServiceModeManager.h"
#include "CalibrationBridgeDispatch.h"

namespace
{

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
    return calibrationRecoveryStatusPayload(audioProcessor.getCalibrationSettings());
}

juce::var calibrationTableState(ABDSimpleJuno106AudioProcessor& audioProcessor)
{
    return calibrationTableStatePayload(audioProcessor.getCalibrationSettings());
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

            // La tabla es la unica fuente de los nombres: se busca la accion y
            // no se compara la cadena en cada rama. Las acciones que solo
            // necesitan la calibracion se despachan ya; las que necesitan el
            // processor vuelven false y las sigue atendiendo esta funcion.
            const auto* entry = findCalibrationAction(action);
            const CalibrationActionId act =
                entry != nullptr ? entry->id : CalibrationActionId::none;

            if (handleCalibrationAction(act, *obj,
                                        audioProcessor.getCalibrationSettings(),
                                        dispatchToJS))
            {
                completion({});
                return;
            }

            if (act == CalibrationActionId::testVoice)
                smm.setVoiceSolo((int)obj->getProperty("voice"));
            else if (act == CalibrationActionId::stopVoiceTest)
                smm.clearVoiceSolo();
            else if (act == CalibrationActionId::sweepVCF)
                smm.startVCFSweep();
            else if (act == CalibrationActionId::playTestScale)
            {
                if (smm.isTestScaleActive())
                    smm.stopAllTests();
                else
                    smm.startTestScale();
            }
            else if (act == CalibrationActionId::onTestScaleState)
            {
                dispatchToJS("onTestScaleState", juce::var(smm.isTestScaleActive()));
            }
            else if (act == CalibrationActionId::exportCalibration)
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
            else if (act == CalibrationActionId::importCalibration)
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
            else if (act == CalibrationActionId::hpfCycle)
            {
                smm.startHpfCycle();
            }
            else if (act == CalibrationActionId::chorusCycle)
            {
                smm.startChorusCycle();
            }
            else if (act == CalibrationActionId::autoTuneVCF)
            {
                smm.startAutoVcfTune();
            }
            else if (act == CalibrationActionId::toggleRecord)
            {
                audioProcessor.toggleRecording();
            }
            // Dispatch recording state to UI
            else if (act == CalibrationActionId::onRecordingState)
            {
                dispatchToJS("onRecordingState", juce::var(audioProcessor.isRecording()));
            }
            // DAC Hz Table CSV import/export
            else if (act == CalibrationActionId::importDacTable)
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
            else if (act == CalibrationActionId::exportDacTable)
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
            else if (act == CalibrationActionId::importVcaTable)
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
            else if (act == CalibrationActionId::exportVcaTable)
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
            else if (act == CalibrationActionId::importLfoSpeedTable)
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
            else if (act == CalibrationActionId::exportLfoSpeedTable)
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
            else if (act == CalibrationActionId::importLfoRampTable)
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
            else if (act == CalibrationActionId::exportLfoRampTable)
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
            else if (act == CalibrationActionId::importSubLevelTable)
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
            else if (act == CalibrationActionId::exportSubLevelTable)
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
