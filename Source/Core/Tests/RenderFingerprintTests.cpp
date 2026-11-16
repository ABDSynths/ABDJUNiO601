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
 * Juno6PatchBenchTests — 10 patches sinteticos propios del Juno-6 en
 * `Tests/fixtures/Juno6.csv`: banco curado de HPF continuo, sub y chorus, con
 * sierra fija y sin PWM. No depende de ningun volcado externo. Linea base:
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
 *      Tests/baseline/j106_kr_patches_baseline.csv y las "J6PATCH," a
 *      Tests/baseline/j6_patches_baseline.csv (sin el prefijo);
 *   3) volver a ejecutar: ahora compara y falla si algo se mueve.
 */

namespace
{

struct Fingerprint
{
    double rms         = 0.0;
    double rmsThird[3] = {0.0, 0.0, 0.0};
    double peak        = 0.0; // pico en regimen (despues del arranque)
    double impulse     = 0.0; // pico del arranque: mide el impulso DC (F7)
    double zcr         = 0.0;
    double centroid    = 0.0;
    // Centroide por tercios solo para detectar escenarios muertos: el promedio
    // de toda la tirada puede cancelar una modulacion periodica (2,lfo).
    double centroidThird[3] = {0.0, 0.0, 0.0};
};

/** Motor completo sin JUCE audio: misma ruta que un bloque del plugin. */
struct RenderRig
{
    static constexpr int kBlock          = 512;
    static constexpr double kSampleRate  = 48000.0;
    static constexpr double kSeconds     = 1.5;
    static constexpr double kPatchSecond = 0.9; // banco de patches: mas corto que kSeconds

    JunoEngine engine;
    SynthParams params;

    RenderRig()
    {
        engine.prepare(kSampleRate, kBlock);

        // Base comun: una nota, sin arp, sin eco, para que la huella hable del
        // sintetizador y no de los efectos.
        params.arpEnabled      = false;
        params.modelArp        = 2; // arp apagado en los tres builds
        params.delayEnabled    = false;
        params.delayEchoVol    = 0.0f;
        params.delayReverbVol  = 0.0f;
        params.numVoices       = 6;
        params.sawOn           = true;
        params.pulseOn         = true;
        params.subOscLevel     = 0.0f;
        params.noiseLevel      = 0.0f;
        params.attack          = 0.005f;
        params.decay           = 0.35f;
        params.sustain         = 0.7f;
        params.release         = 0.25f;
        params.vcfFreq         = 0.8f;
        params.resonance       = 0.15f;
        params.envAmount       = 0.4f;
        params.chorusMode      = 0;
        params.velocitySens    = 0.0f;
        params.aftertouchToVCF = 0.0f;
        // -12 dB de recorte: el rig no carga el fichero de calibracion, y en el
        // plugin el nivel final lo pone masterOutputGain desde ahi. Con 1.0 el
        // motor entrega picos de ~4.0 (cabeza para 6 voces) y la huella no
        // podria afirmar nada sobre recorte.
        params.masterVolume = 0.25f;
    }

    /** Fija el modelo con la misma numeracion que getValueForModel: 0=J6, 1=J60, 2=J106. */
    void setModel(int model)
    {
        params.modelDCO    = model;
        params.modelHPF    = model;
        params.modelVCF    = model;
        params.modelADSR   = model;
        params.modelChorus = model;
        params.modelPoly   = model;
        params.modelPorta  = model;
        params.modelUnison = model;
        params.modelArp    = 2; // apagado: la huella mide el sintetizador, no el arp
    }

    /** `lfoTrig` es el switch AUTO/MAN del 6/60 (pulsador momentaneo en el 106). */
    void render(std::vector<float>& out, int numSamples, bool lfoTrig = false)
    {
        juce::AudioBuffer<float> buffer(2, kBlock);
        out.clear();
        out.reserve((size_t)numSamples);

        int remaining = numSamples;
        while (remaining > 0)
        {
            const int n = juce::jmin(kBlock, remaining);
            buffer.clear();
            engine.process(params, buffer, n, lfoTrig);

            for (int i = 0; i < n; ++i)
                out.push_back(0.5f * (buffer.getSample(0, i) + buffer.getSample(1, i)));

            remaining -= n;
        }
    }
};

double spectralCentroid(const std::vector<float>& x, int start, int count)
{
    if (count <= 0)
        return 0.0;

    static const double kProbe[8] = {100.0, 200.0, 400.0, 800.0,
                                     1600.0, 3200.0, 6400.0, 12000.0};
    double energy                 = 0.0;
    double wsum                   = 0.0;
    const int end                 = juce::jmin((int)x.size(), start + count);

    for (int p = 0; p < 8; ++p)
    {
        const double w     = 2.0 * juce::MathConstants<double>::pi * kProbe[p] / RenderRig::kSampleRate;
        const double coeff = 2.0 * std::cos(w);
        double q1 = 0.0, q2 = 0.0;

        for (int i = start; i < end; ++i)
        {
            const double s  = (double)x[(size_t)i];
            const double q0 = coeff * q1 - q2 + s;
            q2              = q1;
            q1              = q0;
        }

        const double mag = q1 * q1 + q2 * q2 - coeff * q1 * q2;
        if (mag > 0.0)
        {
            energy += mag;
            wsum += mag * kProbe[p];
        }
    }

    return energy > 0.0 ? wsum / energy : 0.0;
}

/** `seconds` es la duracion real de `x`: el zcr se normaliza por tiempo.
 *  `includeThirdCentroids` solo lo usa la invariante de escenarios; los bancos
 *  de patches no pagan el coste de tres centroides adicionales por fila. */
Fingerprint measure(const std::vector<float>& x, double seconds, bool includeThirdCentroids = false)
{
    Fingerprint f;
    if (x.empty()) return f;

    const int n          = (int)x.size();
    const int third      = n / 3;
    double accAll        = 0.0;
    double accThird[3]   = {0.0, 0.0, 0.0};
    int zc               = 0;
    const int impulseEnd = (int)(0.1 * RenderRig::kSampleRate);

    for (int i = 0; i < n; ++i)
    {
        const double s = (double)x[(size_t)i];
        accAll += s * s;
        // El arranque lleva el impulso DC que se suma DESPUES del volumen
        // maestro (F7 del informe): se mide aparte para no tapar el nivel real.
        if (i < impulseEnd)
            f.impulse = juce::jmax(f.impulse, std::abs(s));
        else
            f.peak = juce::jmax(f.peak, std::abs(s));
        const int t = juce::jmin(2, (third > 0) ? i / third : 0);
        if (i > 0 && ((x[(size_t)i - 1] < 0.0f) != (x[(size_t)i] < 0.0f)))
            ++zc;

        accThird[t] += s * s;
    }

    f.rms = std::sqrt(accAll / (double)n);
    for (int t = 0; t < 3; ++t)
    {
        const int cnt = (t < 2) ? third : juce::jmax(1, n - 2 * third);
        f.rmsThird[t] = std::sqrt(accThird[t] / (double)juce::jmax(1, cnt));
        if (includeThirdCentroids)
            f.centroidThird[t] = spectralCentroid(x, t * third, cnt);
    }

    f.zcr      = (double)zc / juce::jmax(1.0e-9, seconds);
    f.centroid = spectralCentroid(x, 0, n);

    return f;
}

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

// Un escenario muerto da 0,00 % exacto: el rig es determinista y no comparte
// estado entre escenarios. El centroide por tercios es continuo (no tiene la
// cuantizacion de un cruce) y el minimo medido de los 21 casos es 4,52 %
// (modelo 2, pwm_env): el umbral kMinimumDriftPercent = 0,5 % deja 9,0x de
// margen y sigue detectando un escenario que no hace nada. No se pide que el
// escenario sea el correcto (de eso va la linea base), solo que haga algo.
constexpr double kMinimumDriftPercent = 0.5;

/** Renderiza un escenario: `setup` nulo es el init (los valores base del rig). */
Fingerprint renderScenario(int model, void (*setup)(SynthParams&))
{
    RenderRig rig;
    rig.setModel(model);
    if (setup != nullptr)
        setup(rig.params);

    rig.engine.noteOn(1, 60, 0.8f);

    const int numSamples = (int)(RenderRig::kSampleRate * RenderRig::kSeconds);
    std::vector<float> audio;
    rig.render(audio, numSamples);
    return measure(audio, RenderRig::kSeconds, true);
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

using test_support::findRepoFile;

/** Fallo de fixture ausente: nombra la RAIZ del repo, no el cwd. */
juce::String missingFixtureMessage(const juce::String& relativePath)
{
    const auto root = test_support::resolveRepoRoot();
    return "no se encontro " + relativePath + (root.valid() ? " bajo la raiz " + root.dir.getFullPathName() : juce::String(": no hay raiz de repo (define JUNO_REPO_ROOT o deja la marca .repo-root)"));
}

/** Resultado de cargar un fixture: distingue "no esta" de "esta y no vale".

    Esa diferencia es la que decide cada banco: un fichero ausente se puede
    omitir con `JUNO_ALLOW_MISSING_FIXTURES=1`, pero uno que existe y no valida
    tiene que fallar. Un solo sitio clasifica y los tres bancos deciden igual,
    en vez de que cada uno deduzca "ausente" del texto del error.
*/
struct FixtureLoadResult
{
    std::vector<juce::StringArray> rows;
    juce::StringArray headers;
    std::vector<int> lineNumbers;
    juce::String error;
    bool fileMissing = false;

    bool ok() const { return !fileMissing && error.isEmpty(); }
};

test_support::StrictCsvSpec fixtureSpec(int columns, int indexColumn, const juce::String& label)
{
    test_support::StrictCsvSpec spec;
    spec.expectedColumns = columns;
    spec.indexColumn     = indexColumn;
    spec.label           = label;
    return spec;
}

/** Lee un fixture con el lector estricto y clasifica el resultado.

    Deja en `error` el motivo cuando el fichero esta mal formado, y marca
    `fileMissing` cuando no existe (con el aviso anclado a la raiz del repo).
    Es el unico sitio que resuelve la existencia: antes cada loader lo
    comprobaba y los bancos lo volvian a comprobar.
*/
FixtureLoadResult readFixtureCsv(const juce::File& file,
                                 const juce::String& missingLabel,
                                 const test_support::StrictCsvSpec& spec)
{
    FixtureLoadResult result;

    if (!file.existsAsFile())
    {
        result.fileMissing = true;
        result.error       = missingFixtureMessage(missingLabel);
        return result;
    }

    const auto csv     = test_support::readStrictCsv(file, spec);
    result.headers     = csv.headers;
    result.lineNumbers = csv.lineNumbers;
    result.error       = csv.error;

    if (csv.ok())
        result.rows = csv.rows;

    return result;
}

/** Que debe hacer un banco con lo que devolvio `readFixtureCsv`. */
enum class FixtureGate
{
    Run,
    Missing,
    Malformed
};

/**
    Un fixture que EXISTE pero no valida es `Malformed` y falla siempre: la rama
    no mira `JUNO_ALLOW_MISSING_FIXTURES`, asi que el flag no puede tapar un
    fichero roto. La ausencia (que si depende del flag) la resuelve
    `requireRepoFile`.
*/
FixtureGate fixtureLoadGate(const FixtureLoadResult& load)
{
    if (load.fileMissing)
        return FixtureGate::Missing;

    if (!load.error.isEmpty())
        return FixtureGate::Malformed;

    return FixtureGate::Run;
}

juce::File j60PatchCsvFile()
{
    return findRepoFile("Tests/fixtures/Juno60.csv");
}

juce::File j106KrPatchCsvFile()
{
    return findRepoFile("Tests/fixtures/KR106_J106.csv");
}

juce::File j6PatchCsvFile()
{
    return findRepoFile("Tests/fixtures/Juno6.csv");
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
    Contrato de cabecera del fixture del 60: las 28 etiquetas, en su orden.

    No basta con comprobar Number/Name/Chorus: `applyJ60Patch` lee las celdas por
    POSICION (`c[cLfoRate]`, `c[cHpf]`, ...), asi que un CSV con dos columnas
    intercambiadas o una mal etiquetada carga sin protestar y el banco entero
    acaba midiendo otro patch. El orden de `j60HeaderNames` es el contrato del
    mapeo (INFORME_AUDITORIA_J60_J6.md §11.4); aqui solo se aplica.

    La comparacion es literal (mayusculas incluidas): la cabecera la genera otro
    proyecto y no queremos que una diferencia de estilo pase por buena.
*/
bool validateJ60Header(const juce::StringArray& headers, juce::String& error)
{
    if (headers.size() != cColumnCount)
    {
        error = "cabecera de " + juce::String(headers.size()) + " columnas, se esperaban " + juce::String(cColumnCount);
        return false;
    }

    for (int col = 0; col < cColumnCount; ++col)
    {
        const juce::String found    = headers[col].trim();
        const juce::String expected = j60HeaderNames[col];

        if (found == expected)
            continue;

        // Si el nombre existe en el contrato pero en otra columna, es un
        // reordenamiento: decirlo ahorra buscar el fallo a mano.
        int elsewhere = -1;
        for (int k = 0; k < cColumnCount; ++k)
        {
            if (juce::String(j60HeaderNames[k]) == found)
            {
                elsewhere = k;
                break;
            }
        }

        error = "columna " + juce::String(col) + ": se esperaba '" + expected + "' y hay '" + found + "'";

        if (elsewhere >= 0)
            error += " (esa columna es la " + juce::String(elsewhere) + ")";

        return false;
    }

    return true;
}

/** Los deslizadores del CSV van 0..10; el loader ya los valida sin acotarlos. */
float slider10(const juce::String& s)
{
    return s.getFloatValue() / 10.0f;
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
 * codifica LFO Trigger, asi que process() usa su valor por defecto.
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
 * fabrica de KR-106 traen `kLfoMode = 0` (AUTO), asi que process() usa su
 * valor por defecto. El switch de Sub no se puede leer con decodeSW1 porque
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

/** Las filas del fixture de KR-106, sin comentarios ni cabecera.

    Lector estricto (StrictCsv.h): una fila mal formada es un error, no un
    `continue`. La existencia y la clasificacion (ausente / roto) las lleva
    `readFixtureCsv`, igual que en el 60 y el 6. */
FixtureLoadResult loadJ106KrPatchRows()
{
    const juce::String label = "Tests/fixtures/KR106_J106.csv";

    auto load = readFixtureCsv(j106KrPatchCsvFile(), label,
                               fixtureSpec(j106KrColumnCount, j106KrIndex, label));

    if (!load.ok())
        return load;

    // Las dos columnas que usa el mapeo tienen que estar donde dice el enum.
    if (load.headers[j106KrName].trim() != "name" || load.headers[j106KrChorus].trim() != "chorus")
    {
        load.rows.clear();
        load.error = label + ": cabecera inesperada (se esperaban 'name' y 'chorus' en su columna)";
    }

    return load;
}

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

/** Filas del CSV del Juno-6, sin cabecera.

    Lector estricto (StrictCsv.h): ninguna fila se ignora en silencio. La
    existencia y la clasificacion (ausente / roto) las lleva `readFixtureCsv`,
    igual que en el 60 y el KR-106. */
FixtureLoadResult loadJ6PatchRows()
{
    const juce::String label = "Tests/fixtures/Juno6.csv";

    auto load = readFixtureCsv(j6PatchCsvFile(), label,
                               fixtureSpec(j6ColumnCount, j6Index, label));

    if (!load.ok())
        return load;

    if (load.headers[j6Name].trim() != "name" || load.headers[j6Chorus].trim() != "chorus")
    {
        load.rows.clear();
        load.error = label + ": cabecera inesperada (se esperaban 'name' y 'chorus' en su columna)";
    }

    return load;
}

bool parseJ60Float(const juce::String& text, float& value)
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

bool parseJ60Int(const juce::String& text, int& value)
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

bool j60OneOf(const juce::String& text, std::initializer_list<const char*> allowed)
{
    const auto value = text.trim().toUpperCase();
    for (const char* candidate : allowed)
        if (value == candidate) return true;
    return false;
}

struct J60SliderSpec
{
    int column;
    const char* name;
    float min;
    float max;
};

const J60SliderSpec j60SliderSpecs[] = {
    {cLfoRate, "LFO Rate", 0.0f, 10.0f},
    {cLfoDelay, "LFO Delay", 0.0f, 10.0f},
    {cDcoLfo, "DCO Lfo", 0.0f, 10.0f},
    {cDcoPwm, "DCO PWM", 0.0f, 10.0f},
    {cSub, "DCO Sub", 0.0f, 10.0f},
    {cNoise, "DCO Noise", 0.0f, 10.0f},
    {cVcfFreq, "VCF Freq", 0.0f, 10.0f},
    {cVcfRes, "VCF Res", 0.0f, 10.0f},
    {cVcfEnv, "VCF Env", 0.0f, 10.0f},
    {cVcfLfo, "VCF LFO", 0.0f, 10.0f},
    {cVcfKey, "VCF Key", 0.0f, 10.0f},
    {cVcaValue, "VCA Value", -3.0f, 5.0f},
    {cEnvA, "ENV Attack", 0.0f, 10.0f},
    {cEnvD, "ENV Decay", 0.0f, 10.0f},
    {cEnvS, "ENV Sustain", 0.0f, 10.0f},
    {cEnvR, "ENV Release", 0.0f, 10.0f},
};

/** Valida una fila antes de que el motor pueda normalizar un dato invalido. */
bool validateJ60Row(const juce::StringArray& c, int line, juce::String& error)
{
    const auto fail = [&](const juce::String& message) {
        error = "fila " + juce::String(line) + ": " + message;
        return false;
    };

    int number = 0;
    if (!parseJ60Int(c[cNumber], number) || number <= 0)
        return fail("Number invalido");

    if (c[cName].trim().isEmpty())
        return fail("Name vacio");

    for (const auto& spec : j60SliderSpecs)
    {
        float value = 0.0f;
        if (!parseJ60Float(c[spec.column], value))
            return fail(juce::String(spec.name) + " no es numerico");
        if (value < spec.min || value > spec.max)
            return fail(juce::String(spec.name) + " fuera de rango");
    }

    const J60Col switchColumns[] = {cPulse, cSaw, cSubEnabled};
    for (const auto col : switchColumns)
    {
        int value = 0;
        if (!parseJ60Int(c[col], value) || (value != 0 && value != 1))
            return fail(juce::String(j60HeaderNames[col]) + " debe ser 0 o 1");
    }

    int hpf = 0;
    if (!parseJ60Int(c[cHpf], hpf) || hpf < 0 || hpf > 3)
        return fail("HPF debe ser un entero 0..3");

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

    int chorus = 0;
    if (!parseJ60Int(c[cChorus], chorus) || chorus < 0 || chorus > 2)
        return fail("Chorus debe ser 0, 1 o 2");

    return true;
}

/** Las filas del fixture del 60, sin cabecera y ya validadas.

    Sobre el lector estricto comun (`readFixtureCsv`) anade lo propio del 60:
    las 28 etiquetas de la cabecera (`validateJ60Header`) y la semantica de cada
    fila (`validateJ60Row`); el ancho y el indice unico los pone StrictCsv.h.
*/
FixtureLoadResult loadJ60PatchRows(const juce::File& file, const juce::String& missingLabel = {})
{
    const auto label = missingLabel.isNotEmpty() ? missingLabel : file.getFileName();

    auto load = readFixtureCsv(file, label, fixtureSpec(cColumnCount, cNumber, label));

    if (!load.ok())
        return load;

    if (!validateJ60Header(load.headers, load.error))
    {
        load.rows.clear();
        return load;
    }

    for (size_t i = 0; i < load.rows.size(); ++i)
    {
        if (!validateJ60Row(load.rows[i], load.lineNumbers[i], load.error))
        {
            load.rows.clear();
            break;
        }
    }

    return load;
}

} // namespace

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

    /** true si el fichero esta. Si falta, registra el fallo (o el skip con el
        flag explicito `JUNO_ALLOW_MISSING_FIXTURES=1`). */
    bool requireRepoFile(const juce::String& relativePath)
    {
        const auto check = test_support::requireFixture(relativePath);
        if (check.missing)
            expect(check.skipAllowed, check.message);

        return !check.missing;
    }

    /** Linea base versionada ya resuelta; invalida si falta (y ya habra fallado). */
    juce::File requireBaseline(const juce::String& relativePath)
    {
        const auto check = test_support::requireFixture(relativePath);
        if (check.missing)
            expect(check.skipAllowed, check.message);

        return check.file;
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

    Summary renderPatchBank(int model, const juce::String& logPrefix,
                            const juce::File& baseline,
                            const std::vector<Case>& cases)
    {
        Summary result;
        result.haveBaseline = baseline.existsAsFile();
        logMessage(result.haveBaseline
                       ? "Linea base: " + baseline.getFullPathName()
                       : "Sin linea base (se imprime " + logPrefix + ",... para crearla)");

        const juce::String text = result.haveBaseline ? baseline.loadFileAsString()
                                                      : juce::String();

        // Cobertura: cada patch del banco tiene que estar una sola vez en la
        // linea base, y no puede sobrar ninguna fila.
        test_support::BaselineCoverage coverage;
        if (result.haveBaseline)
        {
            juce::StringArray expectedKeys;
            for (const auto& patch : cases)
                expectedKeys.add(patch.baselineKey);

            test_support::BaselineSpec coverageSpec;
            coverageSpec.keyCells  = 1;
            coverageSpec.hasHeader = true;
            coverageSpec.label     = logPrefix;

            coverage = test_support::checkBaselineCoverage(text, expectedKeys, coverageSpec);

            expect(coverage.missing.isEmpty(),
                   logPrefix + ": faltan filas en la linea base: " + test_support::summariseKeys(coverage.missing));
            expect(coverage.duplicated.isEmpty(),
                   logPrefix + ": filas duplicadas en la linea base: " + test_support::summariseKeys(coverage.duplicated));
            expect(coverage.extra.isEmpty(),
                   logPrefix + ": filas de mas en la linea base: " + test_support::summariseKeys(coverage.extra));

            logMessage(logPrefix + ": " + coverage.summary());
        }

        const int numSamples = (int)(RenderRig::kSampleRate * RenderRig::kPatchSecond);

        for (const auto& patch : cases)
        {
            RenderRig rig;
            rig.setModel(model);
            patch.apply(rig.params);

            rig.engine.noteOn(1, 60, 0.8f);

            std::vector<float> audio;
            rig.render(audio, numSamples);

            const Fingerprint f = measure(audio, RenderRig::kPatchSecond);

            logMessage(logPrefix + "," + patch.key + "," + juce::String(f.rms, 8) + "," + juce::String(f.peak, 8) + "," + juce::String(f.zcr, 3) + "," + juce::String(f.centroid, 3));

            expect(std::isfinite(f.rms) && f.rms > 0.0, patch.key + ": RMS finito y audible");
            expect(f.peak < 1.2, patch.key + ": sin desbordar (pico < 1.2 con -12 dB)");
            expect(std::isfinite(f.centroid) && f.centroid > 0.0,
                   patch.key + ": centroide valido");

            result.distinctPrints.addIfNotAlreadyThere(juce::String(f.zcr, 2) + "/" + juce::String(f.centroid, 2));

            if (!result.haveBaseline)
                continue;

            const auto* row = coverage.find(patch.baselineKey);
            if (row == nullptr || row->cells.size() <= 5)
            {
                expect(false, patch.key + ": falta en la linea base");
                continue;
            }

            const double expRms  = row->cells[2].getDoubleValue();
            const double expPeak = row->cells[3].getDoubleValue();
            const double expZcr  = row->cells[4].getDoubleValue();
            const double expCen  = row->cells[5].getDoubleValue();

            if (expRms <= 0.0)
            {
                expect(false, patch.key + ": falta en la linea base");
                continue;
            }

            expectWithinAbsoluteError(f.rms, expRms, expRms * 0.005,
                                      patch.key + ": RMS estable al 0,5 %");
            expectWithinAbsoluteError(f.peak, expPeak,
                                      juce::jmax(0.001, expPeak * 0.01),
                                      patch.key + ": pico estable al 1 %");
            expectWithinAbsoluteError(f.zcr, expZcr,
                                      juce::jmax(1.0, expZcr * 0.02),
                                      patch.key + ": cruces por cero estables al 2 %");
            expectWithinAbsoluteError(f.centroid, expCen,
                                      juce::jmax(1.0, expCen * 0.02),
                                      patch.key + ": centroide estable al 2 %");
            ++result.checked;
        }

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
        const auto baseline     = requireBaseline("Tests/baseline/render_baseline.csv");
        const bool haveBaseline = baseline.existsAsFile();
        logMessage(haveBaseline ? "Linea base: " + baseline.getFullPathName()
                                : "Sin linea base (se imprime BASELINE,... para crearla)");

        auto text = haveBaseline ? baseline.loadFileAsString() : juce::String();

        // Cobertura completa: la linea base tiene que traer exactamente las filas
        // que este test va a renderizar. Ni una menos (se queda sin comparar), ni
        // repetida (gana la primera en silencio) ni de mas (se pudre sin que nadie
        // la mire).
        test_support::BaselineCoverage coverage;
        if (haveBaseline)
        {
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

        // Huella, invariantes y linea base de una fila. Con `haveBaseline`
        // falso solo se emite la huella (es como se regenera el CSV).
        auto checkRow = [&](const juce::String& key, const Fingerprint& f) {
            logMessage("BASELINE," + key + "," + juce::String(f.rms, 8) + "," + juce::String(f.rmsThird[0], 8) + "," + juce::String(f.rmsThird[1], 8) + "," + juce::String(f.rmsThird[2], 8) + "," + juce::String(f.peak, 8) + "," + juce::String(f.impulse, 8) + "," + juce::String(f.zcr, 3) + "," + juce::String(f.centroid, 3));

            // Invariantes que deben cumplirse siempre, con o sin linea base.
            expect(std::isfinite(f.rms) && f.rms > 0.0, key + ": RMS finito y audible");
            expect(f.peak < 1.2, key + ": regimen sin desbordar (pico < 1.2 con -12 dB)");
            expect(std::isfinite(f.centroid) && f.centroid > 0.0, key + ": centroide valido");

            if (!haveBaseline) return;

            const auto* row = coverage.find(key);
            if (row == nullptr || row->cells.size() <= 9)
            {
                expect(false, key + ": falta en la linea base");
                return;
            }

            const double expRms  = row->cells[2].getDoubleValue();
            const double expPeak = row->cells[6].getDoubleValue();
            const double expImp  = row->cells[7].getDoubleValue();
            const double expZcr  = row->cells[8].getDoubleValue();
            const double expCen  = row->cells[9].getDoubleValue();

            if (expRms <= 0.0)
            {
                expect(false, key + ": falta en la linea base");
                return;
            }

            expectWithinAbsoluteError(f.rms, expRms, expRms * 0.005,
                                      key + ": RMS estable al 0,5 %");
            expectWithinAbsoluteError(f.peak, expPeak,
                                      juce::jmax(0.001, expPeak * 0.01),
                                      key + ": pico estable al 1 %");
            expectWithinAbsoluteError(f.impulse, expImp,
                                      juce::jmax(0.001, expImp * 0.01),
                                      key + ": impulso de arranque estable al 1 %");
            expectWithinAbsoluteError(f.zcr, expZcr,
                                      juce::jmax(1.0, expZcr * 0.02),
                                      key + ": cruces por cero estables al 2 %");
            expectWithinAbsoluteError(f.centroid, expCen,
                                      juce::jmax(1.0, expCen * 0.02),
                                      key + ": centroide estable al 2 %");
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

                const double drift = driftPercent(reference, f);
                logMessage("DRIFT," + key + "," + juce::String(drift, 2) + " %");
                expect(drift > kMinimumDriftPercent,
                       key + ": se distingue de init (" + juce::String(drift, 2) + " % en el centroide por tercios)");
            }
        }

        logMessage(haveBaseline
                       ? "Comparadas " + juce::String(checked) + " filas contra la linea base"
                       : "Linea base ausente: no se compara, solo se emite la huella");
    }
};

static RenderFingerprintTests renderFingerprintTestsInstance;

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
        beginTest("mapeo de los 27 campos (INFORME_AUDITORIA_J60_J6.md §11.4)");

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

        const auto load = loadJ60PatchRows(j60PatchCsvFile(), "Tests/fixtures/Juno60.csv");
        const auto gate = fixtureLoadGate(load);

        if (gate != FixtureGate::Run)
        {
            // Solo la ausencia del fixture es un skip; si existe pero esta mal
            // formado, el banco falla en vez de ocultarlo.
            if (gate == FixtureGate::Missing)
            {
                // Fail-closed: el fixture esta versionado. Solo se omite con el flag.
                requireRepoFile("Tests/fixtures/Juno60.csv");
                return;
            }

            expect(false, "el banco J60 existe pero esta mal formado: " + load.error);
            return;
        }

        const auto rows = load.rows;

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
                                             requireBaseline("Tests/baseline/j60_patches_baseline.csv"),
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
                                             requireBaseline("Tests/baseline/j106_patches_baseline.csv"),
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

        const auto load = loadJ106KrPatchRows();

        if (fixtureLoadGate(load) != FixtureGate::Run)
        {
            if (load.fileMissing)
            {
                // Fail-closed: el fixture esta versionado. Solo se omite con el flag.
                requireRepoFile("Tests/fixtures/KR106_J106.csv");
                return;
            }

            expect(false, "el banco KR-106 existe pero esta mal formado: " + load.error);
            return;
        }

        const auto rows = load.rows;

        expectEquals((int)rows.size(), 128, "el banco trae 128 patches");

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
                                             requireBaseline("Tests/baseline/j106_kr_patches_baseline.csv"),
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
 * Banco curado propio del Juno-6 (10 patches).
 *
 * `Tests/fixtures/Juno6.csv` contiene diez patches escritos para este proyecto:
 * HPF continuo, sub y chorus, con sierra fija y sin PWM. No se copia ningun
 * volcado externo ni se depende de su licencia.
 *
 * El test comprueba el mapeo, que el banco cubra los ejes, que no haya PWM y
 * que cada patch tenga una huella distinta; la linea base vive en
 * `Tests/baseline/j6_patches_baseline.csv`.
 */
class Juno6PatchBenchTests : public PatchBenchTestBase
{
public:
    Juno6PatchBenchTests()
        : PatchBenchTestBase("Juno6PatchBench") {}

    void runTest() override
    {
        beginTest("mapeo del banco curado de 10 patches");

        const auto load = loadJ6PatchRows();

        if (fixtureLoadGate(load) != FixtureGate::Run)
        {
            if (load.fileMissing)
            {
                // Fail-closed: el fixture esta versionado. Solo se omite con el flag.
                requireRepoFile("Tests/fixtures/Juno6.csv");
                return;
            }

            expect(false, "el banco del 6 existe pero esta mal formado: " + load.error);
            return;
        }

        const auto rows = load.rows;

        expectEquals((int)rows.size(), 10, "el banco trae 10 patches");

        {
            const auto& row = rows[0];
            RenderRig rig;
            rig.setModel(0);
            applyJ6Patch(rig.params, row);

            const SynthParams& p = rig.params;
            expect(row[j6Name] == "J6P 01 Sub Bass", "primer nombre del banco");
            expectWithinAbsoluteError(p.lfoRate, 0.20f, 1.0e-6f, "LFO Rate");
            expectWithinAbsoluteError(p.lfoDelay, 0.10f, 1.0e-6f, "LFO Delay");
            expectWithinAbsoluteError(p.lfoToDCO, 0.02f, 1.0e-6f, "DCO LFO");
            expectWithinAbsoluteError(p.pwmAmount, 0.0f, 1.0e-6f, "DCO PWM apagado");
            expectEquals(p.pwmMode, 0, "pwmMode 0 -> LFO, sin profundidad");
            expect(!p.pulseOn && p.sawOn, "Sierra fija, sin pulso");
            expectWithinAbsoluteError(p.subOscLevel, 0.80f, 1.0e-6f, "Sub encendido");
            expectWithinAbsoluteError(p.noiseLevel, 0.02f, 1.0e-6f, "Noise");
            expectEquals(p.hpfFreq, 0, "HPF 0 -> escalon 0");
            expectWithinAbsoluteError(p.hpfFreqFine, 0.0f, 1.0e-6f, "HPF 0 -> fraccion 0");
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

        // Ejes del banco: HPF continuo, sub on/off, chorus 0/1/2; sierra fija, sin PWM/pulso.
        {
            juce::StringArray hpfValues, hpfSteps, chorusValues;
            juce::StringArray hpfSubChorusCombos;
            bool subOn = false, subOff = false;
            bool anyFractionalHpf = false;
            bool anyPwm = false, anyPulse = false;

            for (const auto& row : rows)
            {
                hpfValues.addIfNotAlreadyThere(row[j6Hpf].trim());

                const float hpf = juce::jlimit(0.0f, 1.0f, row[j6Hpf].getFloatValue());
                const int step  = juce::jlimit(0, 3, (int)std::floor(hpf * 3.0f));
                hpfSteps.addIfNotAlreadyThere(juce::String(step));
                if (std::abs(hpf * 3.0f - (float)step) > 1.0e-6f)
                    anyFractionalHpf = true;

                chorusValues.addIfNotAlreadyThere(row[j6Chorus].trim());

                if (row[j6SubEnabled].getIntValue() != 0)
                    subOn = true;
                else
                    subOff = true;

                const juce::String combo = juce::String(step) + "|" + (row[j6SubEnabled].getIntValue() != 0 ? juce::String("on") : juce::String("off")) + "|" + row[j6Chorus].trim();
                hpfSubChorusCombos.addIfNotAlreadyThere(combo);

                if (row[j6DcoPwm].getFloatValue() != 0.0f) anyPwm = true;
                if (row[j6Pulse].getIntValue() != 0) anyPulse = true;
            }

            expectEquals(hpfValues.size(), 10, "HPF continuo: diez puntos");
            expectEquals(hpfSteps.size(), 4, "HPF: los cuatro escalones");
            expect(anyFractionalHpf, "HPF: hay posiciones entre escalones");
            expectEquals(chorusValues.size(), 3, "chorus: off/I/II");
            expect(subOn && subOff, "sub: encendido y apagado");
            expect(!anyPwm && !anyPulse, "banco sin PWM ni pulso");

            logMessage("Combinaciones HPF/sub/chorus: " + juce::String(hpfSubChorusCombos.size()));
            expectEquals(hpfSubChorusCombos.size(), 9,
                         "las 9 combinaciones HPF(escalon)/sub/chorus del banco estan presentes");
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
                                             requireBaseline("Tests/baseline/j6_patches_baseline.csv"),
                                             cases);

        logMessage("Huellas distintas: " + juce::String(summary.distinctPrints.size()) + "/" + juce::String(rows.size()));
        expectEquals(summary.distinctPrints.size(), (int)rows.size(),
                     "los 10 patches suenan distintos");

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
 * como posicion de panel (paso/3) y el banco sintetico de 10 patches conserva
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

        const auto load = loadJ60PatchRows(j60PatchCsvFile(), "Tests/fixtures/Juno60.csv");
        const auto gate = fixtureLoadGate(load);

        if (gate != FixtureGate::Run)
        {
            if (gate == FixtureGate::Missing)
            {
                // Fail-closed: el fixture esta versionado. Solo se omite con el flag.
                requireRepoFile("Tests/fixtures/Juno60.csv");
                return;
            }

            expect(false, "el banco J60 para el J6 existe pero esta mal formado: " + load.error);
            return;
        }

        const auto rows = load.rows;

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
                                             requireBaseline("Tests/baseline/j6_from_j60_patches_baseline.csv"),
                                             cases);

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
 * Banco local opcional: lee un `juno6.patches` de 100 x 280 bytes desde una
 * ruta externa. No copia el fichero ni crea una linea base en el repo; si la
 * variable no esta definida o el fichero no existe, el test termina sin fallar.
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

        constexpr size_t kRecordBytes = 280;
        constexpr int kRecordCount    = 100;
        if (bytes.getSize() != kRecordBytes * kRecordCount)
        {
            expect(false, "juno6.patches debe medir 28.000 bytes (100 x 280); mide " + juce::String((int)bytes.getSize()));
            return;
        }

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

        const auto* raw = static_cast<const char*>(bytes.getData());

        auto rowFromRecord = [raw](int index) {
            // Los 34 doubles del registro (offset 8, 8 bytes por campo).
            double v[34] = {};
            for (int f = 0; f < 34; ++f)
                std::memcpy(&v[f], raw + (size_t)index * 280 + 8 + (size_t)f * 8,
                            sizeof(double));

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
        };

        std::vector<PatchBenchTestBase::Case> cases;
        cases.reserve((size_t)kRecordCount);
        for (int i = 0; i < kRecordCount; ++i)
        {
            const juce::StringArray row = rowFromRecord(i);
            const juce::String key      = juce::String(i) + "," + row[j6Name].trim();

            cases.push_back({key, juce::String(i),
                             [row](SynthParams& p) {
                                 applyJ6Patch(p, row);
                             }});
        }

        const auto summary = renderPatchBank(0, "LOCALJ6PATCH", baselineFile, cases);

        logMessage(summary.haveBaseline
                       ? "Comparados " + juce::String(summary.checked) + " patches locales contra la linea base"
                       : "Linea base local ausente: no se compara, solo se emite la huella");
    }
};

static Juno6LocalPatchBenchTests juno6LocalPatchBenchTestsInstance;

/**
 * Contrato de cabecera del fixture del 60.
 *
 * El banco lee las columnas por posicion, asi que la cabecera no es decorativa:
 * si dos columnas se intercambian o una se etiqueta distinto, el banco mediria
 * otro patch sin avisar. Aqui se fija que se validan LAS 28, y que un CSV
 * desordenado o mal etiquetado no carga.
 */
class J60HeaderContractTests : public FixturePolicyTestBase
{
public:
    J60HeaderContractTests()
        : FixturePolicyTestBase("J60HeaderContract", "Integration") {}

    static juce::StringArray expectedHeader()
    {
        juce::StringArray header;
        for (int i = 0; i < cColumnCount; ++i)
            header.add(j60HeaderNames[i]);

        return header;
    }

    static juce::File tempFile(const juce::String& name, const juce::String& text)
    {
        auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                       .getChildFile("ABDJUNiO601_j60_header");
        dir.createDirectory();

        const auto file = dir.getChildFile(name);
        file.replaceWithText(text);
        return file;
    }

    void runTest() override
    {
        beginTest("El contrato tiene 28 etiquetas, todas con nombre y sin repetir");
        {
            expectEquals((int)std::size(j60HeaderNames), cColumnCount, "28 entradas en el contrato");

            juce::StringArray seen;
            for (int i = 0; i < cColumnCount; ++i)
            {
                const juce::String name = j60HeaderNames[i];
                expect(name.isNotEmpty(), "la columna " + juce::String(i) + " tiene nombre");
                expect(!seen.contains(name), "sin etiquetas repetidas: " + name);
                seen.add(name);
            }
        }

        beginTest("La cabecera real del fixture cumple el contrato");
        {
            juce::String error;
            expect(validateJ60Header(expectedHeader(), error),
                   "la cabecera esperada pasa: " + error);

            const auto file = j60PatchCsvFile();
            expect(file.existsAsFile(), "el fixture esta en el repo");

            if (!file.existsAsFile())
                return;

            test_support::StrictCsvSpec spec;
            spec.label = "Tests/fixtures/Juno60.csv";

            const auto csv = test_support::readStrictCsv(file, spec);
            expect(csv.ok(), "el fixture se lee: " + csv.error);

            if (csv.ok())
                expect(validateJ60Header(csv.headers, error),
                       "la cabecera del CSV coincide con el contrato: " + error);
        }

        beginTest("Dos columnas intercambiadas se rechazan");
        {
            auto swapped = expectedHeader();
            swapped.swap(3, 4); // LFO Rate <-> LFO Delay

            juce::String error;
            expect(!validateJ60Header(swapped, error), "el orden de las columnas importa");
            expect(error.contains("columna 3"), "el error senala la columna: " + error);
            expect(error.contains("LFO Rate"), "y el nombre esperado: " + error);
            expect(error.contains("esa columna es la 4"),
                   "y donde esta el nombre que aparecio: " + error);
        }

        beginTest("Una etiqueta mal escrita se rechaza");
        {
            auto renamed = expectedHeader();
            renamed.set(15, "VCF Frequency"); // el contrato dice "VCF Freq"

            juce::String error;
            expect(!validateJ60Header(renamed, error), "un nombre distinto no vale");
            expect(error.contains("columna 15"), "el error senala la columna: " + error);
            expect(error.contains("VCF Freq") && error.contains("VCF Frequency"),
                   "y los dos nombres: " + error);
            expect(!error.contains("esa columna es la"),
                   "no se reporta como reordenamiento: " + error);
        }

        beginTest("Una diferencia de mayusculas se rechaza");
        {
            auto lower = expectedHeader();
            lower.set(1, "name"); // el contrato dice "Name"

            juce::String error;
            expect(!validateJ60Header(lower, error), "la comparacion es literal");
            expect(error.contains("columna 1"), "el error senala la columna: " + error);
        }

        beginTest("Faltar o sobrar una columna se rechaza");
        {
            auto shortHeader = expectedHeader();
            shortHeader.remove(27);

            juce::String error;
            expect(!validateJ60Header(shortHeader, error), "con 27 columnas no vale");
            expect(error.contains("27"), "el error dice cuantas hay: " + error);

            auto longHeader = expectedHeader();
            longHeader.add("Extra");

            juce::String anotherError;
            expect(!validateJ60Header(longHeader, anotherError), "con 29 columnas tampoco");
            expect(anotherError.contains("29"), "el error dice cuantas hay: " + anotherError);
        }

        beginTest("Un CSV con dos columnas intercambiadas no carga");
        {
            const auto realFile = j60PatchCsvFile();
            expect(realFile.existsAsFile(), "el fixture esta en el repo");

            if (!realFile.existsAsFile())
                return; // el fail-closed de la politica ya lo habra senalado

            juce::StringArray lines;
            realFile.readLines(lines);

            // Intercambia las columnas 3 y 4 en la cabecera y en la primera fila
            // de datos: el ancho sigue siendo 28, solo cambia el orden.
            juce::StringArray swappedLines;
            int swappedRows = 0;

            for (int i = 0; i < lines.size() && swappedRows < 2; ++i)
            {
                const auto trimmed = lines[i].trim();
                if (trimmed.isEmpty() || trimmed.startsWith("#"))
                {
                    swappedLines.add(lines[i]);
                    continue;
                }

                juce::StringArray cells;
                cells.addTokens(trimmed, ",", "\"");

                if (cells.size() == cColumnCount)
                {
                    cells.swap(3, 4);
                    ++swappedRows;
                }

                swappedLines.add(cells.joinIntoString(","));
            }

            const auto swappedFile = tempFile("Juno60_swapped.csv",
                                              swappedLines.joinIntoString("\n"));

            const auto load = loadJ60PatchRows(swappedFile);

            expect(load.rows.empty(), "un banco con columnas intercambiadas no puede cargar");
            expect(load.error.contains("columna 3"), "el error senala la columna: " + load.error);
            expect(load.error.contains("LFO Rate"), "y el nombre esperado: " + load.error);
        }
    }
};

static J60HeaderContractTests j60HeaderContractTestsInstance;

/**
 * El banco del 60 solo se omite cuando el fixture NO esta.
 *
 * Si el fichero existe y no valida (columnas de menos, un valor fuera de rango,
 * una cabecera cambiada), el banco tiene que fallar: el flag de fixtures
 * ausentes no puede tapar un CSV roto. El fixture del repo no se toca; se
 * trabaja con copias en %TEMP%.
 */
class J60FixtureGateTests : public FixturePolicyTestBase
{
public:
    J60FixtureGateTests()
        : FixturePolicyTestBase("J60FixtureGate", "Integration") {}

    static juce::File tempDir()
    {
        auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                       .getChildFile("ABDJUNiO601_j60_gate");
        dir.createDirectory();
        return dir;
    }

    void runTest() override
    {
        beginTest("Un Juno60.csv existente pero mal formado hace fallar el banco");
        {
            // Existe y tiene cabecera, y aun asi no sirve: le faltan 26 columnas.
            const auto truncated = tempDir().getChildFile("Juno60_truncado.csv");
            truncated.replaceWithText("Number,Name\n11,Strings 1\n");

            const auto load = loadJ60PatchRows(truncated);
            expect(!load.fileMissing, "el fichero existe: no es la rama de ausencia");
            expect(load.rows.empty(), "no carga ninguna fila");
            expect(load.error.isNotEmpty(), "explica que esta mal: " + load.error);
            expect(!load.ok(), "el resultado no es correcto");
            expect(fixtureLoadGate(load) == FixtureGate::Malformed,
                   "el banco falla en vez de omitir");
        }

        beginTest("Un valor fuera de rango tambien deja el banco en fallo");
        {
            // Copia el fixture real y estropea el HPF de la primera fila.
            const auto real = j60PatchCsvFile();
            expect(real.existsAsFile(), "el fixture esta en el repo");

            if (!real.existsAsFile())
                return;

            juce::StringArray lines;
            real.readLines(lines);

            juce::StringArray broken;
            bool headerSeen = false;
            int patched     = 0;

            for (const auto& line : lines)
            {
                const auto trimmed = line.trim();
                if (trimmed.isEmpty() || trimmed.startsWith("#"))
                {
                    broken.add(line);
                    continue;
                }

                juce::StringArray cells;
                cells.addTokens(trimmed, ",", "\"");

                if (cells.size() == cColumnCount && !headerSeen)
                {
                    headerSeen = true; // esta es la cabecera, se deja tal cual
                }
                else if (cells.size() == cColumnCount && patched == 0)
                {
                    cells.set(cHpf, "9"); // el rango es 0..3
                    ++patched;
                }

                broken.add(cells.joinIntoString(","));
            }

            expect(headerSeen, "se copio la cabecera");
            expectEquals(patched, 1, "se estropeo una sola fila");

            const auto file = tempDir().getChildFile("Juno60_hpf_fuera.csv");
            file.replaceWithText(broken.joinIntoString("\n"));

            const auto load = loadJ60PatchRows(file);
            expect(!load.fileMissing, "el fichero existe");
            expect(load.rows.empty(), "no carga ninguna fila");
            expect(load.error.contains("HPF"), "el error nombra la columna: " + load.error);
            expect(fixtureLoadGate(load) == FixtureGate::Malformed, "y el banco falla");
        }

        beginTest("Un fixture ausente se clasifica como ausente, no como roto");
        {
            const auto absent = tempDir().getChildFile("Juno60_que_no_existe.csv");
            absent.deleteFile();

            const auto load = loadJ60PatchRows(absent, "Tests/fixtures/Juno60.csv");
            expect(load.fileMissing, "se clasifica como ausente");
            expect(load.rows.empty(), "no hay filas");
            expect(!load.ok(), "no esta cargado");
            expect(fixtureLoadGate(load) == FixtureGate::Missing,
                   "la ausencia es la unica rama omitible");
            expect(load.error.contains("Juno60.csv"), "el aviso nombra el fixture: " + load.error);

            // La decision de omitir la toma requireFixture: sin flag es
            // fail-closed, con el flag el contrato se satisface y hay skip.
            const auto failClosed = test_support::requireFixture("Tests/fixtures/__no_existe__.csv", false);
            expect(failClosed.missing, "el fichero de la prueba no esta");
            expect(!failClosed.skipAllowed, "sin flag no se permite omitir");
            expect(failClosed.message.contains("fail-closed"),
                   "y el mensaje lo explica: " + failClosed.message);

            const auto relaxed = test_support::requireFixture("Tests/fixtures/__no_existe__.csv", true);
            expect(relaxed.skipAllowed, "con el flag se permite omitir");
            expect(relaxed.message.contains("omitido"),
                   "y el mensaje lo dice: " + relaxed.message);
        }

        beginTest("El fixture real entra por la rama que ejecuta el banco");
        {
            const auto load = loadJ60PatchRows(j60PatchCsvFile(), "Tests/fixtures/Juno60.csv");
            expect(load.ok(), "el fixture del repo carga: " + load.error);
            expect(load.error.isEmpty(), "sin errores pendientes");
            expect(fixtureLoadGate(load) == FixtureGate::Run, "el banco se ejecuta, no se omite");
        }
    }
};

static J60FixtureGateTests j60FixtureGateTestsInstance;
