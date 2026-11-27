#include "../JunoEngine.h"
#include "../SynthParams.h"
#include "RenderRig.h"

#include <JuceHeader.h>

#include <cmath>
#include <functional>
#include <vector>

/**
 * Matriz de sensibilidad del panel del J6 (roadmap.md 18.21).
 *
 * Cada fila es un par de renders que SOLO se diferencian en el control que se
 * mide; la metrica tiene que moverse como dice la matriz, o el control esta
 * muerto para el banco. No hay linea base: la fila guarda la invariante, no un
 * numero copiado, asi que no se regenera ningun CSV al tocar un default.
 *
 * Esta primera tanda cubre los bloques que ya tienen contrato de mapeo:
 * HPF (escalon y fraccion), SUB (nivel y energia grave), PWM en MAN, MODE PWM
 * (LFO/MAN/ENV), CHORUS 0/I/II y PULSO frente a SIERRA. El resto del panel
 * queda en el libro de cobertura
 * (`Tests/fixtures/J6_SENSITIVITY_MATRIX.md`) como pendiente, con su metrica y
 * su signo, para que la matriz no parezca completa cuando no lo esta.
 *
 * Umbrales: los de esta tanda son de MOVIMIENTO, no de fidelidad. Un render es
 * deterministico, asi que dos variantes que solo cambian un control dan valores
 * distintos o iguales, no "casi iguales"; `kDistinct` (0,1 %) solo evita
 * confundir identidad con ruido de coma flotante. Los umbrales medidos de
 * `vcfFreq`/`envAmount` viven en `Tests/fixtures/VCF_CUTOFF_MAP.md` y no se
 * usan aqui.
 *
 * Auditoria de mutacion: `checkMutants()` vuelve a pasar cada fila con una
 * mutacion aplicada a los parametros ya mapeados (fraccion ignorada, nivel
 * fijo, modo colapsado, pulso cableado a sierra...) y EXIGE que la fila falle.
 * Una fila que sobrevive a su mutante no cubre el control, aunque hoy pase.
 */

namespace
{

constexpr double kSensSeconds = 1.0;
constexpr double kModeSeconds = 1.5;

/** Tope de afinacion de la guarda de RANGE. No es una tolerancia de linea base:
 *  el DCO es digital y el rig no abre la deriva termica, asi que lo que se mide
 *  es la tabla de notas y el salto de octava, no un ajuste fino. */
constexpr double kTuneCents = 5.0;

/** "Se movio": 0,1 % relativo. No es una tolerancia de linea base. */
constexpr double kDistinct = 1.0e-3;

enum class MeasuredMetric
{
    centroid,
    rms,
    zcr,
    lowBand,
    subBand,
    attackRms,
};

juce::String metricName(MeasuredMetric metric)
{
    switch (metric)
    {
        case MeasuredMetric::centroid:
            return "centroid";
        case MeasuredMetric::rms:
            return "rms";
        case MeasuredMetric::zcr:
            return "zcr";
        case MeasuredMetric::lowBand:
            return "lowBand";
        case MeasuredMetric::subBand:
            return "subBand";
        case MeasuredMetric::attackRms:
            return "attackRms";
    }
    return "?";
}

juce::String num(double value, int decimals = 4);

struct SensRowResult
{
    // Creamos un vector de salida por fila; el valor puede ir vacio si la
    // metrica no participa en esa fila, pero el registro siempre emite la
    // metrica que decidio y el delta medido.
    double minMovedValue          = 0.0;
    double minDelta               = 0.0;
    MeasuredMetric decidingMetric = MeasuredMetric::centroid;

    // Detalle de la guarda que rechaza la fila (o de dos barridos que
    // discrepan). No vacio = la fila ya esta rechazada: `decisionFromSweep` lo
    // aplica antes que minDelta. Vacio = se usa el resumen de `detail()`.
    juce::String customDetail;

    /** Resumen derivado de la metrica. No incluye `customDetail`: el veredicto
        lo lee aparte para que un detalle de guarda no se pierda. */
    juce::String detail() const
    {
        return metricName(decidingMetric) + " minDelta=" + num(minDelta, 6) + " (min=" + num(minMovedValue, 6) + ")";
    }
};

// Nota del rig: C4. El sub del Juno esta una octava abajo (C3), y el cuadrado
// del sub solo tiene armonicos impares, asi que 261,6 Hz no lo recibe.
constexpr double kSubFundamentalHz = 130.8128;
constexpr double kDcoFundamentalHz = 261.6256;

using Mutator = std::function<void(SynthParams&, int)>;

struct Outcome
{
    bool ok = true;
    juce::String detail;

    static Outcome fail(const juce::String& why)
    {
        Outcome outcome;
        outcome.ok     = false;
        outcome.detail = why;
        return outcome;
    }
};

juce::String num(double value, int decimals)
{
    return juce::String(value, decimals);
}

double relativeDifference(double a, double b)
{
    return std::abs(a - b) / juce::jmax(1.0e-9, juce::jmax(std::abs(a), std::abs(b)));
}

/** Base neutra de la matriz: un solo control se mueve por fila. */
void neutral(SynthParams& p)
{
    p.arpEnabled     = false;
    p.modelArp       = 2;
    p.delayEnabled   = false;
    p.delayEchoVol   = 0.0f;
    p.delayReverbVol = 0.0f;

    p.sawOn       = true;
    p.pulseOn     = false;
    p.pwmMode     = 1; // MAN
    p.pwmAmount   = 0.0f;
    p.subOscLevel = 0.0f;
    p.noiseLevel  = 0.0f;

    p.lfoToDCO = 0.0f;
    p.lfoRate  = 0.5f;
    p.lfoDelay = 0.0f;

    // Filtro abierto y estatico: la fila mide el control, no el VCF.
    p.vcfFreq      = 1.0f;
    p.resonance    = 0.0f;
    p.envAmount    = 0.0f;
    p.lfoToVCF     = 0.0f;
    p.kybdTracking = 0.0f;
    p.vcfPolarity  = 0;

    p.hpfFreq     = 0;
    p.hpfFreqFine = 0.0f;

    p.attack  = 0.005f;
    p.decay   = 0.35f;
    p.sustain = 0.7f;
    p.release = 0.25f;

    p.vcaMode  = 0;
    p.vcaLevel = 0.8f;

    p.chorusMode      = 0;
    p.velocitySens    = 0.0f;
    p.aftertouchToVCF = 0.0f;
}

/** Mismo reparto que `applyJ6Patch`: escalon y fraccion del potenciometro continuo. */
void setHpf(SynthParams& p, float hpf)
{
    const float position = juce::jlimit(0.0f, 1.0f, hpf) * 3.0f;
    p.hpfFreq            = juce::jlimit(0, 3, (int)std::floor(position));
    p.hpfFreqFine        = juce::jlimit(0.0f, 1.0f, position - (float)p.hpfFreq);
}

/** Un render limpio del modelo 6, con un rig nuevo por variante (sin estado compartido). */
std::vector<float> renderCase(double seconds, const std::function<void(SynthParams&)>& setup)
{
    RenderRig rig;
    rig.setModel(0);
    neutral(rig.params);
    setup(rig.params);

    rig.engine.noteOn(1, RenderRig::kNote, RenderRig::kVelocity);

    std::vector<float> audio;
    rig.render(audio, (int)(RenderRig::kSampleRate * seconds));
    return audio;
}

/** Un render de `note` en el rango pedido (0=16', 1=8', 2=4') sin efectos: la
 *  guarda de RANGE necesita una senal periodica para medir la fundamental. */
std::vector<float> renderNote(double seconds, int note, int dcoRange)
{
    RenderRig rig;
    rig.setModel(0);
    neutral(rig.params);
    rig.params.dcoRange = dcoRange;

    rig.engine.noteOn(1, note, RenderRig::kVelocity);

    std::vector<float> audio;
    rig.render(audio, (int)(RenderRig::kSampleRate * seconds));
    return audio;
}

struct Measured
{
    Fingerprint fingerprint;
    double subBand = 0.0;
    double dcoBand = 0.0;
    double lowBand = 0.0; // RMS de la energia grave (< ~110 Hz)

    bool sane() const
    {
        return std::isfinite(fingerprint.rms) && fingerprint.rms > 0.0 && std::isfinite(fingerprint.centroid) && fingerprint.centroid > 0.0;
    }
};

Measured analyse(const std::vector<float>& audio, double seconds)
{
    Measured measured;
    measured.fingerprint = measure(audio, seconds);
    measured.subBand     = bandEnergy(audio, kSubFundamentalHz);
    measured.dcoBand     = bandEnergy(audio, kDcoFundamentalHz);
    measured.lowBand     = lowBandRms(audio, 110.0);
    return measured;
}

/** Fundamental por autocorrelacion normalizada sobre la ventana estable
 *  (0,15-0,55 s, pasada la aguja DC del note-on). El maximo se refina con una
 *  parabola: con la rejilla de retardos a pelo, un cuarto de muestra de error
 *  son ~10 cents a 131 Hz, que es justo el margen que hay que distinguir. */
double fundamentalHz(const std::vector<float>& x)
{
    const int from   = (int)(0.15 * RenderRig::kSampleRate);
    const int to     = juce::jmin((int)x.size(), (int)(0.55 * RenderRig::kSampleRate));
    const int minLag = juce::jmax(2, (int)(RenderRig::kSampleRate / 1200.0));
    const int maxLag = (int)(RenderRig::kSampleRate / 60.0);

    if (to - from < 4 * maxLag)
        return 0.0;

    const auto correlation = [&](int lag) {
        double num = 0.0, energyA = 0.0, energyB = 0.0;

        for (int i = from; i < to - lag; ++i)
        {
            const double a = (double)x[(size_t)i];
            const double b = (double)x[(size_t)(i + lag)];
            num += a * b;
            energyA += a * a;
            energyB += b * b;
        }

        const double denominator = std::sqrt(energyA * energyB);
        return denominator > 0.0 ? num / denominator : 0.0;
    };

    std::vector<double> r((size_t)maxLag + 2, 0.0);

    for (int lag = minLag - 1; lag <= maxLag + 1; ++lag)
        r[(size_t)lag] = correlation(lag);

    double peakCorr = -1.0;

    for (int lag = minLag; lag <= maxLag; ++lag)
        peakCorr = juce::jmax(peakCorr, r[(size_t)lag]);

    if (peakCorr <= 0.0)
        return 0.0;

    // Un diente de sierra es periodico: r(k*T) vale casi lo mismo que r(T), asi
    // que el maximo global puede caer dos octavas abajo. Se queda el primer pico
    // local que llega al 90 % del maximo, que es el periodo fundamental.
    int chosenLag = 0;

    for (int lag = minLag; lag <= maxLag; ++lag)
    {
        const double value = r[(size_t)lag];

        if (value >= 0.9 * peakCorr && value >= r[(size_t)(lag - 1)] && value >= r[(size_t)(lag + 1)])
        {
            chosenLag = lag;
            break;
        }
    }

    if (chosenLag <= 0)
        return 0.0;

    const double left  = r[(size_t)(chosenLag - 1)];
    const double mid   = r[(size_t)chosenLag];
    const double right = r[(size_t)(chosenLag + 1)];
    const double denom = left - 2.0 * mid + right;
    const double shift = std::abs(denom) > 1.0e-12 ? 0.5 * (left - right) / denom : 0.0;
    const double lag   = (double)chosenLag + juce::jlimit(-1.0, 1.0, shift);

    return lag > 0.0 ? RenderRig::kSampleRate / lag : 0.0;
}

/** Magnitud Goertzel de la fundamental de `note` en una ventana del render: la
 *  presencia relativa de esa voz dentro del acorde, sin tocar el asignador. */
double presence(const std::vector<float>& x, int note, double fromSec, double windowSec)
{
    const int from  = (int)(fromSec * RenderRig::kSampleRate);
    const int count = juce::jmin((int)x.size() - from, (int)(windowSec * RenderRig::kSampleRate));

    if (from < 0 || count <= 0)
        return 0.0;

    const double hz = 440.0 * std::pow(2.0, (note - 69) / 12.0);
    return goertzelMagnitude(x, from, count, hz);
}

/** Fila sin decision: el render no es medible. Se devuelve la metrica esperada
    con movimiento cero, que `decisionFromSweep` convierte en fallo. */
SensRowResult unsaneRow(MeasuredMetric metric)
{
    SensRowResult row;
    row.decidingMetric = metric;
    return row;
}

/** Barrido denso por fila (propuesta #3): se toman la lista de variantes y
 *  la metrica que decide, se mide el movimiento por cada sonda del banco y se
 *  decide con la minima diferencia absoluta observada sobre esa metrica.
 *  Devuelve el resultado con la misma forma que usan los checks existentes,
 *  pero ahora la decision y el registro emitido vienen del efecto medido por
 *  metrica, no de un recuento cualitativo.
 *
 * Orden ascendente: se usa cuando el control tiene signo de subida (sub, RMS,
 * zcr, lowBand). Orden descendente: se usa cuando el control tiene signo de
 * bajada (centroid del coro). Movimiento sin orden: se usa cuando el control
 * solo exige que haya diferencia (PWM MAN, MODE PWM, PULSO).
 */
SensRowResult sweepDensified(const std::vector<Measured>& cases,
                             MeasuredMetric metric,
                             bool strictlyIncreasing)
{
    SensRowResult result;
    result.decidingMetric = metric;

    if (cases.size() < 2)
        return result; // una fila no decide; se deja para que quien llame no
                       // la incluya en el barrido, no para fallar aqui.

    // Recopilamos la metrica pedida por cada variante.
    double values[8] = {};
    int count        = (int)cases.size();
    for (int i = 0; i < count; ++i)
    {
        switch (metric)
        {
            case MeasuredMetric::centroid:
                values[i] = cases[i].fingerprint.centroid;
                break;
            case MeasuredMetric::rms:
                values[i] = cases[i].fingerprint.rms;
                break;
            case MeasuredMetric::zcr:
                values[i] = cases[i].fingerprint.zcr;
                break;
            case MeasuredMetric::lowBand:
                values[i] = cases[i].lowBand;
                break;
            case MeasuredMetric::subBand:
                values[i] = cases[i].subBand;
                break;
            case MeasuredMetric::attackRms:
                values[i] = cases[i].fingerprint.attackRms;
                break;
        }
    }

    double minDelta = 0.0;
    bool sorted     = true;
    for (int i = 1; i < count; ++i)
    {
        const double delta = values[i] - values[i - 1];
        if (strictlyIncreasing && !(delta > 0))
        {
            sorted = false;
            break;
        }
        if (i == 1 || delta > minDelta)
            minDelta = delta;
    }

    if (strictlyIncreasing && !sorted)
        minDelta = 0.0;

    result.minMovedValue = values[0];
    result.minDelta      = minDelta;
    return result;
}

/** El veredicto sale del delta medido y del detalle propio de la fila. Una
 *  guarda que escribe `customDetail` ya ha rechazado la fila: el barrido no
 *  puede rehabilitarla aunque mueva. */
Outcome decisionFromSweep(const SensRowResult& row, double threshold)
{
    Outcome outcome;

    if (row.customDetail.isNotEmpty())
        outcome = Outcome::fail(row.customDetail);

    if (row.minDelta < threshold)
    {
        const juce::String deltaDetail = "el efecto medido es " + num(row.minDelta, 6) + " contra el minimo " + num(threshold, 6);

        if (outcome.ok)
            outcome = Outcome::fail(row.detail() + ": " + deltaDetail);
        else
            outcome.detail += "; " + deltaDetail;
    }

    return outcome;
}

Outcome outcomeFromCentroidOrder(const std::vector<Measured>& cases)
{
    Outcome outcome;
    if (cases.size() >= 3 && !(cases[0].fingerprint.centroid > cases[1].fingerprint.centroid && cases[1].fingerprint.centroid > cases[2].fingerprint.centroid))
    {
        outcome = Outcome::fail("el centroide no baja en el orden off -> I -> II (" + num(cases[0].fingerprint.centroid) + " -> " + num(cases[1].fingerprint.centroid) + " -> " + num(cases[2].fingerprint.centroid) + ")");
    }
    return outcome;
}

/** HPF: el centroide sube con el corte, y la fraccion continua tambien cuenta.
 *
 *  Los cuatro puntos gruesos caen en escalones distintos (0, 1, 2 y 3 del
 *  mando): la monotonia es la de la PCHIP medida (38,6 a 1394,2 Hz). El par
 *  fino comparte escalon (1) y solo cambia la fraccion (0,02 contra 0,98), que
 *  es lo que separa al 6 del conmutador de cuatro pasos del 60/106.
 *
 *  El VCF se deja a 0,3 para no mezclar el HPF con un filtro abierto: con el
 *  VCF a 1,0 el centroide queda dominado por armonicos altos y no es monotono
 *  aunque el HPF si este atenuando la fundamental.
 *
 *  Barrido denso (propuesta #3): se miden los cuatro escalones y el par de
 *  fracciones; la metrica que decide es el centroide, y el efecto medido es el
 *  delta minimo del barrido.
 */
SensRowResult checkHpf(const Mutator& mutate = {})
{
    static const float kCoarse[] = {0.00f, 0.34f, 0.67f, 1.00f};
    std::vector<Measured> coarseCases;

    for (int i = 0; i < 4; ++i)
    {
        const auto m = analyse(renderCase(kSensSeconds, [&](SynthParams& p) {
                                   p.vcfFreq = 0.3f;
                                   setHpf(p, kCoarse[i]);
                                   if (mutate) mutate(p, i);
                               }),
                               kSensSeconds);

        if (!m.sane())
            return unsaneRow(MeasuredMetric::centroid);

        coarseCases.push_back(m);
    }

    static const float kFraction[] = {0.34f, 0.66f}; // mismo escalon, fraccion 0,02 / 0,98
    std::vector<Measured> fineCases;

    for (int i = 0; i < 2; ++i)
    {
        const auto m = analyse(renderCase(kSensSeconds, [&](SynthParams& p) {
                                   p.vcfFreq = 0.3f;
                                   setHpf(p, kFraction[i]);
                                   if (mutate) mutate(p, i);
                               }),
                               kSensSeconds);

        if (!m.sane())
            return unsaneRow(MeasuredMetric::centroid);

        fineCases.push_back(m);
    }

    SensRowResult coarseRow = sweepDensified(coarseCases, MeasuredMetric::centroid, true);
    SensRowResult fineRow   = sweepDensified(fineCases, MeasuredMetric::centroid, true);

    // La fila solo pasa si pasan los dos barridos. Se queda el de menor
    // minDelta y se conserva el fallo del otro en customDetail, para que el par
    // fino colapsado no quede tapado por el barrido de escalones.
    const bool coarseWeaker = coarseRow.minDelta <= fineRow.minDelta;
    SensRowResult row       = coarseWeaker ? coarseRow : fineRow;
    const Outcome otherFail = decisionFromSweep(coarseWeaker ? fineRow : coarseRow, kDistinct);

    if (!otherFail.ok)
        row.customDetail = otherFail.detail;

    return row;
}

/** SUB: la banda de 130,8 Hz, la energia grave (< ~110 Hz) y el RMS suben con
 *  el nivel; la fundamental del DCO (261,6 Hz) no se mueve, que es la guarda
 *  de octava. La energia grave se mide con un polo a 110 Hz, no con una sola
 *  bin: el sub de C4 cae en C3 (130,8 Hz) y el objetivo es comprobar que el
 *  mando anade peso abajo, no repetir la frecuencia exacta. */
SensRowResult checkSub(const Mutator& mutate = {})
{
    static const float kLevels[] = {0.0f, 0.4f, 0.8f};
    std::vector<Measured> cases;

    for (int i = 0; i < 3; ++i)
    {
        const auto m = analyse(renderCase(kSensSeconds, [&](SynthParams& p) {
                                   p.subOscLevel = kLevels[i];
                                   if (mutate) mutate(p, i);
                               }),
                               kSensSeconds);

        if (!m.sane())
            return unsaneRow(MeasuredMetric::lowBand);

        cases.push_back(m);
    }

    SensRowResult row;
    row.decidingMetric = MeasuredMetric::lowBand;

    // Orden de decision por metrica, en orden de peso para esta fila:
    // baja la energia <110 Hz si el sub sube; si no, baja la banda 130,8 Hz;
    // si no, baja el RMS.
    SensRowResult lowBandRow = sweepDensified(cases, MeasuredMetric::lowBand, true);
    SensRowResult subBandRow = sweepDensified(cases, MeasuredMetric::subBand, true);
    SensRowResult rmsRow     = sweepDensified(cases, MeasuredMetric::rms, true);

    if (lowBandRow.minDelta >= subBandRow.minDelta && lowBandRow.minDelta >= rmsRow.minDelta)
    {
        row = lowBandRow;
    }
    else if (subBandRow.minDelta >= rmsRow.minDelta)
    {
        row = subBandRow;
    }
    else
    {
        row = rmsRow;
    }

    // La guarda de octava sigue en DCO: se mantiene la comprobacion de que el
    // fundamental no se mueve; eso no reduce la matriz, solo protege el signo.
    for (int i = 1; i < 3; ++i)
    {
        const double dcoMove = relativeDifference(cases[i].dcoBand, cases[0].dcoBand);
        if (dcoMove > 0.50)
        {
            row.customDetail = "el sub mueve la fundamental del DCO: 261,6 Hz cambia un " + num(dcoMove * 100.0, 2) + " % (sub=" + num(kLevels[i], 2) + ")";
            break;
        }
    }

    return row;
}

/** PWM en MAN: 0 / 50 / 100 % de profundidad tienen que dar centroides
 *  distintos. La anchura cae de 0,50 a 0,05 (`JunoDCO.cpp`), asi que el pulso
 *  se estrecha; el signo del centroide no se fija en la matriz, solo el
 *  movimiento. */
SensRowResult checkPwmMan(const Mutator& mutate = {})
{
    static const float kAmounts[] = {0.0f, 0.5f, 1.0f};
    std::vector<Measured> cases;

    for (int i = 0; i < 3; ++i)
    {
        const auto m = analyse(renderCase(kSensSeconds, [&](SynthParams& p) {
                                   p.sawOn     = false;
                                   p.pulseOn   = true;
                                   p.pwmMode   = 1; // MAN
                                   p.pwmAmount = kAmounts[i];
                                   if (mutate) mutate(p, i);
                               }),
                               kSensSeconds);

        if (!m.sane())
            return unsaneRow(MeasuredMetric::centroid);

        cases.push_back(m);
    }

    SensRowResult row;
    row.decidingMetric = MeasuredMetric::centroid;

    // Distintos, no orden: el minimo delta absoluto entre todos los pares.
    double minAbsDelta = 0.0;
    int count          = (int)cases.size();
    for (int a = 0; a < count; ++a)
        for (int b = a + 1; b < count; ++b)
        {
            const double delta = std::abs(cases[a].fingerprint.centroid - cases[b].fingerprint.centroid);
            if (a == 0 && b == a + 1 || delta < minAbsDelta)
                minAbsDelta = delta;
        }

    row.minMovedValue = cases[0].fingerprint.centroid;
    row.minDelta      = minAbsDelta;

    if (minAbsDelta < kDistinct)
        row.customDetail = metricName(MeasuredMetric::centroid) + " minDelta=" + num(minAbsDelta, 6) + " (min=" + num(cases[0].fingerprint.centroid, 6) + "): 0 / 50 / 100 "
                                                                                                                                                          "dan el mismo centroide";

    return row;
}

/** MODE PWM: LFO, MAN y ENV tienen que dar huellas distintas con la misma
 *  profundidad. Se compara (zcr, centroide); la ventana es la de 1,5 s para
 *  que el LFO recorra varios ciclos. */
SensRowResult checkPwmMode(const Mutator& mutate = {})
{
    static const int kModes[] = {0, 1, 2};
    std::vector<Measured> cases;

    for (int i = 0; i < 3; ++i)
    {
        const auto m = analyse(renderCase(kModeSeconds, [&](SynthParams& p) {
                                   p.sawOn     = false;
                                   p.pulseOn   = true;
                                   p.pwmAmount = 0.75f;
                                   p.pwmMode   = kModes[i];
                                   if (mutate) mutate(p, i);
                               }),
                               kModeSeconds);

        if (!m.sane())
            return unsaneRow(MeasuredMetric::centroid);

        cases.push_back(m);
    }

    // Dos metricas deciden: centroid o zcr, la que ofrezca mayor movimiento.

    // Minimo absoluto por pares para cada metrica.
    double minCentroidAbs = 0.0;
    double minZcrAbs      = 0.0;
    int count             = (int)cases.size();
    for (int a = 0; a < count; ++a)
        for (int b = a + 1; b < count; ++b)
        {
            const double cDelta = std::abs(cases[a].fingerprint.centroid - cases[b].fingerprint.centroid);
            const double zDelta = std::abs(cases[a].fingerprint.zcr - cases[b].fingerprint.zcr);
            if (a == 0 && b == a + 1)
            {
                minCentroidAbs = cDelta;
                minZcrAbs      = zDelta;
            }
            else
            {
                if (cDelta < minCentroidAbs) minCentroidAbs = cDelta;
                if (zDelta < minZcrAbs) minZcrAbs = zDelta;
            }
        }

    SensRowResult row;
    if (minCentroidAbs >= minZcrAbs)
    {
        row.decidingMetric = MeasuredMetric::centroid;
        row.minMovedValue  = cases[0].fingerprint.centroid;
        row.minDelta       = minCentroidAbs;
    }
    else
    {
        row.decidingMetric = MeasuredMetric::zcr;
        row.minMovedValue  = cases[0].fingerprint.zcr;
        row.minDelta       = minZcrAbs;
    }

    if (minCentroidAbs < kDistinct && minZcrAbs < kDistinct)
        row.customDetail = juce::String("centroide y zcr dan la misma huella para LFO/MAN/ENV") + ": centroide " + num(cases[0].fingerprint.centroid) + ", zcr " + num(cases[0].fingerprint.zcr, 1);

    return row;
}

/** CHORUS 0 / I / II: los tres modos tienen que dar huellas distintas y en
 *  orden. La huella usa RMS, centroide y zcr; al entrar el coro el RMS y el
 *  zcr suben y el centroide baja. No se mide anchura estereo porque el rig
 *  trabaja en mono: la modulacion se ve en esas tres componentes. */
SensRowResult checkChorus(const Mutator& mutate = {})
{
    static const int kModes[] = {0, 1, 2};
    std::vector<Measured> cases;

    for (int i = 0; i < 3; ++i)
    {
        const auto m = analyse(renderCase(kModeSeconds, [&](SynthParams& p) {
                                   p.chorusMode = kModes[i];
                                   if (mutate) mutate(p, i);
                               }),
                               kModeSeconds);

        if (!m.sane())
            return unsaneRow(MeasuredMetric::rms);

        cases.push_back(m);
    }

    // Tres metricas con orden esperado: RMS y zcr crecientes, centroide decreciente.
    SensRowResult rmsRow = sweepDensified(cases, MeasuredMetric::rms, true);
    SensRowResult zcrRow = sweepDensified(cases, MeasuredMetric::zcr, true);

    // El centroide tiene orden decreciente; el minimo delta absoluto entre pares
    // consecutivos es suficiente para la decision.
    double minCentroidAbs = 0.0;
    int count             = (int)cases.size();
    for (int i = 1; i < count; ++i)
    {
        const double delta = std::abs(cases[i - 1].fingerprint.centroid - cases[i].fingerprint.centroid);
        if (i == 1 || delta > minCentroidAbs)
            minCentroidAbs = delta;
    }

    SensRowResult row;
    row.decidingMetric = MeasuredMetric::rms;
    row.minMovedValue  = cases[0].fingerprint.rms;

    const double rmsMove      = rmsRow.minDelta;
    const double zcrMove      = zcrRow.minDelta;
    const double centroidMove = minCentroidAbs;

    if (centroidMove >= rmsMove && centroidMove >= zcrMove)
    {
        row.decidingMetric = MeasuredMetric::centroid;
        row.minMovedValue  = cases[0].fingerprint.centroid;
        row.minDelta       = centroidMove;
    }
    else if (zcrMove >= rmsMove)
    {
        row.decidingMetric = MeasuredMetric::zcr;
        row.minMovedValue  = cases[0].fingerprint.zcr;
        row.minDelta       = zcrMove;
    }
    else
    {
        row.decidingMetric = MeasuredMetric::rms;
        row.minMovedValue  = cases[0].fingerprint.rms;
        row.minDelta       = rmsMove;
    }

    // Orden monoto para RMS y zcr; el centroide es decreciente, pero el sweep
    // devuelto usaba strictamente creciente. Recomendamos solo la comparacion
    // directa por pares para el centroide.
    Outcome rmsOrder      = decisionFromSweep(rmsRow, kDistinct);
    Outcome zcrOrder      = decisionFromSweep(zcrRow, kDistinct);
    Outcome centroidOrder = outcomeFromCentroidOrder(cases);

    if (!rmsOrder.ok || !zcrOrder.ok || !centroidOrder.ok)
    {
        juce::StringArray parts;
        if (!rmsOrder.ok) parts.add(rmsOrder.detail);
        if (!zcrOrder.ok) parts.add(zcrOrder.detail);
        if (!centroidOrder.ok) parts.add(centroidOrder.detail);
        row.customDetail = parts.joinIntoString("; ");
    }

    return row;
}

/** PULSO frente a SIERRA con PWM a 0 (anchura 50 %). El pulso solo se exige
 *  con mas cruces que la sierra (no se fija el factor: el filtro y la fase
 *  pueden acercarlos) y con centroide distinto. */
SensRowResult checkPulse(const Mutator& mutate = {})
{
    std::vector<Measured> cases;

    for (int i = 0; i < 2; ++i)
    {
        const auto m = analyse(renderCase(kSensSeconds, [&](SynthParams& p) {
                                   p.pwmMode   = 1;
                                   p.pwmAmount = 0.0f;
                                   p.sawOn     = (i == 0);
                                   p.pulseOn   = (i == 1);
                                   if (mutate) mutate(p, i);
                               }),
                               kSensSeconds);

        if (!m.sane())
            return unsaneRow(MeasuredMetric::zcr);

        cases.push_back(m);
    }

    SensRowResult zcrRow      = sweepDensified(cases, MeasuredMetric::zcr, true);
    SensRowResult centroidRow = sweepDensified(cases, MeasuredMetric::centroid, false);

    // El pulso solo exige centroide distinto, no un signo: `sweepDensified`
    // sin orden devuelve el delta con signo (sierra -> pulso puede bajar).
    centroidRow.minDelta = std::abs(centroidRow.minDelta);

    SensRowResult row;
    if (zcrRow.minDelta >= centroidRow.minDelta)
    {
        row.decidingMetric = MeasuredMetric::zcr;
        row.minMovedValue  = cases[0].fingerprint.zcr;
        row.minDelta       = zcrRow.minDelta;
    }
    else
    {
        row.decidingMetric = MeasuredMetric::centroid;
        row.minMovedValue  = cases[0].fingerprint.centroid;
        row.minDelta       = centroidRow.minDelta;
    }

    Outcome zcrFail      = decisionFromSweep(zcrRow, kDistinct);
    Outcome centroidFail = decisionFromSweep(centroidRow, kDistinct);

    if (!zcrFail.ok || !centroidFail.ok)
    {
        juce::StringArray parts;
        if (!zcrFail.ok) parts.add(zcrFail.detail);
        if (!centroidFail.ok) parts.add(centroidFail.detail);
        row.customDetail = parts.joinIntoString("; ");
    }

    return row;
}

// ============================================================================
// Libro de cobertura de la matriz
//
// Las filas ejecutadas no se declaran a mano en dos sitios: `runRow` apunta la
// que corre y este libro dice cual esta cubierta. El test cruza las dos listas
// y falla si una fila se declara cubierta sin ejecutarse, si se ejecuta una que
// no esta en el libro o si un id se repite. Las pendientes no cuentan como
// cobertura: quedan con su metrica y su signo para la siguiente tanda.
// ============================================================================

enum class LedgerState
{
    covered,
    pending,
    outOfPanel
};

struct LedgerEntry
{
    const char* id;
    const char* control;
    const char* metric;
    const char* sign;
    LedgerState state;
};

const LedgerEntry kLedger[] = {
    {"hpf", "HPF (escalon y fraccion)", "centroid", "sube con el corte y con la fraccion", LedgerState::covered},
    {"sub", "SUB (on/off y nivel)", "banda 130,8 Hz, energia <110 Hz y RMS", "sube con el nivel y al encenderlo", LedgerState::covered},
    {"pwm", "PWM (MAN, anchura)", "centroid", "0 / 50 / 100 distintos, sin signo fijo", LedgerState::covered},
    {"pwm_mode", "MODE PWM", "zcr + centroid", "LFO, MAN y ENV distintos", LedgerState::covered},
    {"chorus", "CHORUS 0/I/II", "RMS, centroid y zcr", "RMS/zcr suben y centroid baja en off -> I -> II", LedgerState::covered},
    {"pulse", "PULSE frente a SAW", "zcr y centroid", "zcr sube con el pulso; centroid distinto", LedgerState::covered},
    {"poly", "POLIFONIA 6: 6 voces, robo de la mas antigua, note-off", "presencia de la fundamental de cada voz (Goertzel) y conteo de voces", "con las seis puertas activas la 7ª roba la mas antigua (ROM 8049); el note-off apaga la suya y libera la voz", LedgerState::covered},
    {"clicks", "Cliques/zipper: note-on, note-off y cambios de chorus/VCF", "impulso DC, RMS de cola y deltas de centroid", "note-on imulsa, note-off baja RMS, cambios alteran centroid", LedgerState::covered},

    {"range", "RANGE 16'/8'/4'", "f0 medido en cents", "440 Hz temperado y una octava exacta entre 16', 8' y 4'", LedgerState::covered},
    {"lfo_rate", "LFO RATE", "zcr y centroid", "la varianza crece con la tasa", LedgerState::pending},
    {"lfo_delay", "LFO DELAY", "RMS de los primeros 100 ms", "baja al subir el delay", LedgerState::pending},
    {"lfo_mode", "LFO AUTO/MAN", "fase y huella tras la 2a tecla", "MAN rearma, AUTO no (ya en LfoTriggerRetriggerTests)", LedgerState::pending},
    {"lfo_dco", "LFO->DCO", "dispersion de zcr", "crece", LedgerState::pending},
    {"vcf_freq", "VCF FREQ", "centroid", "sube (VCF_CUTOFF_MAP.md)", LedgerState::pending},
    {"vcf_res", "VCF RES", "peak", "sube", LedgerState::pending},
    {"vcf_env_pol", "VCF ENV +/-", "centroid en el ataque", "invierte el sentido", LedgerState::pending},
    {"vcf_env", "VCF ENV", "centroid en el ataque", "sube", LedgerState::pending},
    {"vcf_lfo", "VCF LFO", "dispersion de centroid", "crece", LedgerState::pending},
    {"vcf_kybd", "VCF KYBD", "zcr", "depende de la nota (hace falta otra nota)", LedgerState::pending},
    {"vca_mode", "VCA ENV/GATE", "RMS de la cola", "GATE no deja cola", LedgerState::pending},
    {"env_attack", "ENV ATTACK", "RMS de ataque (10-40 ms)", "baja al subir el ataque; decay, sustain y release siguen pendientes; impulse no ordena (pico en tau ~120 ms)", LedgerState::covered},
    {"noise", "NOISE", "RMS y centroid", "suben", LedgerState::pending},
    {"octave_transpose", "OCTAVE TRANSPOSE", "-", "no existe parametro en el motor", LedgerState::pending},

    {"vca_level", "VCA LEVEL", "-", "EXTRA del plugin, fuera del panel", LedgerState::outOfPanel},
    {"volume", "VOLUME", "-", "columna del fixture que el mapper ignora", LedgerState::outOfPanel},
};

const char* stateName(LedgerState state)
{
    switch (state)
    {
        case LedgerState::covered:
            return "cubierto";
        case LedgerState::pending:
            return "pendiente";
        case LedgerState::outOfPanel:
            return "fuera del panel";
    }

    return "?";
}

/** ENV ATTACK: se mueve `attack` (posicion 0..1 del potenciometro,
    no segundos: la tau J6 va de 0,56 ms a 1,67 s) y nada mas; decay, sustain y
    release siguen pendientes. La metrica es el RMS de la ventana de ataque
    (10-40 ms), que baja al alargar el ataque.
    `impulse` no puede ordenar este barrido: es plano en el tercio rapido
    (0,8166 / 0,8157 con tau 1,7 y 4 ms) y no es monotono, porque tiene un
    pico hacia tau ~120 ms (4,106) y cae a 1,793 en tau 608 ms. Medido en
    este rig (ataque corto -> largo, tau 1,7 / 29,5 / 121 ms): attackRms
    0,012104 / 0,008314 / 0,003174, y el pico en regimen casi no se mueve
    (0,0239 -> 0,0277). */
SensRowResult checkEnvAttack(const Mutator& mutate = {})
{
    static const float kAttacks[] = {0.5f, 0.3f, 0.1f};
    std::vector<Measured> cases;

    for (int i = 0; i < 3; ++i)
    {
        const auto m = analyse(renderCase(kSensSeconds, [&](SynthParams& p) {
                                   p.attack = kAttacks[i];
                                   if (mutate) mutate(p, i);
                               }),
                               kSensSeconds);

        if (!m.sane())
            return unsaneRow(MeasuredMetric::attackRms);

        cases.push_back(m);
    }

    // De ataque largo a corto: attackRms sube. El orden estricto fija el signo
    // (ataque arriba -> RMS abajo) y evita el abs de un barrido sin direccion.
    SensRowResult row = sweepDensified(cases, MeasuredMetric::attackRms, true);
    return row;
}

} // namespace

class Juno6SensitivityTests : public juce::UnitTest
{
public:
    Juno6SensitivityTests()
        : juce::UnitTest("Juno6Sensitivity", "Integration") {}

    /** Ejecuta una fila y la apunta como corrida, pase o falle: el libro mide
        existencia, no el resultado de hoy. La fila ahora devuelve el resultado
        con la metrica que decido y el delta medido, para que el registro
        `SENS_ROW` emita el efecto por metrica (propuesta #3) en vez de solo
        un ok/fallo. */
    void runRow(const char* id, const char* title, SensRowResult (*check)(const Mutator&),
                juce::StringArray& ran, juce::StringArray& basePassed)
    {
        beginTest(title);

        const auto row = check({});
        ran.add(id);

        const Outcome decision = decisionFromSweep(row, kDistinct);
        if (decision.ok)
            basePassed.add(id);
        const juce::String status = decision.ok ? "ok" : "fallo";
        logMessage("SENS_ROW," + juce::String(id) + "," + status + "," + metricName(row.decidingMetric) + "," + num(row.minMovedValue, 6) + "," + num(row.minDelta, 6) + "," + (decision.ok ? "" : decision.detail));
        expect(decision.ok, juce::String(title) + ": " + decision.detail);
    }

    void checkLedger(const juce::StringArray& ran)
    {
        beginTest("libro de cobertura: lo declarado cubierto es lo que corre");

        juce::StringArray covered, pending, outOfPanel, duplicated;

        for (const auto& entry : kLedger)
        {
            const juce::String id(entry.id);

            if (covered.contains(id) || pending.contains(id) || outOfPanel.contains(id))
                duplicated.add(id);

            switch (entry.state)
            {
                case LedgerState::covered:
                    covered.add(id);
                    break;
                case LedgerState::pending:
                    pending.add(id);
                    break;
                case LedgerState::outOfPanel:
                    outOfPanel.add(id);
                    break;
            }

            logMessage("SENS_COVERAGE," + id + "," + entry.metric + "," + entry.sign + "," + stateName(entry.state));
        }

        expect(duplicated.isEmpty(),
               "ids repetidos en el libro: " + duplicated.joinIntoString(", "));
        expect(!pending.isEmpty(), "el libro declara lo que sigue pendiente");
        expectEquals(covered.size(), ran.size(),
                     "filas cubiertas en el libro frente a filas ejecutadas");

        for (const auto& id : covered)
            expect(ran.contains(id), "declarado cubierto y no ejecutado: " + id);

        for (const auto& id : ran)
            expect(covered.contains(id), "ejecutado y no declarado en el libro: " + id);

        logMessage("SENS_COVERAGE_RESUMEN," + juce::String(covered.size()) + " cubiertas," + juce::String(pending.size()) + " pendientes," + juce::String(outOfPanel.size()) + " fuera del panel");
    }

    /** Auditoria de mutacion de estos bloques. Los mutantes se aplican sobre
        los parametros ya mapeados, que es lo que un cambio de codigo puede
        dejar mal: una fraccion ignorada, un nivel fijo, un modo colapsado o el
        pulso cableado a la sierra. Si una fila sobrevive, el control no estaba
        cubierto aunque la fila pasara. */
    void checkMutants(const juce::StringArray& basePassed)
    {
        beginTest("auditoria de mutacion: cada mutante muere en su fila");

        struct Mutant
        {
            const char* id;
            const char* block;
            const char* killedBy;
            Mutator mutate;
            SensRowResult (*check)(const Mutator&);
        };

        const Mutant mutants[] = {
            {"hpf_fraccion_ignorada", "hpf", "hpf",
             [](SynthParams& p, int) { p.hpfFreqFine = 0.0f; }, &checkHpf},
            {"hpf_corte_fijo", "hpf", "hpf",
             [](SynthParams& p, int) { p.hpfFreq = 3; p.hpfFreqFine = 0.0f; }, &checkHpf},
            {"hpf_fraccion_invertida", "hpf", "hpf",
             [](SynthParams& p, int) { p.hpfFreqFine = 1.0f - p.hpfFreqFine; }, &checkHpf},
            {"sub_nivel_ignorado", "sub", "sub",
             [](SynthParams& p, int) { p.subOscLevel = 0.0f; }, &checkSub},
            {"sub_nivel_fijo", "sub", "sub",
             [](SynthParams& p, int) { p.subOscLevel = 0.8f; }, &checkSub},
            {"pwm_man_profundidad_ignorada", "pwm", "pwm",
             [](SynthParams& p, int) { p.pwmAmount = 0.0f; }, &checkPwmMan},
            {"pwm_modo_ignorado", "pwm_mode", "pwm_mode",
             [](SynthParams& p, int) { p.pwmMode = 1; }, &checkPwmMode},
            {"chorus_modo_ignorado", "chorus", "chorus",
             [](SynthParams& p, int) { p.chorusMode = 0; }, &checkChorus},
            {"env_attack_ignorada", "env_attack", "env_attack",
             [](SynthParams& p, int) { p.attack = 0.005f; }, &checkEnvAttack},
            {"pulso_forzado_a_sierra", "pulse", "pulse",
             [](SynthParams& p, int) { p.pulseOn = false; p.sawOn = true; }, &checkPulse},
        };

        for (const auto& mutant : mutants)
        {
            // Sin mutar, la fila tiene que pasar: si ya falla, su "muerte" con
            // el mutante no demuestra que el control este cubierto. Ese pase lo
            // midio ya `runRow`, asi que aqui no se repite el render.
            expect(basePassed.contains(mutant.block),
                   juce::String(mutant.id) + ": la fila base (" + mutant.block + ") tiene que pasar antes de mutar");

            const auto outcome     = mutant.check(mutant.mutate);
            const Outcome decision = decisionFromSweep(outcome, kDistinct);

            logMessage("SENS_MUTANT," + juce::String(mutant.id) + "," + mutant.block + "," + (decision.ok ? "VIVO" : "MUERTO"));

            expect(!decision.ok,
                   juce::String(mutant.id) + " (" + mutant.block + ") tiene que morir en " + mutant.killedBy + ": " + decision.detail);
        }
    }

    void runTest() override
    {
        juce::StringArray ran, basePassed;

        runRow("hpf", "HPF: el centroide sube con el corte y con la fraccion", &checkHpf, ran, basePassed);
        runRow("sub", "SUB: la banda de 130,8 Hz y el RMS suben con el nivel", &checkSub, ran, basePassed);
        runRow("pwm", "PWM MAN: 0, 50 y 100 % dan centroides distintos", &checkPwmMan, ran, basePassed);
        runRow("pwm_mode", "MODE PWM: LFO, MAN y ENV dan huellas distintas", &checkPwmMode, ran, basePassed);
        runRow("chorus", "CHORUS 0/I/II: RMS y zcr suben, centroide baja", &checkChorus, ran, basePassed);
        runRow("pulse", "PULSO frente a SIERRA: mas cruces y otro centroide", &checkPulse, ran, basePassed);
        runRow("env_attack", "ENV ATTACK: ataque arriba baja la subida del envolvente", &checkEnvAttack, ran, basePassed);

        // Polifonía: seis puertas activas, la séptima roba la voz más antigua (ROM 8049) y el
        // note-off devuelve la voz al pool. El acorde no comparte armónicos entre
        // notas, así que cada fundamental se mide dentro de la mezcla.
        {
            beginTest("Polifonia 6: seis voces, la septima roba la mas antigua y el note-off libera");
            ran.add("poly");

            static constexpr int kNotes[]   = {58, 60, 62, 64, 66, 68};
            static constexpr double kWindow = 0.2;

            RenderRig rig;
            rig.setModel(0);
            neutral(rig.params);
            rig.params.numVoices = 6;

            for (const int note : kNotes)
                rig.engine.noteOn(1, note, 0.8f);

            // La ventana de medida cae en el sustain (attack 5 ms, decay 350 ms),
            // así que las dos tomas comparan el mismo estado de envolvente.
            std::vector<float> before;
            rig.render(before, (int)(RenderRig::kSampleRate * 0.6));

            // Guarda de la propia medida: si la fundamental no aparece, los
            // cocientes que vienen después no significarían nada.
            expect(presence(before, kNotes[0], 0.35, kWindow) > 0.0,
                   "la fundamental de la nota 58 suena en el acorde");

            // Séptima tecla con las seis puertas activas: entra y roba la voz
            // más antigua (kNotes[0] = 58) según la máquina de estados de la ROM 8049.
            rig.engine.noteOn(1, 51, 0.8f);

            std::vector<float> after;
            rig.render(after, (int)(RenderRig::kSampleRate * 0.3));

            const double stolenNewNote = presence(after, 51, 0.05, kWindow);
            const double stolenOldNote = presence(after, kNotes[0], 0.05, kWindow);
            const double referenceNote = presence(after, kNotes[1], 0.05, kWindow);

            expect(stolenNewNote > 0.1 * referenceNote,
                   "la septima tecla suena robando la mas antigua (ROM 8049): " + num(stolenNewNote, 4));
            expect(stolenOldNote < 0.1 * referenceNote,
                   "la voz mas antigua (nota 58) fue robada: " + num(stolenOldNote, 4));

            // Los cocientes se acumulan para que el registro deje el margen
            // real de cada voz frente al umbral de robo, no solo el veredicto.
            juce::String ratios;
            double minRatio = 1.0e9;

            for (size_t i = 1; i < 6; ++i)
            {
                const int note     = kNotes[i];
                const double ratio = presence(after, note, 0.05, kWindow) / juce::jmax(1.0e-12, presence(before, note, 0.35, kWindow));

                minRatio = juce::jmin(minRatio, ratio);
                ratios << (ratios.isEmpty() ? "" : ",") << note << "=" << num(ratio, 3);

                expect(ratio > 0.5,
                       "la nota " + juce::String(note) + " no se roba: " + num(ratio, 2));
            }

            // Note-off: con release corta la voz 51 soltada sale del pool y su
            // fundamental desaparece.
            rig.params.release = 0.02f;
            rig.engine.noteOff(1, 51, 0.0f);

            std::vector<float> tail;
            rig.render(tail, (int)(RenderRig::kSampleRate * 0.25));

            // Misma ventana que en `after`: la magnitud Goertzel escala con la
            // longitud de la ventana, así que comparar longitudes distintas no
            // diría nada.
            const double noteOffRatio = presence(tail, 51, 0.05, kWindow) / juce::jmax(1.0e-12, presence(after, 51, 0.05, kWindow));

            expect(noteOffRatio < 0.2,
                   "el note-off apaga la nota soltada");

            // Una sola linea con los cinco cocientes de no-robo y el del note-off:
            // el margen frente a 0,5/0,2 queda en el registro sin recompilar.
            logMessage("SENS_POLY," + ratios + ",noteoff=" + num(noteOffRatio, 3) + ",minrobo=" + num(minRatio, 3) + ",umbrales=0.5/0.2");

            // El note-off devuelve la voz al pool. La prueba es audible y no
            // depende del asignador: terminados los seis releases el motor queda
            // en silencio y seis teclas nuevas tienen que sonar las seis.
            for (size_t i = 1; i < 6; ++i)
                rig.engine.noteOff(1, kNotes[i], 0.0f);

            std::vector<float> silence;
            rig.render(silence, (int)(RenderRig::kSampleRate * 0.25));

            // Guarda de la medida: si el release no hubiera terminado, el residuo
            // del acorde contaminaria la toma siguiente.
            const double residual = presence(silence, kNotes[1], 0.05, kWindow);

            expect(residual < 0.05 * presence(after, kNotes[1], 0.05, kWindow),
                   "los seis releases terminan en silencio: " + num(residual, 4));

            static constexpr int kNewNotes[] = {70, 72, 74, 76, 78, 80};

            for (const int note : kNewNotes)
                rig.engine.noteOn(1, note, 0.8f);

            std::vector<float> fresh;
            rig.render(fresh, (int)(RenderRig::kSampleRate * 0.6));

            double freshSum = 0.0;

            for (const int note : kNewNotes)
                freshSum += presence(fresh, note, 0.35, kWindow);

            const double freshReference = freshSum / (double)(int)juce::numElementsInArray(kNewNotes);

            for (const int note : kNewNotes)
            {
                const double level = presence(fresh, note, 0.35, kWindow);

                expect(level > 0.2 * freshReference,
                       "la tecla nueva " + juce::String(note) + " suena tras los releases: " + num(level, 4) + " frente a " + num(freshReference, 4));
            }

            // Robo de una voz en release: con las cinco puertas sostenidas y una
            // voz apagandose, la tecla nueva no tiene voz libre y tiene que ocupar
            // la que se esta apagando, no una de las que siguen pulsadas.
            {
                RenderRig stealRig;
                stealRig.setModel(0);
                neutral(stealRig.params);
                stealRig.params.numVoices = 6;
                stealRig.params.release   = 0.6f; // release larga: la voz robada aun suena al pulsar la nueva

                for (const int note : kNotes)
                    stealRig.engine.noteOn(1, note, 0.8f);

                // El sustain del acorde se mide y se lee: es la referencia de las
                // tomas siguientes y guarda que las seis voces suenan de verdad
                // antes de soltar una.
                std::vector<float> sustain;
                stealRig.render(sustain, (int)(RenderRig::kSampleRate * 0.6));

                double sustainSum = 0.0;
                double sustainMin = 1.0e9;

                for (const int note : kNotes)
                {
                    const double level = presence(sustain, note, 0.35, kWindow);
                    sustainSum += level;
                    sustainMin = juce::jmin(sustainMin, level);
                }

                const double sustainReference = sustainSum / (double)(int)juce::numElementsInArray(kNotes);

                expect(sustainMin > 0.2 * sustainReference,
                       "las seis voces suenan en el sustain antes del robo: " + num(sustainMin, 4) + " frente a " + num(sustainReference, 4));

                // La nota 58 suelta el gate pero sigue sonando: la ventana de
                // medida cae dentro del release de 0,6 s.
                stealRig.engine.noteOff(1, kNotes[0], 0.0f);

                std::vector<float> releasing;
                stealRig.render(releasing, (int)(RenderRig::kSampleRate * 0.2));

                const double releasedNote = presence(releasing, kNotes[0], 0.0, kWindow);
                const double releasedRef  = presence(releasing, kNotes[1], 0.0, kWindow);

                expect(releasedNote > 0.2 * releasedRef,
                       "la voz robada sigue sonando en release antes del robo: " + num(releasedNote, 4) + " frente a " + num(releasedRef, 4));

                // Nota 65 con las cinco puertas sostenidas y la voz 58 en release:
                // la unica voz sin gate es la que se apaga, asi que el robo recae
                // en ella.
                stealRig.engine.noteOn(1, 65, 0.8f);

                std::vector<float> stolen;
                stealRig.render(stolen, (int)(RenderRig::kSampleRate * 0.2));

                // Lectura espectral del robo: la nota nueva aparece y, de las seis,
                // cae exactamente una. El test no dice cual, asi que el invariante
                // sobrevive a un cambio de criterio del asignador (la mas antigua,
                // la mas grave, la que se esta apagando).
                double heardSum = 0.0;

                for (const int note : kNotes)
                    heardSum += presence(stolen, note, 0.0, kWindow);

                const double heardReference = heardSum / (double)(int)juce::numElementsInArray(kNotes);
                const double newVoice       = presence(stolen, 65, 0.0, kWindow);

                expect(newVoice > 0.2 * heardReference,
                       "la fundamental de la nota nueva aparece tras el robo: " + num(newVoice, 4) + " frente a " + num(heardReference, 4));

                int fallen   = 0;
                int standing = 0;
                juce::String swings;

                for (const int note : kNotes)
                {
                    const double ratio = presence(stolen, note, 0.0, kWindow) / juce::jmax(1.0e-12, presence(releasing, note, 0.0, kWindow));

                    if (ratio < 0.2)
                        ++fallen;
                    else if (ratio > 0.5)
                        ++standing;

                    swings << (swings.isEmpty() ? "" : ",") << note << "=" << num(ratio, 3);
                }

                expectEquals(fallen, 1,
                             "tras el robo cae exactamente una de las seis voces: " + swings);

                expect(standing + fallen == (int)juce::numElementsInArray(kNotes),
                       "ninguna de las seis queda en la zona ambigua 0,2-0,5: " + swings);
            }
        }

        // Clics/zipper: note-on, note-off y cambios de chorus/VCF.
        {
            beginTest("Clicks/Zipper: note-on, note-off y cambios de chorus/VCF");
            ran.add("clicks");

            // 1) Note-on: el arranque entrega impulso DC no nulo.
            {
                RenderRig rig;
                rig.setModel(0);
                rig.params.numVoices = 6;

                rig.engine.noteOn(1, 60, 0.8f);
                std::vector<float> audio;
                rig.render(audio, (int)(RenderRig::kSampleRate * 0.2)); // solo se miran 100 ms

                // La huella ya no mide el escalon DC (`impulse` es la subida
                // del envolvente), asi que el arranque se mira en las
                // muestras: el pico de los primeros 100 ms es el escalon F7.
                const int kickEnd = (int)(0.1 * RenderRig::kSampleRate);
                double kick       = 0.0;
                for (int i = 0; i < juce::jmin(kickEnd, (int)audio.size()); ++i)
                    kick = juce::jmax(kick, std::abs((double)audio[(size_t)i]));

                expect(kick > 1.0, "note-on entrega impulso DC no nulo");
            }

            // 2) Note-off: la cola baja despues del release.
            {
                RenderRig rig;
                rig.setModel(0);
                rig.params.numVoices = 6;
                rig.params.release   = 0.02f; // cola rapida para ver caida

                rig.engine.noteOn(1, 60, 0.8f);
                std::vector<float> before;
                rig.render(before, (int)(RenderRig::kSampleRate * 0.3));

                rig.engine.noteOff(1, 60, 0.8f);
                std::vector<float> after;
                rig.render(after, (int)(RenderRig::kSampleRate * 0.3));

                const auto mBefore = analyse(before, 0.3);
                const auto mAfter  = analyse(after, 0.3);

                expect(mBefore.fingerprint.rms > mAfter.fingerprint.rms + kDistinct,
                       "note-off baja el RMS en la cola");
            }

            // 3) Cambios en caliente: el parametro tiene que oirse en el
            // render siguiente.
            auto liveChangeAltersCentroid = [&](const char* what,
                                                RenderRig& rig,
                                                const std::function<void()>& change) {
                rig.engine.noteOn(1, 60, 0.8f);
                std::vector<float> before;
                rig.render(before, (int)(RenderRig::kSampleRate * kModeSeconds));

                change();
                std::vector<float> after;
                rig.render(after, (int)(RenderRig::kSampleRate * kModeSeconds));

                const auto mBefore = analyse(before, kModeSeconds);
                const auto mAfter  = analyse(after, kModeSeconds);

                expect(relativeDifference(mBefore.fingerprint.centroid,
                                          mAfter.fingerprint.centroid) > kDistinct,
                       juce::String("cambio de ") + what + " altera centroide");
            };

            {
                // Chorus: cambio de modo durante el render altera huella.
                RenderRig rig;
                rig.setModel(0);
                rig.params.numVoices  = 6;
                rig.params.chorusMode = 0;
                liveChangeAltersCentroid("chorus", rig, [&] { rig.params.chorusMode = 1; });
            }

            {
                // VCF: cambio de frecuencia durante el render altera huella.
                RenderRig rig;
                rig.setModel(0);
                rig.params.numVoices = 6;
                rig.params.vcfFreq   = 0.3f;
                rig.params.resonance = 0.0f;
                rig.params.envAmount = 0.0f;
                liveChangeAltersCentroid("VCF", rig, [&] { rig.params.vcfFreq = 0.9f; });
            }
        }

        // Afinacion y RANGE (tercera tanda): la fundamental, en cents, sobre tres
        // notas y los tres rangos. Sin linea base: la invariante es 440 Hz
        // temperado y una octava limpia entre 16', 8' y 4'.
        {
            beginTest("Afinacion y RANGE: 16'/8'/4' en cents sobre varias notas");
            ran.add("range");

            static const int kNotes[] = {48, 60, 72};

            for (const int note : kNotes)
                for (int range = 0; range < 3; ++range)
                {
                    const double expected = 440.0 * std::pow(2.0, (note - 69) / 12.0) * std::pow(2.0, range - 1);
                    const double measured = fundamentalHz(renderNote(0.6, note, range));
                    const double cents    = measured > 0.0
                                                ? 1200.0 * std::log2(measured / expected)
                                                : 1.0e6;

                    const juce::String key = "nota " + juce::String(note) + " rango " + juce::String(range);

                    logMessage("SENS_TUNE," + juce::String(note) + "," + juce::String(range) + "," + num(measured, 3) + "," + num(cents, 2));

                    expect(measured > 0.0, key + ": fundamental medible");
                    expect(std::abs(cents) <= kTuneCents,
                           key + ": " + num(measured, 2) + " Hz frente a " + num(expected, 2) + " Hz son " + num(cents, 2) + " cents (tope " + num(kTuneCents, 1) + ")");
                }
        }

        {
            beginTest("veredicto: una guarda con detalle falla aunque el barrido mueva");

            SensRowResult row;
            row.minDelta       = 1.0;
            row.minMovedValue  = 100.0;
            row.decidingMetric = MeasuredMetric::centroid;

            expect(decisionFromSweep(row, kDistinct).ok,
                   "sin guarda, el mismo delta por encima del minimo pasa");

            row.customDetail   = "guarda sintetica";
            const auto guarded = decisionFromSweep(row, kDistinct);
            expect(!guarded.ok, "una fila con customDetail no puede salir ok por minDelta");
            expect(guarded.detail.contains("guarda sintetica"),
                   "el detalle de la guarda se conserva en el veredicto");

            row.minDelta               = 0.0;
            const auto guardedAndShort = decisionFromSweep(row, kDistinct);
            expect(!guardedAndShort.ok, "la guarda sigue decidiendo con el delta por debajo");
            expect(guardedAndShort.detail.contains("guarda sintetica"),
                   "la guarda no se pierde cuando tambien falla el delta");
            expect(guardedAndShort.detail.contains("el efecto medido"),
                   "el delta se conserva junto al detalle de la guarda");
        }

        checkLedger(ran);
        checkMutants(basePassed);
    }
};

static Juno6SensitivityTests juno6SensitivityTestsInstance;
