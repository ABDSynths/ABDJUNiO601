#pragma once

#include <juce_data_structures/juce_data_structures.h>

namespace abd::migration
{

// ============================================================================
// Migracion de semantica de parametros guardados (Sprint 18, Fase B)
//
// `pwmMode` cambio de vocabulario: antes el valor se volcaba al enum del DSP
// con un static_cast (0 = MAN, 1 = LFO); desde `paramSemantics = 2` se guarda
// en el orden del panel (0 = LFO, 1 = MAN, 2 = ENV).
//
// Un proyecto guardado por una version anterior debe sonar exactamente igual,
// asi que 0 y 1 se intercambian. El 2 no puede aparecer en un estado antiguo
// (el parametro estaba limitado a 0..1) y se deja como esta.
// ============================================================================

constexpr int kCurrentParameterSemantics = 2;

/** Devuelve la marca de semantica del arbol; 1 si el arbol no la trae (antiguo). */
inline int readParameterSemantics(const juce::ValueTree& state)
{
    const auto session = state.getChildWithName("Session");
    if (!session.isValid())
        return 1;

    return (int)session.getProperty("paramSemantics", 1);
}

/**
    Remapea `pwmMode` del dominio antiguo al actual si el arbol es anterior a
    `paramSemantics = 2`. Se aplica SOBRE el arbol, antes de entregarlo al APVTS,
    para no notificar a los listeners a mitad de la restauracion.
    Devuelve true si hubo migracion.
*/
inline bool migrateSessionState(juce::ValueTree& state)
{
    if (readParameterSemantics(state) >= kCurrentParameterSemantics)
        return false;

    for (int i = 0; i < state.getNumChildren(); ++i)
    {
        auto child = state.getChild(i);
        if (!child.hasType("PARAM") || child.getProperty("id").toString() != "pwmMode")
            continue;

        const int oldMode = (int)child.getProperty("value");
        child.setProperty("value", (double)(oldMode == 0 ? 1 : 0), nullptr);
        return true;
    }

    return false;
}

} // namespace abd::migration
