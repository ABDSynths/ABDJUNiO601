#pragma once

#include <cstddef>

#include "J106DACHzTable.h"

/**
 * DacHzTable — tabla DAC→Hz del modelo, compilada en el binario.
 *
 * Antes esta cabecera intentaba leer un `kV4Hz.bin` (4096 doubles, volcado del
 * propio `kr106::kV4Hz` generado con `scripts/generate_dac_bin.py`) desde el
 * directorio del ejecutable, y caia a la tabla compilada si no lo encontraba.
 * Ese fichero no lo leia nadie: el Standalone vive en `Release/Standalone/` y
 * el .bin se copiaba a `Release/`, el DLL del VST3 va dentro de su bundle y el
 * AU lo carga el host, asi que la rama de fichero nunca se ejecutaba. Y si
 * hubiera funcionado, el Standalone habria sonado con valores distintos de los
 * plugins del mismo build.
 *
 * La tabla es parte del modelo: se cambia en `kr106::kV4Hz` y se recompila.
 * Para ajustar sin recompilar esta el override de calibracion soportado
 * (`CalibrationSettings::importDacTableCsv` → `customDacTable`), que tiene
 * prioridad sobre esta tabla y se comporta igual en los tres modelos.
 */

/** Devuelve la tabla DAC→Hz de 4096 doubles (solo lectura, validez estatica). */
inline const double* getDacHzTable() noexcept
{
    return kr106::kV4Hz;
}

/** Tamano de la tabla DAC→Hz (siempre 4096). */
inline constexpr std::size_t getDacHzTableSize() noexcept
{
    return kr106::kV4HzSize;
}
