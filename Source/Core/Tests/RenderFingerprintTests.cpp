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
 * Para que sirve: cualquier fase del Sprint 18 (PWM, sub del Juno-6, LFO,
 * profundidad del vibrato, presets...) tiene que mover SOLO las filas que le
 * tocan. Sin esta red, "suena igual" se decide de oido.
 *
 * Como se regenera la linea base (solo cuando el cambio es el buscado):
 *   1) ejecutar JunoUnitTests desde la raiz del proyecto;
 *   2) copiar las lineas que empiezan por "BASELINE," a
 *      Tests/baseline/render_baseline.csv;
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
    static constexpr int kBlock         = 512;
    static constexpr double kSampleRate = 48000.0;
    static constexpr double kSeconds    = 1.5;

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

    void render(std::vector<float>& out, int numSamples)
    {
        juce::AudioBuffer<float> buffer(2, kBlock);
        out.clear();
        out.reserve((size_t)numSamples);

        int remaining = numSamples;
        while (remaining > 0)
        {
            const int n = juce::jmin(kBlock, remaining);
            buffer.clear();
            engine.process(params, buffer, n, false);

            for (int i = 0; i < n; ++i)
                out.push_back(0.5f * (buffer.getSample(0, i) + buffer.getSample(1, i)));

            remaining -= n;
        }
    }
};

Fingerprint measure(const std::vector<float>& x)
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

    f.zcr      = (double)zc / RenderRig::kSeconds;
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

const Scenario kScenarios[] = {
    {"init", nullptr},
    {"pwm_man", &setupPwmMan},
    {"pwm_env", &setupPwmEnv},
    {"lfo", &setupLfo},
    {"hpf2", &setupHpf2},
    {"chorusI", &setupChorusI},
};

constexpr int kNumScenarios = (int)(sizeof(kScenarios) / sizeof(kScenarios[0]));

juce::File baselineFile()
{
    return juce::File::getCurrentWorkingDirectory()
        .getChildFile("Tests")
        .getChildFile("baseline")
        .getChildFile("render_baseline.csv");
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
            // El coro tiene que distinguirse del init en los tres modelos. Que los
            // defaults no diverjan ("Juno chorus defaults") no impide que una
            // regresion deje el coro anulado: entonces la huella no se moveria y
            // la linea base tampoco, que es justo lo que paso con chorusI.
            Fingerprint fpInit, fpChorus;
            bool haveInit = false, haveChorus = false;

            for (int s = 0; s < kNumScenarios; ++s)
            {
                RenderRig rig;
                rig.setModel(model);
                if (kScenarios[s].setup != nullptr)
                    kScenarios[s].setup(rig.params);

                rig.engine.noteOn(1, 60, 0.8f);

                std::vector<float> audio;
                rig.render(audio, numSamples);

                const Fingerprint f = measure(audio);

                const juce::String scenarioName = kScenarios[s].name;
                if (scenarioName == "init")
                {
                    fpInit   = f;
                    haveInit = true;
                }
                else if (scenarioName == "chorusI")
                {
                    fpChorus   = f;
                    haveChorus = true;
                }

                const juce::String key = juce::String(model) + "," + kScenarios[s].name;
                logMessage("BASELINE," + key + "," + juce::String(f.rms, 8) + "," + juce::String(f.rmsThird[0], 8) + "," + juce::String(f.rmsThird[1], 8) + "," + juce::String(f.rmsThird[2], 8) + "," + juce::String(f.peak, 8) + "," + juce::String(f.impulse, 8) + "," + juce::String(f.zcr, 3) + "," + juce::String(f.centroid, 3));

                // Invariantes que deben cumplirse siempre, con o sin linea base.
                expect(std::isfinite(f.rms) && f.rms > 0.0, key + ": RMS finito y audible");
                expect(f.peak < 1.2, key + ": regimen sin desbordar (pico < 1.2 con -12 dB)");
                expect(std::isfinite(f.centroid) && f.centroid > 0.0, key + ": centroide valido");

                if (!haveBaseline) continue;

                const double expRms  = readColumn(text, key, 2);
                const double expPeak = readColumn(text, key, 6);
                const double expImp  = readColumn(text, key, 7);
                const double expZcr  = readColumn(text, key, 8);
                const double expCen  = readColumn(text, key, 9);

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
            }

            expect(haveInit && haveChorus,
                   juce::String(model) + ": el banco trae init y chorusI");

            if (haveInit && haveChorus)
            {
                const double relZcr = (fpInit.zcr > 0.0)
                                          ? std::abs(fpChorus.zcr - fpInit.zcr) / fpInit.zcr
                                          : 0.0;
                const double relCen = (fpInit.centroid > 0.0)
                                          ? std::abs(fpChorus.centroid - fpInit.centroid) / fpInit.centroid
                                          : 0.0;

                // Umbral 1 %: con el coro vivo el banco da 2,2-7 % en cruces o
                // centroide; con el coro anulado da 0,0 % en los dos. No se pide
                // que el coro sea el correcto (de eso va la linea base), solo que
                // haga algo.
                expect(juce::jmax(relZcr, relCen) > 0.01,
                       juce::String(model) + ",chorusI: el coro cambia el timbre respecto a init (zcr " + juce::String((relZcr * 100.0), 2) + " %, centroide " + juce::String((relCen * 100.0), 2) + " %)");
            }
        }

        ctestLog(haveBaseline, checked);
    }

private:
    /** Columna `col` de la fila cuya clave es `key` dentro del CSV. */
    static double readColumn(const juce::String& text, const juce::String& key, int col)
    {
        juce::StringArray lines;
        lines.addLines(text);

        for (auto& line : lines)
        {
            juce::StringArray cells;
            cells.addTokens(line.trim(), ",", "");
            // Acepta tanto la linea cruda del log ("BASELINE,modelo,...")
            // como la fila ya recortada en el CSV ("modelo,...").
            const int off = (cells.size() > 0 && cells[0].trim() == "BASELINE") ? 1 : 0;
            if (cells.size() <= col + off || cells.size() < off + 2) continue;
            if ((cells[off].trim() + "," + cells[off + 1].trim()) != key) continue;
            return cells[col + off].getDoubleValue();
        }
        return 0.0;
    }

    void ctestLog(bool haveBaseline, int checked)
    {
        logMessage(haveBaseline
                       ? "Comparadas " + juce::String(checked) + " filas contra la linea base"
                       : "Linea base ausente: no se compara, solo se emite la huella");
    }
};

static RenderFingerprintTests renderFingerprintTestsInstance;
