#include "../BuildVersion.h"
#include "../FactoryPresets.h"
#include "../JunoEngine.h"
#include "../JunoProtocol.h"
#include "../SynthParams.h"

#include <JuceHeader.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <vector>

#include "BaselineCoverage.h"
#include "BaselineManifest.h"
#include "RenderRig.h"
#include "StrictCsv.h"
#include "TestRepoFile.h"

/**
 * RenderFingerprintTests — Gate 0 del Sprint 18 (roadmap.md).
 *
 * Renderiza un banco corto de escenarios con el motor completo (sin dispositivo
 * de audio) en los tres modelos y saca una huella numerica por escenario:
 * RMS total y por tercios de tiempo, pico, cruces por cero y centroide
 * espectral. La huella se compara contra `Tests/baseline/render_baseline.csv`
 * cuando ese fichero existe.
 *
 * Juno60PatchBenchTests — el mismo rig, aplicado a los 56 patches de fabrica
 * del Juno-60 (`Tests/fixtures/Juno60.csv`, export de junox-master). Mide el
 * motor con material real en vez de con ocho escenarios elegidos a mano, y
 * sirve para detectar que un cambio de fidelidad no mueve patches que no le
 * tocan. Linea base: `Tests/baseline/j60_patches_baseline.csv`.
 *
 * Juno106PatchBenchTests — lo mismo con los 128 patches de
 * `FactoryPresets.h`, en el modelo 106. Linea base:
 * `Tests/baseline/j106_patches_baseline.csv`.
 *
 * Juno106KrPatchBenchTests — el banco de referencia del 106: los 128 patches
 * de fabrica que trae KR-106 en `KR106_Presets.h` (GPL-3), extraidos a
 * `Tests/fixtures/KR106_J106.csv`. Usa el mismo rig y el mismo formato de
 * linea base que el banco del 60, pero mapea los 44 parametros del formato de
 * KR-106. Linea base: `Tests/baseline/j106_kr_patches_baseline.csv`.
 *
 * Juno6PatchBenchTests — 14 patches sinteticos propios del Juno-6 en
 * `Tests/fixtures/Juno6.csv`: diez filas de HPF continuo, sub y chorus, y
 * cuatro de PWM y pulso. El test compara el CSV contra un contrato literal
 * (los diez valores de HPF con su escalon, banda de fraccion, sub y chorus,
 * mas el contorno PWM/pulso); no deduce las guardas del CSV. No depende de
 * ningun volcado externo. Linea base:
 * `Tests/baseline/j6_patches_baseline.csv`.
 *
 * Juno6FromJ60PatchBenchTests — material real para el 6: los 56 patches de
 * fabrica del 60, renderizados en el modelo 6. El 6 no tiene memoria de
 * patches ni banco de fabrica nativo; el corpus del 60 es material real y
 * comparte el panel, con el HPF adaptado a su mando continuo. Usa baseline
 * propia; el banco sintetico anterior conserva la cobertura del HPF continuo.
 *
 * Juno6LocalPatchBenchTests — banco opcional y no versionado. Solo se activa
 * si `JUNO6_PATCHES_PATH` apunta a un `juno6.patches` existente fuera del
 * repo; usa `JUNO6_PATCHES_BASELINE` o un baseline hermano, nunca uno del repo.
 *
 * Para que sirve: cualquier fase del Sprint 18 (PWM, sub del Juno-6, LFO,
 * profundidad del vibrato, presets...) tiene que mover SOLO las filas que le
 * tocan. Sin esta red, "suena igual" se decide de oido.
 *
 * Como se regeneran las lineas base (solo cuando el cambio es el buscado):
 *   1) ejecutar JunoUnitTests desde la raiz del proyecto;
 *   2) copiar las lineas "BASELINE," a Tests/baseline/render_baseline.csv, las
 *      "J60PATCH," a Tests/baseline/j60_patches_baseline.csv, las "J106PATCH,"
 *      a Tests/baseline/j106_patches_baseline.csv, las "J106KRPATCH," a
 *      Tests/baseline/j106_kr_patches_baseline.csv, las "J6PATCH," a
 *      Tests/baseline/j6_patches_baseline.csv y las "J6FROMJ60PATCH," a
 *      Tests/baseline/j6_from_j60_patches_baseline.csv (sin el prefijo);
 *   3) volver a ejecutar: ahora compara y falla si algo se mueve.
 *
 * Todos los bancos de patches comparten el mismo formato: `rms,peak,zcr,centroid`
 * tras la clave. `impulse` (subida relativa de 70-80 ms sobre 10-20 ms) queda
 * fuera a proposito: en el banco del 6 sale ~4 en las 70 filas, asi que no separa
 * patches y solo ensancharia la tolerancia (ver `brainstorm.md` 2). El banco de
 * escenarios si lo compara en su propia linea base.
 */

namespace
{

struct Scenario
{
    const char* name;
    void (*setup)(SynthParams&);
};

void setupPwmMan(SynthParams& p)
{
    p.pwmMode   = 1; // 1 = MAN (vocabulario del panel desde la Fase B)
    p.pwmAmount = 0.75f;
}

void setupPwmEnv(SynthParams& p)
{
    p.pwmMode   = 2; // 2 = ENV: la anchura sigue a la envolvente
    p.pwmAmount = 0.75f;
}

void setupLfo(SynthParams& p)
{
    // LFO global con vibrato: es la unica forma de que la huella vea el LFO
    // (F2: antes cada voz corria su copia con un acumulador compartido).
    p.lfoToDCO = 1.0f;
    p.lfoRate  = 0.75f;
}

void setupHpf2(SynthParams& p)
{
    p.hpfFreq = 2;
}

void setupChorusI(SynthParams& p)
{
    p.chorusMode = 1;
}

void setupChorusII(SynthParams& p)
{
    p.chorusMode = 2;
}

void setupChorusBoth(SynthParams& p)
{
    p.chorusMode = 3;
}

/** Los escenarios del banco. El init no es uno de ellos: es la base del rig. */
const Scenario kScenarios[] = {
    {"pwm_man", &setupPwmMan},
    {"pwm_env", &setupPwmEnv},
    {"lfo", &setupLfo},
    {"hpf2", &setupHpf2},
    {"chorusI", &setupChorusI},
    {"chorusII", &setupChorusII},
    {"chorusBoth", &setupChorusBoth},
};

// Banda de deriva por fila: la linea base guarda, en cada fila de escenario, el
// minimo y el maximo en % de su distancia a `init` al generarla, con un 10 % de
// holgura a cada lado. Un umbral global solo veia el escenario muerto (0,00 %);
// con banda se ve tambien la regresion parcial, que deja el escenario vivo pero
// movido. Un escenario muerto da 0,00 % exacto porque el rig no comparte estado
// (el bucle lo comprueba con un segundo render), y el centroide por tercios es
// continuo, sin la cuantizacion de un cruce. El test imprime cada par en
// `DRIFT,`, el mas flojo en `DRIFT_MIN,` y el que va mas justo de banda en
// `DRIFT_BAND,` (3 modelos x 7 escenarios). Que el escenario sea el correcto lo
// dice la linea base.
constexpr double kDriftBandPercent = 10.0;

/** Escenario del banco de render: el init es `setup` nulo. */
Fingerprint renderScenario(int model, void (*setup)(SynthParams&))
{
    return renderFingerprint(model, setup, RenderRig::kSeconds, true);
}

/** Configuracion de generacion que declara el manifiesto, con los valores del rig.
    Un solo sitio para nota, velocidad y nivel: si el rig cambia, el contrato cambia. */
test_support::GenerationConfig generationConfig(double seconds, std::initializer_list<int> models)
{
    test_support::GenerationConfig config;
    config.sampleRate   = RenderRig::kSampleRate;
    config.blockSize    = RenderRig::kBlock;
    config.seconds      = seconds;
    config.note         = RenderRig::kNote;
    config.velocity     = RenderRig::kVelocity;
    config.masterVolume = RenderRig::kMasterVolume;
    config.buildVersion = juce::String(JUNO_BUILD_VERSION).trim();

    for (int model : models)
        config.models.add(model);

    return config;
}

/** Cambio de la huella `f` respecto a `reference`, en %, por el tercio de
 *  centroide que mas se mueva; asi una modulacion periodica no se cancela. */
double driftPercent(const Fingerprint& reference, const Fingerprint& f)
{
    double drift = 0.0;
    for (int t = 0; t < 3; ++t)
    {
        if (reference.centroidThird[t] > 0.0)
            drift = juce::jmax(drift, std::abs(f.centroidThird[t] - reference.centroidThird[t]) / reference.centroidThird[t]);
    }

    return drift * 100.0;
}

/** Primer campo que cambia entre dos huellas, o vacio si son identicas bit a
    bit. El render no comparte estado, asi que repetirlo tiene que dar lo mismo;
    el nombre del campo es lo que hace util el mensaje cuando deja de serlo. */
juce::String firstFingerprintDifference(const Fingerprint& a, const Fingerprint& b)
{
    if (a.rms != b.rms) return "rms";
    if (a.peak != b.peak) return "pico";
    if (a.impulse != b.impulse) return "impulso";
    if (a.zcr != b.zcr) return "cruces por cero";
    if (a.centroid != b.centroid) return "centroide";

    for (int t = 0; t < 3; ++t)
    {
        if (a.rmsThird[t] != b.rmsThird[t]) return "rms del tercio " + juce::String(t + 1);
        if (a.centroidThird[t] != b.centroidThird[t]) return "centroide del tercio " + juce::String(t + 1);
    }

    return {};
}

using test_support::findRepoFile;

/** Fallo de fixture ausente: nombra la RAIZ del repo, no el cwd. */
juce::String missingFixtureMessage(const juce::String& relativePath)
{
    const auto root = test_support::resolveRepoRoot();
    return "no se encontro " + relativePath + (root.valid() ? " bajo la raiz " + root.dir.getFullPathName() : juce::String(": no hay raiz de repo (define JUNO_REPO_ROOT o deja la marca .repo-root)"));
}

/** Que debe hacer un banco con el fixture que pidio.

    `Malformed` (existe y no valida) falla siempre: no mira
    `JUNO_ALLOW_MISSING_FIXTURES`, asi que el flag no puede tapar un fichero
    roto. La ausencia (`Missing`, que si depende del flag) la resuelve
    `requireFile`.
*/
enum class FixtureGate
{
    Run,
    Missing,
    Malformed
};

/** Resultado de cargar un fixture: distingue "no esta" de "esta y no vale".

    Esa diferencia es la que decide cada banco: un fichero ausente se puede
    omitir con `JUNO_ALLOW_MISSING_FIXTURES=1`, pero uno que existe y no valida
    tiene que fallar. Solo `loadPatchFixture` lo rellena, y las filas solo llegan
    cuando el contrato entero paso (`gate == Run`): no hay que acordarse de
    vaciarlas.
*/
struct FixtureLoadResult
{
    std::vector<juce::StringArray> rows;
    juce::String error;
    FixtureGate gate = FixtureGate::Run;
};

/** Directorio de trabajo de los tests que copian fixtures: %TEMP%, nunca el
    repo. El subdirectorio se crea si no esta. */
juce::File tempFixtureDir(const juce::String& leafName)
{
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                   .getChildFile("ABDJUNiO601_" + leafName);
    dir.createDirectory();
    return dir;
}

/** Escribe `text` en `tempFixtureDir(leafName)/fileName` y devuelve el fichero. */
juce::File tempFixtureCsv(const juce::String& leafName, const juce::String& fileName,
                          const juce::String& text)
{
    const auto file = tempFixtureDir(leafName).getChildFile(fileName);
    file.replaceWithText(text);
    return file;
}

/**
 * Indices del CSV de junox-master (`patches/Juno60.csv`). Se leen por posicion
 * porque el fichero lo genera otro proyecto; la cabecera se valida una vez.
 */
enum J60Col
{
    cNumber = 0,
    cName,
    cRange,
    cLfoRate,
    cLfoDelay,
    cLfoTrigger,
    cDcoLfo,
    cDcoPwm,
    cPwmMod,
    cPulse,
    cSaw,
    cSubEnabled,
    cSub,
    cNoise,
    cHpf,
    cVcfFreq,
    cVcfRes,
    cVcfDir,
    cVcfEnv,
    cVcfLfo,
    cVcfKey,
    cVcaDir,
    cVcaValue,
    cEnvA,
    cEnvD,
    cEnvS,
    cEnvR,
    cChorus,
    cColumnCount
};

/** Cabecera exacta del fixture: el orden de estas columnas es el contrato del mapeo. */
const char* const j60HeaderNames[cColumnCount] = {
    "Number", "Name", "Range", "LFO Rate", "LFO Delay", "LFO Trigger",
    "DCO Lfo", "DCO PWM", "DCO Lfo Mod", "DCO Pulse", "DCO Saw",
    "DCO Sub Enabled", "DCO Sub", "DCO Noise", "HPF", "VCF Freq",
    "VCF Res", "VCF Dir", "VCF Env", "VCF LFO", "VCF Key", "VCA Dir",
    "VCA Value", "ENV Attack", "ENV Decay", "ENV Sustain", "ENV Release",
    "Chorus"};

/**
    Contrato de cabecera de un fixture: las `count` etiquetas, en su orden.

    No basta con comprobar las columnas que usa el mapeo: todas las tablas se
    leen por POSICION (`c[cLfoRate]`, `c[j6Hpf]`, ...), asi que un CSV con dos
    columnas intercambiadas o una mal etiquetada carga sin protestar y el banco
    entero acaba midiendo otro patch. Si el nombre aparece en el contrato pero
    en otra columna, se dice, para no buscar el fallo a mano.

    La comparacion no distingue mayusculas (y perdona espacios de sobra): las
    cabeceras las generan otros proyectos y una diferencia de estilo no cambia
    que columna es cual. El orden y el nombre si importan: eso es el contrato.
    Lo usan los tres fixtures con su propia tabla de nombres.
*/
bool validateHeaderNames(const juce::StringArray& headers,
                         const char* const* expected,
                         int count,
                         const juce::String& label,
                         juce::String& error)
{
    if (headers.size() != count)
    {
        error = label + ": cabecera de " + juce::String(headers.size()) + " columnas, se esperaban " + juce::String(count);
        return false;
    }

    for (int col = 0; col < count; ++col)
    {
        const juce::String found = headers[col].trim();
        const juce::String want  = expected[col];

        if (found.equalsIgnoreCase(want))
            continue;

        // Si el nombre existe en el contrato pero en otra columna, es un
        // reordenamiento: decirlo ahorra buscar el fallo a mano.
        int elsewhere = -1;
        for (int k = 0; k < count; ++k)
        {
            if (juce::String(expected[k]).equalsIgnoreCase(found))
            {
                elsewhere = k;
                break;
            }
        }

        error = label + ": columna " + juce::String(col) + ": se esperaba '" + want + "' y hay '" + found + "'";

        if (elsewhere >= 0)
            error += " (esa columna es la " + juce::String(elsewhere) + ")";

        return false;
    }

    return true;
}

/** Un fixture de patches, con lo que distingue a cada uno.

    La ruta, la tabla de etiquetas (el contrato de la cabecera), el ancho y la
    semantica de celda. Todo lo demas -existencia, lector estricto, orden de las
    etiquetas- es identico en los tres y lo aplica `loadPatchFixture`. El indice
    va en la columna 0 en los tres bancos, asi que no se declara.
*/
struct PatchFixture
{
    const char* path;
    const char* const* headerNames;
    int columns;
    bool (*validateRow)(const juce::StringArray&, int, juce::String&);

    juce::File file() const { return findRepoFile(path); }
};

/** Que lineas toca `editedFixtureCopy`; el resto del fichero queda intacto. */
enum class FixtureEdit
{
    headerAndFirstRow,
    firstRowOnly,
    headerOnly
};

/** Copia el CSV real de un fixture aplicando `edit` a la cabecera y/o a la
    primera fila de datos segun `mode`. Devuelve la copia en %TEMP%, nunca el
    original. */
juce::File editedFixtureCopy(juce::UnitTest& t, const PatchFixture& f,
                             const juce::String& leafName, const juce::String& fileName,
                             FixtureEdit mode,
                             const std::function<void(juce::StringArray&)>& edit)
{
    juce::StringArray lines;
    f.file().readLines(lines);

    juce::StringArray copy;
    bool headerSeen = false;
    int editedRows  = 0;

    for (const auto& line : lines)
    {
        const auto trimmed = line.trim();
        if (trimmed.isEmpty() || trimmed.startsWith("#"))
        {
            copy.add(line);
            continue;
        }

        juce::StringArray cells;
        cells.addTokens(trimmed, ",", "\"");

        if (cells.size() == f.columns && !headerSeen)
        {
            headerSeen = true; // esta es la cabecera

            if (mode != FixtureEdit::firstRowOnly)
                edit(cells);
        }
        else if (cells.size() == f.columns && editedRows == 0 && mode != FixtureEdit::headerOnly)
        {
            edit(cells);
            ++editedRows;
        }

        copy.add(cells.joinIntoString(","));
    }

    t.expect(headerSeen, "se copio la cabecera");

    if (mode != FixtureEdit::headerOnly)
        t.expectEquals(editedRows, 1, "se retoco una sola fila de datos");

    return tempFixtureCsv(leafName, fileName, copy.joinIntoString("\n"));
}

/** Carga un fixture de patches: un solo camino para los tres.

    Primero la existencia (ausente / roto, el aviso anclado a la raiz del repo),
    despues el lector estricto (`readStrictCsv`: ancho, indice unico, ninguna
    fila ignorada), despues las etiquetas de la cabecera contra la tabla del
    fixture y por ultimo la semantica de cada celda. Un fixture ausente o que no
    valida no devuelve NUNCA filas: esa clasificacion es la unica que los bancos
    miran.

    `file` sustituye al fichero del repo para probar una copia (banco de
    contrato) sin tocar el real; por defecto, la ruta del fixture.
*/
FixtureLoadResult loadPatchFixture(const PatchFixture& fixture,
                                   const juce::File& file = {})
{
    const auto actual = (file == juce::File()) ? fixture.file() : file;
    const auto shown  = juce::String(fixture.path);

    FixtureLoadResult result;

    if (!actual.existsAsFile())
    {
        result.gate  = FixtureGate::Missing;
        result.error = missingFixtureMessage(shown);
        return result;
    }

    test_support::StrictCsvSpec spec;
    spec.expectedColumns = fixture.columns;
    spec.label           = shown;

    const auto csv = test_support::readStrictCsv(actual, spec);
    result.error   = csv.error;

    // Un solo sitio decide: si algo no vale, el fixture existe pero no sirve.
    bool valid = csv.ok();

    if (valid)
        valid = validateHeaderNames(csv.headers, fixture.headerNames, fixture.columns, shown,
                                    result.error);

    for (size_t i = 0; valid && i < csv.rows.size(); ++i)
        valid = fixture.validateRow(csv.rows[i], csv.lineNumbers[i], result.error);

    if (!valid)
    {
        result.gate = FixtureGate::Malformed;
        return result;
    }

    result.rows = csv.rows;
    return result;
}

/** Numero finito completo (nada de "12abc" ni de ""): base de la validacion de filas. */
bool parseFixtureFloat(const juce::String& text, float& value)
{
    const auto trimmed = text.trim();
    if (trimmed.isEmpty()) return false;

    const char* begin   = trimmed.toRawUTF8();
    char* end           = nullptr;
    const double parsed = std::strtod(begin, &end);
    if (end == begin || *end != '\0' || !std::isfinite(parsed)) return false;

    value = static_cast<float>(parsed);
    return true;
}

/** Entero completo, sin decimales ni sufijos. */
bool parseFixtureInt(const juce::String& text, int& value)
{
    const auto trimmed = text.trim();
    if (trimmed.isEmpty()) return false;

    const char* begin = trimmed.toRawUTF8();
    char* end         = nullptr;
    const long parsed = std::strtol(begin, &end, 10);
    if (end == begin || *end != '\0' || parsed < (long)std::numeric_limits<int>::min() || parsed > (long)std::numeric_limits<int>::max())
        return false;

    value = static_cast<int>(parsed);
    return true;
}

/** Los deslizadores del CSV van 0..10; el loader ya los valida sin acotarlos. */
float slider10(const juce::String& s)
{
    return s.getFloatValue() / 10.0f;
}

/** Una regla de celda: la columna, si su dominio es entero y los limites. */
struct CellRule
{
    int column;
    bool integer;
    float min;
    float max;
};

/** Valida una fila: las reglas de celda y despues el nombre, que es la
    identidad del patch. El primer fallo deja el error con la linea y la
    etiqueta de la columna. Es el mismo camino para los tres bancos; cada uno
    declara su tabla y, si acaso, sus enumerados de texto aparte. */
bool validateFixtureRow(const juce::StringArray& c, const juce::String& where,
                        const char* const* names, const CellRule* rules, int ruleCount,
                        int nameColumn, juce::String& error)
{
    const auto bound = [](float value) {
        return juce::String(value, 0);
    };

    for (int i = 0; i < ruleCount; ++i)
    {
        const auto& rule = rules[i];
        const auto name  = juce::String(names[rule.column]);
        const auto range = bound(rule.min) + ".." + bound(rule.max);

        if (rule.integer)
        {
            int value = 0;
            if (!parseFixtureInt(c[rule.column], value))
            {
                error = where + name + " debe ser un entero " + range;
                return false;
            }

            if ((float)value < rule.min || (float)value > rule.max)
            {
                error = where + name + " debe ser un entero " + range + ", hay " + juce::String(value);
                return false;
            }
        }
        else
        {
            float value = 0.0f;
            if (!parseFixtureFloat(c[rule.column], value))
            {
                error = where + name + " debe ser un numero " + range;
                return false;
            }

            if (value < rule.min || value > rule.max)
            {
                error = where + name + " debe estar en " + range + ", hay " + juce::String(value);
                return false;
            }
        }
    }

    if (c[nameColumn].trim().isEmpty())
    {
        error = where + names[nameColumn] + " no puede estar vacio";
        return false;
    }

    return true;
}

/**
 * Mapeo 27 campos -> SynthParams. La tabla completa (conversiones, destinos y
 * campos sin equivalente) esta en INFORME_AUDITORIA_J60_J6.md §11.4, unica
 * fuente de verdad; aqui solo se aplica.
 */
void applyJ60Patch(SynthParams& p, const juce::StringArray& c)
{
    const juce::String range = c[cRange].trim().toUpperCase();
    p.dcoRange               = (range == "D") ? 0 : (range == "U" ? 2 : 1);

    p.lfoRate  = slider10(c[cLfoRate]);
    p.lfoDelay = slider10(c[cLfoDelay]);

    p.lfoToDCO  = slider10(c[cDcoLfo]);
    p.pwmAmount = slider10(c[cDcoPwm]);

    const juce::String pwmMod = c[cPwmMod].trim().toUpperCase();
    p.pwmMode                 = (pwmMod == "M") ? 1 : ((pwmMod == "E") ? 2 : 0);

    p.pulseOn = c[cPulse].getIntValue() != 0;
    p.sawOn   = c[cSaw].getIntValue() != 0;

    p.subOscLevel = (c[cSubEnabled].getIntValue() != 0) ? slider10(c[cSub]) : 0.0f;
    p.noiseLevel  = slider10(c[cNoise]);

    p.hpfFreq = juce::roundToInt(c[cHpf].getFloatValue());

    p.vcfFreq      = slider10(c[cVcfFreq]);
    p.resonance    = slider10(c[cVcfRes]);
    p.vcfPolarity  = (c[cVcfDir].trim().toUpperCase() == "I") ? 1 : 0;
    p.envAmount    = slider10(c[cVcfEnv]);
    p.lfoToVCF     = slider10(c[cVcfLfo]);
    p.kybdTracking = slider10(c[cVcfKey]);

    p.vcaMode  = (c[cVcaDir].trim().toUpperCase() == "G") ? 1 : 0;
    p.vcaLevel = 0.5f + c[cVcaValue].getFloatValue() / 10.0f;

    p.attack  = slider10(c[cEnvA]);
    p.decay   = slider10(c[cEnvD]);
    p.sustain = slider10(c[cEnvS]);
    p.release = slider10(c[cEnvR]);

    p.chorusMode = c[cChorus].getIntValue();
}

/**
 * Reutiliza un patch real del 60 como material de regresion para el 6.
 *
 * El Juno-6 no tiene memoria de patches ni banco de fabrica: no existe un
 * "patch del 6" nativo. Los 56 patches del 60 son valores reales de panel y
 * el 6/60 comparten DCO, VCF, ADSR, VCA y coro. El unico control con otra
 * representacion es el HPF: el 60 usa cuatro pasos y el 6 un potenciometro
 * continuo. Se conserva la posicion de panel (paso/3) y se deja la fraccion a
 * cero; no es una equivalencia de frecuencia: el paso 0 del 60 es bypass y el
 * minimo del 6 queda en 38,6 Hz. El banco sintetico J6 cubre las posiciones
 * continuas que este corpus no puede aportar. No se presentan como patches de
 * fabrica del 6. El resto del mapeo es el de applyJ60Patch; la tabla esta en
 * INFORME_AUDITORIA_J60_J6.md §11.4.
 */
void applyJ60PatchToJ6(SynthParams& p, const juce::StringArray& c)
{
    applyJ60Patch(p, c);
    p.hpfFreqFine = 0.0f;
}

/** Bytes de fabrica del 106 (0..127) al rango normalizado del motor. */
float raw127(uint8_t v)
{
    return static_cast<float>(v) / 127.0f;
}

/**
 * Mapeo del patch de fabrica del 106 (18 bytes) a SynthParams.
 *
 * Los 16 sliders son bytes 0..127 -> /127. Los switches no son parametros
 * continuos: SW1 (rango/ondas/chorus) y SW2 (PWM/VCF/VCA/HPF) se decodifican
 * con JunoProtocol, la misma rutina que usa el importador. El 106 solo tiene
 * PWM LFO/MAN; chorusMode se deriva de chorus1/2. El patch de fabrica no
 * codifica LFO Trigger, asi que el rig llama al motor sin pulsador (AUTO).
 */
void applyJ106Patch(SynthParams& p, const JunoPatch& patch)
{
    p.lfoRate      = raw127(patch.lfoRate);
    p.lfoDelay     = raw127(patch.lfoDelay);
    p.lfoToDCO     = raw127(patch.lfoToDCO);
    p.pwmAmount    = raw127(patch.pwm);
    p.noiseLevel   = raw127(patch.noise);
    p.vcfFreq      = raw127(patch.vcfFreq);
    p.resonance    = raw127(patch.resonance);
    p.envAmount    = raw127(patch.envAmount);
    p.lfoToVCF     = raw127(patch.lfoToVCF);
    p.kybdTracking = raw127(patch.kybdTracking);
    p.vcaLevel     = raw127(patch.vcaLevel);
    p.attack       = raw127(patch.attack);
    p.decay        = raw127(patch.decay);
    p.sustain      = raw127(patch.sustain);
    p.release      = raw127(patch.release);
    p.subOscLevel  = raw127(patch.subOsc);

    JunoProtocol::decodeSW1(patch.sw1, p);
    JunoProtocol::decodeSW2(patch.sw2, p);
    p.chorusMode = p.chorus1 ? 1 : (p.chorus2 ? 2 : 0);
}

/**
 * Indices del CSV derivado de `KR106_Presets.h`. Las filas guardan los valores
 * de fabrica como enteros 0..127 (sliders) o posiciones de switch, sin
 * normalizar, para que el fixture se pueda contrastar con el volcado original.
 */
enum J106KrCol
{
    j106KrIndex = 0,
    j106KrName,
    j106KrLfoRate,
    j106KrLfoDelay,
    j106KrLfoToDCO,
    j106KrPwm,
    j106KrSub,
    j106KrSubSwitch,
    j106KrNoise,
    j106KrHpf,
    j106KrVcfFreq,
    j106KrResonance,
    j106KrEnvAmount,
    j106KrLfoToVCF,
    j106KrKybdTracking,
    j106KrVcaLevel,
    j106KrAttack,
    j106KrDecay,
    j106KrSustain,
    j106KrRelease,
    j106KrPulse,
    j106KrSaw,
    j106KrChorus,
    j106KrDcoRange,
    j106KrPwmMode,
    j106KrVcfPolarity,
    j106KrVcaMode,
    j106KrColumnCount
};

/**
 * Mapeo del fixture de KR-106 al motor.
 *
 * Los 44 argumentos de `MakePreset` siguen el enum EParams de KR-106. Los
 * indices que usa este banco son:
 *  - 3..19: sliders (LFO, DCO, VCF, VCA y ADSR) en bytes 0..127.
 *  - 23/24: Pulse y Saw. 25: interruptor de Sub; 26..28: Chorus Off/I/II.
 *  - 29: octava, con la convencion de KR-106 invertida respecto al rango
 *    SysEx: 0 = 4', 1 = 8', 2 = 16'.
 *  - 33..35: PWM Mode, polaridad del VCF y modo del VCA.
 *
 * El 106 no codifica el trigger del LFO en el patch: todos los patches de
 * fabrica de KR-106 traen `kLfoMode = 0` (AUTO), asi que el rig llama al
 * motor sin pulsador (AUTO). El switch de Sub no se puede leer con decodeSW1 porque
 * esa rutina es la del protocolo SysEx de 18 bytes; aqui se aplica antes de
 * normalizar el nivel, que es lo que hace el decodificador de KR-106.
 */
void applyJ106KrPatch(SynthParams& p, const juce::StringArray& c)
{
    auto raw127 = [&c](int col) {
        return (float)juce::jlimit(0, 127, c[col].getIntValue()) / 127.0f;
    };

    p.lfoRate      = raw127(j106KrLfoRate);
    p.lfoDelay     = raw127(j106KrLfoDelay);
    p.lfoToDCO     = raw127(j106KrLfoToDCO);
    p.pwmAmount    = raw127(j106KrPwm);
    p.noiseLevel   = raw127(j106KrNoise);
    p.vcfFreq      = raw127(j106KrVcfFreq);
    p.resonance    = raw127(j106KrResonance);
    p.envAmount    = raw127(j106KrEnvAmount);
    p.lfoToVCF     = raw127(j106KrLfoToVCF);
    p.kybdTracking = raw127(j106KrKybdTracking);
    p.vcaLevel     = raw127(j106KrVcaLevel);
    p.attack       = raw127(j106KrAttack);
    p.decay        = raw127(j106KrDecay);
    p.sustain      = raw127(j106KrSustain);
    p.release      = raw127(j106KrRelease);

    p.subOscLevel = c[j106KrSubSwitch].getIntValue() != 0
                        ? raw127(j106KrSub)
                        : 0.0f;

    p.hpfFreq     = juce::jlimit(0, 3, c[j106KrHpf].getIntValue());
    p.pulseOn     = c[j106KrPulse].getIntValue() != 0;
    p.sawOn       = c[j106KrSaw].getIntValue() != 0;
    p.chorusMode  = juce::jlimit(0, 3, c[j106KrChorus].getIntValue());
    p.dcoRange    = juce::jlimit(0, 2, c[j106KrDcoRange].getIntValue());
    p.pwmMode     = juce::jlimit(0, 2, c[j106KrPwmMode].getIntValue());
    p.vcfPolarity = c[j106KrVcfPolarity].getIntValue() != 0 ? 1 : 0;
    p.vcaMode     = c[j106KrVcaMode].getIntValue() != 0 ? 1 : 0;
}

/** Cabecera exacta del fixture de KR-106: 27 etiquetas, en el orden del enum. */
const char* const j106KrHeaderNames[j106KrColumnCount] = {
    "index", "name", "lfo_rate", "lfo_delay", "lfo_to_dco", "pwm", "sub", "sub_switch",
    "noise", "hpf", "vcf_freq", "resonance", "env_amount", "lfo_to_vcf", "kybd_tracking",
    "vca_level", "attack", "decay", "sustain", "release", "pulse", "saw", "chorus",
    "dco_range", "pwm_mode", "vcf_polarity", "vca_mode"};

/**
    Semantica de una fila de KR-106, con los mismos criterios que el 60.

    El mapeo limita con `jlimit` y convierte con `getIntValue()`, que devuelve 0
    ante basura: una celda fuera de rango o no numerica acabaria midiendo un
    patch que no esta en el fichero. Aqui se rechaza en vez de corregirla en
    silencio.
*/
bool validateJ106KrRow(const juce::StringArray& c, int line, juce::String& error)
{
    const juce::String where = "KR106_J106.csv:" + juce::String(line) + ": ";

    // Bytes 0..127, interruptores y escalonados del panel. El chorus llega a 3
    // (I+II) y `applyJ106KrPatch` lo acota a 0..3, no a 2: una celda 3 es un
    // patch valido y no se puede rechazar.
    static const CellRule rules[] = {
        {j106KrLfoRate, true, 0.0f, 127.0f},
        {j106KrLfoDelay, true, 0.0f, 127.0f},
        {j106KrLfoToDCO, true, 0.0f, 127.0f},
        {j106KrPwm, true, 0.0f, 127.0f},
        {j106KrSub, true, 0.0f, 127.0f},
        {j106KrNoise, true, 0.0f, 127.0f},
        {j106KrVcfFreq, true, 0.0f, 127.0f},
        {j106KrResonance, true, 0.0f, 127.0f},
        {j106KrEnvAmount, true, 0.0f, 127.0f},
        {j106KrLfoToVCF, true, 0.0f, 127.0f},
        {j106KrKybdTracking, true, 0.0f, 127.0f},
        {j106KrVcaLevel, true, 0.0f, 127.0f},
        {j106KrAttack, true, 0.0f, 127.0f},
        {j106KrDecay, true, 0.0f, 127.0f},
        {j106KrSustain, true, 0.0f, 127.0f},
        {j106KrRelease, true, 0.0f, 127.0f},
        {j106KrSubSwitch, true, 0.0f, 1.0f},
        {j106KrPulse, true, 0.0f, 1.0f},
        {j106KrSaw, true, 0.0f, 1.0f},
        {j106KrVcfPolarity, true, 0.0f, 1.0f},
        {j106KrVcaMode, true, 0.0f, 1.0f},
        {j106KrHpf, true, 0.0f, 3.0f},
        {j106KrChorus, true, 0.0f, 3.0f},
        {j106KrDcoRange, true, 0.0f, 2.0f},
        {j106KrPwmMode, true, 0.0f, 2.0f},
    };

    return validateFixtureRow(c, where, j106KrHeaderNames, rules, (int)std::size(rules),
                              j106KrName, error);
}

/** El fixture de KR-106: 27 columnas, indice en la 0, celdas de 0 a 127. */
const PatchFixture kJ106KrFixture{"Tests/fixtures/KR106_J106.csv", j106KrHeaderNames,
                                  j106KrColumnCount, &validateJ106KrRow};

/** Indices del CSV del banco sintetico propio del Juno-6. */
enum J6Col
{
    j6Index = 0,
    j6Name,
    j6Volume,
    j6OctaveTranspose,
    j6LfoRate,
    j6LfoDelay,
    j6LfoMode,
    j6DcoLfo,
    j6DcoPwm,
    j6PwmMode,
    j6Pulse,
    j6Saw,
    j6SubEnabled,
    j6Sub,
    j6Noise,
    j6Hpf,
    j6VcfFreq,
    j6VcfRes,
    j6VcfPolarity,
    j6VcfEnv,
    j6VcfLfo,
    j6VcfKey,
    j6VcaMode,
    j6Attack,
    j6Decay,
    j6Sustain,
    j6Release,
    j6Chorus,
    j6ColumnCount
};

/** Mapeo del CSV sintetico del Juno-6 al motor (el CSV ya usa el orden del motor).
 *  HPF 0..1 -> hpfFreq=floor(hpf*3)+fraccion; sub=interruptor?nivel:0;
 *  volume no se aplica (vcaLevel=0,5); dcoRange=1 (8'); lfoMode no se aplica. */
void applyJ6Patch(SynthParams& p, const juce::StringArray& c)
{
    p.dcoRange = 1;

    p.lfoRate   = c[j6LfoRate].getFloatValue();
    p.lfoDelay  = c[j6LfoDelay].getFloatValue();
    p.lfoToDCO  = c[j6DcoLfo].getFloatValue();
    p.pwmAmount = c[j6DcoPwm].getFloatValue();
    p.pwmMode   = c[j6PwmMode].getIntValue();

    p.pulseOn = c[j6Pulse].getIntValue() != 0;
    p.sawOn   = c[j6Saw].getIntValue() != 0;

    p.subOscLevel = (c[j6SubEnabled].getIntValue() != 0) ? c[j6Sub].getFloatValue() : 0.0f;
    p.noiseLevel  = c[j6Noise].getFloatValue();

    const float hpf    = juce::jlimit(0.0f, 1.0f, c[j6Hpf].getFloatValue());
    const float hpfPos = hpf * 3.0f;
    p.hpfFreq          = juce::jlimit(0, 3, (int)std::floor(hpfPos));
    p.hpfFreqFine      = juce::jlimit(0.0f, 1.0f, hpfPos - (float)p.hpfFreq);

    p.vcfFreq      = c[j6VcfFreq].getFloatValue();
    p.resonance    = c[j6VcfRes].getFloatValue();
    p.vcfPolarity  = c[j6VcfPolarity].getIntValue() != 0 ? 1 : 0;
    p.envAmount    = c[j6VcfEnv].getFloatValue();
    p.lfoToVCF     = c[j6VcfLfo].getFloatValue();
    p.kybdTracking = c[j6VcfKey].getFloatValue();

    p.vcaMode  = c[j6VcaMode].getIntValue() != 0 ? 1 : 0;
    p.vcaLevel = 0.5f;

    p.attack  = c[j6Attack].getFloatValue();
    p.decay   = c[j6Decay].getFloatValue();
    p.sustain = c[j6Sustain].getFloatValue();
    p.release = c[j6Release].getFloatValue();

    p.chorusMode = c[j6Chorus].getIntValue();
}

/** Cabecera exacta del fixture del Juno-6: 28 etiquetas, en el orden del enum. */
const char* const j6HeaderNames[j6ColumnCount] = {
    "index", "name", "volume", "octaveTranspose", "lfoRate", "lfoDelay", "lfoMode",
    "dcoLfo", "dcoPwm", "pwmMode", "pulse", "saw", "subEnabled", "sub", "noise", "hpf",
    "vcfFreq", "vcfRes", "vcfPolarity", "vcfEnv", "vcfLfo", "vcfKey", "vcaMode",
    "attack", "decay", "sustain", "release", "chorus"};

/**
    Semantica de una fila del Juno-6, con los mismos criterios que el 60.

    `applyJ6Patch` lee con `getFloatValue()`/`getIntValue()`, que devuelven 0 ante
    una celda vacia o con texto: sin esta validacion un valor imposible entraba
    como cero sin dejar rastro. Aqui se rechaza la fila.
*/
bool validateJ6Row(const juce::StringArray& c, int line, juce::String& error)
{
    const juce::String where = "Juno6.csv:" + juce::String(line) + ": ";

    // Solo las columnas que lee `applyJ6Patch`; `volume`, `octaveTranspose` y
    // `lfoMode` siguen en el CSV como documentacion, pero nadie las lee.
    static const CellRule rules[] = {
        {j6LfoRate, false, 0.0f, 1.0f},
        {j6LfoDelay, false, 0.0f, 1.0f},
        {j6DcoLfo, false, 0.0f, 1.0f},
        {j6DcoPwm, false, 0.0f, 1.0f},
        {j6Sub, false, 0.0f, 1.0f},
        {j6Noise, false, 0.0f, 1.0f},
        {j6Hpf, false, 0.0f, 1.0f},
        {j6VcfFreq, false, 0.0f, 1.0f},
        {j6VcfRes, false, 0.0f, 1.0f},
        {j6VcfEnv, false, 0.0f, 1.0f},
        {j6VcfLfo, false, 0.0f, 1.0f},
        {j6VcfKey, false, 0.0f, 1.0f},
        {j6Attack, false, 0.0f, 1.0f},
        {j6Decay, false, 0.0f, 1.0f},
        {j6Sustain, false, 0.0f, 1.0f},
        {j6Release, false, 0.0f, 1.0f},
        {j6Pulse, true, 0.0f, 1.0f},
        {j6Saw, true, 0.0f, 1.0f},
        {j6SubEnabled, true, 0.0f, 1.0f},
        {j6VcfPolarity, true, 0.0f, 1.0f},
        {j6VcaMode, true, 0.0f, 1.0f},
        {j6PwmMode, true, 0.0f, 2.0f},
        {j6Chorus, true, 0.0f, 3.0f},
    };

    return validateFixtureRow(c, where, j6HeaderNames, rules, (int)std::size(rules), j6Name,
                              error);
}

/** El fixture del Juno-6: 28 columnas, indice en la 0, celdas normalizadas. */
const PatchFixture kJ6Fixture{"Tests/fixtures/Juno6.csv", j6HeaderNames,
                              j6ColumnCount, &validateJ6Row};

bool j60OneOf(const juce::String& text, std::initializer_list<const char*> allowed)
{
    const auto value = text.trim().toUpperCase();
    for (const char* candidate : allowed)
        if (value == candidate) return true;
    return false;
}

/** Las reglas de celda del 60: deslizadores 0..10 (VCA Value en -3..5),
    interruptores, HPF de cuatro pasos y chorus. El numero de patch, el nombre y
    los enumerados de texto se validan aparte. */
const CellRule j60CellRules[] = {
    {cLfoRate, false, 0.0f, 10.0f},
    {cLfoDelay, false, 0.0f, 10.0f},
    {cDcoLfo, false, 0.0f, 10.0f},
    {cDcoPwm, false, 0.0f, 10.0f},
    {cSub, false, 0.0f, 10.0f},
    {cNoise, false, 0.0f, 10.0f},
    {cVcfFreq, false, 0.0f, 10.0f},
    {cVcfRes, false, 0.0f, 10.0f},
    {cVcfEnv, false, 0.0f, 10.0f},
    {cVcfLfo, false, 0.0f, 10.0f},
    {cVcfKey, false, 0.0f, 10.0f},
    {cVcaValue, false, -3.0f, 5.0f},
    {cEnvA, false, 0.0f, 10.0f},
    {cEnvD, false, 0.0f, 10.0f},
    {cEnvS, false, 0.0f, 10.0f},
    {cEnvR, false, 0.0f, 10.0f},
    {cPulse, true, 0.0f, 1.0f},
    {cSaw, true, 0.0f, 1.0f},
    {cSubEnabled, true, 0.0f, 1.0f},
    {cHpf, true, 0.0f, 3.0f},
    {cChorus, true, 0.0f, 2.0f},
};

/** Valida una fila antes de que el motor pueda normalizar un dato invalido. */
bool validateJ60Row(const juce::StringArray& c, int line, juce::String& error)
{
    const juce::String where = "fila " + juce::String(line) + ": ";

    const auto fail = [&where, &error](const juce::String& message) {
        error = where + message;
        return false;
    };

    int number = 0;
    if (!parseFixtureInt(c[cNumber], number) || number <= 0)
        return fail("Number invalido");

    if (!validateFixtureRow(c, where, j60HeaderNames, j60CellRules, (int)std::size(j60CellRules),
                            cName, error))
        return false;

    if (!j60OneOf(c[cRange], {"N", "D", "U"}))
        return fail("Range debe ser N, D o U");
    if (!j60OneOf(c[cLfoTrigger], {"A", "M"}))
        return fail("LFO Trigger debe ser A o M");
    if (!j60OneOf(c[cPwmMod], {"L", "M", "E"}))
        return fail("DCO Lfo Mod debe ser L, M o E");
    if (!j60OneOf(c[cVcfDir], {"N", "I"}))
        return fail("VCF Dir debe ser N o I");
    if (!j60OneOf(c[cVcaDir], {"E", "G"}))
        return fail("VCA Dir debe ser E o G");

    return true;
}

/** El fixture del 60: el orden de `j60HeaderNames` es el contrato del mapeo
    (INFORME_AUDITORIA_J60_J6.md §11.4); 28 columnas con el numero en la 0. */
const PatchFixture kJ60Fixture{"Tests/fixtures/Juno60.csv", j60HeaderNames,
                               cColumnCount, &validateJ60Row};

} // namespace

// Tolerancias de las lineas base de huellas, compartidas por el banco de
// escenarios y los de patches (incluido el local del 6): RMS al 0,5 %, pico,
// impulso y ventana de ataque al 1 %, cruces y centroide al 2 %. Los suelos absolutos de pico,
// cruces y centroide evitan pedirle a una fila casi nula una precision que
// ningun render cumple. Los mensajes de fallo llevan el porcentaje escrito:
// al mover un numero hay que mover su texto.
constexpr double kHalfPercentTolerance = 0.005;
constexpr double kOnePercentTolerance  = 0.01;
constexpr double kTwoPercentTolerance  = 0.02;
constexpr double kPeakFloor            = 0.001;
constexpr double kShapeFloor           = 1.0;

/** Compara una huella con su fila de linea base. La escalera de tolerancias y
    sus mensajes son los mismos en todos los bancos; el impulso (subida del
    envolvente pasada la ventana DC) solo se compara cuando la fila lo trae
    (`expected.impulse > 0`), que hoy es solo la linea base de escenarios.
    Devuelve false si la fila no trae RMS, que es cuando no hay nada que
    comparar. */
bool expectFingerprintMatches(juce::UnitTest& unitTest, const juce::String& key,
                              const Fingerprint& f, const Fingerprint& expected)
{
    if (!(expected.rms > 0.0))
    {
        unitTest.expect(false, key + ": falta en la linea base");
        return false;
    }

    unitTest.expectWithinAbsoluteError(f.rms, expected.rms, expected.rms * kHalfPercentTolerance,
                                       key + ": RMS estable al 0,5 %");
    unitTest.expectWithinAbsoluteError(f.peak, expected.peak,
                                       juce::jmax(kPeakFloor, expected.peak * kOnePercentTolerance),
                                       key + ": pico estable al 1 %");

    // `impulse` ronda 1 y la puerta ya garantiza que la fila lo trae: tolerancia
    // relativa, sin el suelo de pico que se puso cuando medía ~4.
    if (expected.impulse > 0.0)
        unitTest.expectWithinAbsoluteError(f.impulse, expected.impulse,
                                           expected.impulse * kOnePercentTolerance,
                                           key + ": subida del envolvente estable al 1 %");

    unitTest.expectWithinAbsoluteError(f.zcr, expected.zcr,
                                       juce::jmax(kShapeFloor, expected.zcr * kTwoPercentTolerance),
                                       key + ": cruces por cero estables al 2 %");
    unitTest.expectWithinAbsoluteError(f.centroid, expected.centroid,
                                       juce::jmax(kShapeFloor, expected.centroid * kTwoPercentTolerance),
                                       key + ": centroide estable al 2 %");
    return true;
}

/**
 * Base comun de los bancos de patches: un caso es un patch ya mapeado a
 * SynthParams. El bucle de render, invariantes, huellas y comparacion contra
 * la linea base es identico para todos; solo cambia como se construye cada
 * caso.
 */
class FixturePolicyTestBase : public juce::UnitTest
{
protected:
    explicit FixturePolicyTestBase(const juce::String& name,
                                   const juce::String& category = "Integration")
        : juce::UnitTest(name, category) {}

    /** Resuelve un fichero del repo. Si falta, registra el fallo (o el skip con
        el flag explicito `JUNO_ALLOW_MISSING_FIXTURES=1`) y devuelve vacio. */
    juce::File requireFile(const juce::String& relativePath)
    {
        const auto check = test_support::requireFixture(relativePath);

        // Un skip se anota y se dice en la salida: no cuenta como cobertura.
        test_support::recordCoverageFile(getName(), relativePath,
                                         !check.missing ? "ok"
                                                        : (check.skipAllowed ? "omitido" : "ausente"));

        if (!check.missing)
            return check.file;

        if (check.skipAllowed)
            logMessage("SKIP " + getName() + ": " + relativePath + " ausente (" + juce::String(test_support::kAllowMissingFixturesEnv) + "=1)");

        // El mensaje de `requireFixture` ya dice bajo que raiz se busco (o que
        // no hay raiz); el cwd lo completa cuando la raiz sale de el.
        expect(check.skipAllowed,
               check.message + " [cwd: " + juce::File::getCurrentWorkingDirectory().getFullPathName() + "]");
        return {};
    }
};

class PatchBenchTestBase : public FixturePolicyTestBase
{
protected:
    struct Case
    {
        juce::String key;
        juce::String baselineKey;
        std::function<void(SynthParams&)> apply;
    };

    struct Summary
    {
        bool haveBaseline = false;
        int checked       = 0;
        juce::StringArray distinctPrints;
    };

    explicit PatchBenchTestBase(const juce::String& name)
        : FixturePolicyTestBase(name, "Integration") {}

    /** Carga el fixture del banco y resuelve la puerta.

        Devuelve las filas solo cuando el contrato entero paso. Si el fixture no
        esta, lo decide `requireFile` (fail-closed, o skip con el flag); si
        existe pero no vale, el banco falla, porque el flag de ausentes no puede
        tapar un CSV roto. En los dos casos devuelve vacio (un fixture valido
        nunca viene sin filas: `readStrictCsv` rechaza un CSV solo con cabecera)
        y el banco se para, que es lo unico que cada uno tiene que mirar. */
    std::vector<juce::StringArray> loadBankRows(const PatchFixture& fixture,
                                                const juce::String& bankName)
    {
        // La tabla es la unica fuente de verdad: un fixture nuevo sin declarar
        // falla aqui, tanto si existe en este disco como si no. Sin esto, un
        // banco podria medir un CSV que un clon limpio nunca tendria.
        if (!test_support::isDeclaredArtifact(fixture.path))
        {
            expect(false, bankName + ": '" + juce::String(fixture.path) + "' no esta declarado en declaredArtifacts()");
            return {};
        }

        const auto load = loadPatchFixture(fixture);

        if (load.gate == FixtureGate::Run)
            return load.rows;

        if (load.gate == FixtureGate::Missing)
            requireFile(fixture.path);
        else
            expect(false, bankName + " existe pero esta mal formado: " + load.error);

        return {};
    }

    /** Una fila de linea base por caso: `rms,peak,zcr,centroid` tras la clave,
        seis columnas como el resto de los bancos de patches. `impulse` no entra
        en la huella de patches (ver `brainstorm.md` 2).

        Con `seedIfMissing` el banco escribe la linea base que falta con las
        filas de esta misma pasada y la compara acto seguido: una sola tirada
        sirve para emitirla y para leerla. Solo lo usa el banco local del 6,
        cuya linea base vive fuera del repo; los bancos versionados siguen
        fallando si su fichero no esta. */
    Summary renderPatchBank(int model, const juce::String& logPrefix,
                            const juce::File& baseline,
                            const std::vector<Case>& cases,
                            bool seedIfMissing = false)
    {
        Summary result;
        result.haveBaseline = baseline.existsAsFile();
        logMessage(result.haveBaseline
                       ? "Linea base: " + baseline.getFullPathName()
                       : "Sin linea base (se imprime " + logPrefix + ",... para crearla)");

        // La configuracion declarada en el manifiesto tiene que ser la de este
        // rig: si cambia el reloj o la ventana, la linea base ya no significa lo
        // mismo, y esto falla en vez de comparar otra cosa.
        if (result.haveBaseline)
        {
            const auto actual = generationConfig(RenderRig::kPatchSecond, {model});

            const auto relative = baseline.getRelativePathFrom(test_support::resolveRepoRoot().dir);

            // Las lineas base locales (p. ej. la del banco opcional del J6) no
            // estan en el manifiesto del repo: ahi no hay configuracion que
            // comparar, y se dice en vez de dar el chequeo por bueno.
            if (test_support::baselineIsDeclared(relative))
            {
                const auto problems = test_support::checkGenerationForBaseline(relative, actual);

                expect(problems.isEmpty(),
                       "generacion declarada de " + relative + ": " + problems.joinIntoString(" | "));
            }
            else if (test_support::isDeclaredArtifact(relative))
            {
                // Una linea base de la tabla de artefactos que el manifiesto no
                // declara no es "local": es un manifiesto roto o desfasado. Si
                // aqui solo se avisara, la procedencia quedaria sin verificar y
                // el banco seguiria comparando filas como si nada.
                expect(false, "generacion declarada de " + relative + ": el manifiesto no la declara (procedencia sin verificar)");
            }
            else
            {
                logMessage("GENERACION SIN DECLARAR: " + relative + " (linea base local, fuera del manifiesto del repo)");
            }
        }

        // Cobertura: cada patch del banco tiene que estar una sola vez en la
        // linea base, y no puede sobrar ninguna fila. Va en un lambda porque se
        // repite cuando el banco acaba de escribir la linea base que faltaba.
        const auto readCoverage = [&]() {
            test_support::BaselineCoverage cov;
            if (!result.haveBaseline)
                return cov;

            juce::StringArray expectedKeys;
            for (const auto& patch : cases)
                expectedKeys.add(patch.baselineKey);

            test_support::BaselineSpec coverageSpec;
            coverageSpec.keyCells  = 1;
            coverageSpec.hasHeader = true;
            coverageSpec.label     = logPrefix;

            cov = test_support::checkBaselineCoverage(baseline.loadFileAsString(), expectedKeys,
                                                      coverageSpec);

            expect(cov.missing.isEmpty(),
                   logPrefix + ": faltan filas en la linea base: " + test_support::summariseKeys(cov.missing));
            expect(cov.duplicated.isEmpty(),
                   logPrefix + ": filas duplicadas en la linea base: " + test_support::summariseKeys(cov.duplicated));
            expect(cov.extra.isEmpty(),
                   logPrefix + ": filas de mas en la linea base: " + test_support::summariseKeys(cov.extra));

            logMessage(logPrefix + ": " + cov.summary());
            return cov;
        };

        test_support::BaselineCoverage coverage = readCoverage();

        struct Rendered
        {
            Case patch;
            Fingerprint fingerprint;
            juce::String row;
        };

        std::vector<Rendered> rendered;
        rendered.reserve(cases.size());

        for (const auto& patch : cases)
        {
            const Fingerprint f = renderFingerprint(model, patch.apply, RenderRig::kPatchSecond, false);

            const juce::String row = patch.key + "," + juce::String(f.rms, 8) + "," + juce::String(f.peak, 8) + "," + juce::String(f.zcr, 3) + "," + juce::String(f.centroid, 3);

            logMessage(logPrefix + "," + row);

            expectSaneFingerprint(*this, patch.key, f, "sin desbordar (pico < 1.2 con -12 dB)");

            result.distinctPrints.addIfNotAlreadyThere(juce::String(f.zcr, 2) + "/" + juce::String(f.centroid, 2));

            rendered.push_back({patch, f, row});
        }

        // Linea base que falta y el banco puede crearla: se escribe con las filas
        // de esta pasada y se relee por el mismo camino que una existente, asi
        // queda verificado el formato emitido, no solo el render.
        if (!result.haveBaseline && seedIfMissing)
        {
            juce::String text = "index,name,rms,peak,zcr,centroid\n";
            for (const auto& item : rendered)
                text += item.row + "\n";

            if (!baseline.replaceWithText(text))
            {
                expect(false, logPrefix + ": no se pudo escribir la linea base " + baseline.getFullPathName());
                return result;
            }

            logMessage(logPrefix + ": linea base escrita en " + baseline.getFullPathName());
            result.haveBaseline = true;
            coverage            = readCoverage();
        }

        for (const auto& item : rendered)
        {
            if (!result.haveBaseline)
                continue;

            const int minCells = 6;
            const auto* row    = coverage.find(item.patch.baselineKey);
            if (row == nullptr || row->cells.size() < minCells)
            {
                expect(false, item.patch.key + ": falta en la linea base");
                continue;
            }

            Fingerprint expected;
            expected.rms      = row->cells[2].getDoubleValue();
            expected.peak     = row->cells[3].getDoubleValue();
            expected.zcr      = row->cells[4].getDoubleValue();
            expected.centroid = row->cells[5].getDoubleValue();

            if (!expectFingerprintMatches(*this, item.patch.key, item.fingerprint, expected))
                continue;

            ++result.checked;
        }

        test_support::recordBenchRows(getName(), logPrefix, result.checked);
        return result;
    }
};

class RenderFingerprintTests : public FixturePolicyTestBase
{
public:
    RenderFingerprintTests()
        : FixturePolicyTestBase("RenderFingerprint", "Integration") {}

    void runTest() override
    {
        beginTest("huella por modelo y escenario");

        // Fail-closed: la linea base esta versionada, su ausencia es un fallo.
        const auto baseline     = requireFile("Tests/baseline/render_baseline.csv");
        const bool haveBaseline = baseline.existsAsFile();
        logMessage(haveBaseline ? "Linea base: " + baseline.getFullPathName()
                                : "Sin linea base (se imprime BASELINE,... para crearla)");

        // Mismo contrato que en los bancos de patches: la linea base se genero
        // con esta configuracion o no se compara.
        if (haveBaseline)
        {
            const auto actual = generationConfig(RenderRig::kSeconds, {0, 1, 2});

            const auto relative = baseline.getRelativePathFrom(test_support::resolveRepoRoot().dir);
            const auto problems = test_support::checkGenerationForBaseline(relative, actual);

            expect(problems.isEmpty(),
                   "generacion declarada de " + relative + ": " + problems.joinIntoString(" | "));
        }

        // Cobertura completa: la linea base tiene que traer exactamente las filas
        // que este test va a renderizar. Ni una menos (se queda sin comparar), ni
        // repetida (gana la primera en silencio) ni de mas (se pudre sin que nadie
        // la mire).
        test_support::BaselineCoverage coverage;
        if (haveBaseline)
        {
            const juce::String text = baseline.loadFileAsString();
            juce::StringArray expectedKeys;
            for (int model = 0; model <= 2; ++model)
            {
                expectedKeys.add(juce::String(model) + ",init");
                for (const auto& scenario : kScenarios)
                    expectedKeys.add(juce::String(model) + "," + scenario.name);
            }

            test_support::BaselineSpec coverageSpec;
            coverageSpec.keyCells  = 2;
            coverageSpec.hasHeader = true;
            coverageSpec.label     = "Tests/baseline/render_baseline.csv";

            coverage = test_support::checkBaselineCoverage(text, expectedKeys, coverageSpec);

            expect(coverage.missing.isEmpty(),
                   "faltan filas en la linea base de render: " + test_support::summariseKeys(coverage.missing));
            expect(coverage.duplicated.isEmpty(),
                   "filas duplicadas en la linea base de render: " + test_support::summariseKeys(coverage.duplicated));
            expect(coverage.extra.isEmpty(),
                   "filas de mas en la linea base de render: " + test_support::summariseKeys(coverage.extra));

            logMessage("Cobertura render_baseline.csv: " + coverage.summary());
        }

        int checked = 0;

        // Par mas flojo y par mas justo de banda: se imprimen al final para que
        // la nota de la guarda se lea de la salida en vez de apuntarse a mano.
        double minDrift = std::numeric_limits<double>::infinity();
        juce::String minDriftKey;
        double minBandRoom = std::numeric_limits<double>::infinity();
        juce::String minBandKey;
        int driftPairs = 0;

        // Huella, invariantes y linea base de una fila. Con `haveBaseline`
        // falso solo se emite la huella (es como se regenera el CSV).
        auto checkRow = [&](const juce::String& key, const Fingerprint& f) {
            logMessage("BASELINE," + key + "," + juce::String(f.rms, 8) + "," + juce::String(f.rmsThird[0], 8) + "," + juce::String(f.rmsThird[1], 8) + "," + juce::String(f.rmsThird[2], 8) + "," + juce::String(f.peak, 8) + "," + juce::String(f.impulse, 8) + "," + juce::String(f.zcr, 3) + "," + juce::String(f.centroid, 3));

            // Invariantes que deben cumplirse siempre, con o sin linea base.
            expectSaneFingerprint(*this, key, f, "regimen sin desbordar (pico < 1.2 con -12 dB)");

            if (!haveBaseline) return;

            const auto* row = coverage.find(key);
            if (row == nullptr || row->cells.size() <= 9)
            {
                expect(false, key + ": falta en la linea base");
                return;
            }

            Fingerprint expected;
            expected.rms      = row->cells[2].getDoubleValue();
            expected.peak     = row->cells[6].getDoubleValue();
            expected.impulse  = row->cells[7].getDoubleValue();
            expected.zcr      = row->cells[8].getDoubleValue();
            expected.centroid = row->cells[9].getDoubleValue();

            if (!expectFingerprintMatches(*this, key, f, expected)) return;

            ++checked;
        };

        // Ojo: COMPILING_JUNO* esta acotado al target del plugin
        // (CMakeLists.txt:337-345), asi que este binario de tests siempre
        // compila las macros hibridas y puede renderizar los tres modelos en
        // cualquier build. El banco no necesita filtrar por modelo.
        for (int model = 0; model <= 2; ++model)
        {
            const juce::String modelKey = juce::String(model);

            // El init es la base del rig: una referencia por modelo, no una fila
            // mas que haya que emparejar por nombre. Todo escenario tiene que
            // distinguirse de ella; si uno se queda muerto, su huella no se mueve,
            // la linea base tampoco y el banco sigue "verde" sin cubrir nada (es
            // justo lo que paso con chorusI).
            const Fingerprint reference = renderScenario(model, nullptr);
            checkRow(modelKey + ",init", reference);

            for (const auto& scenario : kScenarios)
            {
                const juce::String key = modelKey + "," + scenario.name;
                const Fingerprint f    = renderScenario(model, scenario.setup);
                checkRow(key, f);

                // Determinismo ejecutado, no prometido: el mismo escenario
                // renderizado otra vez tiene que dar la misma huella bit a bit.
                // Si no, la linea base no vale entre corridas y la deriva de
                // abajo mediria ruido del banco, no del escenario.
                const Fingerprint replay = renderScenario(model, scenario.setup);
                const auto diff          = firstFingerprintDifference(f, replay);
                expect(diff.isEmpty(),
                       key + ": dos renders del mismo escenario difieren en " + diff);

                const double drift   = driftPercent(reference, f);
                const auto driftText = juce::String(drift, 2);
                logMessage("DRIFT," + key + "," + driftText + " %");

                if (drift < minDrift)
                {
                    minDrift    = drift;
                    minDriftKey = key;
                }
                ++driftPairs;

                if (!haveBaseline)
                {
                    // Regenerar es copiar la banda que corresponde a hoy a las
                    // columnas drift_min/drift_max de la fila.
                    logMessage("DRIFTBAND," + key + "," + juce::String(drift * (1.0 - kDriftBandPercent / 100.0), 2) + "," + juce::String(drift * (1.0 + kDriftBandPercent / 100.0), 2));
                }
                else
                {
                    const auto* bandRow = coverage.find(key);
                    // Sin fila o sin las dos columnas no hay banda; lo <= 0 cubre
                    // tambien una banda mal escrita (minimo 0).
                    const bool hasBand = bandRow != nullptr && bandRow->cells.size() > 11;
                    const double lo    = hasBand ? bandRow->cells[10].getDoubleValue() : 0.0;
                    const double hi    = hasBand ? bandRow->cells[11].getDoubleValue() : 0.0;

                    if (lo <= 0.0)
                    {
                        expect(false, key + ": falta la banda de deriva en la linea base");
                    }
                    else
                    {
                        const double room = juce::jmin(drift - lo, hi - drift);

                        if (room < minBandRoom)
                        {
                            minBandRoom = room;
                            minBandKey  = key;
                        }

                        expect(drift >= lo && drift <= hi,
                               key + ": la deriva se sale de su banda [" + juce::String(lo, 2) + ", " + juce::String(hi, 2) + "] % (" + driftText + " % en el centroide por tercios)");
                    }
                }
            }
        }

        logMessage("DRIFT_MIN," + minDriftKey + "," + juce::String(minDrift, 2) + " %");

        if (haveBaseline)
            logMessage("DRIFT_BAND," + minBandKey + "," + juce::String(minBandRoom, 2) + " % de holgura al borde mas cercano, " + juce::String(driftPairs) + " pares");

        logMessage(haveBaseline
                       ? "Comparadas " + juce::String(checked) + " filas contra la linea base"
                       : "Linea base ausente: no se compara, solo se emite la huella");

        test_support::recordBenchRows(getName(), "render_baseline", checked);
    }
};

static RenderFingerprintTests renderFingerprintTestsInstance;

/**
 * AUTO vs MAN del LFO: lo que el banco de una sola nota no puede ver.
 *
 * Con una sola nota desde reposo las dos posiciones del switch del 6/60 arrancan
 * el LFO en fase 0 y la huella sale igual, que es justo el limite que dejaba
 * abierto INFORME_AUDITORIA_J60_J6 2.4. La diferencia esta en la SEGUNDA tecla:
 * en MAN el LFO rearma la fase y en AUTO sigue libre. Este caso toca dos teclas
 * y exige las dos cosas, la fase medida en el motor y que la ventana posterior a
 * la tecla no de la misma huella.
 */
class LfoTriggerRetriggerTests : public juce::UnitTest
{
public:
    LfoTriggerRetriggerTests()
        : juce::UnitTest("LfoTriggerRetrigger", "Integration") {}

    struct Run
    {
        float phaseAfterKey = 0.0f; // fase del LFO tras el bloque de la 2a tecla
        Fingerprint afterKey;       // huella de la ventana posterior a esa tecla
        int samples = 0;
    };

    static Run renderTwoKeys(int model, abd::synth::LfoTriggerMode mode)
    {
        RenderRig rig;
        rig.setModel(model);
        // Vibrato ancho: la fase del LFO se ve en la afinacion, no en el nivel.
        rig.params.lfoToDCO = 0.8f;
        rig.params.lfoRate  = 0.4f;
        rig.params.lfoDelay = 0.0f;

        std::vector<float> first;
        rig.engine.noteOn(1, 60, 0.8f);
        // 0,37 s no es multiplo del periodo del LFO: la segunda tecla llega con
        // la fase a media vuelta, que es lo que distingue MAN de AUTO.
        rig.render(first, (int)(RenderRig::kSampleRate * 0.37), false, mode);

        // Segunda tecla con la primera aun pulsada: el gate no cambia de estado,
        // asi que solo el evento de tecla puede rearmar la fase.
        rig.engine.noteOn(1, 64, 0.8f);

        std::vector<float> block, rest;
        rig.render(block, RenderRig::kBlock, false, mode);

        Run run;
        run.phaseAfterKey = rig.engine.getMasterLfoPhase();

        rig.render(rest, (int)(RenderRig::kSampleRate * 0.2), false, mode);
        std::vector<float> after = block;
        after.insert(after.end(), rest.begin(), rest.end());
        run.samples  = (int)after.size();
        run.afterKey = measure(after, (double)run.samples / RenderRig::kSampleRate);
        return run;
    }

    void runTest() override
    {
        beginTest("MAN rearma la fase del LFO por tecla; AUTO no");

        static const char* const kModelNames[] = {"J6", "J60"};

        for (int model = 0; model <= 1; ++model)
        {
            const Run autoRun      = renderTwoKeys(model, abd::synth::LfoTriggerMode::kAuto);
            const Run manRun       = renderTwoKeys(model, abd::synth::LfoTriggerMode::kManual);
            const juce::String tag = juce::String(kModelNames[model]);

            logMessage("LFO RETRIGGER," + juce::String(model) + "," + juce::String(autoRun.phaseAfterKey, 4) + "," + juce::String(manRun.phaseAfterKey, 4) + "," + juce::String(autoRun.afterKey.zcr, 1) + "," + juce::String(manRun.afterKey.zcr, 1) + "," + juce::String(autoRun.afterKey.centroid, 1) + "," + juce::String(manRun.afterKey.centroid, 1));

            // AUTO: la segunda tecla no devuelve la fase a cero; el LFO sigue.
            expect(autoRun.phaseAfterKey > 0.1f,
                   tag + ": en AUTO la segunda tecla no rearma la fase (" + juce::String(autoRun.phaseAfterKey, 4) + ")");

            // MAN: rearmada en la tecla, solo avanza el bloque que la consume.
            expect(manRun.phaseAfterKey < 0.05f,
                   tag + ": en MAN la segunda tecla rearma la fase (" + juce::String(manRun.phaseAfterKey, 4) + ")");

            // Y se oye: la ventana posterior a la tecla no es la misma huella.
            const double zcrDiff = std::abs(manRun.afterKey.zcr - autoRun.afterKey.zcr) / juce::jmax(1.0, autoRun.afterKey.zcr) * 100.0;
            expect(zcrDiff > 0.5,
                   tag + ": AUTO y MAN no dan la misma ventana tras la 2a tecla (" + juce::String(zcrDiff, 2) + " % de zcr)");
        }
    }
};

static LfoTriggerRetriggerTests lfoTriggerRetriggerTestsInstance;

/**
 * Banco de fabrica del Juno-60 (56 patches de junox-master).
 *
 * Se renderiza solo en el modelo 60: los patches son del 60, y pasarlos por el
 * 6/106 mediria esos modelos con material que no es suyo (el 106 tiene sus
 * propios 128). Lo que se protege aqui es el mapeo de los 27 campos
 * (INFORME_AUDITORIA_J60_J6.md §11.4) y que el motor responda a ellos: si un
 * campo se deja de leer, su patch se cae de la linea base; si dos campos se
 * confunden, se mueven varias filas.
 */
class Juno60PatchBenchTests : public PatchBenchTestBase
{
public:
    Juno60PatchBenchTests()
        : PatchBenchTestBase("Juno60PatchBench") {}

    void runTest() override
    {
        beginTest("mapeo de los 27 campos");

        // Fila 11 del CSV (Strings 1), copiada tal cual: el mapeo se comprueba
        // con un patch real, no con uno inventado.
        {
            juce::StringArray row;
            row.addTokens("11,Strings 1,N,6,0,A,0,0,L,0,1,0,0,0,0,7,0,N,0,0,10,E,0,4,0,10,4.5,1", ",", "\"");

            RenderRig rig;
            rig.setModel(1);
            applyJ60Patch(rig.params, row);

            const SynthParams& p = rig.params;
            expectEquals(p.dcoRange, 1, "Range N -> 8'");
            expectWithinAbsoluteError(p.lfoRate, 0.6f, 1.0e-6f, "LFO Rate 6 -> 0,6");
            expectWithinAbsoluteError(p.lfoDelay, 0.0f, 1.0e-6f, "LFO Delay 0");
            expectWithinAbsoluteError(p.lfoToDCO, 0.0f, 1.0e-6f, "DCO Lfo 0");
            expectWithinAbsoluteError(p.pwmAmount, 0.0f, 1.0e-6f, "DCO PWM 0");
            expectEquals(p.pwmMode, 0, "DCO Lfo Mod L -> LFO");
            expect(!p.pulseOn && p.sawOn, "Pulse 0 / Saw 1");
            expectWithinAbsoluteError(p.subOscLevel, 0.0f, 1.0e-6f, "Sub deshabilitado");
            expectWithinAbsoluteError(p.noiseLevel, 0.0f, 1.0e-6f, "Noise 0");
            expectEquals(p.hpfFreq, 0, "HPF 0");
            expectWithinAbsoluteError(p.vcfFreq, 0.7f, 1.0e-6f, "VCF Freq 7");
            expectWithinAbsoluteError(p.resonance, 0.0f, 1.0e-6f, "VCF Res 0");
            expectEquals(p.vcfPolarity, 0, "VCF Dir N -> normal");
            expectWithinAbsoluteError(p.envAmount, 0.0f, 1.0e-6f, "VCF Env 0");
            expectWithinAbsoluteError(p.lfoToVCF, 0.0f, 1.0e-6f, "VCF LFO 0");
            expectWithinAbsoluteError(p.kybdTracking, 1.0f, 1.0e-6f, "VCF Key 10");
            expectEquals(p.vcaMode, 0, "VCA Dir E -> envolvente");
            expectWithinAbsoluteError(p.vcaLevel, 0.5f, 1.0e-6f, "VCA Value 0 -> 0,5");
            expectWithinAbsoluteError(p.attack, 0.4f, 1.0e-6f, "ENV Attack 4");
            expectWithinAbsoluteError(p.decay, 0.0f, 1.0e-6f, "ENV Decay 0");
            expectWithinAbsoluteError(p.sustain, 1.0f, 1.0e-6f, "ENV Sustain 10");
            expectWithinAbsoluteError(p.release, 0.45f, 1.0e-6f, "ENV Release 4,5");
            expectEquals(p.chorusMode, 1, "Chorus 1 -> modo I");
        }

        // Y una fila sintetica que ejercita las letras contrarias.
        {
            juce::StringArray row;
            row.addTokens("99,Letras,U,5,2,M,3,4,E,1,0,1,8,2,2,6,7,I,5,4,3,G,2,1,3,5,6,2", ",", "\"");

            RenderRig rig;
            rig.setModel(1);
            applyJ60Patch(rig.params, row);

            const SynthParams& p = rig.params;
            expectEquals(p.dcoRange, 2, "Range U -> 4'");
            expectEquals(p.pwmMode, 2, "DCO Lfo Mod E -> ENV");
            expect(!p.sawOn, "Saw 0");
            expectWithinAbsoluteError(p.subOscLevel, 0.8f, 1.0e-6f, "Sub habilitado al 8");
            expectWithinAbsoluteError(p.noiseLevel, 0.2f, 1.0e-6f, "Noise 2");
            expectEquals(p.hpfFreq, 2, "HPF 2");
            expectEquals(p.vcfPolarity, 1, "VCF Dir I -> invertida");
            expectEquals(p.vcaMode, 1, "VCA Dir G -> gate");
            expectWithinAbsoluteError(p.vcaLevel, 0.7f, 1.0e-6f, "VCA Value 2 -> 0,7");
            expectEquals(p.chorusMode, 2, "Chorus 2 -> modo II");
        }

        beginTest("banco completo contra la linea base");

        const auto rows = loadBankRows(kJ60Fixture, "el banco J60");

        if (rows.empty())
            return;

        expectEquals((int)rows.size(), 56, "el banco trae 56 patches");

        // El loader valida antes de mapear; estos mutantes prueban que un dato
        // invalido se rechaza en vez de acotarse o caer en un default.
        {
            juce::String validationError;

            auto invalid               = rows.front();
            invalid.getReference(cHpf) = "4";
            expect(!validateJ60Row(invalid, 1, validationError), "HPF fuera de 0..3 se rechaza");

            invalid                        = rows.front();
            invalid.getReference(cLfoRate) = "11";
            expect(!validateJ60Row(invalid, 1, validationError), "slider fuera de 0..10 se rechaza");

            invalid                      = rows.front();
            invalid.getReference(cRange) = "X";
            expect(!validateJ60Row(invalid, 1, validationError), "Range desconocido se rechaza");

            invalid                       = rows.front();
            invalid.getReference(cChorus) = "3";
            expect(!validateJ60Row(invalid, 1, validationError), "Chorus fuera de 0..2 se rechaza");
        }

        std::vector<PatchBenchTestBase::Case> cases;
        cases.reserve(rows.size());
        juce::StringArray hpfSubChorusCombos;
        for (const auto& row : rows)
        {
            const int number             = row[cNumber].getIntValue();
            const juce::String patchName = row[cName].trim();

            // El switch AUTO/MAN del CSV no se aplica: con una nota desde reposo
            // las dos posiciones arrancan en fase 0 y la huella no las distingue
            // (ver "LFO Trigger" en Tests/baseline/README.md).
            cases.push_back({juce::String(number) + "," + patchName, juce::String(number),
                             [row](SynthParams& p) {
                                 applyJ60Patch(p, row);
                             }});

            // Guarda de combinaciones HPF/sub/chorus: un mapeo roto que haga
            // colapsar una combinacion no debe pasar por casualidad.
            const juce::String combo = row[cHpf].trim() + "|" + (row[cSubEnabled].getIntValue() != 0 ? juce::String("on") : juce::String("off")) + "|" + row[cChorus].trim();
            hpfSubChorusCombos.addIfNotAlreadyThere(combo);
        }

        const auto summary = renderPatchBank(1, "J60PATCH",
                                             requireFile("Tests/baseline/j60_patches_baseline.csv"),
                                             cases);

        // Un mapeo roto (p. ej. leer siempre la misma columna) dejaria huellas
        // repetidas: se exige que todos los patches suenen distintos.
        logMessage("Huellas distintas: " + juce::String(summary.distinctPrints.size()) + "/" + juce::String(cases.size()));
        expectEquals(summary.distinctPrints.size(), (int)cases.size(),
                     "los 56 patches suenan distintos");

        logMessage("Combinaciones HPF/sub/chorus: " + juce::String(hpfSubChorusCombos.size()));
        expectEquals(hpfSubChorusCombos.size(), 12,
                     "las 12 combinaciones HPF/sub/chorus del banco estan presentes");

        logMessage(summary.haveBaseline
                       ? "Comparados " + juce::String(summary.checked) + " patches contra la linea base"
                       : "Linea base ausente: no se compara, solo se emite la huella");
    }
};

static Juno60PatchBenchTests juno60PatchBenchTestsInstance;

/**
 * Banco de fabrica del Juno-106 (128 patches de FactoryPresets.h).
 *
 * Se renderiza solo en el modelo 106. El banco cubre los 18 bytes del patch:
 * los 16 sliders continuos y los dos bytes de switches, decodificados con
 * JunoProtocol. Si un campo deja de leerse, su patch se cae de la linea base;
 * si dos campos se confunden, se mueven varias filas.
 */
class Juno106PatchBenchTests : public PatchBenchTestBase
{
public:
    Juno106PatchBenchTests()
        : PatchBenchTestBase("Juno106PatchBench") {}

    void runTest() override
    {
        beginTest("mapeo de los 18 bytes");

        {
            const JunoPatch& patch = junoFactoryPatches[0]; // A11 Brass Set 1
            RenderRig rig;
            rig.setModel(2);
            applyJ106Patch(rig.params, patch);

            const SynthParams& p = rig.params;
            expectWithinAbsoluteError(p.lfoRate, patch.lfoRate / 127.0f, 1.0e-6f, "LFO Rate");
            expectWithinAbsoluteError(p.lfoDelay, patch.lfoDelay / 127.0f, 1.0e-6f, "LFO Delay");
            expectWithinAbsoluteError(p.lfoToDCO, patch.lfoToDCO / 127.0f, 1.0e-6f, "DCO LFO");
            expectWithinAbsoluteError(p.pwmAmount, patch.pwm / 127.0f, 1.0e-6f, "DCO PWM");
            expectWithinAbsoluteError(p.noiseLevel, patch.noise / 127.0f, 1.0e-6f, "DCO Noise");
            expectWithinAbsoluteError(p.vcfFreq, patch.vcfFreq / 127.0f, 1.0e-6f, "VCF Freq");
            expectWithinAbsoluteError(p.resonance, patch.resonance / 127.0f, 1.0e-6f, "VCF Res");
            expectWithinAbsoluteError(p.envAmount, patch.envAmount / 127.0f, 1.0e-6f, "VCF Env");
            expectWithinAbsoluteError(p.lfoToVCF, patch.lfoToVCF / 127.0f, 1.0e-6f, "VCF LFO");
            expectWithinAbsoluteError(p.kybdTracking, patch.kybdTracking / 127.0f, 1.0e-6f, "VCF Key");
            expectWithinAbsoluteError(p.vcaLevel, patch.vcaLevel / 127.0f, 1.0e-6f, "VCA Level");
            expectWithinAbsoluteError(p.attack, patch.attack / 127.0f, 1.0e-6f, "ENV Attack");
            expectWithinAbsoluteError(p.decay, patch.decay / 127.0f, 1.0e-6f, "ENV Decay");
            expectWithinAbsoluteError(p.sustain, patch.sustain / 127.0f, 1.0e-6f, "ENV Sustain");
            expectWithinAbsoluteError(p.release, patch.release / 127.0f, 1.0e-6f, "ENV Release");
            expectWithinAbsoluteError(p.subOscLevel, patch.subOsc / 127.0f, 1.0e-6f, "DCO Sub");

            expectEquals(p.dcoRange, 0, "SW1: 16'");
            expect(!p.pulseOn && p.sawOn, "SW1: pulse off / saw on");
            expectEquals(p.chorusMode, 1, "SW1: chorus I");
            expectEquals(p.pwmMode, 1, "SW2: PWM MAN");
            expectEquals(p.vcfPolarity, 0, "SW2: VCF normal");
            expectEquals(p.vcaMode, 0, "SW2: VCA env");
            expectEquals(p.hpfFreq, 1, "SW2: HPF 1");
        }

        {
            const JunoPatch& patch = junoFactoryPatches[12]; // A25 Donald Pluck
            RenderRig rig;
            rig.setModel(2);
            applyJ106Patch(rig.params, patch);

            const SynthParams& p = rig.params;
            expectEquals(p.dcoRange, 2, "SW1: 4'");
            expect(p.pulseOn && !p.sawOn, "SW1: pulse on / saw off");
            expectEquals(p.chorusMode, 0, "SW1: chorus off");
            expectEquals(p.pwmMode, 1, "SW2: PWM MAN");
            expectEquals(p.vcfPolarity, 1, "SW2: VCF invertida");
            expectEquals(p.vcaMode, 1, "SW2: VCA gate");
            expectEquals(p.hpfFreq, 3, "SW2: HPF 3");
        }

        beginTest("banco completo contra la linea base");

        constexpr int numPatches = (int)std::size(junoFactoryPatches);
        expectEquals(numPatches, 128, "el banco trae 128 patches");

        std::vector<PatchBenchTestBase::Case> cases;
        cases.reserve(numPatches);
        for (int i = 0; i < numPatches; ++i)
        {
            const JunoPatch& patch = junoFactoryPatches[i];
            cases.push_back({juce::String(i) + "," + patch.name, juce::String(i),
                             [patch](SynthParams& p) {
                                 applyJ106Patch(p, patch);
                             }});
        }

        const auto summary = renderPatchBank(2, "J106PATCH",
                                             requireFile("Tests/baseline/j106_patches_baseline.csv"),
                                             cases);

        logMessage("Huellas distintas: " + juce::String(summary.distinctPrints.size()) + "/" + juce::String(numPatches));
        expectEquals(summary.distinctPrints.size(), numPatches,
                     "los 128 patches suenan distintos");

        logMessage(summary.haveBaseline
                       ? "Comparados " + juce::String(summary.checked) + " patches contra la linea base"
                       : "Linea base ausente: no se compara, solo se emite la huella");
    }
};

static Juno106PatchBenchTests juno106PatchBenchTestsInstance;

/**
 * Banco de fabrica del Juno-106 segun KR-106 (128 patches de `KR106_Presets.h`).
 *
 * El fixture `Tests/fixtures/KR106_J106.csv` se extrae de las 128 primeras
 * entradas del volcado de KR-106 (A11..B88); las 83 restantes del header son
 * material del 6/60 y no entran en este banco. Se renderiza solo en el modelo
 * 106 y se compara con su propia linea base. El mapeo no reutiliza
 * `JunoPatch`/`decodeSW*`: el formato de KR-106 tiene 44 parametros y un switch
 * de Sub que el protocolo de 18 bytes no expone, asi que se traduce campo a
 * campo desde el CSV.
 */
class Juno106KrPatchBenchTests : public PatchBenchTestBase
{
public:
    Juno106KrPatchBenchTests()
        : PatchBenchTestBase("Juno106KrPatchBench") {}

    void runTest() override
    {
        beginTest("mapeo de los 44 parametros de KR-106");

        const auto rows = loadBankRows(kJ106KrFixture, "el banco KR-106");

        if (rows.empty())
            return;

        expectEquals((int)rows.size(), 128, "el banco trae 128 patches");

        // Misma guarda que el banco del 60: el loader valida antes de mapear, y
        // estos mutantes prueban que un dato imposible se rechaza en vez de
        // acotarse o caer en un default. La fila sin mutar tiene que pasar, para
        // que el rechazo no venga de otro motivo.
        {
            juce::String validationError;

            expect(validateJ106KrRow(rows.front(), 1, validationError),
                   "la fila real del banco pasa la validacion: " + validationError);

            auto invalid                    = rows.front();
            invalid.getReference(j106KrPwm) = "128";
            expect(!validateJ106KrRow(invalid, 1, validationError),
                   "un byte fuera de 0..127 se rechaza");

            invalid                               = rows.front();
            invalid.getReference(j106KrSubSwitch) = "2";
            expect(!validateJ106KrRow(invalid, 1, validationError),
                   "un interruptor fuera de 0..1 se rechaza");

            invalid                         = rows.front();
            invalid.getReference(j106KrHpf) = "4";
            expect(!validateJ106KrRow(invalid, 1, validationError),
                   "HPF fuera de 0..3 se rechaza");

            invalid                            = rows.front();
            invalid.getReference(j106KrChorus) = "4";
            expect(!validateJ106KrRow(invalid, 1, validationError),
                   "chorus fuera de 0..3 se rechaza");

            invalid                              = rows.front();
            invalid.getReference(j106KrDcoRange) = "3";
            expect(!validateJ106KrRow(invalid, 1, validationError),
                   "dcoRange fuera de 0..2 se rechaza");

            invalid                          = rows.front();
            invalid.getReference(j106KrName) = "  ";
            expect(!validateJ106KrRow(invalid, 1, validationError),
                   "un patch sin nombre se rechaza");
        }

        {
            const auto& row = rows[0]; // A11 Brass
            RenderRig rig;
            rig.setModel(2);
            applyJ106KrPatch(rig.params, row);

            const SynthParams& p = rig.params;
            expect(row[j106KrName].trim() == "A11 Brass", "primer nombre del banco");
            expectWithinAbsoluteError(p.lfoRate, 20.0f / 127.0f, 1.0e-6f, "LFO Rate");
            expectWithinAbsoluteError(p.lfoDelay, 49.0f / 127.0f, 1.0e-6f, "LFO Delay");
            expectWithinAbsoluteError(p.lfoToDCO, 0.0f, 1.0e-6f, "DCO LFO");
            expectWithinAbsoluteError(p.pwmAmount, 102.0f / 127.0f, 1.0e-6f, "DCO PWM");
            expectWithinAbsoluteError(p.subOscLevel, 0.0f, 1.0e-6f, "DCO Sub");
            expectWithinAbsoluteError(p.noiseLevel, 0.0f, 1.0e-6f, "DCO Noise");
            expectEquals(p.hpfFreq, 1, "HPF");
            expectWithinAbsoluteError(p.vcfFreq, 35.0f / 127.0f, 1.0e-6f, "VCF Freq");
            expectWithinAbsoluteError(p.resonance, 13.0f / 127.0f, 1.0e-6f, "VCF Res");
            expectWithinAbsoluteError(p.envAmount, 58.0f / 127.0f, 1.0e-6f, "VCF Env");
            expectWithinAbsoluteError(p.lfoToVCF, 0.0f, 1.0e-6f, "VCF LFO");
            expectWithinAbsoluteError(p.kybdTracking, 86.0f / 127.0f, 1.0e-6f, "VCF Kbd");
            expectWithinAbsoluteError(p.vcaLevel, 108.0f / 127.0f, 1.0e-6f, "VCA Level");
            expectWithinAbsoluteError(p.attack, 3.0f / 127.0f, 1.0e-6f, "ENV Attack");
            expectWithinAbsoluteError(p.decay, 49.0f / 127.0f, 1.0e-6f, "ENV Decay");
            expectWithinAbsoluteError(p.sustain, 45.0f / 127.0f, 1.0e-6f, "ENV Sustain");
            expectWithinAbsoluteError(p.release, 32.0f / 127.0f, 1.0e-6f, "ENV Release");
            expect(!p.pulseOn && p.sawOn, "Pulse off / Saw on");
            expectEquals(p.chorusMode, 1, "Chorus I");
            expectEquals(p.dcoRange, 0, "Octava: 16'");
            expectEquals(p.pwmMode, 1, "PWM Mode: MAN");
            expectEquals(p.vcfPolarity, 0, "VCF normal");
            expectEquals(p.vcaMode, 0, "VCA env");
        }

        {
            const auto& row = rows[1]; // A12 Brass Swell
            RenderRig rig;
            rig.setModel(2);
            applyJ106KrPatch(rig.params, row);

            const SynthParams& p = rig.params;
            expectWithinAbsoluteError(p.subOscLevel, 70.0f / 127.0f, 1.0e-6f,
                                      "Sub encendido con su nivel");
            expectEquals(p.dcoRange, 1, "Octava: 8'");
            expectEquals(p.chorusMode, 1, "Chorus I");
            expectEquals(p.hpfFreq, 0, "HPF: bass boost");
        }

        {
            const auto& row = rows[4]; // A15 Moving Strings
            RenderRig rig;
            rig.setModel(2);
            applyJ106KrPatch(rig.params, row);

            const SynthParams& p = rig.params;
            expectWithinAbsoluteError(p.subOscLevel, 14.0f / 127.0f, 1.0e-6f,
                                      "Sub encendido con su nivel");
            expectEquals(p.dcoRange, 1, "Octava: 8'");
            expectEquals(p.chorusMode, 2, "Chorus II");
        }

        // El switch de Sub no esta en el protocolo de 18 bytes; esta fila
        // sintetica comprueba que el nivel se anula cuando el switch esta off.
        {
            juce::StringArray row;
            for (int i = 0; i < j106KrColumnCount; ++i)
                row.add("0");
            row.set(j106KrName, "Synthetic");
            row.set(j106KrSub, "100");
            row.set(j106KrSubSwitch, "0");
            row.set(j106KrHpf, "3");
            row.set(j106KrPulse, "1");
            row.set(j106KrSaw, "0");
            row.set(j106KrChorus, "1");
            row.set(j106KrDcoRange, "2");
            row.set(j106KrPwmMode, "0");
            row.set(j106KrVcfPolarity, "1");
            row.set(j106KrVcaMode, "1");

            RenderRig rig;
            rig.setModel(2);
            applyJ106KrPatch(rig.params, row);

            const SynthParams& p = rig.params;
            expectWithinAbsoluteError(p.subOscLevel, 0.0f, 1.0e-6f,
                                      "Sub switch off anula el nivel");
            expectEquals(p.hpfFreq, 3, "HPF 3");
            expect(p.pulseOn && !p.sawOn, "Pulse on / Saw off");
            expectEquals(p.chorusMode, 1, "Chorus I");
            expectEquals(p.dcoRange, 2, "Octava: 4'");
            expectEquals(p.pwmMode, 0, "PWM Mode: LFO");
            expectEquals(p.vcfPolarity, 1, "VCF invertida");
            expectEquals(p.vcaMode, 1, "VCA gate");
        }

        beginTest("banco completo contra la linea base");

        std::vector<PatchBenchTestBase::Case> cases;
        cases.reserve(rows.size());
        for (int i = 0; i < (int)rows.size(); ++i)
        {
            const auto& row        = rows[(size_t)i];
            const int index        = row[j106KrIndex].getIntValue();
            const juce::String key = juce::String(index) + "," + row[j106KrName].trim();

            expectEquals(index, i, "indice del banco conservado: " + key);

            // Los 128 patches de KR-106 traen kLfoMode = 0 (AUTO): no hay un
            // switch manual que pasar a process().
            cases.push_back({key, juce::String(index),
                             [row](SynthParams& p) {
                                 applyJ106KrPatch(p, row);
                             }});
        }

        const auto summary = renderPatchBank(2, "J106KRPATCH",
                                             requireFile("Tests/baseline/j106_kr_patches_baseline.csv"),
                                             cases);

        logMessage("Huellas distintas: " + juce::String(summary.distinctPrints.size()) + "/" + juce::String(rows.size()));
        expectEquals(summary.distinctPrints.size(), (int)rows.size(),
                     "los 128 patches suenan distintos");

        logMessage(summary.haveBaseline
                       ? "Comparados " + juce::String(summary.checked) + " patches KR-106 contra la linea base"
                       : "Linea base ausente: no se compara, solo se emite la huella");
    }
};

static Juno106KrPatchBenchTests juno106KrPatchBenchTestsInstance;

/**
 * Banco curado propio del Juno-6 (14 patches).
 *
 * `Tests/fixtures/Juno6.csv` contiene catorce patches escritos para este proyecto:
 * diez con HPF continuo, sub y chorus y sierra fija, y cuatro que ejercen PWM
 * (LFO, MAN, ENV) y la onda de pulso. No se copia ningun volcado externo ni se
 * depende de su licencia. El panel real tambien tiene PWM y sub; el contrato
 * literal fija que las diez filas de HPF/sub/chorus mantengan esos ejes
 * apagados y que las cuatro filas de PWM/pulso los ejerciten.
 *
 * El test comprueba el mapeo contra un contrato literal (los diez valores de
 * HPF con su escalon, su banda de fraccion, el sub y el chorus), el contorno de
 * PWM y pulso de las filas nuevas, y que cada patch tenga una huella distinta;
 * la linea base vive en
 * `Tests/baseline/j6_patches_baseline.csv`.
 */
class Juno6PatchBenchTests : public PatchBenchTestBase
{
public:
    Juno6PatchBenchTests()
        : PatchBenchTestBase("Juno6PatchBench") {}

    void runTest() override
    {
        beginTest("mapeo del banco curado de 14 patches");

        const auto rows = loadBankRows(kJ6Fixture, "el banco del 6");

        if (rows.empty())
            return;

        // Misma guarda que el banco del 60: el loader valida antes de mapear, y
        // estos mutantes prueban que un dato imposible se rechaza en vez de
        // acotarse o caer en un default. La fila sin mutar tiene que pasar, para
        // que el rechazo no venga de otro motivo.
        {
            juce::String validationError;

            expect(validateJ6Row(rows.front(), 1, validationError),
                   "la fila real del banco pasa la validacion: " + validationError);

            auto invalid                = rows.front();
            invalid.getReference(j6Hpf) = "1.5";
            expect(!validateJ6Row(invalid, 1, validationError),
                   "HPF fuera de 0..1 se rechaza (el 6 es continuo, no de cuatro pasos)");

            invalid                         = rows.front();
            invalid.getReference(j6LfoRate) = "2";
            expect(!validateJ6Row(invalid, 1, validationError),
                   "un slider fuera de 0..1 se rechaza");

            invalid                         = rows.front();
            invalid.getReference(j6PwmMode) = "3";
            expect(!validateJ6Row(invalid, 1, validationError),
                   "pwmMode fuera de 0..2 se rechaza");

            invalid                        = rows.front();
            invalid.getReference(j6Chorus) = "4";
            expect(!validateJ6Row(invalid, 1, validationError),
                   "chorus fuera de 0..3 se rechaza");

            invalid                            = rows.front();
            invalid.getReference(j6SubEnabled) = "2";
            expect(!validateJ6Row(invalid, 1, validationError),
                   "un interruptor fuera de 0..1 se rechaza");

            invalid                      = rows.front();
            invalid.getReference(j6Name) = " ";
            expect(!validateJ6Row(invalid, 1, validationError),
                   "un patch sin nombre se rechaza");
        }

        {
            const auto& row = rows[0];
            RenderRig rig;
            rig.setModel(0);
            applyJ6Patch(rig.params, row);

            const SynthParams& p = rig.params;
            // Lo que el contrato de abajo ya cubre fila a fila (HPF con su
            // escalon y banda, PWM y las ondas) no se repite aqui.
            expect(row[j6Name] == "J6P 01 Sub Bass", "primer nombre del banco");
            expectWithinAbsoluteError(p.lfoRate, 0.20f, 1.0e-6f, "LFO Rate");
            expectWithinAbsoluteError(p.lfoDelay, 0.10f, 1.0e-6f, "LFO Delay");
            expectWithinAbsoluteError(p.lfoToDCO, 0.02f, 1.0e-6f, "DCO LFO");
            expectWithinAbsoluteError(p.subOscLevel, 0.80f, 1.0e-6f, "Sub encendido");
            expectWithinAbsoluteError(p.noiseLevel, 0.02f, 1.0e-6f, "Noise");
            expectWithinAbsoluteError(p.vcfFreq, 0.38f, 1.0e-6f, "VCF Freq");
            expectWithinAbsoluteError(p.resonance, 0.20f, 1.0e-6f, "VCF Res");
            expectEquals(p.vcfPolarity, 0, "VCF normal");
            expectWithinAbsoluteError(p.envAmount, 0.30f, 1.0e-6f, "VCF Env");
            expectWithinAbsoluteError(p.lfoToVCF, 0.05f, 1.0e-6f, "VCF LFO");
            expectWithinAbsoluteError(p.kybdTracking, 0.45f, 1.0e-6f, "VCF Key");
            expectEquals(p.vcaMode, 0, "VCA envolvente");
            expectWithinAbsoluteError(p.vcaLevel, 0.5f, 1.0e-6f, "VCA sin nivel en el CSV");
            expectWithinAbsoluteError(p.attack, 0.01f, 1.0e-6f, "ENV Attack");
            expectWithinAbsoluteError(p.decay, 0.35f, 1.0e-6f, "ENV Decay");
            expectWithinAbsoluteError(p.sustain, 0.65f, 1.0e-6f, "ENV Sustain");
            expectWithinAbsoluteError(p.release, 0.18f, 1.0e-6f, "ENV Release");
            expectEquals(p.chorusMode, 0, "Chorus off");
            expectEquals(p.dcoRange, 1, "Range base 8'");
            expectWithinAbsoluteError(p.masterVolume, 0.25f, 1.0e-6f, "volume no es el master del rig");
        }

        // Contrato literal del banco: cada fila fija HPF, escalon, banda de
        // fraccion (cuartos), sub, chorus y el contorno PWM/pulso. No se deduce
        // del CSV: la tabla es la referencia y el CSV tiene que coincidir con
        // ella fila a fila.
        struct J6Contract
        {
            double hpf;   // valor del CSV, 0..1
            int step;     // hpfFreq que produce applyJ6Patch
            int band;     // cuarta parte de hpfFreqFine: 0..3
            bool sub;     // subEnabled
            int chorus;   // chorusMode
            int pwmMode;  // 0=LFO, 1=MAN, 2=ENV
            float dcoPwm; // profundidad de PWM
            bool pulse;   // onda de pulso
            bool saw;     // diente de sierra
        };

        static const J6Contract kContract[] = {
            {0.00, 0, 0, true, 0, 0, 0.00f, false, true},  // J6P 01 Sub Bass
            {0.18, 0, 2, false, 0, 0, 0.00f, false, true}, // J6P 02 Hollow Saw
            {0.34, 1, 0, false, 1, 0, 0.00f, false, true}, // J6P 03 Chorus I Pad
            {0.47, 1, 1, false, 2, 0, 0.00f, false, true}, // J6P 04 Chorus II Pad
            {0.58, 1, 2, true, 1, 0, 0.00f, false, true},  // J6P 05 Sub Chorus I
            {0.66, 1, 3, false, 0, 0, 0.00f, false, true}, // J6P 06 Bright Brass
            {0.78, 2, 1, false, 2, 0, 0.00f, false, true}, // J6P 07 Air Saw
            {0.08, 0, 0, true, 0, 0, 0.00f, false, true},  // J6P 08 Deep Sub
            {1.00, 3, 0, false, 1, 0, 0.00f, false, true}, // J6P 09 Glass Chorus
            {0.28, 0, 3, true, 2, 0, 0.00f, false, true},  // J6P 10 Dark Sub Chorus
            {0.47, 1, 1, false, 1, 0, 0.45f, true, true},  // J6P 11 PWM LFO Saw
            {0.78, 2, 1, false, 2, 1, 0.30f, true, false}, // J6P 12 PWM Man Square
            {0.00, 0, 0, true, 2, 2, 0.60f, true, false},  // J6P 13 PWM Env Pulse
            {0.34, 1, 0, true, 1, 0, 0.00f, true, false},  // J6P 14 Pure Pulse Chorus
        };

        if (rows.size() != std::size(kContract))
        {
            expect(false, "el CSV trae " + juce::String((int)rows.size()) + " filas; el contrato declara " + juce::String((int)std::size(kContract)));
            return;
        }

        // El CSV, fila a fila, contra el contrato.
        for (int i = 0; i < (int)rows.size(); ++i)
        {
            const auto& row          = rows[(size_t)i];
            const auto& c            = kContract[i];
            const juce::String patch = "patch " + juce::String(i) + " (" + row[j6Name].trim() + ")";

            RenderRig rig;
            rig.setModel(0);
            applyJ6Patch(rig.params, row);
            const SynthParams& p = rig.params;

            expectWithinAbsoluteError(row[j6Hpf].getFloatValue(), (float)c.hpf, 1.0e-6f,
                                      patch + ": HPF del contrato");
            expectEquals(p.hpfFreq, c.step, patch + ": escalon del contrato");
            const int band = juce::jlimit(0, 3, (int)std::floor(p.hpfFreqFine * 4.0f));
            expectEquals(band, c.band,
                         patch + ": banda de fraccion (fraccion " + juce::String(p.hpfFreqFine, 3) + ")");
            expect((row[j6SubEnabled].getIntValue() != 0) == c.sub,
                   patch + ": sub del contrato");
            expectEquals(row[j6Chorus].getIntValue(), c.chorus, patch + ": chorus del contrato");
            expectEquals(row[j6PwmMode].getIntValue(), c.pwmMode,
                         patch + ": pwmMode del contrato");
            expectWithinAbsoluteError(p.pwmAmount, c.dcoPwm, 1.0e-6f,
                                      patch + ": dcoPwm del contrato");
            expectEquals(p.pwmMode, c.pwmMode, patch + ": pwmMode mapeado");
            expect(p.pulseOn == c.pulse, patch + ": onda de pulso del contrato");
            expect(p.sawOn == c.saw, patch + ": diente de sierra del contrato");
            expect(p.pulseOn || p.sawOn, patch + ": el DCO tiene una fuente encendida");
        }

        beginTest("banco completo contra la linea base");

        // La existencia ya la decidio la compuerta al principio del test:
        // repetirla aqui solo podia contradecirla.
        std::vector<PatchBenchTestBase::Case> cases;
        cases.reserve(rows.size());
        for (int i = 0; i < (int)rows.size(); ++i)
        {
            const auto& row        = rows[(size_t)i];
            const int index        = row[j6Index].getIntValue();
            const juce::String key = juce::String(index) + "," + row[j6Name].trim();

            expectEquals(index, i, "indice del banco conservado: " + key);

            cases.push_back({key, juce::String(index),
                             [row](SynthParams& p) {
                                 applyJ6Patch(p, row);
                             }});
        }

        const auto summary = renderPatchBank(0, "J6PATCH",
                                             requireFile("Tests/baseline/j6_patches_baseline.csv"), cases);

        logMessage("Huellas distintas: " + juce::String(summary.distinctPrints.size()) + "/" + juce::String(rows.size()));
        expectEquals(summary.distinctPrints.size(), (int)rows.size(),
                     "los 14 patches suenan distintos");

        logMessage(summary.haveBaseline
                       ? "Comparados " + juce::String(summary.checked) + " patches contra la linea base"
                       : "Linea base ausente: no se compara, solo se emite la huella");
    }
};

static Juno6PatchBenchTests juno6PatchBenchTestsInstance;

/**
 * Material real para el Gate 0 del Juno-6: los 56 patches de fabrica del
 * Juno-60, renderizados en el modelo 6.
 *
 * Decision: el 6 no tiene memoria de patches, asi que no existe un banco de
 * fabrica nativo; el unico volcado externo conocido (`juno6.patches`) no se
 * puede redistribuir. El corpus del 60 ya esta en el repo (GPL-3), cubre el
 * panel comun y es material real, no un barrido sintetico. El HPF se adapta
 * como posicion de panel (paso/3) y el banco sintetico de 14 patches conserva
 * la cobertura del HPF continuo. Baseline propia: no se mezcla con la del 60.
 */
class Juno6FromJ60PatchBenchTests : public PatchBenchTestBase
{
public:
    Juno6FromJ60PatchBenchTests()
        : PatchBenchTestBase("Juno6FromJ60PatchBench") {}

    void runTest() override
    {
        beginTest("mapeo del patch real del 60 al motor del 6");

        const auto rows = loadBankRows(kJ60Fixture, "el banco J60 para el J6");

        if (rows.empty())
            return;

        expectEquals((int)rows.size(), 56, "el corpus real del 60 trae 56 patches");

        {
            const auto& row = rows.front();
            RenderRig rig;
            rig.setModel(0);
            applyJ60PatchToJ6(rig.params, row);

            const SynthParams& p = rig.params;
            expectEquals(p.hpfFreq, row[cHpf].getIntValue(),
                         "HPF: el paso 0..3 del 60 se conserva como posicion del 6");
            expectWithinAbsoluteError(p.hpfFreqFine, 0.0f, 1.0e-6f,
                                      "HPF: el corpus discreto no inventa una fraccion");
            expectWithinAbsoluteError(p.vcaLevel,
                                      0.5f + row[cVcaValue].getFloatValue() / 10.0f,
                                      1.0e-6f,
                                      "VCA Value se conserva al pasar el patch al 6");
            expectEquals(p.chorusMode, row[cChorus].getIntValue(),
                         "Chorus 0/1/2 del 60 es valido en el 6");
        }

        beginTest("banco real del 60 renderizado en el 6 contra su linea base");

        std::vector<PatchBenchTestBase::Case> cases;
        cases.reserve(rows.size());
        juce::StringArray hpfSubChorusCombos;
        for (const auto& row : rows)
        {
            const int number             = row[cNumber].getIntValue();
            const juce::String patchName = row[cName].trim();

            cases.push_back({juce::String(number) + "," + patchName, juce::String(number),
                             [row](SynthParams& p) {
                                 applyJ60PatchToJ6(p, row);
                             }});

            const juce::String combo = row[cHpf].trim() + "|" + (row[cSubEnabled].getIntValue() != 0 ? juce::String("on") : juce::String("off")) + "|" + row[cChorus].trim();
            hpfSubChorusCombos.addIfNotAlreadyThere(combo);
        }

        const auto summary = renderPatchBank(0, "J6FROMJ60PATCH",
                                             requireFile("Tests/baseline/j6_from_j60_patches_baseline.csv"), cases);

        logMessage("Huellas distintas J6/J60: " + juce::String(summary.distinctPrints.size()) + "/" + juce::String(rows.size()));
        expectEquals(summary.distinctPrints.size(), (int)rows.size(),
                     "los 56 patches reales suenan distintos en el modelo 6");

        logMessage("Combinaciones HPF/sub/chorus: " + juce::String(hpfSubChorusCombos.size()));
        expectEquals(hpfSubChorusCombos.size(), 12,
                     "las 12 combinaciones HPF/sub/chorus del banco estan presentes");

        logMessage(summary.haveBaseline
                       ? "Comparados " + juce::String(summary.checked) + " patches J6/J60 contra la linea base"
                       : "Linea base J6/J60 ausente: no se compara, solo se emite la huella");
    }
};

static Juno6FromJ60PatchBenchTests juno6FromJ60PatchBenchTestsInstance;

/**
 * Regresion de ataque del Juno-6: dos patches identicos salvo `attack`
 * (0,01 frente a 0,45 del mando de ENV Attack) en el mismo motor.
 *
 * Vive aparte de los dos bancos y no toca ninguno de sus fixtures: fabrica sus
 * dos casos aqui, asi que no depende de una fila del CSV ni del contrato del
 * banco, y anadir o quitar patches no la mueve. Tampoco compara contra linea
 * base: lo que afirma es una separacion entre dos renders, no un valor
 * congelado, y por eso no hay nada que regenerar cuando cambie la calibracion.
 *
 * La magnitud que se mira es la ventana de ataque (10-40 ms): el ataque corto
 * ya esta en regimen ahi y el largo va por la mitad. `impulse` mira la subida
 * relativa de esa misma region (RMS 70-80 ms sobre 10-20 ms) y se imprime al
 * lado, pero la prueba sigue siendo `attackRms`, que no depende del nivel.
 */
class Juno6AttackRegressionTests : public FixturePolicyTestBase
{
public:
    Juno6AttackRegressionTests()
        : FixturePolicyTestBase("Juno6AttackRegression") {}

    void runTest() override
    {
        beginTest("dos patches identicos salvo ENV Attack");

        // Patch literal y comun: entre los dos renders solo cambia el ataque.
        auto applyPatch = [](SynthParams& p, float attack) {
            p.sawOn       = true;
            p.pulseOn     = false;
            p.subOscLevel = 0.6f;
            p.noiseLevel  = 0.0f;
            p.hpfFreq     = 0;
            p.hpfFreqFine = 0.0f;
            p.vcfFreq     = 0.6f;
            p.resonance   = 0.20f;
            p.envAmount   = 0.35f;
            p.lfoToDCO    = 0.0f;
            p.lfoToVCF    = 0.0f;
            p.chorusMode  = 0;
            p.vcaMode     = 0;
            p.attack      = attack;
            p.decay       = 0.60f;
            p.sustain     = 0.80f;
            p.release     = 0.30f;
        };

        // La identidad se comprueba sobre los params ya mapeados, no sobre el
        // literal: si alguien toca el patch, el fallo dice en que campo.
        {
            RenderRig shortRig;
            RenderRig longRig;
            shortRig.setModel(0);
            longRig.setModel(0);
            applyPatch(shortRig.params, 0.01f);
            applyPatch(longRig.params, 0.45f);

            const SynthParams& a = shortRig.params;
            const SynthParams& b = longRig.params;

            expectWithinAbsoluteError(a.attack, 0.01f, 1.0e-6f, "ataque corto del caso");
            expectWithinAbsoluteError(b.attack, 0.45f, 1.0e-6f, "ataque largo del caso");

            expectWithinAbsoluteError(a.decay, b.decay, 1.0e-6f, "mismo decay");
            expectWithinAbsoluteError(a.sustain, b.sustain, 1.0e-6f, "mismo sustain");
            expectWithinAbsoluteError(a.release, b.release, 1.0e-6f, "mismo release");
            expectWithinAbsoluteError(a.vcfFreq, b.vcfFreq, 1.0e-6f, "mismo VCF Freq");
            expectWithinAbsoluteError(a.resonance, b.resonance, 1.0e-6f, "misma resonancia");
            expectWithinAbsoluteError(a.envAmount, b.envAmount, 1.0e-6f, "mismo VCF Env");
            expectWithinAbsoluteError(a.hpfFreqFine, b.hpfFreqFine, 1.0e-6f, "mismo HPF");
            expectEquals(a.hpfFreq, b.hpfFreq, "mismo escalon de HPF");
            expectEquals(a.chorusMode, b.chorusMode, "mismo chorus");
            expect(a.sawOn == b.sawOn && a.pulseOn == b.pulseOn, "mismas ondas");
        }

        const auto render = [&applyPatch](float attack) {
            return renderFingerprint(0, [applyPatch, attack](SynthParams& p) { applyPatch(p, attack); }, RenderRig::kPatchSecond, false);
        };

        const Fingerprint kShort = render(0.01f);
        const Fingerprint kLong  = render(0.45f);

        logMessage("J6ATTACK,0.01,attackRms=" + juce::String(kShort.attackRms, 8) + ",impulse=" + juce::String(kShort.impulse, 8) + ",rms=" + juce::String(kShort.rms, 8));
        logMessage("J6ATTACK,0.45,attackRms=" + juce::String(kLong.attackRms, 8) + ",impulse=" + juce::String(kLong.impulse, 8) + ",rms=" + juce::String(kLong.rms, 8));

        // Los dos renders son validos y audibles, para que la separacion no
        // venga de un caso muerto.
        expectSaneFingerprint(*this, "ataque 0,01", kShort, "sin desbordar (pico < 1.2 con -12 dB)");
        expectSaneFingerprint(*this, "ataque 0,45", kLong, "sin desbordar (pico < 1.2 con -12 dB)");

        // La ventana de ataque tiene que separarlos con holgura: `attack` es la
        // posicion del mando, no segundos (0,45 -> tau ~88 ms), asi que a los
        // 40 ms la envolvente lenta aun va por la mitad y la rapida ya esta
        // arriba. El factor 2 es el margen minimo que se exige, no el valor
        // medido (el log trae los dos numeros).
        expect(kShort.attackRms > 2.0 * kLong.attackRms,
               "la ventana de ataque separa 0,01 s de 0,45 s: " + juce::String(kShort.attackRms, 6) + " vs " + juce::String(kLong.attackRms, 6));

        // `impulse` (subida del envolvente pasada la ventana DC) sale al lado en
        // el log: el ataque lento sigue subiendo y el corto ya cae, asi que es la
        // otra cara de la separacion. La prueba sigue siendo `attackRms`.
        logMessage("J6ATTACK: impulse (subida 70-80 / 10-20 ms) = " + juce::String(kShort.impulse, 8) + " vs " + juce::String(kLong.impulse, 8));

        // Aislamiento: `impulse` es una subida, asi que tiene que crecer con el
        // mando de ataque del 6, no solo separar los dos extremos. Se comprueba
        // en seis posiciones; el 0,1 % de margen deja pasar los dos ataques mas
        // rapidos, que ya estan arriba a los 10-20 ms y comparten meseta.
        juce::String sweep;
        double previousRise = 0.0;
        for (const float attack : {0.01f, 0.10f, 0.20f, 0.35f, 0.45f, 0.60f})
        {
            const double rise = render(attack).impulse;
            expect(rise >= previousRise * 0.999,
                   "impulse crece con el ataque del 6 (posicion " + juce::String(attack, 2) + "): " + juce::String(rise, 6));
            previousRise = rise;
            sweep << juce::String(attack, 2) << "=" << juce::String(rise, 6) << " ";
        }
        logMessage("J6ATTACK barrido: " + sweep);
    }
};

static Juno6AttackRegressionTests juno6AttackRegressionTestsInstance;

namespace
{

/** Un registro del `juno6.patches`: 34 doubles en el offset 8 de 280 bytes. */
constexpr int kJ6LocalFields      = 34;
constexpr int kJ6LocalRecordBytes = 280;
constexpr int kJ6LocalFieldOffset = 8;

void readJ6LocalRecord(const char* raw, int index, double (&v)[kJ6LocalFields])
{
    std::memcpy(v,
                raw + (size_t)index * kJ6LocalRecordBytes + (size_t)kJ6LocalFieldOffset,
                sizeof(double) * (size_t)kJ6LocalFields);
}

/**
 * Forma de los 34 campos de un registro. Vacio = valido; si no, campo y motivo.
 *
 * El volcado no se versiona, asi que esto es lo que impide que un fichero
 * cualquiera de 28.000 bytes se mapee como si fuera un Juno-6. Los indices y
 * dominios son los que consume el mapeo del banco, contrastados con el volcado
 * de Ultramaster (los deslizadores llegan a 0,992: [0,1] no recorta lo medido):
 *
 *   11,15,16,17,23,27,32,33  interruptores y coro -> {0,1}
 *   14                       pwmMode              -> -1/0/1 (el mapeo lo lleva a 2/1/0)
 *   3                        volume               -> [0,1]
 *   4                        octava               -> [0,2]
 *   9,10,12,13,18,19,20,21,22,24,25,26,28,29,30,31  deslizadores -> [0,1]
 *   0..2 y 5..8              sin uso en el mapeo; solo se exige que sean finitos.
 */
juce::String validateJ6LocalRecord(const double (&v)[kJ6LocalFields], int index)
{
    const juce::String field = "registro " + juce::String(index) + ", campo ";

    for (int f = 0; f < kJ6LocalFields; ++f)
        if (!std::isfinite(v[f]))
            return field + juce::String(f) + ": no finito (" + juce::String(v[f]) + ")";

    static const int kBinaryFields[] = {11, 15, 16, 17, 23, 27, 32, 33};
    for (const int f : kBinaryFields)
        if (v[f] != 0.0 && v[f] != 1.0)
            return field + juce::String(f) + ": binario fuera de {0,1} (" + juce::String(v[f]) + ")";

    if (!(v[14] == -1.0 || v[14] == 0.0 || v[14] == 1.0))
        return field + "14: pwmMode fuera de {-1,0,1} (" + juce::String(v[14]) + ")";

    if (v[3] < 0.0 || v[3] > 1.0)
        return field + "3: volume fuera de [0,1] (" + juce::String(v[3]) + ")";

    if (v[4] < 0.0 || v[4] > 2.0)
        return field + "4: octava fuera de [0,2] (" + juce::String(v[4]) + ")";

    static const int kSliderFields[] = {9, 10, 12, 13, 18, 19, 20, 21, 22,
                                        24, 25, 26, 28, 29, 30, 31};
    for (const int f : kSliderFields)
        if (v[f] < 0.0 || v[f] > 1.0)
            return field + juce::String(f) + ": deslizador fuera de [0,1] (" + juce::String(v[f]) + ")";

    return {};
}

/** Fila del banco local para `applyJ6Patch`, con el orden del volcado. */
juce::StringArray rowFromRecord(const double (&v)[kJ6LocalFields], int index)
{
    auto D = [&v](int f) {
        return juce::String(v[f], 9);
    };
    auto B = [&v](int f) {
        return juce::String(v[f] != 0.0 ? 1 : 0);
    };

    juce::StringArray row;
    row.add(juce::String(index));
    row.add("J6L " + juce::String(index + 1).paddedLeft('0', 3));
    row.add(D(3));  // volume
    row.add(D(4));  // octaveTranspose
    row.add(D(9));  // lfoRate
    row.add(D(10)); // lfoDelay
    row.add(B(11)); // lfoMode
    row.add(D(12)); // dcoLfo
    row.add(D(13)); // dcoPwm
    const int pwmMode = v[14] < -0.5 ? 2 : (v[14] > 0.5 ? 0 : 1);
    row.add(juce::String(pwmMode));
    row.add(B(15)); // pulse
    row.add(B(16)); // saw
    row.add(B(17)); // subEnabled
    row.add(D(18)); // sub
    row.add(D(19)); // noise
    row.add(D(20)); // hpf
    row.add(D(21)); // vcfFreq
    row.add(D(22)); // vcfRes
    row.add(B(23)); // vcfPolarity
    row.add(D(24)); // vcfEnv
    row.add(D(25)); // vcfLfo
    row.add(D(26)); // vcfKey
    row.add(B(27)); // vcaMode
    row.add(D(28)); // attack
    row.add(D(29)); // decay
    row.add(D(31)); // sustain (swap del volcado)
    row.add(D(30)); // release (swap del volcado)
    const int chorusMode = (v[32] != 0.0 ? 1 : 0) + (v[33] != 0.0 ? 2 : 0);
    row.add(juce::String(chorusMode));
    return row;
}

} // namespace

/**
 * Banco local opcional: lee un `juno6.patches` de 100 x 280 bytes desde una
 * ruta externa. No copia el fichero ni crea una linea base en el repo; si la
 * variable no esta definida o el fichero no existe, el test termina sin fallar.
 *
 * El binario no viaja: lo que lo identifica es su tamano y su SHA-256, que se
 * emiten en la salida (`J6LOCALPATCH: ...`) y se registran como primera linea
 * de su linea base (`# juno6.patches,bytes=...,sha256=...`). Si el fichero
 * cambia, la linea base deja de ser la suya y eso se detecta.
 *
 * Tres puertas antes de aceptar el volcado: tamano (100 x 280), forma de
 * los 34 campos de cada registro (`validateJ6LocalRecord`) y huellas
 * distintas (100 registros, 100 huellas). La forma rechaza numeros no
 * finitos o fuera de dominio; las huellas rechazan un relleno que pase la
 * forma, como un volcado de ceros.
 */
class Juno6LocalPatchBenchTests : public PatchBenchTestBase
{
public:
    Juno6LocalPatchBenchTests()
        : PatchBenchTestBase("Juno6LocalPatchBench") {}

    void runTest() override
    {
        const juce::String rawPath =
            juce::SystemStats::getEnvironmentVariable("JUNO6_PATCHES_PATH", {});
        if (rawPath.isEmpty())
            return; // opcional: no hay ruta configurada

        const juce::File patchFile = juce::File(rawPath);
        if (!patchFile.existsAsFile())
        {
            logMessage("JUNO6_PATCHES_PATH no apunta a un fichero existente; "
                       "se omite el banco local");
            return;
        }

        beginTest("banco local desde JUNO6_PATCHES_PATH");

        juce::MemoryBlock bytes;
        if (!patchFile.loadFileAsData(bytes))
        {
            expect(false, "no se pudo leer " + patchFile.getFullPathName());
            return;
        }

        constexpr int kRecordCount = 100;
        if (bytes.getSize() != (size_t)kJ6LocalRecordBytes * (size_t)kRecordCount)
        {
            expect(false, "juno6.patches debe medir 28.000 bytes (100 x 280); mide " + juce::String((int)bytes.getSize()));
            return;
        }

        const auto* raw = static_cast<const char*>(bytes.getData());

        std::vector<PatchBenchTestBase::Case> cases;
        cases.reserve((size_t)kRecordCount);

        // Puerta 2: forma de los 34 campos en CADA registro. Construir la fila
        // no aplica el patch; la validacion termina antes de renderizar nada.
        for (int i = 0; i < kRecordCount; ++i)
        {
            double v[kJ6LocalFields] = {};
            readJ6LocalRecord(raw, i, v);

            const juce::String error = validateJ6LocalRecord(v, i);
            if (error.isNotEmpty())
            {
                expect(false, "volcado local con forma inesperada: " + error);
                return;
            }

            const juce::StringArray row = rowFromRecord(v, i);
            const juce::String key      = juce::String(i) + "," + row[j6Name].trim();

            cases.push_back({key, juce::String(i),
                             [row](SynthParams& p) {
                                 applyJ6Patch(p, row);
                             }});
        }

        // Identidad del binario: tamano y SHA-256. El `.patches` no se copia al
        // repo; esto es lo que viaja a la linea base para saber de que volcado
        // salieron las 100 huellas.
        const auto binaryHash         = test_support::sha256Hex(bytes.getData(), bytes.getSize());
        const juce::String binaryLine = "# juno6.patches,bytes=" + juce::String((int)bytes.getSize()) + ",sha256=" + binaryHash;

        logMessage("J6LOCALPATCH: " + patchFile.getFullPathName() + " " + binaryLine);

        const juce::String baselineEnv =
            juce::SystemStats::getEnvironmentVariable("JUNO6_PATCHES_BASELINE", {});
        const juce::File baselineFile =
            baselineEnv.isNotEmpty()
                ? juce::File(baselineEnv)
                : patchFile.getSiblingFile("juno6_patches_baseline.csv");

        // Aviso: si el volcado o la baseline caen dentro del repo, pueden
        // acabar versionados por error. Ambos estan en .gitignore por nombre
        // por defecto, pero un nombre personalizado no lo estaria.
        const auto repoRoot      = test_support::resolveRepoRoot();
        const juce::File rootDir = repoRoot.valid() ? repoRoot.dir
                                                    : juce::File::getCurrentWorkingDirectory();
        if (patchFile.isAChildOf(rootDir) || baselineFile.isAChildOf(rootDir))
            logMessage("ADVERTENCIA: volcado o baseline dentro del repositorio; "
                       "no los commitees (ver .gitignore)");

        // Si la linea base registra el binario, tiene que ser este mismo. Si no
        // lo registra, no cuenta como cobertura verificada: se emite la linea
        // que hay que anadir, en vez de dar por bueno un volcado cualquiera.
        if (baselineFile.existsAsFile())
        {
            const auto baselineText = baselineFile.loadFileAsString();
            const auto metadata     = test_support::checkBinaryBaselineMetadata(
                baselineText, "juno6.patches", bytes.getSize(), binaryHash);

            if (!metadata.found)
            {
                test_support::recordCoverageFile(getName(), baselineFile.getFileName(),
                                                 "sin hash del binario");
                logMessage("SIN VERIFICAR: la linea base no registra el binario; anade como primera linea: " + binaryLine);
            }
            else
            {
                expect(metadata.problems.isEmpty(), metadata.problems.joinIntoString(" | "));
            }
        }

        // `seedIfMissing`: si el script pasa una linea base temporal que aun no
        // existe, el banco la escribe con esta misma pasada y la compara, sin
        // necesidad de una segunda ejecucion.
        const auto summary = renderPatchBank(0, "LOCALJ6PATCH", baselineFile, cases, true);

        logMessage(summary.haveBaseline
                       ? "Comparados " + juce::String(summary.checked) + " patches locales contra la linea base"
                       : "Linea base local ausente: no se compara, solo se emite la huella");

        // Puerta 3: 100 registros tienen que dar 100 huellas. Un volcado de
        // ceros (o cualquier relleno con forma valida) pasa el resto de los
        // chequeos y muere aqui.
        logMessage("Huellas distintas: " + juce::String(summary.distinctPrints.size()) + "/" + juce::String(kRecordCount));
        expectEquals(summary.distinctPrints.size(), kRecordCount,
                     "el volcado local no puede repetir huellas: 100 registros, 100 huellas");
    }
};

static Juno6LocalPatchBenchTests juno6LocalPatchBenchTestsInstance;

/**
 * Forma del volcado local y swap sustain/release.
 *
 * El banco local solo corre cuando hay `JUNO6_PATCHES_PATH` en el entorno, asi
 * que esto fija en memoria lo que de otro modo solo se probaria con el fichero
 * delante: que la forma de los 34 campos se valide campo a campo y que
 * sustain/release se lean en el orden del volcado (sustain = campo 31, release =
 * campo 30), no en el orden del CSV del motor.
 */
class J6LocalDumpShapeTests : public FixturePolicyTestBase
{
public:
    J6LocalDumpShapeTests()
        : FixturePolicyTestBase("J6LocalDumpShape", "Integration") {}

    /** Registro con todos los campos dentro de dominio. */
    static void fillValidRecord(double (&v)[kJ6LocalFields])
    {
        for (int f = 0; f < kJ6LocalFields; ++f)
            v[f] = 0.0;

        v[3]  = 0.75; // volume
        v[4]  = 2.0;  // octava
        v[9]  = 0.25; // lfoRate
        v[10] = 0.50; // lfoDelay
        v[11] = 1.0;  // lfoMode
        v[12] = 0.30; // dcoLfo
        v[13] = 0.40; // dcoPwm
        v[14] = -1.0; // pwmMode -> 2 (ENV)
        v[15] = 0.0;  // pulse
        v[16] = 1.0;  // saw
        v[17] = 1.0;  // subEnabled
        v[18] = 0.60; // sub
        v[19] = 0.10; // noise
        v[20] = 0.25; // hpf
        v[21] = 0.70; // vcfFreq
        v[22] = 0.20; // vcfRes
        v[23] = 1.0;  // vcfPolarity
        v[24] = 0.45; // vcfEnv
        v[25] = 0.05; // vcfLfo
        v[26] = 0.90; // vcfKey
        v[27] = 1.0;  // vcaMode
        v[28] = 0.10; // attack
        v[29] = 0.35; // decay
        v[30] = 0.20; // release (swap: el volcado lo guarda antes)
        v[31] = 0.80; // sustain (swap)
        v[32] = 1.0;  // coro I
        v[33] = 1.0;  // coro II
    }

    void runTest() override
    {
        beginTest("Un registro valido pasa la forma y mapea sustain/release con el swap");
        {
            double v[kJ6LocalFields] = {};
            fillValidRecord(v);

            const juce::String error = validateJ6LocalRecord(v, 7);
            expect(error.isEmpty(), "registro valido: " + error);

            const juce::StringArray row = rowFromRecord(v, 7);
            expectEquals((int)row.size(), (int)j6ColumnCount, "28 columnas para applyJ6Patch");

            SynthParams p;
            applyJ6Patch(p, row);

            expectWithinAbsoluteError(p.sustain, 0.80f, 1.0e-6f,
                                      "sustain = campo 31 (swap del volcado)");
            expectWithinAbsoluteError(p.release, 0.20f, 1.0e-6f,
                                      "release = campo 30 (swap del volcado)");
            expectWithinAbsoluteError(p.attack, 0.10f, 1.0e-6f, "attack = campo 28");
            expectWithinAbsoluteError(p.decay, 0.35f, 1.0e-6f, "decay = campo 29");
            expectEquals((int)p.pwmMode, 2, "pwmMode -1 -> 2 (ENV)");
            expectEquals((int)p.chorusMode, 3, "coro I+II = 3");
            expectEquals(p.hpfFreq, 0, "hpf 0,25 -> posicion 0");
            expectWithinAbsoluteError(p.hpfFreqFine, 0.75f, 1.0e-6f,
                                      "hpf 0,25 -> fraccion 0,75");
        }

        beginTest("Un campo fuera de forma se rechaza nombrando el indice");
        {
            struct Mutation
            {
                int field;
                double value;
                const char* what;
            };

            // Una mutacion por rama de validateJ6LocalRecord; las variantes
            // del mismo dominio no anaden una rama nueva.
            const Mutation mutations[] = {
                {0, std::numeric_limits<double>::quiet_NaN(), "NaN en un campo sin uso"},
                {11, 2.0, "binario = 2"},
                {14, 0.5, "pwmMode intermedio"},
                {3, 1.2, "volume > 1"},
                {4, -1.0, "octava negativa"},
                {21, 1.5, "vcfFreq > 1"},
            };

            for (const auto& m : mutations)
            {
                double v[kJ6LocalFields] = {};
                fillValidRecord(v);
                v[m.field] = m.value;

                const juce::String error = validateJ6LocalRecord(v, 3);
                expect(error.isNotEmpty(), juce::String(m.what) + ": se rechaza");
                expect(error.contains("campo " + juce::String(m.field)),
                       juce::String(m.what) + ": nombra el campo " + juce::String(m.field) + " (" + error + ")");
            }
        }

        beginTest("Un registro de ceros pasa la forma: por eso hace falta exigir huellas");
        {
            double zeros[kJ6LocalFields] = {};
            const juce::String error     = validateJ6LocalRecord(zeros, 0);
            expect(error.isEmpty(),
                   "todo cero es una forma valida (lo rechaza la puerta de huellas): " + error);
        }
    }
};

static J6LocalDumpShapeTests j6LocalDumpShapeTestsInstance;

/**
 * Contrato de cabecera de los tres fixtures de patches.
 *
 * Todas las tablas se leen por POSICION (`c[cLfoRate]`, `c[j6Hpf]`, ...), asi
 * que la cabecera no es decorativa: si dos columnas se intercambian o una se
 * etiqueta distinto, el banco mediria otro patch sin avisar. Aqui se fija, para
 * cada fixture y con SU tabla, que se validan TODAS las etiquetas y que un CSV
 * desordenado o mal etiquetado no llega a producir filas. El fixture del repo no
 * se toca: las copias van a %TEMP%.
 */
class PatchHeaderContractTests : public FixturePolicyTestBase
{
public:
    PatchHeaderContractTests()
        : FixturePolicyTestBase("PatchHeaderContract", "Integration") {}

    /** Las dos columnas que se intercambian no son `name` ni `chorus`: el CSV
        conserva esas dos etiquetas en su sitio y aun asi no puede cargar. */
    struct Case
    {
        const PatchFixture* fixture;
        int swapA;
        int swapB;
    };

    static std::vector<Case> cases()
    {
        return {{&kJ60Fixture, cLfoRate, cLfoDelay},
                {&kJ6Fixture, j6LfoRate, j6LfoDelay},
                {&kJ106KrFixture, j106KrLfoRate, j106KrLfoDelay}};
    }

    /** La cabecera esperada, tal cual, para compararla contra el contrato del
        propio fixture (asi la tabla se prueba contra si misma, que es lo que
        pide el banco: la tabla es el contrato). */
    static juce::StringArray expectedHeader(const PatchFixture& f)
    {
        juce::StringArray header;
        for (int i = 0; i < f.columns; ++i)
            if (f.headerNames[i] != nullptr)
                header.add(f.headerNames[i]);

        return header;
    }

    /** El contrato de cabecera del fixture, con su etiqueta: el banco mira lo
        mismo que `loadPatchFixture`, sin pasar por disco. */
    static bool headerOk(const PatchFixture& f, const juce::StringArray& headers, juce::String& error)
    {
        return validateHeaderNames(headers, f.headerNames, f.columns, f.path, error);
    }

    /** La cabecera tal como la ve el lector estricto: el contrato de nombres no
        tiene que caerse porque una fila este mal, asi que solo se comparan las
        etiquetas. */
    static juce::StringArray realHeader(const PatchFixture& f)
    {
        test_support::StrictCsvSpec spec;
        spec.expectedColumns = f.columns;
        spec.label           = f.path;

        return test_support::readStrictCsv(f.file(), spec).headers;
    }

    /** Copia el CSV real con dos columnas intercambiadas -cabecera y primera
        fila-, con `name` y `chorus` en su sitio: mismo ancho, otro orden. */
    static juce::File swappedCopy(juce::UnitTest& t, const Case& c)
    {
        const auto swapColumns = [&c](juce::StringArray& cells) {
            std::swap(cells.getReference(c.swapA), cells.getReference(c.swapB));
        };

        return editedFixtureCopy(t, *c.fixture, "patch_header",
                                 juce::File(c.fixture->path).getFileNameWithoutExtension() + "_swapped.csv",
                                 FixtureEdit::headerAndFirstRow, swapColumns);
    }

    void runTest() override
    {
        for (const auto& c : cases())
        {
            const auto& f = *c.fixture;
            const juce::String label(f.path);

            beginTest(label + ": la tabla del contrato esta completa y sin repetidos");
            {
                juce::StringArray seen;

                for (int col = 0; col < f.columns; ++col)
                {
                    const char* raw = f.headerNames[col];
                    expect(raw != nullptr, label + ": la columna " + juce::String(col) + " tiene nombre");

                    if (raw == nullptr)
                        continue;

                    const juce::String name(raw);
                    expect(name.isNotEmpty(),
                           label + ": la etiqueta de la columna " + juce::String(col) + " no esta vacia");
                    // La comparacion ignora mayusculas, asi que la tabla tampoco
                    // puede tener dos etiquetas que solo difieran en eso.
                    expect(!seen.contains(name, true), label + ": sin etiquetas repetidas: " + name);
                    seen.add(name);
                }

                juce::String error;
                expect(headerOk(f, expectedHeader(f), error), "la cabecera esperada pasa: " + error);
            }

            beginTest(label + ": la cabecera real coincide etiqueta a etiqueta");
            {
                expect(f.file().existsAsFile(), label + " esta en el repo");

                if (!f.file().existsAsFile())
                    continue; // el fail-closed de la politica ya lo habra senalado

                juce::String error;
                expect(headerOk(f, realHeader(f), error),
                       label + ": la cabecera del CSV coincide con el contrato: " + error);
            }

            beginTest(label + ": dos columnas intercambiadas se rechazan");
            {
                auto swapped = expectedHeader(f);
                std::swap(swapped.getReference(c.swapA), swapped.getReference(c.swapB));

                juce::String error;
                expect(!headerOk(f, swapped, error), "el orden de las columnas importa");
                expect(error.contains("columna " + juce::String(c.swapA)),
                       "el error senala la columna: " + error);
                expect(error.contains("esa columna es la " + juce::String(c.swapB)),
                       "y donde estaba el nombre que aparecio: " + error);
            }

            beginTest(label + ": una etiqueta mal escrita se rechaza");
            {
                auto renamed = expectedHeader(f);
                renamed.set(1, "name_mal_escrito"); // el contrato dice "name"/"Name"

                juce::String error;
                expect(!headerOk(f, renamed, error), "un nombre distinto no vale");
                expect(error.contains("columna 1"), "el error senala la columna: " + error);
                expect(!error.contains("esa columna es la"),
                       "no se reporta como reordenamiento: " + error);
            }

            beginTest(label + ": una diferencia de mayusculas no rompe el contrato");
            {
                // Las cabeceras vienen de otros proyectos: el estilo no cambia
                // que columna es cual. El orden y el nombre si.
                auto upper = expectedHeader(f);
                for (int col = 0; col < upper.size(); ++col)
                    upper.set(col, upper[col].toUpperCase());

                juce::String error;
                expect(headerOk(f, upper, error), "las mayusculas no cambian el contrato: " + error);
            }

            beginTest(label + ": faltar o sobrar una columna se rechaza");
            {
                auto shortHeader = expectedHeader(f);
                shortHeader.remove(f.columns - 1);

                juce::String error;
                expect(!headerOk(f, shortHeader, error), "con una columna de menos no vale");
                expect(error.contains(juce::String(f.columns - 1)), "el error dice cuantas hay: " + error);

                auto longHeader = expectedHeader(f);
                longHeader.add("Extra");

                juce::String anotherError;
                expect(!headerOk(f, longHeader, anotherError), "con una de mas tampoco");
                expect(anotherError.contains(juce::String(f.columns + 1)),
                       "el error dice cuantas hay: " + anotherError);
            }

            beginTest(label + ": un CSV real desordenado no carga filas");
            {
                const auto load = loadPatchFixture(f, swappedCopy(*this, c));

                expect(load.rows.empty(), "un banco con columnas intercambiadas no puede cargar");
                expect(load.gate == FixtureGate::Malformed,
                       "existe pero no vale: el banco falla en vez de omitir: " + load.error);
                expect(load.error.contains("columna " + juce::String(c.swapA)),
                       "el error senala la columna: " + load.error);
            }
        }
    }
};

static PatchHeaderContractTests patchHeaderContractTestsInstance;

/**
 * La puerta de los tres fixtures de patches: uno que EXISTE y no valida hace
 * fallar el banco; uno ausente es lo unico omitible.
 *
 * La puerta (`FixtureGate`) es la misma para los tres, asi que se prueba con los
 * tres: un CSV con columnas de menos, con una celda no numerica, con un valor
 * fuera de rango o con una etiqueta mal escrita no puede entrar por la rama del
 * ausente, y el fixture del repo entra por la rama que ejecuta el banco. El
 * fixture real no se toca: las copias van a %TEMP%.
 */
class PatchFixtureGateTests : public FixturePolicyTestBase
{
public:
    PatchFixtureGateTests()
        : FixturePolicyTestBase("PatchFixtureGate", "Integration") {}

    /** La celda que se estropea es el HPF: esta en los tres fixtures y su rango
        no admite "9" (0..3 en el 60 y el KR-106, 0..1 en el 6). */
    struct Case
    {
        const PatchFixture* fixture;
        int hpfColumn;
    };

    static std::vector<Case> cases()
    {
        return {{&kJ60Fixture, cHpf},
                {&kJ6Fixture, j6Hpf},
                {&kJ106KrFixture, j106KrHpf}};
    }

    /** Un subdirectorio por fixture: las copias de un banco no pisan las del otro. */
    static juce::String gateLeaf(const PatchFixture& f)
    {
        return "gate_" + juce::File(f.path).getFileNameWithoutExtension();
    }

    /** Copia el CSV real con el HPF de la primera fila fuera de rango: la
        cabecera y el resto del fichero quedan como estaban, asi que lo unico
        que puede rechazar el banco es la semantica de la fila. */
    static juce::File hpfOutOfRangeCopy(juce::UnitTest& t, const Case& c)
    {
        const auto breakHpf = [&c](juce::StringArray& cells) {
            cells.set(c.hpfColumn, "9");
        };

        return editedFixtureCopy(t, *c.fixture, gateLeaf(*c.fixture), "hpf_fuera.csv",
                                 FixtureEdit::firstRowOnly, breakHpf);
    }

    /** La misma celda, pero con texto: se rechaza por no ser un numero, no por
        el rango, asi que ejercita la otra mitad del validador de fila. */
    static juce::File hpfNotNumericCopy(juce::UnitTest& t, const Case& c)
    {
        const auto breakHpf = [&c](juce::StringArray& cells) {
            cells.set(c.hpfColumn, "abc");
        };

        return editedFixtureCopy(t, *c.fixture, gateLeaf(*c.fixture), "hpf_no_numerico.csv",
                                 FixtureEdit::firstRowOnly, breakHpf);
    }

    /** Copia el CSV real con una etiqueta de cabecera cambiada y todas las filas
        intactas: lo unico que puede rechazarla es el contrato de nombres. */
    static juce::File mislabeledCopy(juce::UnitTest& t, const PatchFixture& f)
    {
        const auto renameHeader = [](juce::StringArray& cells) {
            cells.set(1, "name_mal_escrito"); // el contrato dice Name/name
        };

        return editedFixtureCopy(t, f, gateLeaf(f), "etiqueta_mal.csv", FixtureEdit::headerOnly,
                                 renameHeader);
    }

    /** Un CSV que existe y no vale tiene que dejar el banco en `Malformed`, nunca
        en la rama omitible: las tres comprobaciones viven en un sitio y no
        repetidas en cada caso. `needle` vacio cuando el error no nombra columna. */
    void expectMalformed(const juce::String& label, const PatchFixture& f, const juce::File& copy,
                         const juce::String& needle)
    {
        const auto load = loadPatchFixture(f, copy);

        expect(load.rows.empty(), label + ": no carga ninguna fila");
        expect(load.gate == FixtureGate::Malformed,
               label + ": existe y no vale, asi que falla en vez de omitirse: " + load.error);

        if (needle.isNotEmpty())
            expect(load.error.contains(needle), label + ": el error senala la columna: " + load.error);
    }

    void runTest() override
    {
        for (const auto& c : cases())
        {
            const auto& f = *c.fixture;
            const juce::String label(f.path);

            beginTest(label + ": existente pero con columnas de menos hace fallar el banco");
            {
                // Existe y tiene cabecera, y aun asi no sirve: le faltan columnas.
                const auto truncated = tempFixtureCsv(gateLeaf(f), "truncado.csv",
                                                      juce::String(f.headerNames[0]) + "," + juce::String(f.headerNames[1]) + "\n0,x\n");

                expectMalformed(label, f, truncated, {});
            }

            beginTest(label + ": un valor fuera de rango tambien deja el banco en fallo");
            {
                expectMalformed(label, f, hpfOutOfRangeCopy(*this, c), f.headerNames[c.hpfColumn]);
            }

            beginTest(label + ": una celda no numerica tambien deja el banco en fallo");
            {
                expectMalformed(label, f, hpfNotNumericCopy(*this, c), f.headerNames[c.hpfColumn]);
            }

            beginTest(label + ": una etiqueta mal escrita en el CSV no carga filas");
            {
                expectMalformed(label, f, mislabeledCopy(*this, f), "columna 1");
            }

            beginTest(label + ": uno ausente se clasifica como ausente, no como roto");
            {
                const auto absent = tempFixtureDir(gateLeaf(f)).getChildFile("no_existe.csv");
                absent.deleteFile();

                const auto load = loadPatchFixture(f, absent);
                expect(load.rows.empty(), "no hay filas");
                expect(load.gate == FixtureGate::Missing,
                       "la ausencia es la unica rama omitible");
                expect(load.error.contains(juce::File(f.path).getFileName()),
                       "el aviso nombra el fixture: " + load.error);
            }

            beginTest(label + ": el fixture real entra por la rama que ejecuta el banco");
            {
                const auto load = loadPatchFixture(f);
                expect(load.gate == FixtureGate::Run,
                       "el banco se ejecuta, no se omite: " + load.error);
                expect(!load.rows.empty(), "y trae filas");
            }
        }
    }
};

static PatchFixtureGateTests patchFixtureGateTestsInstance;
