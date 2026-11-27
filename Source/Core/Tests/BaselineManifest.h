#pragma once

#include <JuceHeader.h>

#include <cstdint>
#include <cstring>
#include <vector>

#include "BaselineCoverage.h" // summariseKeys
#include "TestRepoFile.h"     // findRepoFile

namespace test_support
{
// ============================================================================
// Manifiesto de lineas base: fixture, escenarios, filas y configuracion
//
// Un CSV de linea base no dice con que se genero. El manifiesto
// (`Tests/baseline/baseline_manifest.json`) asocia a cada uno:
//
//   - el fixture del que salen los casos: ruta, SHA-256 y filas aportadas
//     (`none` si los escenarios son sinteticos, `compiled` si el banco es una
//     tabla compilada);
//   - la lista exacta de escenarios (claves de fila, en el orden del fichero);
//   - el numero de filas;
//   - la configuracion de generacion (frecuencia, bloque, ventana, nota,
//     velocidad, nivel, modelos y version del motor).
//
// Si algo no coincide (fixture cambiado, fila de mas o de menos, otro sample
// rate) el chequeo devuelve el problema y la prueba falla: una linea base
// generada con otra configuracion no protege de nada, y compararla en silencio
// es peor que no tenerla.
//
// Este header no regenera nada: solo lee y compara.
// ============================================================================

/** Ruta del manifiesto, relativa a la raiz del repo. */
inline constexpr const char* kBaselineManifestPath = "Tests/baseline/baseline_manifest.json";

// ============================================================================
// SHA-256 (el target de tests no enlaza juce_cryptography)
//
// Se autocomprueba en BaselineManifestTests con el vector conocido de "abc":
// ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad
// ============================================================================

namespace detail_sha256
{
inline std::uint32_t rotr(std::uint32_t x, int n)
{
    return (x >> n) | (x << (32 - n));
}

inline void compress(std::uint32_t state[8], const unsigned char* block)
{
    static const std::uint32_t k[64] = {
        0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u,
        0x923f82a4u, 0xab1c5ed5u, 0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
        0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u, 0xe49b69c1u, 0xefbe4786u,
        0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
        0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u,
        0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
        0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u, 0xa2bfe8a1u, 0xa81a664bu,
        0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
        0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au,
        0x5b9cca4fu, 0x682e6ff3u, 0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
        0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};

    std::uint32_t w[64];

    for (int i = 0; i < 16; ++i)
        w[i] = ((std::uint32_t)block[i * 4] << 24) | ((std::uint32_t)block[i * 4 + 1] << 16) | ((std::uint32_t)block[i * 4 + 2] << 8) | (std::uint32_t)block[i * 4 + 3];

    for (int i = 16; i < 64; ++i)
    {
        const std::uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        const std::uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i]                   = w[i - 16] + s0 + w[i - 7] + s1;
    }

    std::uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
    std::uint32_t e = state[4], f = state[5], g = state[6], h = state[7];

    for (int i = 0; i < 64; ++i)
    {
        const std::uint32_t s1    = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
        const std::uint32_t ch    = (e & f) ^ (~e & g);
        const std::uint32_t temp1 = h + s1 + ch + k[i] + w[i];
        const std::uint32_t s0    = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
        const std::uint32_t maj   = (a & b) ^ (a & c) ^ (b & c);
        const std::uint32_t temp2 = s0 + maj;

        h = g;
        g = f;
        f = e;
        e = d + temp1;
        d = c;
        c = b;
        b = a;
        a = temp1 + temp2;
    }

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
    state[5] += f;
    state[6] += g;
    state[7] += h;
}
} // namespace detail_sha256

inline juce::String sha256Hex(const void* data, std::size_t size)
{
    std::uint32_t state[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                              0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};

    const auto* bytes        = static_cast<const unsigned char*>(data);
    const std::size_t blocks = size / 64;

    for (std::size_t i = 0; i < blocks; ++i)
        detail_sha256::compress(state, bytes + i * 64);

    unsigned char tail[128] = {};
    const std::size_t rest  = size - blocks * 64;
    if (rest > 0)
        std::memcpy(tail, bytes + blocks * 64, rest);

    tail[rest] = 0x80;

    const std::size_t tailBlocks = (rest + 1 + 8 <= 64) ? 1 : 2;
    const std::uint64_t bits     = (std::uint64_t)size * 8u;

    for (int i = 0; i < 8; ++i)
        tail[tailBlocks * 64 - 1 - i] = (unsigned char)(bits >> (8 * i));

    for (std::size_t i = 0; i < tailBlocks; ++i)
        detail_sha256::compress(state, tail + i * 64);

    juce::String hex;
    for (int i = 0; i < 8; ++i)
        hex << juce::String::formatted("%08x", (unsigned int)state[i]);

    return hex;
}

/** SHA-256 de un fichero; cadena vacia si no se puede leer. */
inline juce::String sha256HexOfFile(const juce::File& file)
{
    if (!file.existsAsFile())
        return {};

    juce::MemoryBlock data;
    if (!file.loadFileAsData(data))
        return {};

    return sha256Hex(data.getData(), data.getSize());
}

/**
 * Metadatos del binario local en su linea base:
 *
 *     # juno6.patches,bytes=28000,sha256=...
 *
 * `found` dice si la linea existe; si existe, `problems` recoge los campos que
 * no coinciden con el binario real. La politica de cobertura (que hacer cuando
 * no hay linea) queda en el banco, no aqui.
 */
struct BinaryBaselineMetadata
{
    bool found = false;
    juce::StringArray problems;
};

inline BinaryBaselineMetadata checkBinaryBaselineMetadata(const juce::String& baselineText,
                                                          const juce::String& name,
                                                          std::size_t actualBytes,
                                                          const juce::String& actualHash)
{
    BinaryBaselineMetadata result;
    const auto marker          = juce::String("# ") + name;
    const auto actualBytesText = juce::String((int)actualBytes);

    juce::StringArray lines;
    lines.addLines(baselineText);

    for (const auto& rawLine : lines)
    {
        const auto trimmed = rawLine.trim();
        if (!trimmed.startsWith(marker))
            continue;

        // Solo los campos que siguen al nombre: `bytes=...` y `sha256=...`.
        const auto fields = trimmed.fromFirstOccurrenceOf(",", false, false);

        juce::StringArray parts;
        parts.addTokens(fields, ",", "");

        juce::String declaredBytes, declaredHash;
        for (const auto& part : parts)
        {
            const auto cell = part.trim();
            if (cell.startsWith("bytes="))
                declaredBytes = cell.fromFirstOccurrenceOf("=", false, false).trim();
            else if (cell.startsWith("sha256="))
                declaredHash = cell.fromFirstOccurrenceOf("=", false, false).trim();
        }

        result.found = true;

        if (declaredBytes.isEmpty())
            result.problems.add("la linea base no declara 'bytes' en " + marker);
        else if (declaredBytes != actualBytesText)
            result.problems.add("la linea base declara " + declaredBytes + " bytes y " + name + " mide " + actualBytesText);

        if (declaredHash.isEmpty())
            result.problems.add("la linea base no declara 'sha256' en " + marker);
        else if (declaredHash != actualHash)
            result.problems.add(name + " no es el que genero la linea base: sha256 " + actualHash + " != declarado " + declaredHash);

        break;
    }

    return result;
}

// ============================================================================
// Estructuras del manifiesto
// ============================================================================

struct GenerationConfig
{
    double sampleRate   = 0.0;
    int blockSize       = 0;
    double seconds      = 0.0; // ventana renderizada por caso
    int note            = 0;
    double velocity     = 0.0;
    double masterVolume = 0.0;
    juce::Array<int> models;   // modelos sobre los que se genero
    juce::String buildVersion; // JUNO_BUILD_VERSION que genero la linea base
};

struct BaselineFixture
{
    juce::String kind = "none"; // "csv", "compiled" o "none"
    juce::String path;          // solo para kind == "csv"
    juce::String sha256;        // solo para kind == "csv"
    int rows = 0;               // filas de datos que aporta el fixture
};

struct BaselineManifestEntry
{
    juce::String path;  // CSV de linea base, relativo a la raiz
    juce::String bench; // clase de test que lo genera
    int keyCells = 1;   // celdas que forman la clave ("0,init" son 2)
    int rows     = 0;   // filas esperadas en el CSV
    BaselineFixture fixture;
    juce::StringArray scenarios; // claves de fila, en orden
    GenerationConfig generation;
};

struct BaselineManifest
{
    bool ok = false;
    juce::String error;
    std::vector<BaselineManifestEntry> entries;

    const BaselineManifestEntry* find(const juce::String& baselinePath) const
    {
        for (const auto& entry : entries)
            if (entry.path == baselinePath)
                return &entry;

        return nullptr;
    }
};

/** Carga y valida la forma del manifiesto. `file` debe existir. */
inline BaselineManifest loadBaselineManifest(const juce::File& file)
{
    BaselineManifest manifest;

    if (!file.existsAsFile())
    {
        manifest.error = "no existe " + file.getFullPathName();
        return manifest;
    }

    juce::var parsed;
    const auto result = juce::JSON::parse(file.loadFileAsString(), parsed);
    if (result.failed())
    {
        manifest.error = "JSON invalido: " + result.getErrorMessage();
        return manifest;
    }

    const auto* root = parsed.getDynamicObject();
    if (root == nullptr)
    {
        manifest.error = "la raiz del manifiesto no es un objeto";
        return manifest;
    }

    const auto list = root->getProperty("baselines");
    if (!list.isArray())
    {
        manifest.error = "falta el array 'baselines'";
        return manifest;
    }

    const auto* array = list.getArray();

    for (const auto& item : *array)
    {
        const auto* object = item.getDynamicObject();
        if (object == nullptr)
        {
            manifest.error = "una entrada de 'baselines' no es un objeto";
            return manifest;
        }

        BaselineManifestEntry entry;
        entry.path     = object->getProperty("path").toString();
        entry.bench    = object->getProperty("bench").toString();
        entry.keyCells = (int)object->getProperty("keyCells");
        entry.rows     = (int)object->getProperty("rows");

        if (entry.path.isEmpty())
        {
            manifest.error = "una entrada no declara 'path'";
            return manifest;
        }

        if (entry.keyCells <= 0)
        {
            manifest.error = entry.path + ": 'keyCells' tiene que ser >= 1";
            return manifest;
        }

        if (const auto* fixture = object->getProperty("fixture").getDynamicObject())
        {
            entry.fixture.kind   = fixture->getProperty("kind").toString().isEmpty()
                                       ? juce::String("none")
                                       : fixture->getProperty("kind").toString();
            entry.fixture.path   = fixture->getProperty("path").toString();
            entry.fixture.sha256 = fixture->getProperty("sha256").toString();
            entry.fixture.rows   = (int)fixture->getProperty("rows");
        }

        if (const auto* scenarios = object->getProperty("scenarios").getArray())
            for (const auto& scenario : *scenarios)
                entry.scenarios.add(scenario.toString());

        if (const auto* generation = object->getProperty("generation").getDynamicObject())
        {
            entry.generation.sampleRate   = (double)generation->getProperty("sampleRate");
            entry.generation.blockSize    = (int)generation->getProperty("blockSize");
            entry.generation.seconds      = (double)generation->getProperty("seconds");
            entry.generation.note         = (int)generation->getProperty("note");
            entry.generation.velocity     = (double)generation->getProperty("velocity");
            entry.generation.masterVolume = (double)generation->getProperty("masterVolume");
            entry.generation.buildVersion = generation->getProperty("buildVersion").toString().trim();

            if (const auto* models = generation->getProperty("models").getArray())
                for (const auto& model : *models)
                    entry.generation.models.add((int)model);
        }
        else
        {
            manifest.error = entry.path + ": falta 'generation'";
            return manifest;
        }

        manifest.entries.push_back(entry);
    }

    manifest.ok = true;
    return manifest;
}

/** Manifiesto del repo actual (`Tests/baseline/baseline_manifest.json`). */
inline BaselineManifest loadBaselineManifest()
{
    return loadBaselineManifest(findRepoFile(kBaselineManifestPath));
}

// ============================================================================
// Comprobaciones: devuelven la lista de problemas; vacia = coincide
// ============================================================================

/** Filas de datos de un CSV: sin vacias, sin comentarios '#' y sin cabecera. */
inline int countCsvDataRows(const juce::String& text)
{
    juce::StringArray lines;
    lines.addLines(text);

    bool header = false;
    int data    = 0;

    for (const auto& raw : lines)
    {
        const auto trimmed = raw.trim();
        if (trimmed.isEmpty() || trimmed.startsWithChar('#'))
            continue;

        if (!header)
        {
            header = true;
            continue;
        }

        ++data;
    }

    return data;
}

/** Claves de fila de un CSV de linea base (primeras `keyCells` celdas). */
inline juce::StringArray baselineKeys(const juce::String& text, int keyCells)
{
    juce::StringArray lines;
    lines.addLines(text);

    juce::StringArray keys;
    bool header = false;

    for (const auto& raw : lines)
    {
        const auto trimmed = raw.trim();
        if (trimmed.isEmpty() || trimmed.startsWithChar('#'))
            continue;

        if (!header)
        {
            header = true;
            continue;
        }

        juce::StringArray cells;
        cells.addTokens(trimmed, ",", "");

        juce::StringArray keyParts;
        for (int i = 0; i < keyCells && i < cells.size(); ++i)
            keyParts.add(cells[i].trim());

        keys.add(keyParts.joinIntoString(","));
    }

    return keys;
}

/** Problemas de integridad del fixture declarado (hash y filas). */
inline juce::StringArray checkManifestFixture(const BaselineManifestEntry& entry,
                                              const juce::File& repoRoot)
{
    juce::StringArray problems;
    const auto& fixture = entry.fixture;

    if (fixture.kind == "none")
    {
        if (fixture.rows != 0)
            problems.add("kind 'none' no puede declarar filas de fixture (" + juce::String(fixture.rows) + ")");

        return problems;
    }

    if (fixture.kind == "compiled")
    {
        // Banco compilado: no hay fichero que hashear, pero las filas que
        // aporta tienen que ser las que tiene la linea base.
        if (fixture.rows != entry.rows)
            problems.add("el fixture compilado aporta " + juce::String(fixture.rows) + " filas y la linea base declara " + juce::String(entry.rows));

        return problems;
    }

    if (fixture.kind != "csv")
    {
        problems.add("tipo de fixture desconocido: '" + fixture.kind + "'");
        return problems;
    }

    const auto file = repoRoot.getChildFile(fixture.path);
    if (!file.existsAsFile())
    {
        problems.add("no existe el fixture '" + fixture.path + "' bajo " + repoRoot.getFullPathName());
        return problems;
    }

    const auto actualHash = sha256HexOfFile(file);
    if (actualHash != fixture.sha256)
        problems.add("el fixture '" + fixture.path + "' ha cambiado: sha256 " + actualHash + " != declarado " + fixture.sha256);

    const int actualRows = countCsvDataRows(file.loadFileAsString());
    if (actualRows != fixture.rows)
        problems.add("el fixture '" + fixture.path + "' aporta " + juce::String(actualRows) + " filas y declara " + juce::String(fixture.rows));

    return problems;
}

/** Problemas de la linea base frente a su manifiesto: filas y escenarios. */
inline juce::StringArray checkManifestBaseline(const BaselineManifestEntry& entry,
                                               const juce::String& csvText)
{
    juce::StringArray problems;
    const auto keys = baselineKeys(csvText, entry.keyCells);

    if (entry.rows != keys.size())
        problems.add("declara " + juce::String(entry.rows) + " filas y el CSV tiene " + juce::String(keys.size()));

    if (entry.scenarios.isEmpty())
        problems.add("no declara escenarios");

    for (const auto& scenario : entry.scenarios)
        if (!keys.contains(scenario))
            problems.add("falta el escenario '" + scenario + "'");

    for (const auto& key : keys)
    {
        if (!entry.scenarios.contains(key))
            problems.add("escenario de mas '" + key + "'");
    }

    juce::StringArray seen, duplicated;
    for (const auto& key : keys)
    {
        if (seen.contains(key))
            duplicated.addIfNotAlreadyThere(key);
        seen.add(key);
    }

    if (!duplicated.isEmpty())
        problems.add("escenarios repetidos: " + summariseKeys(duplicated));

    if (keys != entry.scenarios)
        problems.add("el orden de las filas no coincide con el manifiesto");

    return problems;
}

/** Problemas de la version del motor declarada frente a la build actual. */
inline juce::StringArray checkBuildVersion(const juce::String& declared, const juce::String& actual)
{
    juce::StringArray problems;

    if (declared.isEmpty())
        problems.add("no declara buildVersion");
    else if (actual.isEmpty())
        problems.add("la build actual no declara JUNO_BUILD_VERSION");
    else if (declared != actual)
        problems.add("buildVersion declarada '" + declared + "' != build actual '" + actual + "' (la linea base no la genero esta build)");

    return problems;
}

/** Problemas de la configuracion de generacion frente a la real del rig. */
inline juce::StringArray checkManifestGeneration(const BaselineManifestEntry& entry,
                                                 const GenerationConfig& actual)
{
    juce::StringArray problems;
    const auto& declared = entry.generation;

    const auto sameD = [](double a, double b, double tol) {
        return std::abs(a - b) <= tol;
    };

    problems.addArray(checkBuildVersion(declared.buildVersion, actual.buildVersion));

    if (!sameD(declared.sampleRate, actual.sampleRate, 1.0e-9))
        problems.add("sampleRate declarado " + juce::String(declared.sampleRate, 1) + " != rig " + juce::String(actual.sampleRate, 1));

    if (declared.blockSize != actual.blockSize)
        problems.add("blockSize declarado " + juce::String(declared.blockSize) + " != rig " + juce::String(actual.blockSize));

    if (!sameD(declared.seconds, actual.seconds, 1.0e-9))
        problems.add("ventana declarada " + juce::String(declared.seconds, 3) + " s != rig " + juce::String(actual.seconds, 3) + " s");

    if (declared.note != actual.note)
        problems.add("nota declarada " + juce::String(declared.note) + " != rig " + juce::String(actual.note));

    if (!sameD(declared.velocity, actual.velocity, 1.0e-6))
        problems.add("velocidad declarada " + juce::String(declared.velocity, 3) + " != rig " + juce::String(actual.velocity, 3));

    if (!sameD(declared.masterVolume, actual.masterVolume, 1.0e-6))
        problems.add("masterVolume declarado " + juce::String(declared.masterVolume, 3) + " != rig " + juce::String(actual.masterVolume, 3));

    if (declared.models != actual.models)
    {
        juce::StringArray declaredModels, actualModels;
        for (const auto model : declared.models)
            declaredModels.add(juce::String(model));
        for (const auto model : actual.models)
            actualModels.add(juce::String(model));

        problems.add("modelos declarados [" + declaredModels.joinIntoString(",") + "] != rig [" + actualModels.joinIntoString(",") + "]");
    }

    return problems;
}

/** Clave normalizada de una ruta de linea base (Windows usa '\\', el manifiesto '/'). */
inline juce::String manifestPathKey(const juce::String& path)
{
    return juce::String(path).replaceCharacter('\\', '/');
}

/** true si el manifiesto del repo declara esa linea base. */
inline bool baselineIsDeclared(const juce::String& baselinePath)
{
    const auto manifest = loadBaselineManifest();
    return manifest.ok && manifest.find(manifestPathKey(baselinePath)) != nullptr;
}

/** Atajo para los bancos: generacion declarada de una linea base vs la del rig. */
inline juce::StringArray checkGenerationForBaseline(const juce::String& baselinePath,
                                                    const GenerationConfig& actual)
{
    const auto manifest = loadBaselineManifest();

    if (!manifest.ok)
        return {"no se pudo cargar el manifiesto: " + manifest.error};

    const auto normalized = manifestPathKey(baselinePath);

    const auto* entry = manifest.find(normalized);
    if (entry == nullptr)
        return {"el manifiesto no declara la linea base '" + normalized + "'"};

    return checkManifestGeneration(*entry, actual);
}

} // namespace test_support
