#define JUCE_UNIT_TESTS 1
#include <JuceHeader.h>
#include <cmath>
#include <cstdlib>
#include <random>
#include <vector>

#include "../CalibrationSettings.h"
#include "../JunoConstants.h"
#include "../Synth/ChorusBBD.h"
#include "../SynthParams.h"

namespace
{
/** Punto comun de los tests del coro: brazo seco a cero (se mide solo el coro,
    sin la suma de IC6), sin siseo ni ripple y con el LFO en fase conocida tras
    `reset()`. Solo cambian la saturacion y el corte del filtro. */
void prepareChorusForMeasurement(ChorusBBD& chorus, float sat, float cutoff)
{
    chorus.prepare(44100.0, 512);
    chorus.setCalibrationParams(JunoConstants::kChorusDelayMs, JunoConstants::kChorusDelayMs,
                                0.0f, 1.0f, 1.5f, sat, cutoff,
                                JunoConstants::kChorusBothRateHz);
    chorus.setMix(1.0f);
    chorus.setDepth(1.0f);
    chorus.setHissLevel(-96.0f);
    chorus.setNoiseWear(0.0f);
}
} // namespace

class ChorusBBDTests : public juce::UnitTest
{
public:
    ChorusBBDTests()
        : juce::UnitTest("ChorusBBD Tests", "JunoDSP") {}

    void runTest() override
    {
        // Use a dynamic signal (rising saw) so that different L/R delays
        // produce different output samples — constant/DC input makes
        // Hermite interpolation return the same value regardless of delay.
        auto makeDynamicSignal = [](juce::AudioBuffer<float>& buf) {
            for (int i = 0; i < buf.getNumSamples(); ++i)
                buf.setSample(0, i, std::sin(2.0f * juce::MathConstants<float>::pi * 440.0f * i / 44100.0f));
            // Copy to R so we start with identical channels
            for (int i = 0; i < buf.getNumSamples(); ++i)
                buf.setSample(1, i, buf.getSample(0, i));
        };

        beginTest("BBDLine cubre el peor coro valido (chorusDelayII + chorusModDepth)");
        {
            // Contrato sacado de los rangos de CalibrationSettings, no de la
            // constante del propio BBDLine: si alguien ensancha el rango de
            // calibracion sin tocar el buffer, esto falla.
            //   chorusDelayII  max 20,0 ms
            //   chorusModDepth max  5,0 ms -> swing = 2,13 * (5,0 / 1,5) = 7,1 ms
            //   trim de reloj del 1,5 % en ChorusBBD::process()
            constexpr float kCenterMaxMs = 20.0f;
            constexpr float kSwingMaxMs  = 2.13f * (5.0f / 1.5f);
            constexpr float kClockTrim   = 1.015f;
            const float worstMs          = (kCenterMaxMs + kSwingMaxMs) * kClockTrim;

            std::printf("  chorusBBD: peor retardo valido = %.2f ms\n", worstMs);

            for (double sr : {44100.0, 48000.0, 96000.0})
            {
                BBDLine line;
                line.Init((float)sr, 9661.0f);

                const float worstSamples = worstMs * 0.001f * (float)sr;
                expect((float)line.mBuf.size() > worstSamples + 4.0f,
                       "a " + juce::String(sr) + " Hz el buffer de " + juce::String((int)line.mBuf.size()) + " muestras no cubre las " + juce::String(worstSamples) + " del peor caso");
            }
        }

        beginTest("BBDLine recorta un retardo mayor que el buffer en vez de aliasar");
        {
            BBDLine line;
            line.Init(44100.0f, 9661.0f);
            line.Clear();

            // Patron variado: si el retardo aliasa a otra zona, el valor cambia.
            for (size_t i = 0; i < line.mBuf.size(); ++i)
                line.mBuf[i] = (float)((i * 37u) % 101u);

            line.mWPos = 500;

            const float maxDelay = (float)(line.mMask - 2);
            const float atMax    = line.ReadHermite(maxDelay);
            const float beyond   = line.ReadHermite(maxDelay + 5000.0f);

            expect(std::isfinite(atMax), "ReadHermite debe devolver un valor finito");
            expectWithinAbsoluteError(beyond, atMax, 1.0e-6f,
                                      "un retardo de maxDelay+5000 debe recortarse a maxDelay, no dar la vuelta");
        }

        beginTest("Stereo Phase Relationship");
        {
            ChorusBBD chorus;
            chorus.prepare(44100.0, 512);
            chorus.setMode(ChorusBBD::Mode::ChorusI);
            chorus.setMix(1.0f);

            juce::AudioBuffer<float> buffer(2, 2048);
            buffer.clear();
            makeDynamicSignal(buffer);

            chorus.process(buffer);

            // In Chorus I, L/R should be different (antiphase LFO produces
            // different delay modulation on each channel)
            bool anyDifference = false;
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                if (std::abs(buffer.getSample(0, i) - buffer.getSample(1, i)) > 1e-4f)
                {
                    anyDifference = true;
                    break;
                }
            }
            expect(anyDifference, "Chorus I should produce stereo difference via antiphase LFO");
        }

        beginTest("Saturation & Filtering");
        {
            // La saturacion del BBD se comprueba como compresion: al multiplicar
            // la entrada por 10 la salida debe crecer mucho menos que 10 veces.
            auto peakFor = [](float amplitude) {
                ChorusBBD chorus;
                chorus.prepare(44100.0, 512);
                chorus.setMode(ChorusBBD::Mode::ChorusI);
                chorus.setMix(1.0f);
                // El sumador IC6 siempre suma algo de seco: se anula para medir el BBD.
                chorus.setCalibrationParams(3.2f, 3.3f, /*dry*/ 0.0f, /*wet*/ 1.257f,
                                            1.5f, 1.2f, 9661.0f, JunoConstants::kChorusBothRateHz);

                juce::AudioBuffer<float> buffer(1, 2048);
                for (int i = 0; i < buffer.getNumSamples(); ++i)
                    buffer.setSample(0, i, amplitude);

                chorus.process(buffer);

                float peak = 0.0f;
                for (int i = 200; i < buffer.getNumSamples(); ++i) // skip first samples (delay line filling)
                    peak = std::max(peak, std::abs(buffer.getSample(0, i)));
                return peak;
            };

            const float p10  = peakFor(10.0f);
            const float p100 = peakFor(100.0f);

            expect(p10 > 0.1f, "Chorus should still produce output (not silent)");
            expect(p100 > p10, "A hotter input must still be louder");
            expect(p100 < p10 * 4.0f, "BBD should compress hot signals (x10 input must not be x10 out)");
        }

        beginTest("Mix 0 anula el coro: la salida es la entrada intacta");
        {
            ChorusBBD chorus;
            chorus.prepare(44100.0, 512);
            chorus.setMode(ChorusBBD::Mode::ChorusI);
            chorus.setMix(0.0f);

            juce::AudioBuffer<float> buffer(1, 1024);
            for (int i = 0; i < 1024; ++i)
                buffer.setSample(0, i, std::sin(2.0f * juce::MathConstants<float>::pi * 440.0f * i / 44100.0f));

            juce::AudioBuffer<float> reference(1, 1024);
            reference.copyFrom(0, 0, buffer, 0, 0, 1024);

            chorus.process(buffer);

            float maxDiff = 0.0f;
            for (int i = 0; i < 1024; ++i)
                maxDiff = std::max(maxDiff, std::abs(buffer.getSample(0, i) - reference.getSample(0, i)));

            expect(maxDiff < 1e-6f,
                   "con Mix 0 el IC6 solo suma seco: maxDiff=" + juce::String(maxDiff));
        }

        beginTest("La linea BBD satura por si sola (sin sumador de seco)");
        {
            // Aqui no hay IC6: se mide el tanh de la linea MN3009, que es donde
            // vive la saturacion. 10x de entrada no puede dar 10x de salida.
            auto rmsFor = [](float amplitude) {
                BBDLine line;
                line.Init(44100.f, 9661.f);
                line.mSatDrive       = 0.12f;
                line.mSatDriveSmooth = 0.12f;

                const float delaySamples = 3.2f * 0.001f * 44100.f;
                double acc               = 0.0;
                int n                    = 0;

                for (int i = 0; i < 4096; ++i)
                {
                    const float in  = amplitude * std::sin(2.0f * juce::MathConstants<float>::pi * 440.0f * i / 44100.0f);
                    const float out = line.Process(in, delaySamples);

                    if (i > 1024)
                    {
                        acc += (double)out * out;
                        ++n;
                    }
                }

                return (float)std::sqrt(acc / std::max(1, n));
            };

            const float r10  = rmsFor(10.0f);
            const float r100 = rmsFor(100.0f);

            expect(r10 > 1e-4f, "la linea BBD debe dar salida, rms=" + juce::String(r10));
            expect(r100 > r10, "mas entrada sigue dando mas salida");
            expect(r100 < r10 * 3.0f,
                   "tanh de la linea: 10x entrada no debe dar 10x salida (r10=" + juce::String(r10) + ", r100=" + juce::String(r100) + ")");
        }
        beginTest("El sumador IC6 es fiel: seco 0.863 + humedo 1.257, no crossfade");
        {
            // En el Juno el coro es una SUMA de brazos (IC6), no un crossfade:
            // con Mix 1.0 el seco sigue presente con su ganancia de hardware.
            auto dcOut = [](float dryGain, float wetGain) {
                ChorusBBD chorus;
                chorus.prepare(44100.0, 512);
                chorus.setMode(ChorusBBD::Mode::ChorusI);
                chorus.setMix(1.0f);
                chorus.setCalibrationParams(3.2f, 3.3f, dryGain, wetGain,
                                            1.5f, 1.2f, 9661.0f, JunoConstants::kChorusBothRateHz);

                juce::AudioBuffer<float> buffer(1, 8192);
                buffer.clear();
                // El brazo seco es instantaneo (no tiene estado): para leerlo hay
                // que mantener la DC durante toda la ventana.
                for (int i = 0; i < buffer.getNumSamples(); ++i)
                    buffer.setSample(0, i, 0.02f); // DC suave, lejos del tanh

                chorus.process(buffer);
                return buffer.getSample(0, 8000);
            };

            const float dryOnly     = dcOut(0.863f, 0.0f);
            const float dryPlus     = dcOut(0.863f, 1.257f);
            const float expectedDry = 0.863f * 0.02f;

            expect(std::abs(dryOnly - expectedDry) < expectedDry * 0.25f,
                   "el brazo seco debe valer calGainDry (esperado=" + juce::String(expectedDry) + ", medido=" + juce::String(dryOnly) + ")");
            expect(std::abs(dryPlus - dryOnly) > expectedDry * 0.1f,
                   "el brazo humedo debe sumarse al seco (dry=" + juce::String(dryOnly) + ", dry+wet=" + juce::String(dryPlus) + ")");
            expect(dryPlus > expectedDry,
                   "Mix 1.0 conserva el seco: es la suma de hardware (out=" + juce::String(dryPlus) + ")");
        }
    }
};

static ChorusBBDTests chorusBBDTestsInstance;

/**
 * Contrato de los defaults del coro.
 *
 * Los tres sitios que consumen `JunoConstants` (SynthParams, CalibrationSettings
 * y ChorusBBD) tienen que arrancar con el MISMO numero. Antes cada uno llevaba
 * su copia y el test de paridad comparaba contra literales ya viejos (0,513 /
 * 0,78 / 7,7), asi que pasaba mientras los tres se separaban del constante.
 * Aqui la referencia es siempre `JunoConstants`, y ademas se comprueba que los
 * tres modos siguen comportandose como dice el motor.
 */
class JunoChorusContractTests : public juce::UnitTest
{
public:
    JunoChorusContractTests()
        : juce::UnitTest("Juno chorus contract", "JunoDSP") {}

    static juce::AudioBuffer<float> makeSine(int numSamples)
    {
        juce::AudioBuffer<float> b(2, numSamples);
        for (int i = 0; i < numSamples; ++i)
        {
            const float v = std::sin(2.0f * juce::MathConstants<float>::pi * 440.0f * (float)i / 44100.0f);
            b.setSample(0, i, v);
            b.setSample(1, i, v);
        }
        return b;
    }

    static float maxDiff(const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
    {
        float d = 0.0f;
        for (int i = 0; i < a.getNumSamples(); ++i)
            d = juce::jmax(d, std::abs(a.getSample(0, i) - b.getSample(0, i)));
        return d;
    }

    void runTest() override
    {
        beginTest("JunoConstants llega a SynthParams");
        {
            const SynthParams p{};
            expectWithinAbsoluteError(p.chorusDelayI, JunoConstants::kChorusDelayMs, 1.0e-6f, "chorusDelayI");
            expectWithinAbsoluteError(p.chorusDelayII, JunoConstants::kChorusDelayMs, 1.0e-6f, "chorusDelayII");
            expectWithinAbsoluteError(p.chorusLfoRate, JunoConstants::kChorusRateIHz, 1.0e-6f, "chorusLfoRate");
            expectWithinAbsoluteError(p.chorusLfoRateII, JunoConstants::kChorusRateIIHz, 1.0e-6f, "chorusLfoRateII");
            expectWithinAbsoluteError(p.chorusBothRate, JunoConstants::kChorusBothRateHz, 1.0e-6f, "chorusBothRate");
        }

        beginTest("JunoConstants llega a CalibrationSettings en los tres modelos");
        {
            CalibrationSettings cal(false, false); // sin leer ni escribir el JSON del usuario

            const struct
            {
                const char* id;
                float value;
            } rows[] = {
                {"chorusDelayI", JunoConstants::kChorusDelayMs},
                {"chorusDelayII", JunoConstants::kChorusDelayMs},
                {"chorusLfoRate", JunoConstants::kChorusRateIHz},
                {"chorusLfoRateII", JunoConstants::kChorusRateIIHz},
                {"chorusBothRate", JunoConstants::kChorusBothRateHz}};

            for (const auto& row : rows)
            {
                for (int model = 0; model < 3; ++model)
                    expectWithinAbsoluteError(cal.getValueForModel(row.id, model), row.value, 1.0e-6f,
                                              juce::String(row.id) + " en el modelo " + juce::String(model));
            }
        }

        beginTest("JunoConstants llega a ChorusBBD y los tres modos se comportan");
        {
            ChorusBBD chorus;
            const auto snapshot = chorus.getSnapshot();
            expectWithinAbsoluteError(snapshot.delayI, JunoConstants::kChorusDelayMs, 1.0e-6f, "delay I por defecto");
            expectWithinAbsoluteError(snapshot.delayII, JunoConstants::kChorusDelayMs, 1.0e-6f, "delay II por defecto");
            expectWithinAbsoluteError(snapshot.rate, JunoConstants::kChorusRateIHz, 1.0e-6f, "tasa I por defecto");
            expectWithinAbsoluteError(snapshot.bothRate, JunoConstants::kChorusBothRateHz, 1.0e-6f, "tasa I+II por defecto");

            prepareChorusForMeasurement(chorus, 1.2f, 9661.0f);

            const auto dry = makeSine(4096);

            auto render = [&](ChorusBBD::Mode m) {
                juce::AudioBuffer<float> b = dry;
                chorus.setMode(m);
                chorus.reset(); // misma fase de LFO y lineas vacias en cada modo
                chorus.process(b);
                return b;
            };

            juce::AudioBuffer<float> bypass = dry;
            chorus.setMode(ChorusBBD::Mode::Off);
            chorus.process(bypass);
            expectWithinAbsoluteError(maxDiff(bypass, dry), 0.0f, 1.0e-9f,
                                      "Off devuelve la senal intacta");

            const auto modeI    = render(ChorusBBD::Mode::ChorusI);
            const auto modeII   = render(ChorusBBD::Mode::ChorusII);
            const auto modeBoth = render(ChorusBBD::Mode::ChorusBoth);

            expect(maxDiff(modeI, dry) > 1.0e-4f, "Chorus I debe alterar la senal");
            expect(maxDiff(modeII, dry) > 1.0e-4f, "Chorus II debe alterar la senal");
            expect(maxDiff(modeBoth, dry) > 1.0e-4f, "Chorus I+II debe alterar la senal");

            // El motor los separa por tasa (I = rateI, II = rateII, Both = bothRate)
            // y por profundidad (I 2,13 ms, II 1,71 ms, Both 0,236 ms): si dos modos
            // colapsan, es que uno dejo de leer su constante.
            expect(maxDiff(modeI, modeII) > 1.0e-6f, "Chorus I y II no pueden ser identicos");
            expect(maxDiff(modeI, modeBoth) > 1.0e-4f, "Chorus I e I+II no pueden ser identicos");
            expect(maxDiff(modeII, modeBoth) > 1.0e-4f, "Chorus II e I+II no pueden ser identicos");

            std::printf("  chorusContract: I-II=%.6f I-Both=%.6f II-Both=%.6f\n",
                        maxDiff(modeI, modeII), maxDiff(modeI, modeBoth), maxDiff(modeII, modeBoth));
        }
    }
};

static JunoChorusContractTests junoChorusContractTestsInstance;

/**
 * Medida del coro SIN referencia congelada.
 *
 * No compara contra ningun CSV: estima el retardo central, la frecuencia del
 * LFO, la profundidad, la antifase L/R y la FORMA de la trayectoria (triangulo
 * en I y II, seno en I+II) a partir de la senal renderizada.
 *
 * Metodo: correlacion cruzada entrada/humedo, ventanas de kWindow muestras cada
 * kHop. El pico da el retardo MEDIO de la ventana, a resolucion de una muestra:
 * dentro de esos 2,9 ms el LFO se mueve 0,2 muestras como mucho, asi que a
 * efectos de la medida es el retardo instantaneo. La trayectoria d(t) da el
 * resto (media = centro, semirrecorrido = profundidad, cruces por la media =
 * frecuencia, forma = rectitud y reparto del tiempo). Se usa correlacion y no
 * la forma de onda porque el pico depende de la POSICION y no de la ganancia: el
 * BBD aplica trim de reloj, perdida CTE y filtros, que escalan y deforman pero
 * no mueven el pico. Se toma |correlacion| para no depender de la polaridad del
 * camino humedo, y si el pico cae en un borde de la busqueda (kMinLagMs..kMaxLagMs)
 * la trayectoria se marca recortada y el test falla en vez de medir de menos.
 *
 * Se silencia la saturacion (calSatBoost = 0) para que la linea sea lineal y
 * el pico no se desplace por compresion. La entrada es ruido con semilla fija.
 */
class JunoChorusMeasurementTests : public juce::UnitTest
{
public:
    JunoChorusMeasurementTests()
        : juce::UnitTest("Juno chorus measurement", "JunoDSP") {}

    struct Measurement
    {
        float centreMs  = 0.0f;
        float depthMs   = 0.0f;
        float rateHz    = 0.0f;
        float antiphase = 0.0f; // correlacion dL' vs dR' normalizada
    };

    // Un unico sitio para la rejilla de analisis: si el hop de aqui y el de
    // `runTest` se separan, `hopSeconds` (y con el la tasa) sale mal sin avisar.
    static constexpr int kHop         = 256; // muestras entre ventanas (2,9 ms)
    static constexpr int kWindow      = 128; // muestras por ventana
    static constexpr double kMinLagMs = 0.5; // limites de la busqueda de retardo
    static constexpr double kMaxLagMs = 12.0;

    static std::vector<float> makeNoise(int n, uint32_t seed)
    {
        std::mt19937 rng(seed);
        std::uniform_real_distribution<float> dist(-1.0f, 1.0f);
        std::vector<float> v((size_t)n);
        for (auto& x : v) x = dist(rng);
        return v;
    }

    /** Trayectoria de retardo en muestras, por correlacion cruzada.
        `clipped` sale en true si algun pico toco un borde de la busqueda: la
        trayectoria esta recortada y centro, profundidad y forma no valen. */
    static std::vector<float> delayTrajectory(const std::vector<float>& in,
                                              const std::vector<float>& wet,
                                              double sr, int startSample,
                                              bool& clipped)
    {
        clipped = false;

        const int minLag = (int)std::floor(kMinLagMs * 0.001 * sr);
        const int maxLag = (int)std::ceil(kMaxLagMs * 0.001 * sr);
        const int n      = (int)in.size();

        std::vector<float> traj;
        for (int s = startSample; s + kWindow + maxLag < n; s += kHop)
        {
            int bestLag = minLag;
            float best  = -1.0f;

            for (int lag = minLag; lag <= maxLag; ++lag)
            {
                float acc = 0.0f;
                for (int i = 0; i < kWindow; ++i)
                    acc += in[(size_t)(s + i)] * wet[(size_t)(s + i + lag)];

                // |correlacion|: un camino humedo invertido sigue dando el mismo
                // retardo, que es lo unico que se mide aqui.
                acc = std::abs(acc);
                if (acc > best)
                {
                    best    = acc;
                    bestLag = lag;
                }
            }

            if (bestLag == minLag || bestLag == maxLag)
                clipped = true;

            traj.push_back((float)bestLag);
        }
        return traj;
    }

    static float meanOf(const std::vector<float>& v)
    {
        float s = 0.0f;
        for (float x : v) s += x;
        return v.empty() ? 0.0f : s / (float)v.size();
    }

    /** Frecuencia por cruces ascendentes de la media, con interpolacion lineal.
        Se mide entre el primero y el ultimo cruce (no por conteo/N) para que la
        resolucion no la fije la duracion del buffer. */
    static float rateFromCrossings(const std::vector<float>& traj, float mean, double hopSeconds)
    {
        std::vector<double> times;
        for (size_t i = 1; i < traj.size(); ++i)
        {
            const float a = traj[i - 1] - mean;
            const float b = traj[i] - mean;
            if (a <= 0.0f && b > 0.0f)
            {
                const double frac = (double)(-a) / (double)(b - a);
                times.push_back(((double)i - 1.0 + frac) * hopSeconds);
            }
        }
        if (times.size() < 3) return 0.0f;
        const double span = times.back() - times.front();
        if (span <= 0.0) return 0.0f;
        return (float)((double)(times.size() - 1) / span);
    }

    static float correlation(const std::vector<float>& a, const std::vector<float>& b,
                             float meanA, float meanB)
    {
        const size_t n = std::min(a.size(), b.size());
        double num = 0.0, da2 = 0.0, db2 = 0.0;
        for (size_t i = 0; i < n; ++i)
        {
            const double da = (double)a[i] - meanA;
            const double db = (double)b[i] - meanB;
            num += da * db;
            da2 += da * da;
            db2 += db * db;
        }
        if (da2 <= 0.0 || db2 <= 0.0) return 0.0f;
        return (float)(num / std::sqrt(da2 * db2));
    }

    /** Residuo RMS de ajustar una recta al tramo de subida, normalizado por su
        recorrido. Un LFO triangular sube en linea recta, asi que solo queda la
        cuantizacion de 1 muestra del pico de correlacion (~0,002 con decenas de
        muestras de profundidad); un seno se aplana al llegar a los extremos y
        deja ~0,043. Se mide entre el minimo y el maximo que le sigue dentro de
        un periodo, para no encadenar dos semiperiodos. */
    static float risingResidual(const std::vector<float>& traj, int periodHops)
    {
        if (traj.size() < 8 || periodHops < 4)
            return 1.0f;

        const size_t half = traj.size() / 2;
        size_t lo         = 0;
        for (size_t i = 1; i < half; ++i)
            if (traj[i] < traj[lo]) lo = i;

        const size_t limit = std::min(traj.size() - 1, lo + (size_t)periodHops);
        size_t hi          = lo;
        for (size_t i = lo + 1; i <= limit; ++i)
            if (traj[i] > traj[hi]) hi = i;

        if (hi < lo + 3)
            return 1.0f;

        const double n = (double)(hi - lo + 1);
        double sx = 0.0, sy = 0.0, sxx = 0.0, sxy = 0.0;
        for (size_t i = lo; i <= hi; ++i)
        {
            const double x = (double)(i - lo);
            const double y = (double)traj[i];
            sx += x;
            sy += y;
            sxx += x * x;
            sxy += x * y;
        }

        const double denom = n * sxx - sx * sx;
        if (std::abs(denom) < 1.0e-12)
            return 1.0f;

        const double slope = (n * sxy - sx * sy) / denom;
        const double icept = (sy - slope * sx) / n;

        double err = 0.0;
        for (size_t i = lo; i <= hi; ++i)
        {
            const double d = (double)traj[i] - (icept + slope * (double)(i - lo));
            err += d * d;
        }

        const double span = (double)traj[hi] - (double)traj[lo];
        if (span <= 0.0)
            return 1.0f;

        return (float)(std::sqrt(err / n) / span);
    }

    /** Fraccion del tiempo con la trayectoria a mas de 0,7 de la amplitud del
        centro. Es la firma de la FORMA: un triangulo la recorre a velocidad
        constante y reparte el tiempo por igual (0,30); un seno se frena en los
        extremos y pasa ahi ~0,51 del tiempo. Sirve cuando el residuo de la recta
        queda al nivel de la cuantizacion (I+II, ~20 muestras de recorrido y un
        pico de correlacion cuantizado a 1). */
    static float fractionNearExtremes(const std::vector<float>& traj, float mean, float amp)
    {
        if (traj.empty() || amp <= 0.0f)
            return 0.0f;

        size_t near = 0;
        for (float d : traj)
            if (std::abs(d - mean) > 0.7f * amp)
                ++near;

        return (float)near / (float)traj.size();
    }

    /** Retardo central medido con el LFO quieto (profundidad 0): con el
        retardo fijo, lo unico que lo decide es `calDelayI`/`calDelayII`, que es
        justo lo que se quiere comprobar. Media ventana de correlacion basta, asi
        que el buffer es corto. Devuelve -1 si el pico se recorto.
        Ojo: `setCalibrationParams` guarda el corte pero no reinicializa las lineas
        BBD (eso lo hace `setFilterCutoff`), asi que el filtro real es el que dejo
        `prepare()`; da igual para el retardo, que no depende de el. */
    static float measuredStaticCentreMs(ChorusBBD::Mode mode, float calDelayI, float calDelayII)
    {
        constexpr double kSr   = 44100.0;
        constexpr int kSamples = (int)(kSr * 0.5);
        const int startSample  = (int)(kSr * 0.1); // lineas y filtros ya llenos

        const auto noise = makeNoise(kSamples, 0xC0FFEEu);

        ChorusBBD chorus;
        prepareChorusForMeasurement(chorus, 0.0f, 15000.0f);

        // calModDepth = 0 deja el retardo fijo en el centro de cada modo.
        chorus.setCalibrationParams(calDelayI, calDelayII,
                                    0.0f, 1.0f, /*depth*/ 0.0f, 0.0f, 15000.0f,
                                    JunoConstants::kChorusBothRateHz);
        chorus.setMode(mode);

        juce::AudioBuffer<float> buffer(2, kSamples);
        for (int i = 0; i < kSamples; ++i)
        {
            buffer.setSample(0, i, noise[(size_t)i]);
            buffer.setSample(1, i, noise[(size_t)i]);
        }

        chorus.reset();
        chorus.process(buffer);

        std::vector<float> wet((size_t)kSamples);
        for (int i = 0; i < kSamples; ++i)
            wet[(size_t)i] = buffer.getSample(0, i);

        bool clipped    = false;
        const auto traj = delayTrajectory(noise, wet, kSr, startSample, clipped);
        if (clipped || traj.empty())
            return -1.0f;

        return (float)(meanOf(traj) / kSr * 1000.0);
    }

    void runTest() override
    {
        constexpr double kSampleRate = 44100.0;
        constexpr int kSeconds       = 10;   // 0,514 Hz = 1,95 s/periodo: hacen falta varios
        constexpr double kStartSec   = 0.30; // salta el transitorio de filtros/slew
        const double hopSeconds      = (double)kHop / kSampleRate;
        const int numSamples         = (int)(kSampleRate * kSeconds);
        const int startSample        = (int)(kSampleRate * kStartSec);

        const auto noise = makeNoise(numSamples, 0xC0FFEEu);

        struct ModeCase
        {
            const char* name;
            ChorusBBD::Mode mode;
            float rateHz;
            float expectCentreMs;
            float expectDepthMs;
        };

        const ModeCase cases[] = {
            {"Chorus I", ChorusBBD::Mode::ChorusI, JunoConstants::kChorusRateIHz, JunoConstants::kChorusDelayMs, 2.13f},
            {"Chorus II", ChorusBBD::Mode::ChorusII, JunoConstants::kChorusRateIIHz, JunoConstants::kChorusDelayMs, 1.71f},
            {"Chorus I+II", ChorusBBD::Mode::ChorusBoth, JunoConstants::kChorusBothRateHz, JunoConstants::kChorusDelayMs, 0.236f}};

        for (const auto& c : cases)
        {
            beginTest(juce::String("Medida de ") + c.name);

            ChorusBBD chorus;
            // Saturacion anulada: la linea queda lineal y el pico de correlacion
            // no se desplaza.
            prepareChorusForMeasurement(chorus, 0.0f, 15000.0f);

            juce::AudioBuffer<float> buffer(2, numSamples);
            for (int i = 0; i < numSamples; ++i)
            {
                buffer.setSample(0, i, noise[(size_t)i]);
                buffer.setSample(1, i, noise[(size_t)i]);
            }

            chorus.setMode(c.mode);

            // I y II leen `lfoRate` (setRate). En I+II manda `calBothRate`, que ya
            // dejo puesto prepareChorusForMeasurement: ahi un setRate no hace nada.
            if (c.mode != ChorusBBD::Mode::ChorusBoth)
                chorus.setRate(c.rateHz); // I: kChorusRateIHz, II: kChorusRateIIHz

            chorus.reset();
            chorus.process(buffer);

            std::vector<float> wetL((size_t)numSamples), wetR((size_t)numSamples);
            for (int i = 0; i < numSamples; ++i)
            {
                wetL[(size_t)i] = buffer.getSample(0, i);
                wetR[(size_t)i] = buffer.getSample(1, i);
            }

            bool clippedL    = false;
            bool clippedR    = false;
            const auto trajL = delayTrajectory(noise, wetL, kSampleRate, startSample, clippedL);
            const auto trajR = delayTrajectory(noise, wetR, kSampleRate, startSample, clippedR);

            expect(trajL.size() > 50, "la trayectoria del canal L debe tener muestras suficientes");
            if (trajL.size() < 50)
                continue;

            // Un pico en el borde significa que el retardo real se sale de la ventana
            // de busqueda: la trayectoria queda plana ahi y todo lo que se deduce de
            // ella (centro, profundidad, forma) seria un artefacto del recorte.
            expect(!clippedL && !clippedR,
                   juce::String(c.name) + ": el retardo tiene que caer dentro de [" + juce::String(kMinLagMs) + ", " + juce::String(kMaxLagMs) + "] ms");

            const float meanL = meanOf(trajL);
            const float meanR = meanOf(trajR);

            float minL = trajL[0], maxL = trajL[0];
            for (float d : trajL)
            {
                minL = std::min(minL, d);
                maxL = std::max(maxL, d);
            }

            Measurement m;
            m.centreMs  = (float)(meanL / kSampleRate * 1000.0);
            m.depthMs   = (float)((maxL - minL) * 0.5 / kSampleRate * 1000.0);
            m.rateHz    = rateFromCrossings(trajL, meanL, hopSeconds);
            m.antiphase = correlation(trajL, trajR, meanL, meanR);

            // Forma del LFO. Hasta ahora el test comprobaba centro, profundidad y
            // tasa, y daba por hecho que los tres modos comparten forma; no la
            // comparten: ChorusBBD usa un triangulo en I y II y un seno en I+II.
            const int periodHops     = (int)std::round((double)kSampleRate / (double)c.rateHz / (double)kHop);
            const float amp          = std::max(std::abs(maxL - meanL), std::abs(meanL - minL));
            const float rampResidual = risingResidual(trajL, periodHops);
            const float nearExtremes = fractionNearExtremes(trajL, meanL, amp);

            std::printf("  chorusShape[%s]: subida=%.4f (residuo RMS / recorrido)  extremos=%.2f (fraccion |y|>0.7)\n",
                        c.name, rampResidual, nearExtremes);

            std::printf("  chorusMeasure[%s]: centro=%.3f ms (esperado %.3f)  prof=%.3f ms (esperado %.3f)  LFO=%.3f Hz (esperado %.3f)  L/R=%.3f\n",
                        c.name, m.centreMs, c.expectCentreMs, m.depthMs, c.expectDepthMs, m.rateHz, c.rateHz, m.antiphase);

            // Centro: el trim de reloj reparte +-1,5 % entre los dos canales, asi
            // que el margen del 8 % cubre de sobra ese reparto.
            expectWithinAbsoluteError(m.centreMs, c.expectCentreMs, c.expectCentreMs * 0.08f,
                                      juce::String(c.name) + ": retardo central medido " + juce::String(m.centreMs) + " ms");

            // Profundidad: cuantizada a 1 muestra por la correlacion. En I+II son
            // 10 muestras, de ahi el margen mas ancho.
            const float depthTol = (c.mode == ChorusBBD::Mode::ChorusBoth) ? 0.45f : 0.25f;
            expectWithinAbsoluteError(m.depthMs, c.expectDepthMs, c.expectDepthMs * depthTol,
                                      juce::String(c.name) + ": profundidad medida " + juce::String(m.depthMs) + " ms");

            // Frecuencia del LFO: entre el primer y el ultimo cruce, margen del 10 %.
            expectWithinAbsoluteError(m.rateHz, c.rateHz, c.rateHz * 0.10f,
                                      juce::String(c.name) + ": LFO medido " + juce::String(m.rateHz) + " Hz");

            // Antifase: las dos lineas van con el LFO invertido.
            expect(m.antiphase < -0.80f,
                   juce::String(c.name) + ": L y R deben ir en antifase, correlacion " + juce::String(m.antiphase));

            // Forma del LFO, en las dos direcciones: si alguien unificara los tres
            // modos en una sola forma, esto falla. En I y II la subida tiene que ser
            // recta (triangulo) y el tiempo tiene que repartirse por igual; en I+II la
            // trayectoria tiene que frenarse en los extremos (seno). En I+II el pico
            // de correlacion se cuantiza a 1 muestra sobre un recorrido de ~20, asi
            // que alli manda la firma arcoseno, que no depende de la amplitud.
            if (c.mode == ChorusBBD::Mode::ChorusBoth)
            {
                expect(nearExtremes > 0.42f,
                       juce::String(c.name) + ": el LFO tiene que ser senoidal (se frena en los " + "extremos), fraccion " + juce::String(nearExtremes));
            }
            else
            {
                expect(rampResidual < 0.015f,
                       juce::String(c.name) + ": el tramo de subida tiene que ser recto (triangulo), residuo " + juce::String(rampResidual));
                expect(nearExtremes < 0.40f,
                       juce::String(c.name) + ": un triangulo reparte el tiempo por igual, fraccion " + juce::String(nearExtremes));
            }
        }

        // Que delay manda en cada modo. En II el centro sale de `calDelayII`
        // (ChorusBBD::process: centerDelayMs = (mode == ChorusII) ? calDelayII :
        // calDelayI). Con los dos valores de fabrica iguales, la medida anterior no
        // puede distinguir un modo del otro; aqui se separan 1,7 ms.
        beginTest("Chorus II sigue a calDelayII y Chorus I a calDelayI");
        {
            constexpr float kCustomDelayII = 5.0f;

            const float centreII = measuredStaticCentreMs(ChorusBBD::Mode::ChorusII,
                                                          JunoConstants::kChorusDelayMs,
                                                          kCustomDelayII);
            const float centreI  = measuredStaticCentreMs(ChorusBBD::Mode::ChorusI,
                                                          JunoConstants::kChorusDelayMs,
                                                          kCustomDelayII);

            std::printf("  chorusDelayRouting: calDelayI=%.2f calDelayII=%.2f -> medido I=%.3f ms  II=%.3f ms\n",
                        JunoConstants::kChorusDelayMs, kCustomDelayII, centreI, centreII);

            expect(centreI > 0.0f && centreII > 0.0f,
                   "las dos medidas tienen que caer dentro de la ventana de busqueda");

            // El 3 % cubre el trim de reloj (+-1,5 %) de cada linea BBD.
            expectWithinAbsoluteError(centreII, kCustomDelayII, kCustomDelayII * 0.03f,
                                      juce::String("Chorus II: centro medido ") + juce::String(centreII) + " ms; calDelayII=" + juce::String(kCustomDelayII) + ", no calDelayI=" + juce::String(JunoConstants::kChorusDelayMs));
            expectWithinAbsoluteError(centreI, JunoConstants::kChorusDelayMs,
                                      JunoConstants::kChorusDelayMs * 0.03f,
                                      juce::String("Chorus I: centro medido ") + juce::String(centreI) + " ms; calDelayI=" + juce::String(JunoConstants::kChorusDelayMs) + ", no calDelayII=" + juce::String(kCustomDelayII));
        }
    }
};

static JunoChorusMeasurementTests junoChorusMeasurementTestsInstance;
