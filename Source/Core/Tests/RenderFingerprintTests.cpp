#include "../JunoEngine.h"
#include "../SynthParams.h"

#include <JuceHeader.h>
#include <cmath>
#include <cstdio>
#include <vector>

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
 * motor con material real en vez de con seis escenarios elegidos a mano, y
 * sirve para detectar que un cambio de fidelidad no mueve patches que no le
 * tocan. Linea base: `Tests/baseline/j60_patches_baseline.csv`.
 *
 * Para que sirve: cualquier fase del Sprint 18 (PWM, sub del Juno-6, LFO,
 * profundidad del vibrato, presets...) tiene que mover SOLO las filas que le
 * tocan. Sin esta red, "suena igual" se decide de oido.
 *
 * Como se regeneran las lineas base (solo cuando el cambio es el buscado):
 *   1) ejecutar JunoUnitTests desde la raiz del proyecto;
 *   2) copiar las lineas "BASELINE," a Tests/baseline/render_baseline.csv y las
 *      "J60PATCH," (sin el prefijo) a Tests/baseline/j60_patches_baseline.csv;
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
};

/** Motor completo sin JUCE audio: misma ruta que un bloque del plugin. */
struct RenderRig
{
    static constexpr int kBlock          = 512;
    static constexpr double kSampleRate  = 48000.0;
    static constexpr double kSeconds     = 1.5;
    static constexpr double kPatchSecond = 0.9; // banco de patches: mas corto, 56 tiradas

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

/** `seconds` es la duracion real de `x`: el zcr se normaliza por tiempo. */
Fingerprint measure(const std::vector<float>& x, double seconds)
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
        if (i > 0 && ((x[(size_t)i - 1] < 0.0f) != (x[(size_t)i] < 0.0f)))
            ++zc;

        const int t = juce::jmin(2, (third > 0) ? i / third : 0);
        accThird[t] += s * s;
    }

    f.rms = std::sqrt(accAll / (double)n);
    for (int t = 0; t < 3; ++t)
    {
        const int cnt = (t < 2) ? third : juce::jmax(1, n - 2 * third);
        f.rmsThird[t] = std::sqrt(accThird[t] / (double)juce::jmax(1, cnt));
    }

    f.zcr      = (double)zc / juce::jmax(1.0e-9, seconds);
    f.centroid = 0.0;

    // Centroide aproximado con 8 sondas Goertzel logaritmicas: barato,
    // determinista y suficiente para detectar un cambio de brillo.
    static const double kProbe[8] = {100.0, 200.0, 400.0, 800.0,
                                     1600.0, 3200.0, 6400.0, 12000.0};
    double energy                 = 0.0;
    double wsum                   = 0.0;

    for (int p = 0; p < 8; ++p)
    {
        const double w     = 2.0 * juce::MathConstants<double>::pi * kProbe[p] / RenderRig::kSampleRate;
        const double coeff = 2.0 * std::cos(w);
        double q1 = 0.0, q2 = 0.0;

        for (int i = 0; i < n; ++i)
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

    if (energy > 0.0)
        f.centroid = wsum / energy;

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

/** Los escenarios del banco. El init no es uno de ellos: es la base del rig. */
const Scenario kScenarios[] = {
    {"pwm_man", &setupPwmMan},
    {"pwm_env", &setupPwmEnv},
    {"lfo", &setupLfo},
    {"hpf2", &setupHpf2},
    {"chorusI", &setupChorusI},
};

constexpr int kNumScenarios = (int)(sizeof(kScenarios) / sizeof(kScenarios[0]));

// Un escenario muerto da 0,00 % exacto: el rig es determinista y no comparte
// estado entre escenarios. 0,5 % queda por encima de la cuantizacion de las dos
// metricas (un cruce son 0,67/s sobre ~523 = 0,13 %) y deja 3,5x de margen al
// escenario mas flojo medido (lfo en el 106: 1,78 % de centroide). No se pide
// que el escenario sea el correcto (de eso va la linea base), solo que haga algo.
constexpr double kMinimumDriftPercent = 0.5;

/** Renderiza un escenario: `setup` nulo es el init (los valores base del rig). */
Fingerprint renderScenario(int model, void (*setup)(SynthParams&), int numSamples)
{
    RenderRig rig;
    rig.setModel(model);
    if (setup != nullptr)
        setup(rig.params);

    rig.engine.noteOn(1, 60, 0.8f);

    std::vector<float> audio;
    rig.render(audio, numSamples);
    return measure(audio, RenderRig::kSeconds);
}

/** Cambio de la huella `f` respecto a `reference`, en %, por la metrica que mas se mueva. */
double driftPercent(const Fingerprint& reference, const Fingerprint& f)
{
    const double zcr = (reference.zcr > 0.0)
                           ? std::abs(f.zcr - reference.zcr) / reference.zcr
                           : 0.0;
    const double cen = (reference.centroid > 0.0)
                           ? std::abs(f.centroid - reference.centroid) / reference.centroid
                           : 0.0;
    return juce::jmax(zcr, cen) * 100.0;
}

juce::File baselineFile()
{
    return juce::File::getCurrentWorkingDirectory()
        .getChildFile("Tests")
        .getChildFile("baseline")
        .getChildFile("render_baseline.csv");
}

juce::File j60PatchBaselineFile()
{
    return juce::File::getCurrentWorkingDirectory()
        .getChildFile("Tests")
        .getChildFile("baseline")
        .getChildFile("j60_patches_baseline.csv");
}

juce::File j60PatchCsvFile()
{
    return juce::File::getCurrentWorkingDirectory()
        .getChildFile("Tests")
        .getChildFile("fixtures")
        .getChildFile("Juno60.csv");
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

/** Los deslizadores del CSV van 0..10; el motor los consume normalizados 0..1. */
float slider10(const juce::String& s)
{
    return juce::jlimit(0.0f, 1.0f, s.getFloatValue() / 10.0f);
}

/**
 * Mapeo 27 campos -> SynthParams. Las decisiones, con su motivo:
 *
 *  - Range N/D/U: el CSV guarda la posicion del switch del panel; el motor usa
 *    0=16', 1=8', 2=4' (octava abajo = 'D').
 *  - LFO Trigger A/M: no es un parametro, es el argumento `lfoTrig` de
 *    JunoEngine::process. El banco lo devuelve aparte y el test lo pasa.
 *  - DCO Lfo Mod L/M/E: nuestro pwmMode ya usa el orden del panel 0/1/2.
 *  - DCO Sub: el CSV separa interruptor (Enabled) y nivel (Sub); el motor tiene
 *    un solo `subOscLevel`, asi que el nivel manda y el interruptor lo anula.
 *  - HPF: el CSV ya viene en pasos 0..3, que es justo `hpfFreq` (el hpfFreqFine
 *    solo existe para el potenciometro continuo del Juno-6, no aplica al 60).
 *  - VCF Dir N/I: N normal, I invertida -> vcfPolarity 0/1.
 *  - VCA Dir E/G -> vcaMode 0=envolvente, 1=gate (JunoVoice.cpp:522).
 *  - VCA Value: bipolar alrededor del centro (-3..+5); junox suma 0,5 para
 *    dejarlo en 0..1, que es el rango de vcaLevel.
 *  - ENV A/D/S/R: el motor recibe el deslizador normalizado, no segundos
 *    (JunoVoice pasa `attack` a setAttackRaw): mapeo 1:1.
 *  - Chorus 0/1/2: misma numeracion que ChorusBBD::Mode (Off/I/II).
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

    p.hpfFreq = juce::jlimit(0, 3, juce::roundToInt(c[cHpf].getFloatValue()));

    p.vcfFreq      = slider10(c[cVcfFreq]);
    p.resonance    = slider10(c[cVcfRes]);
    p.vcfPolarity  = (c[cVcfDir].trim().toUpperCase() == "I") ? 1 : 0;
    p.envAmount    = slider10(c[cVcfEnv]);
    p.lfoToVCF     = slider10(c[cVcfLfo]);
    p.kybdTracking = slider10(c[cVcfKey]);

    p.vcaMode  = (c[cVcaDir].trim().toUpperCase() == "G") ? 1 : 0;
    p.vcaLevel = juce::jlimit(0.0f, 1.0f, 0.5f + c[cVcaValue].getFloatValue() / 10.0f);

    p.attack  = slider10(c[cEnvA]);
    p.decay   = slider10(c[cEnvD]);
    p.sustain = slider10(c[cEnvS]);
    p.release = slider10(c[cEnvR]);

    p.chorusMode = juce::jlimit(0, 3, c[cChorus].getIntValue());
}

/** Las filas del CSV sin cabecera, ya troceadas. `error` queda vacio si va bien. */
std::vector<juce::StringArray> loadJ60PatchRows(juce::String& error)
{
    std::vector<juce::StringArray> rows;
    const auto file = j60PatchCsvFile();

    if (!file.existsAsFile())
    {
        error = "no existe " + file.getFullPathName();
        return rows;
    }

    juce::StringArray lines;
    file.readLines(lines);

    if (lines.size() < 2)
    {
        error = "CSV vacio";
        return rows;
    }

    const juce::StringArray headers = juce::StringArray::fromTokens(lines[0], ",", "\"");
    if (headers.size() < cColumnCount || headers[cName].trim() != "Name" || headers[cChorus].trim() != "Chorus")
    {
        error = "cabecera inesperada: " + lines[0];
        return rows;
    }

    for (int i = 1; i < lines.size(); ++i)
    {
        if (lines[i].trim().isEmpty()) continue;

        juce::StringArray cells = juce::StringArray::fromTokens(lines[i], ",", "\"");
        if (cells.size() < cColumnCount || cells[cNumber].trim().isEmpty()) continue;

        rows.push_back(cells);
    }

    return rows;
}

/** Columna `col` de la fila cuyas primeras `keyCells` celdas forman `key`. */
double csvCell(const juce::String& text, const juce::String& key, int keyCells, int col)
{
    juce::StringArray lines;
    lines.addLines(text);

    for (auto& line : lines)
    {
        juce::StringArray cells;
        cells.addTokens(line.trim(), ",", "");
        // Acepta tanto la linea cruda del log ("BASELINE,modelo,...") como la
        // fila ya recortada en el CSV ("modelo,...").
        const int off = (cells.size() > 0 && cells[0].trim() == "BASELINE") ? 1 : 0;
        if (cells.size() < off + keyCells || cells.size() <= col + off) continue;

        juce::String rowKey;
        for (int i = 0; i < keyCells; ++i)
            rowKey += (i == 0 ? juce::String() : juce::String(",")) + cells[off + i].trim();

        if (rowKey != key) continue;
        return cells[col + off].getDoubleValue();
    }
    return 0.0;
}

} // namespace

class RenderFingerprintTests : public juce::UnitTest
{
public:
    RenderFingerprintTests()
        : juce::UnitTest("RenderFingerprint", "Integration") {}

    void runTest() override
    {
        beginTest("huella por modelo y escenario");

        const auto baseline     = baselineFile();
        const bool haveBaseline = baseline.existsAsFile();
        logMessage(haveBaseline ? "Linea base: " + baseline.getFullPathName()
                                : "Sin linea base (se imprime BASELINE,... para crearla)");

        auto text = haveBaseline ? baseline.loadFileAsString() : juce::String();

        const int numSamples = (int)(RenderRig::kSampleRate * RenderRig::kSeconds);
        int checked          = 0;

        // Ojo: COMPILING_JUNO* esta acotado al target del plugin
        // (CMakeLists.txt:337-345), asi que este binario de tests siempre
        // compila las macros hibridas y puede renderizar los tres modelos en
        // cualquier build. El banco no necesita filtrar por modelo.
        for (int model = 0; model <= 2; ++model)
        {
            // Huella, invariantes y linea base de una fila. Con `haveBaseline`
            // falso solo se emite la huella (es como se regenera el CSV).
            auto checkRow = [&](const juce::String& key, const Fingerprint& f) {
                logMessage("BASELINE," + key + "," + juce::String(f.rms, 8) + "," + juce::String(f.rmsThird[0], 8) + "," + juce::String(f.rmsThird[1], 8) + "," + juce::String(f.rmsThird[2], 8) + "," + juce::String(f.peak, 8) + "," + juce::String(f.impulse, 8) + "," + juce::String(f.zcr, 3) + "," + juce::String(f.centroid, 3));

                // Invariantes que deben cumplirse siempre, con o sin linea base.
                expect(std::isfinite(f.rms) && f.rms > 0.0, key + ": RMS finito y audible");
                expect(f.peak < 1.2, key + ": regimen sin desbordar (pico < 1.2 con -12 dB)");
                expect(std::isfinite(f.centroid) && f.centroid > 0.0, key + ": centroide valido");

                if (!haveBaseline) return;

                const double expRms  = csvCell(text, key, 2, 2);
                const double expPeak = csvCell(text, key, 2, 6);
                const double expImp  = csvCell(text, key, 2, 7);
                const double expZcr  = csvCell(text, key, 2, 8);
                const double expCen  = csvCell(text, key, 2, 9);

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

            // El init es la base del rig: una referencia por modelo, no una fila
            // mas que haya que emparejar por nombre. Todo escenario tiene que
            // distinguirse de ella; si uno se queda muerto, su huella no se mueve,
            // la linea base tampoco y el banco sigue "verde" sin cubrir nada (es
            // justo lo que paso con chorusI).
            const Fingerprint reference = renderScenario(model, nullptr, numSamples);
            checkRow(juce::String(model) + ",init", reference);

            for (int s = 0; s < kNumScenarios; ++s)
            {
                const juce::String key = juce::String(model) + "," + kScenarios[s].name;
                const Fingerprint f    = renderScenario(model, kScenarios[s].setup, numSamples);
                checkRow(key, f);

                const double drift = driftPercent(reference, f);
                expect(drift > kMinimumDriftPercent,
                       key + ": se distingue de init (" + juce::String(drift, 2) + " % en zcr o centroide)");
            }
        }

        ctestLog(haveBaseline, checked);
    }

private:
    void ctestLog(bool haveBaseline, int checked)
    {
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
 * propios 128). Lo que se protege aqui es el mapeo de los 27 campos y que el
 * motor responda a ellos: si un campo se deja de leer, su patch se cae de la
 * linea base; si dos campos se confunden, se mueven varias filas.
 */
class Juno60PatchBenchTests : public juce::UnitTest
{
public:
    Juno60PatchBenchTests()
        : juce::UnitTest("Juno60PatchBench", "Integration") {}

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
            expect(row[cLfoTrigger].trim() == "A", "LFO Trigger A -> automatico");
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
            expect(row[cLfoTrigger].trim() == "M", "LFO Trigger M -> manual");
        }

        beginTest("banco completo contra la linea base");

        juce::String loadError;
        const auto rows = loadJ60PatchRows(loadError);
        if (rows.empty())
        {
            expect(false, "no se pudo cargar el banco: " + loadError);
            return;
        }

        expectEquals((int)rows.size(), 56, "el banco trae 56 patches");

        const auto baseline     = j60PatchBaselineFile();
        const bool haveBaseline = baseline.existsAsFile();
        logMessage(haveBaseline ? "Linea base: " + baseline.getFullPathName()
                                : "Sin linea base (se imprime J60PATCH,... para crearla)");

        const juce::String text = haveBaseline ? baseline.loadFileAsString() : juce::String();

        const int numSamples = (int)(RenderRig::kSampleRate * RenderRig::kPatchSecond);
        int checked          = 0;
        int silent           = 0;
        int clipped          = 0;

        juce::StringArray distinctPrints;

        for (const auto& row : rows)
        {
            const int number        = row[cNumber].getIntValue();
            const juce::String name = row[cName].trim();

            RenderRig rig;
            rig.setModel(1);
            applyJ60Patch(rig.params, row);

            // AUTO/MAN es un argumento del motor, no un campo de SynthParams.
            const bool lfoManual = row[cLfoTrigger].trim().toUpperCase() == "M";

            rig.engine.noteOn(1, 60, 0.8f);

            std::vector<float> audio;
            rig.render(audio, numSamples, lfoManual);

            const Fingerprint f    = measure(audio, RenderRig::kPatchSecond);
            const juce::String key = juce::String(number) + "," + name;

            logMessage("J60PATCH," + key + "," + juce::String(f.rms, 8) + "," + juce::String(f.peak, 8) + "," + juce::String(f.zcr, 3) + "," + juce::String(f.centroid, 3));

            if (!(std::isfinite(f.rms) && f.rms > 0.0)) ++silent;
            if (!(f.peak < 1.2)) ++clipped;

            expect(std::isfinite(f.rms) && f.rms > 0.0, key + ": RMS finito y audible");
            expect(f.peak < 1.2, key + ": sin desbordar (pico < 1.2 con -12 dB)");
            expect(std::isfinite(f.centroid) && f.centroid > 0.0, key + ": centroide valido");

            // Sin el numero: la huella tiene que ser distinta por si misma.
            distinctPrints.add(juce::String(f.zcr, 2) + "/" + juce::String(f.centroid, 2));

            if (haveBaseline)
            {
                const double expRms  = csvCell(text, juce::String(number), 1, 2);
                const double expPeak = csvCell(text, juce::String(number), 1, 3);
                const double expZcr  = csvCell(text, juce::String(number), 1, 4);
                const double expCen  = csvCell(text, juce::String(number), 1, 5);

                if (expRms <= 0.0)
                {
                    expect(false, key + ": falta en la linea base");
                    continue;
                }

                expectWithinAbsoluteError(f.rms, expRms, expRms * 0.005,
                                          key + ": RMS estable al 0,5 %");
                expectWithinAbsoluteError(f.peak, expPeak,
                                          juce::jmax(0.001, expPeak * 0.01),
                                          key + ": pico estable al 1 %");
                expectWithinAbsoluteError(f.zcr, expZcr,
                                          juce::jmax(1.0, expZcr * 0.02),
                                          key + ": cruces por cero estables al 2 %");
                expectWithinAbsoluteError(f.centroid, expCen,
                                          juce::jmax(1.0, expCen * 0.02),
                                          key + ": centroide estable al 2 %");
                ++checked;
            }
        }

        // Un mapeo roto (p. ej. leer siempre la misma columna) dejaria huellas
        // repetidas: se exige que casi todos los patches suenen distintos.
        juce::StringArray unique;
        for (const auto& d : distinctPrints)
            if (!unique.contains(d)) unique.add(d);

        logMessage("Huellas distintas: " + juce::String(unique.size()) + "/" + juce::String(rows.size()));
        expect(unique.size() >= 45, "al menos 45 de 56 patches suenan distintos");
        expectEquals(silent, 0, "ningun patch mudo");
        expectEquals(clipped, 0, "ningun patch desborda");

        logMessage(haveBaseline
                       ? "Comparados " + juce::String(checked) + " patches contra la linea base"
                       : "Linea base ausente: no se compara, solo se emite la huella");
    }
};

static Juno60PatchBenchTests juno60PatchBenchTestsInstance;
