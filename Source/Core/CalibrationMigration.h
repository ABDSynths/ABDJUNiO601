#pragma once

#include "JunoConstants.h"

#include <cmath>
#include <string>

// ============================================================================
// Migracion de perfiles de calibracion guardados
//
// El centro del coro se midio de nuevo: `chorusDelayI` paso de 3.2 ms a
// 3.3 ms (= JunoConstants::kChorusDelayMs). `chorusDelayII` ya estaba en 3.3,
// asi que un perfil antiguo guardo la pareja 3.2 / 3.3 y ahora los dos modos
// comparten 3.3.
//
// Un perfil guardado tiene que seguir sonando igual salvo que el usuario no
// hubiera tocado el mando: solo el valor de fabrica antiguo se mueve. Un 2.8 o
// un 3.55 son decisiones del usuario y se respetan tal cual.
//
// Los ids son los que registra `regTriple` en CalibrationSettings:
// chorusDelayI_J6, chorusDelayI_J60 y chorusDelayI_J106 (y las copias de
// chorusDelayII, que NO se migran).
//
// v4 (2026-11-16) anade otra migracion, en CalibrationSettings: los perfiles
// anteriores al reparto por modelo traen un unico valor por parametro, y las
// copias `_J6/_J60/_J106` que falten lo heredan al cargar. Esa parte necesita
// el registro de parametros, asi que vive alli y no aqui.
// v5 (2026-11-18) anade la persistencia de las tablas personalizadas bajo
// `_tables`. No hay migracion de datos: un fichero anterior simplemente no
// trae el bloque y sigue usando las tablas de fabrica.
// ============================================================================

namespace abd::calibration::migration
{

constexpr float kMatchEpsilonMs = 1.0e-4f;

/** true para `chorusDelayI` y sus copias por modelo; false para `chorusDelayII`. */
inline bool isChorusDelayIId(const std::string& id)
{
    static const std::string prefix = "chorusDelayI";
    if (id.size() < prefix.size() || id.compare(0, prefix.size(), prefix) != 0)
        return false;

    if (id.size() == prefix.size())
        return true;

    if (id[prefix.size()] != '_')
        return false; // "chorusDelayII..." cae aqui

    const std::string model = id.substr(prefix.size() + 1);
    return model == "J6" || model == "J60" || model == "J106";
}

/**
    Devuelve el valor ya migrado de un parametro leido de un perfil guardado.
    Solo cambia el default de fabrica antiguo (3.2 ms) de `chorusDelayI` en
    ficheros anteriores a v3; cualquier valor personalizado se devuelve intacto.
*/
inline float migrateValue(const std::string& id, float value, int fileVersion)
{
    if (fileVersion >= JunoConstants::kChorusDelayIMigrationVersion)
        return value; // ya migrado: un 3.2 aqui es una eleccion del usuario

    if (!isChorusDelayIId(id))
        return value;

    if (std::fabs(value - JunoConstants::kLegacyChorusDelayIMs) > kMatchEpsilonMs)
        return value; // personalizado

    return JunoConstants::kChorusDelayMs;
}

} // namespace abd::calibration::migration
