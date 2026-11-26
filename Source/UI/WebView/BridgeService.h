#pragma once
#include <JuceHeader.h>

class ABDSimpleJuno106AudioProcessor;

namespace BridgeService {

/** Estado de recuperacion del perfil de calibracion que la UI necesita
    para avisar al usuario al arrancar. */
juce::var calibrationRecoveryStatus(ABDSimpleJuno106AudioProcessor& audioProcessor);

/** Que tablas personalizadas estan activas (`hasCustom*`). La UI lo pinta como
    badge de estado: la etiqueta de fabrica no puede deducirse del texto, porque
    una tabla importada sobrevive a reiniciar el plugin. */
juce::var calibrationTableState(ABDSimpleJuno106AudioProcessor& audioProcessor);

void serviceAction(
    ABDSimpleJuno106AudioProcessor& audioProcessor,
    std::unique_ptr<juce::FileChooser>& fileChooser,
    const juce::Array<juce::var>& args,
    const std::function<void(const juce::String&, const juce::var&)>& dispatchToJS,
    juce::WebBrowserComponent::NativeFunctionCompletion completion);

} // namespace BridgeService
