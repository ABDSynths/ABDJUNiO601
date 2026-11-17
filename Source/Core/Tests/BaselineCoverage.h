#pragma once

#include <JuceHeader.h>

#include <vector>

namespace test_support
{
// ============================================================================
// Cobertura de una linea base
//
// Comparar fila a fila no basta: si la linea base trae una fila de menos, el
// test solo falla por la clave que busca (y con un mensaje generico); si trae
// una repetida, la busqueda devolvia la primera sin avisar; y si trae una de
// mas, nadie la mira y se queda ahi para siempre.
//
// Este chequeo cruza las claves esperadas (las que el test va a renderizar) con
// las que realmente hay en el fichero y devuelve las cuatro categorias:
//   - ausentes:   esperadas que no estan;
//   - duplicadas: aparecen mas de una vez;
//   - extra:      estan pero nadie las espera (incluye filas sin clave);
//   - comparadas: esperadas presentes exactamente una vez.
// ============================================================================

struct BaselineRow
{
    juce::String key;        // celdas 0..keyCells-1 unidas por ','
    juce::StringArray cells; // la fila entera, ya sin una columna "BASELINE"
    int line = 0;            // linea 1-based del fichero
};

struct BaselineSpec
{
    int keyCells = 1;      // celdas que forman la clave ("11" o "0,init")
    bool hasHeader = true; // la primera linea util es cabecera, no fila
    juce::String label;    // nombre para los mensajes
};

struct BaselineCoverage
{
    int expected = 0;
    int compared = 0;
    juce::StringArray missing;
    juce::StringArray duplicated;
    juce::StringArray extra;
    std::vector<BaselineRow> rows;

    bool complete() const
    {
        return missing.isEmpty() && duplicated.isEmpty() && extra.isEmpty();
    }

    const BaselineRow* find(const juce::String& key) const
    {
        for (const auto& row : rows)
            if (row.key == key)
                return &row;

        return nullptr;
    }

    juce::String summary() const
    {
        return juce::String(compared) + "/" + juce::String(expected) + " filas comparadas"
               + "; " + juce::String(missing.size()) + " ausentes"
               + "; " + juce::String(duplicated.size()) + " duplicadas"
               + "; " + juce::String(extra.size()) + " extra";
    }
};

/** Lista de claves para un mensaje, recortada para no inundar el log. */
inline juce::String summariseKeys(const juce::StringArray& keys, int maxItems = 8)
{
    juce::StringArray shown;
    for (int i = 0; i < keys.size() && i < maxItems; ++i)
        shown.add(keys[i]);

    juce::String text = shown.joinIntoString(", ");
    if (keys.size() > maxItems)
        text << " (+" << (keys.size() - maxItems) << " mas)";

    return text;
}

inline BaselineCoverage checkBaselineCoverage(const juce::String& text,
                                              const juce::StringArray& expectedKeys,
                                              const BaselineSpec& spec)
{
    BaselineCoverage coverage;
    coverage.expected = expectedKeys.size();

    juce::StringArray lines;
    lines.addLines(text);

    juce::StringArray keys;   // en orden de aparicion
    juce::Array<int> counts;  // apariciones de cada clave

    bool skippedHeader = false;

    for (int i = 0; i < lines.size(); ++i)
    {
        const auto trimmed = lines[i].trim();

        // Lineas de comentario: metadatos de la linea base (p. ej. el tamano y
        // el SHA-256 del binario del que salio). No son filas.
        if (trimmed.isEmpty() || trimmed.startsWithChar('#'))
            continue;

        if (spec.hasHeader && !skippedHeader)
        {
            skippedHeader = true;
            continue;
        }

        juce::StringArray cells;
        cells.addTokens(trimmed, ",", "");

        // Igual que el lector de siempre: acepta tanto la linea recortada
        // ("0,init,...") como la cruda del log ("BASELINE,0,init,...").
        int off = 0;
        if (cells.size() > 0 && cells[0].trim() == "BASELINE")
            off = 1;

        if (spec.keyCells <= 0 || cells.size() - off < spec.keyCells)
        {
            coverage.extra.add("<linea " + juce::String(i + 1) + ": sin clave>");
            continue;
        }

        BaselineRow row;
        row.line = i + 1;
        row.cells = cells;
        row.cells.removeRange(0, off);

        juce::StringArray keyCells;
        for (int k = 0; k < spec.keyCells; ++k)
            keyCells.add(row.cells[k].trim());
        row.key = keyCells.joinIntoString(",");

        for (auto& cell : row.cells)
            cell = cell.trim();

        coverage.rows.push_back(row);

        const int existing = keys.indexOf(row.key);
        if (existing >= 0)
            counts.set(existing, counts[existing] + 1);
        else
        {
            keys.add(row.key);
            counts.add(1);
        }
    }

    for (int k = 0; k < keys.size(); ++k)
    {
        if (counts[k] > 1)
            coverage.duplicated.add(keys[k]);

        if (expectedKeys.contains(keys[k]))
        {
            if (counts[k] == 1)
                ++coverage.compared;
        }
        else
        {
            coverage.extra.add(keys[k]);
        }
    }

    for (const auto& key : expectedKeys)
        if (!keys.contains(key))
            coverage.missing.add(key);

    return coverage;
}

} // namespace test_support
