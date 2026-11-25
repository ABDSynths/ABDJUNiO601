#pragma once

/**
 * PwmModelRules - unica fuente de verdad de las reglas PWM por modelo.
 *
 * Antes vivian repartidas: las paradas y el recorte de ENV en `bridge-core.js`
 * (`isJ106 ? '2' : '3'` y el `> 0,75 -> 0,5`), la inversion como literal en
 * `JunoDCO.cpp`, y el recorrido de duty como numeros sueltos en
 * `CalibrationSettings.cpp` y `JunoDCO.h`. Cualquier cambio tenia que tocar
 * tres sitios y dos lenguajes.
 *
 * Ahora:
 *   - el motor lee `forRoutingModel(dcoModel)` (espacio de `SynthParams`),
 *   - la UI recibe la tabla por `initData.pwm` (`WebViewEditor.cpp`),
 *   - `CalibrationSettings` y `JunoDCO.h` toman de aqui sus defaults.
 *
 * Ojo con los dos espacios de indices, que NO coinciden:
 *   - `JUNO_TARGET_MODEL` (build y UI): 0=SuperSix, 1=J106, 2=J60, 3=J6
 *   - enrutado de `SynthParams` (motor): 0=J6, 1=J60, 2=J106
 *
 * Cabecera a proposito sin JUCE: la usan el motor y los tests.
 */
namespace PwmModelRules
{
    /** Reglas de una posicion de modelo. */
    struct Rules
    {
        int  stops       = 3;  ///< posiciones del interruptor: 2 (LFO/MAN) o 3 (+ENV)
        bool envAllowed  = true;
        bool inverted    = true;  ///< el comparador invierte la anchura (1 - duty)
        int  defaultMode = 0;     ///< 0 = LFO
    };

    // Recorrido de duty compartido por los cuatro modelos. Hoy no hay medida
    // que lo haga distinto por modelo; si alguna vez la hay, se cambia aqui y
    // lo heredan calibracion, motor y tests a la vez.
    constexpr float kDutyMin      = 0.05f;
    constexpr float kDutyMax      = 0.95f;
    constexpr float kDutyCenter   = 0.50f;
    constexpr float kOffThreshold = 0.05f;
    constexpr int   kDefaultMode  = 0;  // LFO: arranque de `pwmMode` en el APVTS

    /** Reglas por `JUNO_TARGET_MODEL` (0=SuperSix, 1=J106, 2=J60, 3=J6). */
    constexpr Rules forTargetModel (int targetModel) noexcept
    {
        switch (targetModel)
        {
            // Ficha del 106: solo LFO / MANUAL, sin tercera parada ENV.
            case 1:  return Rules { 2, false, true, kDefaultMode };
            case 2:  return Rules { 3, true,  true, kDefaultMode };  // J60
            case 3:  return Rules { 3, true,  true, kDefaultMode };  // J6
            default: return Rules { 3, true,  true, kDefaultMode };  // SuperSix
        }
    }

    /** Reglas por modelo de enrutado de `SynthParams` (0=J6, 1=J60, 2=J106). */
    constexpr Rules forRoutingModel (int routingModel) noexcept
    {
        return forTargetModel (routingModel == 0 ? 3 : (routingModel == 1 ? 2 : 1));
    }
}
