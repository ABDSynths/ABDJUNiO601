#pragma once

#include <juce_core/juce_core.h>

#include <functional>

#include "../../Core/CalibrationSettings.h"

namespace BridgeService
{
/** Cableado de la accion de bridge `acceptRecoveredProfile`: reconoce el nombre
    exacto, acepta el perfil recuperado y despacha `onCalibrationRecoveredProfile`
    con `ok` (se pudo guardar) y `pending` (el guardado sigue bloqueado).
    Devuelve false para las demas acciones, que `serviceAction` atiende despues.

    Vive aparte de `serviceAction` para que una prueba pueda ejecutar el
    cableado sin instanciar el processor ni WebView2. */
inline bool handleAcceptRecoveredProfile(
    const juce::String& action,
    CalibrationSettings& calibrations,
    const std::function<void(const juce::String&, const juce::var&)>& dispatchToJS)
{
    if (action != "acceptRecoveredProfile")
        return false;

    const bool ok = calibrations.acceptRecoveredProfile();

    juce::Logger::writeToLog(ok ? "[JUNiO] Recovered calibration profile accepted"
                                : "[JUNiO] Recovered calibration profile could not be saved");

    juce::DynamicObject::Ptr state = new juce::DynamicObject();
    state->setProperty("ok", ok);
    state->setProperty("pending", calibrations.hasUnreadableProfile());
    dispatchToJS("onCalibrationRecoveredProfile", juce::var(state.get()));
    return true;
}

} // namespace BridgeService
