#define JUCE_UNIT_TESTS 1
#include <JuceHeader.h>

#include "BaselineCoverage.h"

// ============================================================================
// Cobertura de baselines
//
// Comparar fila a fila deja tres agujeros: una fila ausente solo se nota por la
// clave que se busca, una duplicada gana la primera en silencio y una de mas no
// la mira nadie. Aqui se fija el contrato del chequeo de cobertura: las cuatro
// categorias y el resumen de filas comparadas.
// ============================================================================
class BaselineCoverageTests : public juce::UnitTest
{
public:
    BaselineCoverageTests()
        : juce::UnitTest("Baseline coverage", "TestSupport") {}

    static test_support::BaselineSpec spec(int keyCells, bool hasHeader = true)
    {
        test_support::BaselineSpec s;
        s.keyCells  = keyCells;
        s.hasHeader = hasHeader;
        s.label     = "prueba.csv";
        return s;
    }

    void runTest() override
    {
        using namespace test_support;

        const juce::String threeRows =
            "model,scenario,rms,peak\n"
            "0,init,0.020,0.030\n"
            "0,lfo,0.010,0.020\n"
            "1,init,0.021,0.031\n";

        beginTest("Cobertura exacta: todas las filas comparadas");
        {
            juce::StringArray expected;
            expected.add("0,init");
            expected.add("0,lfo");
            expected.add("1,init");

            const auto coverage = checkBaselineCoverage(threeRows, expected, spec(2));

            expect(coverage.complete(), "no debe faltar ni sobrar nada: " + coverage.summary());
            expectEquals(coverage.expected, 3, "tres filas esperadas");
            expectEquals(coverage.compared, 3, "tres comparadas");
            expectEquals((int)coverage.rows.size(), 3, "tres filas leidas");
            expect(coverage.summary().contains("3/3 filas comparadas"),
                   "el resumen dice cuantas se compararon: " + coverage.summary());
        }

        beginTest("Una fila ausente se reporta y baja el contador");
        {
            juce::StringArray expected;
            expected.add("0,init");
            expected.add("0,lfo");
            expected.add("2,init"); // no esta en la linea base

            const auto coverage = checkBaselineCoverage(threeRows, expected, spec(2));

            expect(!coverage.complete(), "no puede darse por completa");
            expectEquals(coverage.compared, 2, "solo dos comparadas");
            expectEquals(coverage.missing.size(), 1, "una ausente");
            expect(coverage.missing.contains("2,init"),
                   "y es la que falta: " + summariseKeys(coverage.missing));
            expect(coverage.duplicated.isEmpty(), "sin duplicadas");
        }

        beginTest("Una fila duplicada se reporta");
        {
            const juce::String text =
                "model,scenario,rms,peak\n"
                "0,init,0.020,0.030\n"
                "0,lfo,0.010,0.020\n"
                "0,lfo,0.011,0.021\n"
                "1,init,0.021,0.031\n";

            juce::StringArray expected;
            expected.add("0,init");
            expected.add("0,lfo");
            expected.add("1,init");

            const auto coverage = checkBaselineCoverage(text, expected, spec(2));

            expect(!coverage.complete(), "un duplicado invalida la linea base");
            expectEquals(coverage.duplicated.size(), 1, "una clave duplicada");
            expect(coverage.duplicated.contains("0,lfo"),
                   "y es la repetida: " + summariseKeys(coverage.duplicated));
            expectEquals(coverage.compared, 2, "la duplicada no cuenta como comparada");
            expect(coverage.find("0,lfo") != nullptr,
                   "find sigue devolviendo la primera aparicion");
        }

        beginTest("Una fila de mas se reporta como extra");
        {
            const juce::String text = threeRows + "9,sobra,0.100,0.200\n";

            juce::StringArray expected;
            expected.add("0,init");
            expected.add("0,lfo");
            expected.add("1,init");

            const auto coverage = checkBaselineCoverage(text, expected, spec(2));

            expect(!coverage.complete(), "una fila que nadie compara no puede pasar");
            expectEquals(coverage.extra.size(), 1, "una extra");
            expect(coverage.extra.contains("9,sobra"),
                   "y es la que sobra: " + summariseKeys(coverage.extra));
            expectEquals(coverage.compared, 3, "las otras tres si se comparan");
        }

        beginTest("La cabecera no cuenta como fila");
        {
            juce::StringArray expected;
            expected.add("model,scenario"); // la propia cabecera

            const auto withHeader = checkBaselineCoverage(threeRows, expected, spec(2, true));
            expect(withHeader.missing.contains("model,scenario"),
                   "con hasHeader la cabecera no existe como fila");

            const auto withoutHeader = checkBaselineCoverage(threeRows, expected, spec(2, false));
            expect(!withoutHeader.missing.contains("model,scenario"),
                   "sin hasHeader la cabecera entra como fila");
            expectEquals(withoutHeader.extra.size(), 3, "y las otras tres quedan como extra");
        }

        beginTest("La linea cruda del log (prefijo BASELINE) se acepta");
        {
            const juce::String text =
                "BASELINE,0,init,0.020,0.030\n"
                "BASELINE,1,init,0.021,0.031\n";

            juce::StringArray expected;
            expected.add("0,init");
            expected.add("1,init");

            const auto coverage = checkBaselineCoverage(text, expected, spec(2, false));

            expect(coverage.complete(), "el prefijo no forma parte de la clave: " + coverage.summary());
            expectEquals(coverage.compared, 2, "dos comparadas");

            const auto* row = coverage.find("0,init");
            expect(row != nullptr, "la clave existe");
            if (row != nullptr)
            {
                expectEquals(row->cells.size(), 4, "el prefijo se quita de la fila");
                expectWithinAbsoluteError(row->cells[2].getDoubleValue(), 0.020, 1.0e-9,
                                          "y las metricas quedan en su columna");
            }
        }

        beginTest("Una fila sin clave suficiente se reporta como extra");
        {
            const juce::String text =
                "model,scenario,rms\n"
                "0,init,0.020\n"
                "solo-una\n";

            juce::StringArray expected;
            expected.add("0,init");

            const auto coverage = checkBaselineCoverage(text, expected, spec(2));

            expect(!coverage.complete(), "la fila rota no puede pasar desapercibida");
            expectEquals(coverage.compared, 1, "la buena se compara");
            expectEquals(coverage.extra.size(), 1, "una fila senalada");
            expect(coverage.extra[0].contains("sin clave"),
                   "con un mensaje claro: " + coverage.extra[0]);
            expect(coverage.extra[0].contains("linea 3"), "y con su linea: " + coverage.extra[0]);
        }

        beginTest("Los indices de fila apuntan a la linea real");
        {
            juce::StringArray expected;
            expected.add("0,init");
            expected.add("0,lfo");
            expected.add("1,init");

            const auto coverage = checkBaselineCoverage(threeRows, expected, spec(2));
            expectEquals((int)coverage.rows.size(), 3, "tres filas");

            if (coverage.rows.size() == 3)
            {
                expectEquals(coverage.rows[0].line, 2, "la primera fila es la linea 2");
                expectEquals(coverage.rows[2].line, 4, "la tercera es la linea 4");
            }
        }

        beginTest("summariseKeys recorta listas largas");
        {
            juce::StringArray many;
            for (int i = 0; i < 12; ++i)
                many.add(juce::String(i));

            const auto shortText = summariseKeys(many, 4);
            expect(shortText.contains("0, 1, 2, 3"), "muestra los primeros: " + shortText);
            expect(shortText.contains("(+8 mas)"), "y cuantos quedan: " + shortText);
            expect(!shortText.contains("11"), "sin inundar el mensaje: " + shortText);
        }
    }
};

static BaselineCoverageTests baselineCoverageTestsInstance;
