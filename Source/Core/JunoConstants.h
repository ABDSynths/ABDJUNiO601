#pragma once
#include <algorithm>
#include <cmath>

/**
 * JunoConstants.h
 * Centralized constants for JUNiO 601 emulations.
 */
namespace JunoConstants
{
// --- Numerical Helpers ---
static inline float curveMap(float val, float minV, float maxV, float exponent = 3.0f)
{
    // [Fidelity] Roland Juno-106 hardware sliders use a non-linear scaling
    // that is roughly quadratic (approx x^2 or x^3) for better precision in short times.
    // [BUG FIX] Changed min threshold from 1.5ms to 2.5ms to prevent silence/clicks in fast patches.
    float safeMin = std::max(minV, 0.0025f);
    if (val <= 0.0f) return safeMin;
    if (val >= 1.0f) return maxV;
    return safeMin + (maxV - safeMin) * std::pow(val, exponent);
}
// --- Global DSP Constants ---
constexpr float kPwmOffThreshold          = 0.98f;
constexpr float kPwmSlewRateManual        = 0.0009f;
constexpr float kPwmSlewRateLFO           = 0.00047f;
constexpr float kUnisonDetuneMaxSemitones = 0.5f;

// --- LFO ---
// Tope de conversion elegido: 2.0 s. Los manuales de Roland discrepan
// (0-1.5 s servicio 60, 0-2 s usuario 60, 0-2.5 s servicio 6); ver informe §12.5.
// Fuente unica: lo leen SynthParams, CalibrationSettings y JunoLFO.
constexpr float kLfoDelayMaxSeconds = 2.0f;

// --- Coro BBD ---
// KR-106, rama activa: un solo centro para los dos BBD y los tres modos, que se
// distinguen por velocidad y profundidad, no por retardo. Aqui viven los defaults:
// los leen SynthParams, CalibrationSettings y ChorusBBD.
// Procedencia: click de una nota, (τL+τR)/2 de los BBD en antifase, std < 0,04 ms.
constexpr float kChorusDelayMs    = 3.3f;
constexpr float kChorusRateIHz    = 0.514f;
constexpr float kChorusRateIIHz   = 0.842f;
constexpr float kChorusBothRateHz = 7.85f;

// --- Versioning ---
static constexpr int kCurrentSaveFormatVersion = 2;

// calibration.json y los perfiles exportados. v3: `chorusDelayI` paso de 3.2 a
// 3.3 ms, asi que los perfiles anteriores migran ese default (CalibrationMigration.h).
// v4: un perfil anterior al reparto por modelo guardaba un solo valor por
// parametro; al cargarlo, las copias `_J6/_J60/_J106` que falten heredan ese
// valor, para que las entradas nuevas no queden en el default y la calibracion
// guardada desaparezca (CalibrationSettings::inheritLegacyModelCopies).
// v5: las tablas personalizadas (DAC, VCA, LFO y sub-osc) se guardan bajo
// `_tables`; el bloque es aditivo y un fichero sin overrides no lo escribe, asi
// que los perfiles v1-v4 cargan sin migracion ni reescritura.
// Un fichero ya en la version actual no se reescribe: la migracion solo guarda
// cuando algun valor cambio, asi que cargar dos veces lo deja identico.
static constexpr int   kCurrentCalibrationVersion    = 5;
// Version en la que cambio el default de chorusDelayI: a partir de ella un 3.2
// es una eleccion del usuario y no se toca.
static constexpr int   kChorusDelayIMigrationVersion = 3;
// Version en la que el guardado paso a escribir las copias por modelo. Se usa
// como corte de la herencia v4 para que una version posterior (v5: tablas) no
// vuelva a propagar valores base que un perfil ya repartido no necesita.
static constexpr int   kModelCopyInheritanceVersion  = 4;
static constexpr float kLegacyChorusDelayIMs         = 3.2f;
} // namespace JunoConstants
