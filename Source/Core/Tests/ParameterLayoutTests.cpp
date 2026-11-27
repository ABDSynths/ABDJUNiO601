/**
 * Contrato del layout APVTS con INFORME_AUDITORIA_J60_J6.md §11.4.
 *
 * El informe fija dos cosas que no deben envejecer en silencio:
 *  - el conjunto exacto de 84 IDs de parametro del layout, en su orden;
 *  - 27 parametros de patch del Juno-60 (26 del panel + hpfFreqFine).
 *
 * El test consume `JunoParameters::createLayout()`, la misma funcion con la que
 * PluginProcessor construye su APVTS (la guarda de cableado de abajo lo fija),
 * sin instanciar el procesador ni la UI.
 *
 * Los 27 IDs de patch del 60 se listan aqui y no se parsean del informe: la tabla
 * no es maquina-legible y expandir su tramo `attack`..`release` con el propio orden
 * esperado daba por bueno cualquier reordenamiento.
 */

#include "../Synth/JunoDCO.h"
#include "ParameterLayout.h"
#include "TestRepoFile.h"

#include <JuceHeader.h>
#include <array>

namespace
{
/** Host minimo para crear un APVTS: el procesador real arrastra UI/WebView y no
    forma parte de este target, y un AudioProcessor vacio solo necesita el
    grafo que ya trae JUCE. */
struct LayoutFixture
{
    juce::AudioProcessorGraph host;
    juce::AudioProcessorValueTreeState apvts{host, nullptr, "Parameters",
                                             JunoParameters::createLayout()};

    juce::StringArray ids() const
    {
        juce::StringArray out;
        for (const auto* parameter : host.getParameters())
            if (const auto* ranged = dynamic_cast<const juce::RangedAudioParameter*>(parameter))
                out.add(ranged->paramID);
        return out;
    }
};
/** Fuente C++ sin comentarios.
 *
 *  La guarda de cableado mira la fuente de `PluginProcessor.cpp`, y un
 *  comentario no es codigo: uno que mencione `addParameter(` no puede hacer
 *  fallar la comprobacion, ni otro que nombre `createParameterLayout()` puede
 *  dar por buena una llamada que no existe. Cada comentario se sustituye por un
 *  espacio para no unir tokens, y se respetan cadenas y caracteres literales,
 *  donde `//` no abre comentario.
 */
juce::String sourceWithoutComments(const juce::String& text)
{
    enum class State
    {
        code,
        lineComment,
        blockComment,
        quoted
    };

    juce::String out;
    State state        = State::code;
    juce_wchar closing = 0;

    for (int i = 0; i < text.length(); ++i)
    {
        const juce_wchar ch   = text[i];
        const juce_wchar next = (i + 1 < text.length()) ? text[i + 1] : 0;

        switch (state)
        {
            case State::code:
                if (ch == '/' && next == '/')
                {
                    state = State::lineComment;
                    out += ' ';
                    ++i;
                }
                else if (ch == '/' && next == '*')
                {
                    state = State::blockComment;
                    out += ' ';
                    ++i;
                }
                else
                {
                    out += ch;

                    if (ch == '"' || ch == '\'')
                    {
                        closing = ch;
                        state   = State::quoted;
                    }
                }
                break;

            case State::lineComment:
                if (ch == '\n' || ch == '\r')
                    state = State::code;
                break;

            case State::blockComment:
                if (ch == '*' && next == '/')
                {
                    state = State::code;
                    ++i;
                }
                break;

            case State::quoted:
                out += ch;

                if (ch == '\\' && i + 1 < text.length())
                    out += text[++i];
                else if (ch == closing)
                    state = State::code;
                break;
        }
    }

    return out;
}

} // namespace

class ParameterLayoutTests final : public juce::UnitTest
{
public:
    ParameterLayoutTests()
        : juce::UnitTest("Parameter Layout Contract", "Integration") {}

    void runTest() override
    {
        beginTest("84 IDs exactos y 27 de patch del Juno-60");

        const LayoutFixture fixture;
        const auto ids = fixture.ids();

        // Contrato completo de INFORME §11.4: los 84 IDs, en el orden en que
        // createLayout() los declara. El array fija el recuento al compilar.
        const std::array<const char*, 84> layoutIds = {
            "dcoRange", "sawOn", "pulseOn", "pwm",
            "pwmMode", "subOsc", "noise", "lfoToDCO",
            "hpfFreq", "hpfFreqFine", "vcfFreq", "resonance",
            "thermalDrift", "unisonWidth", "unisonDetune", "chorusMix",
            "vcfPolarity", "kybdTracking", "envAmount", "lfoToVCF",
            "vcaMode", "vcaLevel", "attack", "decay",
            "sustain", "release", "lfoRate", "lfoDelay",
            "chorus1", "chorus2", "polyMode", "portamentoTime",
            "portamentoOn", "portamentoLegato", "bender", "benderToDCO",
            "benderToVCF", "benderToLFO", "tune", "midiOut",
            "memoryProtect", "masterVolume", "lfoTrig", "midiChannel",
            "benderRange", "velocitySens", "lcdBrightness", "numVoices",
            "sustainInverted", "arpHold", "chorusHiss", "midiFunction",
            "aftertouchToVCF", "lowCpuMode", "modelDCO", "modelHPF",
            "modelVCF", "modelADSR", "modelChorus", "modelArp",
            "modelPoly", "modelPorta", "modelUnison", "arpEnabled",
            "arpMode", "arpRange", "arpRate", "arpSync",
            "arpDivision", "delayEnabled", "delaySetting", "delayRepeatRate",
            "delayIntensity", "delayBass", "delayTreble", "delayReverbVol",
            "delayEchoVol", "delayEchoCancel", "delaySyncEnabled", "delaySyncDivision",
            "delayReverbType", "delayWowFlutter", "delayReverbDecay", "delayEchoIsolator"};

        juce::StringArray layoutOrder;
        for (const char* id : layoutIds)
            layoutOrder.add(id);

        // Un ID de mas cambia el recuento, uno de menos o movido aparece en la
        // primera posicion distinta y un repetido tambien rompe el recuento: con
        // comparar la secuencia basta. El mensaje dice ademas que falta y sobra.
        int firstDiff = 0;
        while (firstDiff < layoutOrder.size() && firstDiff < ids.size() && ids[firstDiff] == layoutOrder[firstDiff])
            ++firstDiff;

        const bool sameIds = firstDiff == layoutOrder.size() && ids.size() == layoutOrder.size();

        if (!sameIds)
        {
            juce::StringArray missing, extra;

            for (const auto& id : layoutOrder)
                if (!ids.contains(id))
                    missing.add(id);

            for (const auto& id : ids)
                if (!layoutOrder.contains(id))
                    extra.add(id);

            juce::String detail;

            if (firstDiff < ids.size() && firstDiff < layoutOrder.size())
                detail = "posicion " + juce::String(firstDiff) + ": layout " + ids[firstDiff] + ", contrato " + layoutOrder[firstDiff] + ". ";

            expect(false, "el layout no coincide con el contrato (INFORME 11.4): " + detail + "faltan [" + missing.joinIntoString(", ") + "], sobran [" + extra.joinIntoString(", ") + "]");
        }

        // Los 27 IDs de patch del Juno-60 que fija INFORME 11.4: los 26 campos del
        // panel mas `hpfFreqFine`. El layout no los marca, asi que esta lista es el
        // contrato; si uno desaparece o se escribe mal, el test lo dice.
        const std::array<const char*, 27> j60PatchIds = {
            "dcoRange", "lfoRate", "lfoDelay", "lfoTrig",
            "lfoToDCO", "pwm", "pwmMode", "pulseOn",
            "sawOn", "subOsc", "noise", "hpfFreq",
            "vcfFreq", "resonance", "vcfPolarity", "envAmount",
            "lfoToVCF", "kybdTracking", "vcaMode", "vcaLevel",
            "attack", "decay", "sustain", "release",
            "chorus1", "chorus2", "hpfFreqFine"};

        juce::StringArray patchIds;

        for (const char* id : j60PatchIds)
            patchIds.addIfNotAlreadyThere(id);

        juce::StringArray notInLayout;

        for (const auto& id : patchIds)
            if (!ids.contains(id))
                notInLayout.add(id);

        expectEquals(patchIds.size(), 27, "la lista fija 27 IDs de patch del 60");
        expect(notInLayout.isEmpty(),
               "IDs de patch del 60 que no estan en el layout: " + notInLayout.joinIntoString(", "));

        beginTest("el plugin sigue construyendo su APVTS con este layout");
        {
            // La guarda de arriba solo vale si el plugin usa esta misma funcion.
            // PluginProcessor.cpp no se compila en este target (arrastra UI), asi
            // que el cableado se comprueba sobre la fuente: sin comentarios (un
            // texto que mencione `addParameter(` no es una llamada) y sin espacios.
            const auto source = test_support::requireRepoFile(
                *this, "Source/Core/PluginProcessor.cpp", "cableado del layout");

            if (source.existsAsFile())
            {
                juce::String compact;
                for (const auto ch : sourceWithoutComments(source.loadFileAsString()))
                    if (!juce::CharacterFunctions::isWhitespace(ch))
                        compact += ch;

                expect(compact.contains("returnJunoParameters::createLayout();"),
                       "createParameterLayout() debe devolver JunoParameters::createLayout()");
                expect(compact.indexOf("createParameterLayout()") != compact.lastIndexOf("createParameterLayout()"),
                       "createParameterLayout() debe usarse en el APVTS, no solo definirse");
                expect(!compact.contains("addParameter("),
                       "el plugin no debe anadir parametros fuera del layout compartido");
            }
        }

        beginTest("pwmMode: rango 0..2 y mapa LFO/MAN/ENV");
        {
            // El fallo historico fue dejar el rango en 0..1: la UI mandaba
            // 0 / 0,5 / 1 normalizados y ENV se perdia al redondear. Este
            // contrato fija las dos mitades: el parametro llega a 2 y el
            // vocabulario del panel se traduce al enum del DSP.
            auto* pwmMode = dynamic_cast<juce::AudioParameterInt*>(fixture.apvts.getParameter("pwmMode"));
            expect(pwmMode != nullptr, "pwmMode debe ser un AudioParameterInt");

            if (pwmMode != nullptr)
            {
                expectEquals(pwmMode->getRange().getStart(), 0,
                             "pwmMode empieza en LFO (0)");
                expectEquals(pwmMode->getRange().getEnd(), 2,
                             "pwmMode llega a ENV (2), no se queda en 0..1");
                expectWithinAbsoluteError(pwmMode->getNormalisableRange().interval, 1.0f, 1.0e-6f,
                                          "pwmMode tiene tres pasos enteros");
                expectEquals(pwmMode->get(), 0, "pwmMode arranca en LFO");

                expectWithinAbsoluteError(pwmMode->convertFrom0to1(0.0f), 0.0f, 1.0e-6f,
                                          "0 normalizado -> LFO (0)");
                expectWithinAbsoluteError(pwmMode->convertFrom0to1(0.5f), 1.0f, 1.0e-6f,
                                          "0,5 normalizado -> MAN (1)");
                expectWithinAbsoluteError(pwmMode->convertFrom0to1(1.0f), 2.0f, 1.0e-6f,
                                          "1 normalizado -> ENV (2)");
            }

            expect(JunoDCO::pwmModeFromPanel(0) == JunoDCO::PWMMode::LFO,
                   "panel 0 debe mapear a LFO");
            expect(JunoDCO::pwmModeFromPanel(1) == JunoDCO::PWMMode::Manual,
                   "panel 1 debe mapear a MAN");
            expect(JunoDCO::pwmModeFromPanel(2) == JunoDCO::PWMMode::Env,
                   "panel 2 debe mapear a ENV");
        }
    }
};

static ParameterLayoutTests parameterLayoutTestsInstance;