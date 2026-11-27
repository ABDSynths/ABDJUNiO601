#define JUCE_UNIT_TESTS 1
#include "TestRepoFile.h"
#include <JuceHeader.h>
#include <cstdio>

/**
 * Guarda de empaquetado de la WebUI.
 *
 * `WebViewEditor` resuelve primero en disco (`Source/UI/WebUI`) y solo despues
 * cae a `BinaryData`. Consecuencia: si un asset no entra en
 * `juce_add_binary_data`, en desarrollo funciona (lo lee del disco) y en un
 * build sin la carpeta fuente el `resourceProvider` devuelve `std::nullopt`,
 * que el WebView traduce en 404. El sintoma es una UI a medias solo en el
 * paquete, justo el escenario que no se ve al ejecutar desde el repo.
 *
 * Este test fija el manifiesto real (el bloque `juce_add_binary_data` de
 * `CMakeLists.txt`, no una copia) y exige que cubra todo lo que `index.html`
 * referencia, mas `style.css` y los tres ficheros que el provider mapea de
 * forma explicita. Tambien fija de donde salen `targetModel` y las paradas de
 * PWM MODE, que son lo primero que se rompe si el arranque asume Super Six.
 *
 * No instancia WebView2 (no hay bucle de mensajes en un `UnitTest`); lo que
 * garantiza es la condicion que hace que el arranque embebido responda 200:
 * el recurso esta en el manifiesto.
 */
class JunoWebUiResourceTests : public juce::UnitTest
{
public:
    JunoWebUiResourceTests()
        : juce::UnitTest("Juno WebUI resources", "JunoUI") {}

    /** Quita espacios, tabs y saltos para comparar codigo sin depender de formato. */
    static juce::String compact(const juce::String& s)
    {
        return s.removeCharacters(" \t\r\n");
    }

    void runTest() override
    {
        const auto cmakeFile = test_support::requireRepoFile(*this, "CMakeLists.txt",
                                                             "manifiesto de la WebUI");
        if (!cmakeFile.existsAsFile())
            return;

        const juce::String cmake = cmakeFile.loadFileAsString();

        // El bloque se localiza una sola vez: los dos tests siguientes trabajan
        // sobre el mismo manifiesto (recalcularlo era ademas un guardia muerto).
        const int blockStart = cmake.indexOf(0, juce::String("juce_add_binary_data(ABDSimpleJuno106_WebUI"));
        const int blockEnd   = blockStart >= 0 ? cmake.indexOf(blockStart, juce::String(")")) : -1;
        const juce::String manifest =
            (blockStart >= 0 && blockEnd > blockStart) ? cmake.substring(blockStart, blockEnd)
                                                       : juce::String();

        beginTest("El manifiesto de BinaryData existe y cubre index.html y style.css");
        {
            expect(blockStart >= 0, "no se encontro el bloque juce_add_binary_data de la WebUI");
            expect(blockEnd > blockStart, "el bloque juce_add_binary_data no cierra");

            if (manifest.isEmpty())
                return; // ya reportado: sin bloque no hay nada que comparar

            expect(manifest.contains("Source/UI/WebUI/index.html"),
                   "index.html debe estar embebido: sin el no hay UI");
            expect(manifest.contains("Source/UI/WebUI/style.css"),
                   "style.css debe estar embebido: sin el la UI sale sin estilos");

            // Los cuatro que el resourceProvider mapea de forma explicita.
            for (const char* explicitAsset : {"index.html", "style.css", "service.js", "service.css"})
            {
                const juce::String path = juce::String("Source/UI/WebUI/") + explicitAsset;
                expect(manifest.contains(path), path + " debe estar en el manifiesto");
            }

            std::printf("  webUiResources: manifiesto = %d bytes, index.html y style.css presentes\n",
                        manifest.length());
        }

        beginTest("Todo lo que index.html referencia esta en el manifiesto");
        {
            const auto htmlFile = test_support::requireRepoFile(*this, "Source/UI/WebUI/index.html",
                                                                "referencias de index.html");
            if (!htmlFile.existsAsFile())
                return;

            const juce::String html = htmlFile.loadFileAsString();
            expect(html.isNotEmpty(), "index.html no puede estar vacio");

            juce::StringArray refs;
            const char* attributes[] = {"src=\"", "href=\""};

            for (const char* attr : attributes)
            {
                int pos = 0;
                while ((pos = html.indexOf(pos, juce::String(attr))) >= 0)
                {
                    const int valueStart = pos + (int)juce::String(attr).length();
                    const int valueEnd   = html.indexOf(valueStart, juce::String("\""));

                    if (valueEnd > valueStart)
                        refs.addIfNotAlreadyThere(html.substring(valueStart, valueEnd));

                    pos = (valueEnd > valueStart) ? valueEnd : valueStart;
                }
            }

            expect(refs.size() > 0, "index.html no referencia ningun asset (parser roto)");

            int internal = 0;
            for (const auto& ref : refs)
            {
                // Externos, anclas y data-URI no pasan por el resourceProvider.
                if (ref.startsWith("http") || ref.startsWith("//") || ref.startsWith("data:") || ref.startsWith("#"))
                    continue;

                ++internal;
                const juce::String path = juce::String("Source/UI/WebUI/") + ref;
                expect(manifest.contains(path),
                       "index.html pide '" + ref + "' y no esta en el manifiesto: "
                                                   "en el paquete daria 404");
            }

            std::printf("  webUiResources: %d referencias, %d internas comprobadas\n",
                        refs.size(), internal);
        }

        beginTest("Cada asset del manifiesto existe en disco");
        {
            const juce::StringArray lines = juce::StringArray::fromLines(manifest);

            int checked = 0;
            for (const auto& rawLine : lines)
            {
                const juce::String line = rawLine.trim();
                if (!line.startsWith("Source/UI/WebUI/"))
                    continue;

                ++checked;
                test_support::requireRepoFile(*this, line,
                                              "el manifiesto lista '" + line + "': BinaryData generaria un recurso nulo");
            }

            expect(checked > 0, "no se encontro ningun asset en el manifiesto (parser roto)");
            std::printf("  webUiResources: %d assets del manifiesto verificados en disco\n", checked);
        }

        beginTest("El WebView arranca con el targetModel compilado, no con un literal");
        {
            const auto editorFile = test_support::requireRepoFile(
                *this, "Source/UI/WebView/WebViewEditor.cpp", "arranque del WebView");
            if (!editorFile.existsAsFile())
                return;

            const juce::String editor = compact(editorFile.loadFileAsString());

            expect(editor.contains("withInitialisationData(\"targetModel\",(int)JUNO_TARGET_MODEL)"),
                   "targetModel debe venir de JUNO_TARGET_MODEL; si se asume Super Six, "
                   "un build fijo 106 arranca con las paradas equivocadas");

            expect(!editor.contains("\"targetModel\",2)"),
                   "hay un targetModel con literal 2: el arranque no puede asumir Super Six");
            expect(!editor.contains("\"targetModel\",0)"),
                   "hay un targetModel con literal 0: debe salir del modelo compilado");
        }

        beginTest("Las paradas de PWM MODE salen del modelo, y sus scripts estan embebidos");
        {
            const auto bridgeFile = test_support::requireRepoFile(
                *this, "Source/UI/WebUI/bridge-core.js", "paradas de PWM MODE");
            const auto slidersFile = test_support::requireRepoFile(
                *this, "Source/UI/WebUI/ui-sliders.js", "paradas de PWM MODE");

            if (!bridgeFile.existsAsFile() || !slidersFile.existsAsFile())
                return;

            const juce::String bridge  = compact(bridgeFile.loadFileAsString());
            const juce::String sliders = compact(slidersFile.loadFileAsString());

            // Las paradas y el ENV salen de la tabla unica (PwmModelRules.h),
            // que llega por initData.pwm. La regla duplicada ya no debe existir.
            expect(bridge.contains("setAttribute('data-pwm-stops',String(pwmRules.stops))"),
                   "bridge-core.js debe leer las paradas de pwmRules.stops");
            expect(bridge.contains("!pwmRules.envAllowed"),
                   "el recorte de ENV debe salir de pwmRules.envAllowed");
            expect(!bridge.contains("isJ106?'2':'3'"),
                   "no debe quedar la regla duplicada isJ106 ? 2 : 3 en la UI");
            expect(sliders.contains("getPwmModeStops"),
                   "ui-sliders.js debe leer las paradas de getPwmModeStops()");
            expect(sliders.contains("data-pwm-stops"),
                   "getPwmModeStops() debe leer el atributo data-pwm-stops");

            // Y ambos scripts tienen que llegar al WebView sin disco.
            expect(manifest.contains("Source/UI/WebUI/bridge-core.js"),
                   "bridge-core.js debe estar embebido");
            expect(manifest.contains("Source/UI/WebUI/ui-sliders.js"),
                   "ui-sliders.js debe estar embebido");

            std::printf("  webUiResources: PWM stops = 2 (J106) / 3 (J6, J60, Super Six)\n");
        }

        std::printf("  webUiResources: === ALL CHECKS PASSED ===\n");
    }
};

static JunoWebUiResourceTests junoWebUiResourceTests;
