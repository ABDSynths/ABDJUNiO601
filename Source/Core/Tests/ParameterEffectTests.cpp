/**
 * ParameterEffectTests — "el parametro hace algo".
 *
 * El layout declara 84 parametros y hasta ahora nadie comprobaba que mover uno
 * cambie la salida: un parametro podia quedarse sin lector en el DSP (el caso
 * de `vcfFbScale`, que la calibracion declaraba y `JunoVCF` ignoraba) y la
 * unica forma de enterarse era leer el codigo. Este test recorre los IDs del
 * layout real (`JunoParameters::createLayout()`, el mismo APVTS del plugin),
 * pone cada uno al 0 % y al 100 % de su rango normalizado y compara las dos
 * tiradas del motor completo. Si la salida es identica byte a byte, el
 * parametro no hace nada: o esta en `kNoEffect` con su razon, o el test falla
 * nombrandolo.
 *
 * Por que comparar contra otra tirada del mismo rig y no contra una linea
 * base: el rig es determinista (semillas fijas en el motor, mismo numero de
 * bloques), asi que un parametro vivo da una diferencia pequena pero distinta
 * de cero, y uno muerto da exactamente la misma muestra. No hay tolerancia que
 * ajustar ni baseline que regenerar cuando cambia la fidelidad del motor.
 *
 * La lista blanca no es un aparcamiento: cada entrada dice POR QUE el rig no
 * puede oirla. Las que no dependen del rig sino de que nadie lee el campo
 * (modelPoly) se marcan como hallazgo, que es justo lo que este test viene a
 * sacar a la luz.
 */

#include "../JunoEngine.h"
#include "../ParameterLayout.h"
#include "../SynthParams.h"
#include "ArpModelGate.h"
#include <JuceHeader.h>
#include <cmath>
#include <cstdio>
#include <limits>
#include <vector>

namespace
{

/** El motor lee `chorusMode`, no los dos botones: el processor deriva el modo
    antes de llamar (ProcessorState.cpp). El rig hace lo mismo para que
    chorus1/chorus2 tengan el efecto que tienen en el plugin. */
void applyChorusButtons(SynthParams& p)
{
    p.chorusMode = (p.chorus1 && p.chorus2) ? 3 : (p.chorus2 ? 2 : (p.chorus1 ? 1 : 0));
}

/**
 * Rig del sondeo: motor completo, sin dispositivo de audio, con un patch base
 * que enciende a proposito las funciones de las que dependen otros parametros
 * (coro, arp, eco, unisono, portamento, bender), para que mover un parametro
 * "de segundo nivel" (chorusMix, delayBass, arpMode...) se pueda oir.
 *
 * Dos eventos de nota: el segundo es el que hace audible el portamento, que
 * solo actua al pasar de una nota a otra con el glide ya activo.
 */
struct Rig
{
    static constexpr double kSampleRate = 48000.0;
    static constexpr int kBlock         = 512;
    static constexpr double kFirstNote  = 0.12; // tres notas + una segunda frase
    static constexpr double kHold       = 0.25;
    static constexpr double kTail       = 0.20; // release y cola del eco

    const int notes[4] = {48, 55, 60, 72};

    JunoEngine engine;
    SynthParams params;

    Rig()
    {
        // Super Six: es el unico modo en el que existen a la vez arp y eco, y
        // asi el barrido cubre tambien esos parametros en los builds fijos.
        engine.setTargetModel(0);
        engine.prepare(kSampleRate, kBlock);
        engine.setHostInfo(120.0, true, 0.0);

        params.modelDCO    = 2;
        params.modelHPF    = 2;
        params.modelVCF    = 2;
        params.modelADSR   = 2;
        params.modelChorus = 2;
        params.modelPoly   = 2;
        params.modelPorta  = 2;
        params.modelUnison = 2;
        params.modelArp    = 0;

        // DCO / mezcla
        params.dcoRange    = 1;
        params.sawOn       = true;
        params.pulseOn     = true;
        params.pwmAmount   = 0.5f;
        params.pwmMode     = 0;
        params.subOscLevel = 0.3f;
        params.noiseLevel  = 0.1f;

        // LFO
        params.lfoToDCO = 0.3f;
        params.lfoToVCF = 0.25f;
        params.lfoRate  = 0.5f;
        params.lfoDelay = 0.3f;

        // VCF / VCA / envolvente
        params.vcfFreq      = 0.7f;
        params.resonance    = 0.25f;
        params.envAmount    = 0.45f;
        params.kybdTracking = 0.5f;
        params.vcfPolarity  = 0;
        params.vcaMode      = 0;
        params.vcaLevel     = 0.8f;
        params.attack       = 0.01f;
        params.decay        = 0.25f;
        params.sustain      = 0.7f;
        params.release      = 0.15f;

        // Coro: encendido para que chorusMix y chorusHiss tengan donde actuar
        params.chorus1    = true;
        params.chorus2    = false;
        params.chorusMix  = 0.5f;
        params.chorusHiss = 1.0f;
        applyChorusButtons(params);

        // Performance
        params.polyMode          = 3; // unisono: numVoices, unisonWidth y modelUnison viven
        params.numVoices         = 6;
        params.unisonDetune      = 0.3f;
        params.unisonStereoWidth = 0.3f;
        params.velocitySens      = 0.5f;
        params.portamentoOn      = true;
        params.portamentoTime    = 0.5f;
        params.portamentoLegato  = false;
        params.benderValue       = 0.5f;
        params.benderToDCO       = 0.5f;
        params.benderToVCF       = 0.2f;
        params.benderToLFO       = 0.2f;
        params.benderRange       = 2;
        params.tune              = 0.0f;

        // Arpegiador
        params.arpEnabled  = true;
        params.arpMode     = 0;
        params.arpRange    = 1;
        params.arpRate     = 1.0f; // maxima: la secuencia da varias vueltas en la tirada
        params.arpSync     = false;
        params.arpDivision = 6;
        params.arpHold     = false;

        // Eco de cinta (Super Six)
        params.delayEnabled      = true;
        params.delaySetting      = 10; // H1+H2+H3 + reverb: eco y reverb a la vez
        params.delayRepeatRate   = 0.5f;
        params.delayIntensity    = 0.5f;
        params.delayBass         = 0.5f;
        params.delayTreble       = 0.5f;
        params.delayReverbVol    = 0.4f;
        params.delayEchoVol      = 0.6f;
        params.delayEchoCancel   = false;
        params.delaySyncEnabled  = false;
        params.delaySyncDivision = 2;
        params.delayReverbType   = 1;
        params.delayWowFlutter   = 0.4f;
        params.delayReverbDecay  = 0.5f;
        params.delayEchoIsolator = 0.5f;

        params.masterVolume = 0.3f;
        params.lowCpuMode   = false;

        // El suelo de ruido no es un parametro: fuera, para que la comparacion
        // hable solo de lo que mueve el usuario.
        params.noiseFloorMul  = 0.0f;
        params.mainsRippleMul = 0.0f;
    }

    std::vector<float> render()
    {
        juce::AudioBuffer<float> buffer(2, kBlock);
        std::vector<float> out;
        out.reserve((size_t)(kSampleRate * (kFirstNote + kHold + kTail)) + 2 * kBlock);

        // Calentamiento: el motor cachea arpEnabled dentro de process(), y una
        // tecla anterior a esa cache entraria por la via polifonica en vez de
        // por el arpegiador.
        buffer.clear();
        engine.process(params, buffer, kBlock, false, abd::synth::LfoTriggerMode::kAuto);

        for (int i = 0; i < 3; ++i)
            engine.noteOn(1, notes[i], 0.8f);
        renderSeconds(buffer, out, kFirstNote);

        engine.noteOn(1, notes[3], 0.8f); // segunda frase: el portamento se oye aqui
        renderSeconds(buffer, out, kHold);

        for (int note : notes)
            engine.noteOff(1, note, 0.0f);
        renderSeconds(buffer, out, kTail);

        return out;
    }

    void renderSeconds(juce::AudioBuffer<float>& buffer, std::vector<float>& out, double seconds)
    {
        int remaining = (int)(kSampleRate * seconds);

        while (remaining > 0)
        {
            const int n = juce::jmin(kBlock, remaining);
            buffer.clear();
            engine.process(params, buffer, n, false, abd::synth::LfoTriggerMode::kAuto);

            for (int i = 0; i < n; ++i)
                out.push_back(0.5f * (buffer.getSample(0, i) + buffer.getSample(1, i)));

            remaining -= n;
        }
    }
};

/** Mayor diferencia absoluta muestra a muestra; infinito si la tirada cambia
    de longitud (no deberia: el rig fija los bloques). */
float maxDifference(const std::vector<float>& a, const std::vector<float>& b)
{
    if (a.size() != b.size())
        return std::numeric_limits<float>::infinity();

    float maxDiff = 0.0f;
    for (size_t i = 0; i < a.size(); ++i)
        maxDiff = juce::jmax(maxDiff, std::abs(a[i] - b[i]));

    return maxDiff;
}

/** Un parametro del layout y como se copia su valor real a SynthParams. */
struct Probe
{
    const char* id;
    void (*apply)(SynthParams&, float);
};

/** Los 84 IDs, en el orden del layout. Un ID nuevo sin fila aqui (ni en la
    lista blanca) hace fallar el test: el barrido no puede quedarse corto. */
const Probe kProbes[] = {
    {"dcoRange", [](SynthParams& p, float v) {
         p.dcoRange = (int)std::lround(v);
     }},
    {"sawOn", [](SynthParams& p, float v) {
         p.sawOn = v > 0.5f;
     }},
    {"pulseOn", [](SynthParams& p, float v) {
         p.pulseOn = v > 0.5f;
     }},
    {"pwm", [](SynthParams& p, float v) {
         p.pwmAmount = v;
     }},
    {"pwmMode", [](SynthParams& p, float v) {
         p.pwmMode = (int)std::lround(v);
     }},
    {"subOsc", [](SynthParams& p, float v) {
         p.subOscLevel = v;
     }},
    {"noise", [](SynthParams& p, float v) {
         p.noiseLevel = v;
     }},
    {"lfoToDCO", [](SynthParams& p, float v) {
         p.lfoToDCO = v;
     }},
    {"hpfFreq", [](SynthParams& p, float v) {
         p.hpfFreq = (int)std::lround(v);
     }},
    {"vcfFreq", [](SynthParams& p, float v) {
         p.vcfFreq = v;
     }},
    {"resonance", [](SynthParams& p, float v) {
         p.resonance = v;
     }},
    {"unisonWidth", [](SynthParams& p, float v) {
         p.unisonStereoWidth = v;
     }},
    {"unisonDetune", [](SynthParams& p, float v) {
         p.unisonDetune = v;
     }},
    {"chorusMix", [](SynthParams& p, float v) {
         p.chorusMix = v;
     }},
    {"vcfPolarity", [](SynthParams& p, float v) {
         p.vcfPolarity = (int)std::lround(v);
     }},
    {"kybdTracking", [](SynthParams& p, float v) {
         p.kybdTracking = v;
     }},
    {"envAmount", [](SynthParams& p, float v) {
         p.envAmount = v;
     }},
    {"lfoToVCF", [](SynthParams& p, float v) {
         p.lfoToVCF = v;
     }},
    {"vcaMode", [](SynthParams& p, float v) {
         p.vcaMode = (int)std::lround(v);
     }},
    {"vcaLevel", [](SynthParams& p, float v) {
         p.vcaLevel = v;
     }},
    {"attack", [](SynthParams& p, float v) {
         p.attack = v;
     }},
    {"decay", [](SynthParams& p, float v) {
         p.decay = v;
     }},
    {"sustain", [](SynthParams& p, float v) {
         p.sustain = v;
     }},
    {"release", [](SynthParams& p, float v) {
         p.release = v;
     }},
    {"lfoRate", [](SynthParams& p, float v) {
         p.lfoRate = v;
     }},
    {"lfoDelay", [](SynthParams& p, float v) {
         p.lfoDelay = v;
     }},
    {"chorus1", [](SynthParams& p, float v) {
         p.chorus1 = v > 0.5f;
         applyChorusButtons(p);
     }},
    {"chorus2", [](SynthParams& p, float v) {
         p.chorus2 = v > 0.5f;
         applyChorusButtons(p);
     }},
    {"polyMode", [](SynthParams& p, float v) {
         p.polyMode = (int)std::lround(v);
     }},
#if JUNO_TARGET_MODEL == 0 || JUNO_TARGET_MODEL == 1
    // El glide es del 106: GET_MODEL_PORTA solo vale 2 en el 106 y en el hibrido.
    {"portamentoTime", [](SynthParams& p, float v) {
         p.portamentoTime = v;
     }},
    {"portamentoOn", [](SynthParams& p, float v) {
         p.portamentoOn = v > 0.5f;
     }},
#endif
    {"bender", [](SynthParams& p, float v) {
         p.benderValue = v;
     }},
    {"benderToDCO", [](SynthParams& p, float v) {
         p.benderToDCO = v;
     }},
    {"benderToVCF", [](SynthParams& p, float v) {
         p.benderToVCF = v;
     }},
    {"tune", [](SynthParams& p, float v) {
         p.tune = v;
     }},
    {"masterVolume", [](SynthParams& p, float v) {
         p.masterVolume = v;
     }},
    {"benderRange", [](SynthParams& p, float v) {
         p.benderRange = (int)std::lround(v);
     }},
    {"velocitySens", [](SynthParams& p, float v) {
         p.velocitySens = v;
     }},
    {"numVoices", [](SynthParams& p, float v) {
         p.numVoices = (int)std::lround(v);
     }},
    {"chorusHiss", [](SynthParams& p, float v) {
         p.chorusHiss = v;
     }},
    {"lowCpuMode", [](SynthParams& p, float v) {
         p.lowCpuMode = v > 0.5f;
     }},

#if JUNO_TARGET_MODEL == 0
    // En el hibrido el routing por preset es real: GET_MODEL_* lee estos campos.
    {"modelDCO", [](SynthParams& p, float v) {
         p.modelDCO = (int)std::lround(v);
     }},
    {"modelHPF", [](SynthParams& p, float v) {
         p.modelHPF = (int)std::lround(v);
     }},
    {"modelVCF", [](SynthParams& p, float v) {
         p.modelVCF = (int)std::lround(v);
     }},
    {"modelADSR", [](SynthParams& p, float v) {
         p.modelADSR = (int)std::lround(v);
     }},
    {"modelPorta", [](SynthParams& p, float v) {
         p.modelPorta = (int)std::lround(v);
     }},
    {"modelUnison", [](SynthParams& p, float v) {
         p.modelUnison = (int)std::lround(v);
     }},
    {"modelArp", [](SynthParams& p, float v) {
         p.modelArp = (int)std::lround(v);
     }},
#endif

    {"arpEnabled", [](SynthParams& p, float v) {
         p.arpEnabled = v > 0.5f;
     }},
    {"arpMode", [](SynthParams& p, float v) {
         p.arpMode = (int)std::lround(v);
     }},
    {"arpRange", [](SynthParams& p, float v) {
         p.arpRange = (int)std::lround(v);
     }},
    {"arpRate", [](SynthParams& p, float v) {
         p.arpRate = v;
     }},
    {"arpSync", [](SynthParams& p, float v) {
         p.arpSync = v > 0.5f;
     }},
    {"arpHold", [](SynthParams& p, float v) {
         p.arpHold = v > 0.5f;
     }},

    {"delayEnabled", [](SynthParams& p, float v) {
         p.delayEnabled = v > 0.5f;
     }},
    {"delaySetting", [](SynthParams& p, float v) {
         p.delaySetting = (int)std::lround(v);
     }},
    {"delayRepeatRate", [](SynthParams& p, float v) {
         p.delayRepeatRate = v;
     }},
    {"delayIntensity", [](SynthParams& p, float v) {
         p.delayIntensity = v;
     }},
    {"delayBass", [](SynthParams& p, float v) {
         p.delayBass = v;
     }},
    {"delayTreble", [](SynthParams& p, float v) {
         p.delayTreble = v;
     }},
    {"delayReverbVol", [](SynthParams& p, float v) {
         p.delayReverbVol = v;
     }},
    {"delayEchoVol", [](SynthParams& p, float v) {
         p.delayEchoVol = v;
     }},
    {"delayEchoCancel", [](SynthParams& p, float v) {
         p.delayEchoCancel = v > 0.5f;
     }},
    {"delaySyncEnabled", [](SynthParams& p, float v) {
         p.delaySyncEnabled = v > 0.5f;
     }},
    {"delayReverbType", [](SynthParams& p, float v) {
         p.delayReverbType = (int)std::lround(v);
     }},
    {"delayWowFlutter", [](SynthParams& p, float v) {
         p.delayWowFlutter = v;
     }},
    {"delayReverbDecay", [](SynthParams& p, float v) {
         p.delayReverbDecay = v;
     }},
    {"delayEchoIsolator", [](SynthParams& p, float v) {
         p.delayEchoIsolator = v;
     }},
};

/** Parametros que este rig no puede oir, con la razon por la que no. */
struct NoEffect
{
    const char* id;
    const char* reason;
};

const NoEffect kNoEffect[] = {
    {"hpfFreqFine",
     "solo el Juno-6 tiene potenciometro continuo de HPF; en el 60/106 manda hpfFreq"},
    {"thermalDrift",
     "el motor lo sobrescribe cada bloque con el generador de deriva (updateThermalDrift): "
     "HALLAZGO, el deslizador no llega al DSP"},
    {"portamentoLegato",
     "solo recorta el glide en mono/legato; el rig sondea en unisono, donde la segunda "
     "nota ya es legato"},
    {"midiOut", "es salida MIDI, no audio: la consume el processor"},
    {"midiChannel", "es filtrado de entrada MIDI, no audio: la consume el processor"},
    {"midiFunction", "es la funcion del interruptor MIDI del panel: la consume el processor"},
    {"memoryProtect", "proteccion de escritura de memoria: la consume PresetManager/UI"},
    {"lcdBrightness", "brillo del LCD: es UI pura"},
    {"sustainInverted", "la inversion del pedal se aplica antes de handleSustain(); el rig no "
                        "pisa el pedal"},
    {"lfoTrig", "es un pulsador momentaneo: el trigger viaja como argumento de process(), no "
                "como valor de SynthParams"},
    {"aftertouchToVCF", "el rig no genera aftertouch (currentAftertouch se queda en 0)"},
    {"benderToLFO",
     "el processor lo suma a lfoToDCO antes de llamar al motor (ProcessorState.cpp), asi que el "
     "valor de SynthParams que ve el motor ya lo incluye"},
    {"arpDivision", "solo se usa con arpSync, y el rig sondea el arp en modo libre"},
    {"delaySyncDivision", "solo se usa con delaySyncEnabled, que el rig mantiene apagado"},

#if JUNO_TARGET_MODEL == 2 || JUNO_TARGET_MODEL == 3
    {"portamentoOn", "GET_MODEL_PORTA no vale 2 en este build: el portamento es del 106"},
    {"portamentoTime", "GET_MODEL_PORTA no vale 2 en este build: el portamento es del 106"},
#endif

#if JUNO_TARGET_MODEL != 0
    // En un build de modelo fijo GET_MODEL_* son constantes: el parametro existe
    // en el APVTS pero el routing no lo mira (igual que en ProcessorState.cpp).
    {"modelDCO", "build de modelo fijo: GET_MODEL_DCO no lee el parametro"},
    {"modelHPF", "build de modelo fijo: GET_MODEL_HPF no lee el parametro"},
    {"modelVCF", "build de modelo fijo: GET_MODEL_VCF no lee el parametro"},
    {"modelADSR", "build de modelo fijo: GET_MODEL_ADSR no lee el parametro"},
    {"modelChorus", "build de modelo fijo: GET_MODEL_CHORUS no lee el parametro"},
    {"modelPorta", "build de modelo fijo: GET_MODEL_PORTA no lee el parametro"},
    {"modelUnison", "build de modelo fijo: GET_MODEL_UNISON no lee el parametro"},
    {"modelArp", "build de modelo fijo: arpAllowed() no depende del parametro"},
    {"modelPoly", "build de modelo fijo: GET_MODEL_POLY no lee el parametro"},
#else
    {"modelPoly",
     "HALLAZGO: nadie consulta GET_MODEL_POLY (el modo de voces sale directo de polyMode)"},
    {"modelChorus",
     "applyChorus() ignora el modelo: los tres Juno llevan coro hardware y el modo sale de "
     "chorus1/chorus2"},
#endif
};

/** Host minimo para el APVTS, igual que en ParameterLayoutTests: el procesador
    real arrastra UI/WebView y no forma parte de este target. */
struct LayoutFixture
{
    juce::AudioProcessorGraph host;
    juce::AudioProcessorValueTreeState apvts{host, nullptr, "Parameters",
                                             JunoParameters::createLayout()};
};

} // namespace

class ParameterEffectTests final : public juce::UnitTest
{
public:
    ParameterEffectTests()
        : juce::UnitTest("Parameter Effect", "Integration") {}

    void runTest() override
    {
        beginTest("cada parametro registrado mueve la salida o esta en la lista blanca");

        const LayoutFixture fixture;

        // Contrato de cobertura: el barrido y la lista blanca juntos tienen que
        // nombrar cada ID del layout exactamente una vez. Un parametro nuevo
        // obliga a decidir: se sondea o se razona por que no.
        juce::StringArray layoutIds;
        for (const auto* parameter : fixture.host.getParameters())
            if (const auto* ranged = dynamic_cast<const juce::RangedAudioParameter*>(parameter))
                layoutIds.add(ranged->paramID);

        juce::StringArray swept;

        for (const auto& probe : kProbes)
        {
            if (!layoutIds.contains(probe.id))
                expect(false, juce::String("el sondeo nombra '") + probe.id + "', que no esta en el layout");

            if (swept.contains(probe.id))
                expect(false, juce::String("'") + probe.id + "' se sondea dos veces");

            swept.add(probe.id);
        }

        juce::StringArray excused;

        for (const auto& entry : kNoEffect)
        {
            if (!layoutIds.contains(entry.id))
                expect(false, juce::String("la lista blanca nombra '") + entry.id + "', que no esta en el layout");

            if (excused.contains(entry.id))
                expect(false, juce::String("'") + entry.id + "' esta dos veces en la lista blanca");

            if (swept.contains(entry.id))
                expect(false, juce::String("'") + entry.id + "' se sondea y ademas esta en la lista blanca");

            excused.add(entry.id);
        }

        juce::StringArray uncovered;

        for (const auto& id : layoutIds)
            if (!swept.contains(id) && !excused.contains(id))
                uncovered.add(id);

        expect(uncovered.isEmpty(),
               "parametros del layout que ni se sondean ni estan en la lista blanca: " + uncovered.joinIntoString(", "));

        // El barrido.
        for (const auto& probe : kProbes)
        {
            auto* parameter = fixture.apvts.getParameter(probe.id);

            if (parameter == nullptr)
            {
                expect(false, juce::String("no hay parametro '") + probe.id + "' en el APVTS");
                continue;
            }

            // 0 % y 100 % del rango normalizado, tal cual: es la posicion del
            // deslizador, no el valor real (los enteros 1..12 no empiezan en 0).
            const float low  = parameter->convertFrom0to1(0.0f);
            const float high = parameter->convertFrom0to1(1.0f);

            Rig lowRig, highRig;
            probe.apply(lowRig.params, low);
            probe.apply(highRig.params, high);

            const auto lowAudio  = lowRig.render();
            const auto highAudio = highRig.render();
            const float distance = maxDifference(lowAudio, highAudio);

            std::printf("PARAM %-20s 0%%=%.6g 100%%=%.6g distancia=%.3g\n", probe.id,
                        (double)low, (double)high, (double)distance);

            // Un parametro vivo cambia al menos una muestra; uno muerto repite
            // la tirada exacta. El umbral solo descarta el ruido de coma
            // flotante, no un efecto pequeno pero real.
            expect(distance > 1.0e-6f,
                   juce::String("'") + probe.id + "' no cambia la salida entre el 0 % y el 100 %: o el DSP no lo lee, o "
                                                  "falta en la lista blanca con su razon");
        }
    }
};

static ParameterEffectTests parameterEffectTestsInstance;
