#pragma once

namespace abd::model
{

// ============================================================================
// ¿Tiene arpegiador este build? (Sprint 18, G3 / F11)
//
// El Juno-106 no lo tiene. El build 106 solo lo apagaba si el preset traia
// modelArp = 2, y el macro GET_MODEL_ARP() devolvia -1, que NO significa "off"
// para el motor (el motor compara con 2). Resultado: un preset con modelArp 0 o
// 1 encendia el arpegiador en un 106.
//
// Numeracion de JUNO_TARGET_MODEL (CMakeLists.txt:9):
//   0 = SuperSix (hibrido), 1 = Juno-106, 2 = Juno-60, 3 = Juno-6
// ============================================================================

constexpr int kTargetSuperSix = 0;
constexpr int kTargetJ106     = 1;
constexpr int kTargetJ60      = 2;
constexpr int kTargetJ6       = 3;

constexpr bool isHybridBuild = (JUNO_TARGET_MODEL == kTargetSuperSix);

/** Indice 0=J6, 1=J60, 2=J106: el que usan los parametros modelX y las tablas
    de calibracion por modelo. */
constexpr int modelIndexForTarget(int targetModel) noexcept
{
    switch (targetModel)
    {
        case kTargetJ106:
            return 2;
        case kTargetJ60:
            return 1;
        case kTargetJ6:
            return 0;
        default:
            return 2; // SuperSix se comporta como 106 por defecto
    }
}

constexpr int kBuildModelIndex = modelIndexForTarget(JUNO_TARGET_MODEL);

/** `modelArp == 2` desactiva el arp en el hibrido; el build 106 no lo tiene. */
inline bool arpAllowed(int targetModel, int modelArpParam) noexcept
{
    if (targetModel == kTargetJ106) return false;
    return modelArpParam != 2;
}

} // namespace abd::model
