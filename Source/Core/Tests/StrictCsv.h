#pragma once

#include <JuceHeader.h>

#include <vector>

namespace test_support
{
// ============================================================================
// Lectura estricta de los CSV de banco (J60, J6 y KR-106)
//
// El cargador del Juno-60 era el unico que no se tragaba filas: exigia cabecera
// exacta, ancho exacto, Number unico y validacion por fila. Los del Juno-6 y
// KR-106 hacian `continue` cuando la fila venia corta, asi que un CSV truncado
// simplemente producia menos patches y el test seguia en verde.
//
// Estas son las reglas, iguales para los tres formatos:
//   - las lineas en blanco y los comentarios `#` no son filas y no cuentan;
//   - la primera linea util es la cabecera, con el ancho exacto esperado;
//   - cada fila tiene EXACTAMENTE ese ancho: ni una columna de mas ni de menos;
//   - la columna indice se elige en la spec y no puede estar vacia ni repetirse;
//   - cualquier incumplimiento es un error con el numero de linea.
//
// El ancho se declara, no se deduce: la cabecera es tan parte del contrato como
// las filas. Ninguna ruta descarta una fila en silencio.
// ============================================================================

struct StrictCsvSpec
{
    int expectedColumns = 0; // obligatorio (> 0): ancho exacto de cabecera y filas
    int indexColumn     = 0;
    juce::String label; // nombre para los mensajes (por defecto, el del fichero)
};

struct StrictCsvResult
{
    juce::StringArray headers;
    std::vector<juce::StringArray> rows;
    std::vector<int> lineNumbers; // linea 1-based del fichero para cada fila
    juce::String error;

    bool ok() const { return error.isEmpty(); }
};

inline StrictCsvResult readStrictCsv(const juce::File& file, const StrictCsvSpec& spec)
{
    StrictCsvResult result;
    const juce::String label = spec.label.isNotEmpty() ? spec.label : file.getFileName();

    const auto fail = [&result, &label](const juce::String& message) {
        result.error = label + ": " + message;
        result.rows.clear();
        result.lineNumbers.clear();
        return result;
    };

    // Las lineas en blanco y los comentarios se saltan igual antes y despues de
    // la cabecera: el criterio vive en un solo sitio.
    const auto isNoise = [](const juce::String& line) {
        const auto trimmed = line.trim();
        return trimmed.isEmpty() || trimmed.startsWith("#");
    };

    if (spec.expectedColumns <= 0)
        return fail("no se declaro el ancho esperado");

    if (!file.existsAsFile())
        return fail("no existe el fichero");

    juce::StringArray lines;
    file.readLines(lines);

    int headerLine = -1;
    for (int i = 0; i < lines.size(); ++i)
    {
        if (isNoise(lines[i]))
            continue;

        headerLine = i;
        break;
    }

    if (headerLine < 0)
        return fail("CSV vacio: no hay cabecera");

    result.headers = juce::StringArray::fromTokens(lines[headerLine], ",", "\"");
    for (auto& header : result.headers)
        header = header.trim();

    const int width = spec.expectedColumns;

    if (result.headers.size() != width)
        return fail("cabecera de " + juce::String(result.headers.size()) + " columnas, se esperaban " + juce::String(width));

    // La columna indice se comprueba una sola vez, contra el ancho ya validado.
    if (spec.indexColumn < 0 || spec.indexColumn >= width)
        return fail("columna indice " + juce::String(spec.indexColumn) + " fuera de rango (" + juce::String(width) + " columnas)");

    juce::StringArray seenIndex;

    for (int i = headerLine + 1; i < lines.size(); ++i)
    {
        if (isNoise(lines[i]))
            continue;

        const int line                = i + 1;
        const juce::StringArray cells = juce::StringArray::fromTokens(lines[i].trim(), ",", "\"");

        if (cells.size() != width)
            return fail("linea " + juce::String(line) + ": " + juce::String(cells.size()) + " columnas, se esperaban " + juce::String(width));

        const auto index = cells[spec.indexColumn].trim();
        if (index.isEmpty())
            return fail("linea " + juce::String(line) + ": indice vacio");

        if (seenIndex.contains(index))
            return fail("linea " + juce::String(line) + ": indice duplicado '" + index + "'");

        seenIndex.add(index);
        result.rows.push_back(cells);
        result.lineNumbers.push_back(line);
    }

    if (result.rows.empty())
        return fail("CSV sin filas");

    return result;
}

} // namespace test_support
