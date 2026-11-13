#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace abd::preset
{

// ============================================================================
// De valor guardado a 0..1 para setValueNotifyingHost (Sprint 18, Fase E / F4)
//
// Los presets y el CSV guardan dos convenciones mezcladas:
//   - parametros continuos: 0..1 (ya normalizado), salvo los que van en
//     unidades fisicas (tune en cents, tiempos en ms), que se salen del rango;
//   - parametros escalonados (enteros): el valor del dominio. hpfFreq va como
//     0..3 y dcoRange/pwmMode como 0..2.
//
// Antes esto se resolvia con `range.end > 3,1 && val > 1,001`, que solo pillaba
// los rangos grandes: hpfFreq = 1 (posicion 1) entraba como 1,0 normalizado y
// acababa en la posicion 3, y dcoRange = 1 (8') acababa en 4'.
// ============================================================================

/** Convierte el valor tal como viene del preset al 0..1 que pide el APVTS. */
inline float toNormalized01(float rawValue, const juce::NormalisableRange<float>& range)
{
    if (!std::isfinite(rawValue))
        return 0.0f;

    // Escalonados: el preset guarda el valor del dominio.
    const bool stepped = (range.interval >= 1.0f) && (range.end > 1.0f);
    if (stepped)
        return juce::jlimit(0.0f, 1.0f, range.convertTo0to1(range.snapToLegalValue(rawValue)));

    // Continuos en unidades fisicas: se reconocen porque se salen de 0..1.
    if (rawValue < 0.0f || rawValue > 1.0f)
        return juce::jlimit(0.0f, 1.0f,
                            range.convertTo0to1(juce::jlimit(range.start, range.end, rawValue)));

    // Continuos ya normalizados.
    return juce::jlimit(0.0f, 1.0f, rawValue);
}

} // namespace abd::preset
