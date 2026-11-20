#pragma once

/**
 * Rig de render compartido por los bancos de huellas y la matriz de
 * sensibilidad del J6.
 *
 * Vivio dentro de `RenderFingerprintTests.cpp` hasta que la matriz de
 * sensibilidad (roadmap.md 18.21) necesito el mismo motor, la misma huella y
 * las mismas sondas. La extraccion es literal: mismos tipos, mismo orden de
 * operaciones y mismas constantes, asi que las lineas base de render no
 * cambian. Lo nuevo es `goertzelMagnitude`/`bandEnergy`, que factorizan el
 * bucle que ya usaba `spectralCentroid` y anaden una sonda por banda para el
 * sub, y `lowBandRms`, un polo a 110 Hz para la energia grave.
 *
 * El rig no carga `CalibrationSettings`: inyecta `SynthParams` directamente,
 * igual que el plugin antes de aplicar la calibracion. La nota, la velocidad y
 * el nivel son los del contrato de `baseline_manifest.json`.
 */

#include "../JunoEngine.h"
#include "../SynthParams.h"

#include <JuceHeader.h>

#include <cmath>
#include <functional>
#include <vector>

struct Fingerprint
{
    double rms         = 0.0;
    double rmsThird[3] = {0.0, 0.0, 0.0};
    double peak        = 0.0; // pico en regimen (despues del arranque)
    // Subida relativa del ataque, sin la aguja DC del note-on: cociente entre
    // el RMS de 70-80 ms y el de 10-20 ms. Un ataque lento sigue subiendo ahi
    // y da ~4; uno corto ya llego al pico mucho antes y da ~1,3. Al ser cociente
    // de dos RMS no depende del nivel del patch.
    double impulse = 0.0;
    // RMS de la ventana de ataque (10-40 ms): la medida que si separa ataque
    // corto de largo. No esta en ninguna linea base; la afirma el caso
    // Juno6AttackRegression con dos renders identicos salvo `attack`.
    double attackRms = 0.0;
    double zcr       = 0.0;
    double centroid  = 0.0;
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
    static constexpr int kNote           = 60;
    static constexpr float kVelocity     = 0.8f;
    static constexpr float kMasterVolume = 0.25f; // -12 dB, ver el ctor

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
        params.masterVolume = kMasterVolume;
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

    /** `pulse` es el pulsador del 106; `mode` es el AUTO/MAN sostenido del 6/60. */
    void render(std::vector<float>& out, int numSamples, bool pulse = false,
                abd::synth::LfoTriggerMode mode = abd::synth::LfoTriggerMode::kAuto)
    {
        juce::AudioBuffer<float> buffer(2, kBlock);
        out.clear();
        out.reserve((size_t)numSamples);

        int remaining = numSamples;
        while (remaining > 0)
        {
            const int n = juce::jmin(kBlock, remaining);
            buffer.clear();
            engine.process(params, buffer, n, pulse, mode);

            for (int i = 0; i < n; ++i)
                out.push_back(0.5f * (buffer.getSample(0, i) + buffer.getSample(1, i)));

            remaining -= n;
        }
    }
};

/** Energia Goertzel de `freqHz` en `x[start, start+count)`. Misma cuenta que
 *  usaba el centroide; devuelve 0 cuando la magnitud no es positiva. */
inline double goertzelMagnitude(const std::vector<float>& x, int start, int count, double freqHz)
{
    if (count <= 0)
        return 0.0;

    const double w     = 2.0 * juce::MathConstants<double>::pi * freqHz / RenderRig::kSampleRate;
    const double coeff = 2.0 * std::cos(w);
    double q1 = 0.0, q2 = 0.0;
    const int end = juce::jmin((int)x.size(), start + count);

    for (int i = start; i < end; ++i)
    {
        const double s  = (double)x[(size_t)i];
        const double q0 = coeff * q1 - q2 + s;
        q2              = q1;
        q1              = q0;
    }

    const double mag = q1 * q1 + q2 * q2 - coeff * q1 * q2;
    return mag > 0.0 ? mag : 0.0;
}

/** Energia de una banda en toda la tirada: la sonda del sub de la matriz. */
inline double bandEnergy(const std::vector<float>& x, double freqHz)
{
    return goertzelMagnitude(x, 0, (int)x.size(), freqHz);
}

/** RMS de una bajada de un polo a `cutoffHz`: energia grave agregada, no una
 *  sola bin. La usa la matriz del 6 para comparar el sub encendido y apagado. */
inline double lowBandRms(const std::vector<float>& x, double cutoffHz)
{
    if (x.empty())
        return 0.0;

    const double alpha = 1.0 - std::exp(-2.0 * juce::MathConstants<double>::pi * cutoffHz / RenderRig::kSampleRate);
    double y           = 0.0;
    double acc         = 0.0;

    for (const float sample : x)
    {
        y += alpha * ((double)sample - y);
        acc += y * y;
    }

    return std::sqrt(acc / (double)x.size());
}

inline double spectralCentroid(const std::vector<float>& x, int start, int count)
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
        const double mag = goertzelMagnitude(x, start, end - start, kProbe[p]);

        if (mag > 0.0)
        {
            energy += mag;
            wsum += mag * kProbe[p];
        }
    }

    return energy > 0.0 ? wsum / energy : 0.0;
}

/** `seconds` es la duracion real de `x`: el zcr se normaliza por tiempo.
 *  `includeThirds` pide el detalle por tercios (RMS y centroide), que solo leen
 *  la invariante de escenarios y la deriva; sin el flag los tercios quedan a
 *  cero, y los bancos de patches se ahorran los tres centroides por fila. */
inline Fingerprint measure(const std::vector<float>& x, double seconds, bool includeThirds = false)
{
    Fingerprint f;
    if (x.empty()) return f;

    const int n   = (int)x.size();
    double accAll = 0.0;
    int zc        = 0;
    // Ventanas del rig, todas en segundos y en un solo sitio. El escalon DC del
    // note-on (F7) ocupa los primeros milisegundos y se suma DESPUES del volumen
    // maestro, asi que `peak` arranca pasado su tramo y las dos medidas del
    // ataque viven dentro de los primeros 80 ms.
    static constexpr double kDcEnd           = 0.100; // fin del arranque (F7)
    static constexpr double kAttackLeadin    = 0.010; // 10-40 ms: nivel de ataque
    static constexpr double kAttackWinLength = 0.030;
    static constexpr double kRiseEarlyFrom   = 0.010; // 10-20 ms: nivel de partida
    static constexpr double kRiseEarlyTo     = 0.020;
    static constexpr double kRiseLateFrom    = 0.070; // 70-80 ms: nivel alcanzado
    static constexpr double kRiseLateTo      = 0.080;
    const int dcEnd                          = (int)(kDcEnd * RenderRig::kSampleRate);

    for (int i = 0; i < n; ++i)
    {
        const double s = (double)x[(size_t)i];
        accAll += s * s;
        // El escalon DC no entra en `peak`: arranca pasado su tramo.
        if (i >= dcEnd)
            f.peak = juce::jmax(f.peak, std::abs(s));
        if (i > 0 && ((x[(size_t)i - 1] < 0.0f) != (x[(size_t)i] < 0.0f)))
            ++zc;
    }

    // Unica implementacion de "RMS de un tramo": una pasada, y con `removeDc`
    // quita la media del tramo, que es donde vive la cola del escalon DC (F7).
    // Sin eso `impulse` dependia de cuanto DC quedaba a cada altura y dejaba de
    // crecer con el ataque.
    const auto windowRms = [&x, n](double fromSec, double toSec, bool removeDc) {
        const int from = (int)(fromSec * RenderRig::kSampleRate);
        const int to   = juce::jmin(n, (int)(toSec * RenderRig::kSampleRate));
        if (to <= from)
            return 0.0;

        double sum = 0.0, sumSq = 0.0;
        for (int i = from; i < to; ++i)
        {
            const double s = (double)x[(size_t)i];
            sum += s;
            sumSq += s * s;
        }

        const double count = (double)(to - from);
        double variance    = sumSq / count;
        if (removeDc)
        {
            const double mean = sum / count;
            variance          = juce::jmax(0.0, variance - mean * mean);
        }

        return std::sqrt(variance);
    };

    // Nivel de ataque: el ataque corto ya esta arriba a los 10-40 ms y el largo
    // no. Lleva el volumen del patch, por eso no sirve para separar ataques.
    f.attackRms = windowRms(kAttackLeadin, kAttackLeadin + kAttackWinLength, false);

    // `impulse`: subida relativa dentro de la region de ataque, 70-80 ms contra
    // 10-20 ms. Al ser cociente de dos RMS no depende del nivel del patch y
    // nunca es negativo. Mas alla de 100 ms no hay subida que medir: `attack` es
    // la posicion del mando y con 0,45 tau es ~88 ms, o sea que a los 100 ms ya
    // esta al ~68 %.
    const double riseEarly = windowRms(kRiseEarlyFrom, kRiseEarlyTo, true);
    const double riseLate  = windowRms(kRiseLateFrom, kRiseLateTo, true);
    f.impulse              = (riseEarly > 0.0 && riseLate > 0.0) ? riseLate / riseEarly : 0.0;

    f.rms = std::sqrt(accAll / (double)n);

    // Tercios contiguos; el ultimo absorbe el resto porque n no es multiplo de 3.
    // `from`/`count` son el unico corte: lo usan el RMS y el centroide.
    if (includeThirds)
    {
        const int third = n / 3;

        for (int t = 0; t < 3; ++t)
        {
            const int from  = t * third;
            const int count = (t < 2) ? third : n - 2 * third;
            double acc      = 0.0;

            for (int i = from; i < from + count; ++i)
                acc += (double)x[(size_t)i] * (double)x[(size_t)i];

            f.rmsThird[t]      = std::sqrt(acc / (double)juce::jmax(1, count));
            f.centroidThird[t] = spectralCentroid(x, from, count);
        }
    }

    f.zcr      = (double)zc / juce::jmax(1.0e-9, seconds);
    f.centroid = spectralCentroid(x, 0, n);

    return f;
}

// Techo de pico de los invariantes (rig a -12 dB): se exige con y sin linea
// base, asi que no es una tolerancia y no puede relajarse con el tiempo.
inline constexpr double kPeakCeiling = 1.2;

/** Invariantes de cualquier huella: audible, sin desbordar y con centroide
    valido. Los comparten el banco de escenarios, los de patches y la matriz de
    sensibilidad; el texto del pico cambia entre baterias, asi que se pasa
    entero y los mensajes quedan como estaban. */
inline void expectSaneFingerprint(juce::UnitTest& unitTest, const juce::String& key,
                                  const Fingerprint& f, const juce::String& peakText)
{
    unitTest.expect(std::isfinite(f.rms) && f.rms > 0.0, key + ": RMS finito y audible");
    unitTest.expect(f.peak < kPeakCeiling, key + ": " + peakText);
    unitTest.expect(std::isfinite(f.centroid) && f.centroid > 0.0, key + ": centroide valido");
}

/** Un render del rig: `setup` nulo es el init, y el banco fija ventana y
 *  tercios (el de patches no los mide). */
inline Fingerprint renderFingerprint(int model, const std::function<void(SynthParams&)>& setup,
                                     double seconds, bool includeThirds)
{
    RenderRig rig;
    rig.setModel(model);
    if (setup)
        setup(rig.params);

    rig.engine.noteOn(1, RenderRig::kNote, RenderRig::kVelocity);

    std::vector<float> audio;
    rig.render(audio, (int)(RenderRig::kSampleRate * seconds));
    return measure(audio, seconds, includeThirds);
}
