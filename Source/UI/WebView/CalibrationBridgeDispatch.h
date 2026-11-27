#pragma once

#include <juce_core/juce_core.h>

#include <functional>

#include "../../Core/CalibrationSettings.h"

namespace BridgeService
{
/** Las acciones de bridge de calibracion.

    El valor de cada entrada es el nombre EXACTO que la UI manda en
    `serviceAction`: la tabla es la unica fuente de las cadenas, y
    `BridgeService::serviceAction()` busca la accion aqui en vez de comparar el
    texto en cada rama. Renombrar una accion es tocar una sola linea, y las
    pruebas que leen la tabla lo ven; antes el nombre vivia tambien en la cadena
    de `serviceAction`, que ningun target de tests compila, asi que renombrarlo
    dejaba la suite en verde y la UI muda. */
enum class CalibrationActionId
{
    acceptRecoveredProfile,
    resetToFactory,
    hardResetToProfile,
    resetParam,
    resetCategory,
    calibrationRecoveryStatus,
    calibrationTableState,
    clearCustomDacTable,
    clearCustomVcaTable,
    clearCustomLfoSpeedTable,
    clearCustomLfoRampTable,
    clearCustomSubLevelTable,
    testVoice,
    stopVoiceTest,
    sweepVCF,
    playTestScale,
    onTestScaleState,
    exportCalibration,
    importCalibration,
    hpfCycle,
    chorusCycle,
    autoTuneVCF,
    toggleRecord,
    onRecordingState,
    importDacTable,
    exportDacTable,
    importVcaTable,
    exportVcaTable,
    importLfoSpeedTable,
    exportLfoSpeedTable,
    importLfoRampTable,
    exportLfoRampTable,
    importSubLevelTable,
    exportSubLevelTable,

    /** Una accion que la tabla no conoce. No se atiende ni se despacha. */
    none
};

using CalibrationDispatchToJS = std::function<void(const juce::String&, const juce::var&)>;

struct CalibrationActionEntry
{
    CalibrationActionId id;
    const char* name;

    /** true si su handler vive en esta unidad y solo necesita la calibracion;
        false si lo atiende `BridgeService.cpp`, que si tiene el processor, el
        modo Service y los file choosers. */
    bool handledHere;
};

inline constexpr CalibrationActionEntry calibrationActions[] = {
    {CalibrationActionId::acceptRecoveredProfile, "acceptRecoveredProfile", true},
    {CalibrationActionId::resetToFactory, "resetToFactory", true},
    {CalibrationActionId::hardResetToProfile, "hardResetToProfile", true},
    {CalibrationActionId::resetParam, "resetParam", true},
    {CalibrationActionId::resetCategory, "resetCategory", true},
    {CalibrationActionId::calibrationRecoveryStatus, "calibrationRecoveryStatus", true},
    {CalibrationActionId::calibrationTableState, "calibrationTableState", true},
    {CalibrationActionId::clearCustomDacTable, "clearCustomDacTable", true},
    {CalibrationActionId::clearCustomVcaTable, "clearCustomVcaTable", true},
    {CalibrationActionId::clearCustomLfoSpeedTable, "clearCustomLfoSpeedTable", true},
    {CalibrationActionId::clearCustomLfoRampTable, "clearCustomLfoRampTable", true},
    {CalibrationActionId::clearCustomSubLevelTable, "clearCustomSubLevelTable", true},
    {CalibrationActionId::testVoice, "testVoice", false},
    {CalibrationActionId::stopVoiceTest, "stopVoiceTest", false},
    {CalibrationActionId::sweepVCF, "sweepVCF", false},
    {CalibrationActionId::playTestScale, "playTestScale", false},
    {CalibrationActionId::onTestScaleState, "onTestScaleState", false},
    {CalibrationActionId::exportCalibration, "exportCalibration", false},
    {CalibrationActionId::importCalibration, "importCalibration", false},
    {CalibrationActionId::hpfCycle, "hpfCycle", false},
    {CalibrationActionId::chorusCycle, "chorusCycle", false},
    {CalibrationActionId::autoTuneVCF, "autoTuneVCF", false},
    {CalibrationActionId::toggleRecord, "toggleRecord", false},
    {CalibrationActionId::onRecordingState, "onRecordingState", false},
    {CalibrationActionId::importDacTable, "importDacTable", false},
    {CalibrationActionId::exportDacTable, "exportDacTable", false},
    {CalibrationActionId::importVcaTable, "importVcaTable", false},
    {CalibrationActionId::exportVcaTable, "exportVcaTable", false},
    {CalibrationActionId::importLfoSpeedTable, "importLfoSpeedTable", false},
    {CalibrationActionId::exportLfoSpeedTable, "exportLfoSpeedTable", false},
    {CalibrationActionId::importLfoRampTable, "importLfoRampTable", false},
    {CalibrationActionId::exportLfoRampTable, "exportLfoRampTable", false},
    {CalibrationActionId::importSubLevelTable, "importSubLevelTable", false},
    {CalibrationActionId::exportSubLevelTable, "exportSubLevelTable", false},
};

inline constexpr int calibrationActionCount =
    static_cast<int>(sizeof(calibrationActions) / sizeof(calibrationActions[0]));

/** La entrada de esa accion, o `nullptr` si la tabla no la conoce. */
const CalibrationActionEntry* findCalibrationAction(const juce::String& action) noexcept;

/** Ejecuta el handler de las acciones que solo necesitan la calibracion y
    devuelve true si la accion quedo atendida.

    Para las que dependen del processor devuelve false SIN efectos, que es como
    `serviceAction` sabe que le toca seguirlas atendiendo el. */
bool handleCalibrationAction(CalibrationActionId action,
                             const juce::DynamicObject& args,
                             CalibrationSettings& calibrations,
                             const CalibrationDispatchToJS& dispatchToJS);

/** Payload de `onCalibrationRecoveryStatus` y de `onCustomTableState`. Viven
    aqui, y no en `BridgeService.cpp`, para que el estado que la UI pinta salga
    de la misma funcion que la accion de la tabla. */
juce::var calibrationRecoveryStatusPayload(CalibrationSettings& calibrations);
juce::var calibrationTableStatePayload(CalibrationSettings& calibrations);

} // namespace BridgeService
