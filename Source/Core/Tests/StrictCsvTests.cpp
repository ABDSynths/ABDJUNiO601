#define JUCE_UNIT_TESTS 1
#include <JuceHeader.h>

#include "StrictCsv.h"
#include "TestRepoFile.h"

// ============================================================================
// Lector CSV estricto, generalizado desde el del Juno-60
//
// El contrato que se fija aqui es el mismo para los tres formatos (J60, J6 y
// KR-106): una fila mal formada no puede desaparecer. Cada caso escribe un CSV
// temporal y comprueba que el lector devuelve error con la linea culpable, sin
// entregar filas a medias.
// ============================================================================
class StrictCsvTests : public juce::UnitTest
{
public:
    StrictCsvTests()
        : juce::UnitTest("Strict CSV loader", "JunoPersistence") {}

    static test_support::StrictCsvSpec spec(int columns, int indexColumn = 0)
    {
        test_support::StrictCsvSpec s;
        s.expectedColumns = columns;
        s.indexColumn     = indexColumn;
        s.label           = "prueba.csv";
        return s;
    }

    /** Un CSV rechazado: no entrega filas ni lineas, y el error lo explica. */
    void expectRejected(const test_support::StrictCsvResult& csv, const juce::String& what,
                        const juce::String& first = {}, const juce::String& second = {})
    {
        expect(!csv.ok(), what + ": tiene que dar error");
        expect(csv.rows.empty(), what + ": sin filas a medias");
        expect(csv.lineNumbers.empty(), what + ": sin lineas de fila");

        if (first.isNotEmpty())
            expect(csv.error.contains(first), what + ": el error dice '" + first + "': " + csv.error);

        if (second.isNotEmpty())
            expect(csv.error.contains(second), what + ": el error dice '" + second + "': " + csv.error);
    }

    void runTest() override
    {
        const auto dir = test_support::tempTestDir("ABDJUNiO601_strict_csv");

        const auto write = [dir](const juce::String& name, const juce::String& text) {
            const auto file = dir.getChildFile(name);
            file.replaceWithText(text);
            return file;
        };

        beginTest("Un CSV bien formado se carga entero");
        {
            const auto csv = test_support::readStrictCsv(write("ok.csv",
                                                               "# banco de prueba\n"
                                                               "index,name,value\n"
                                                               "1,uno,10\n"
                                                               "2,dos,20\n"
                                                               "3,tres,30\n"),
                                                         spec(3));

            expect(csv.ok(), "no debe dar error: " + csv.error);
            expectEquals((int)csv.rows.size(), 3, "tres filas");
            expectEquals(csv.headers.size(), 3, "tres columnas de cabecera");

            if (csv.headers.size() == 3)
                expect(csv.headers[0] == "index" && csv.headers[2] == "value",
                       "cabecera leida en orden y sin espacios");

            expectEquals((int)csv.lineNumbers.size(), 3, "una linea por fila");
            expectEquals(csv.lineNumbers[0], 3, "la primera fila es la linea 3");
        }

        beginTest("Una fila con el ancho equivocado es un error, no una fila menos");
        {
            // Corta y larga son la misma regla (`cells.size() != width`): las dos
            // tienen que fallar, nombrando linea y ancho.
            expectRejected(test_support::readStrictCsv(write("truncado.csv",
                                                             "index,name,value\n"
                                                             "1,uno,10\n"
                                                             "2,dos\n"
                                                             "3,tres,30\n"),
                                                       spec(3)),
                           "fila corta", "linea 3", "2 columnas");

            expectRejected(test_support::readStrictCsv(write("extra.csv",
                                                             "index,name,value\n"
                                                             "1,uno,10\n"
                                                             "2,dos,20,sobra\n"),
                                                       spec(3)),
                           "columna de mas", "linea 3", "4 columnas");
        }

        beginTest("Un indice duplicado es un error");
        {
            const auto csv = test_support::readStrictCsv(write("duplicado.csv",
                                                               "index,name,value\n"
                                                               "1,uno,10\n"
                                                               "2,dos,20\n"
                                                               "2,otro,30\n"),
                                                         spec(3));

            expectRejected(csv, "indice repetido", "duplicado", "linea 4");
        }

        beginTest("Un indice vacio es un error");
        {
            const auto csv = test_support::readStrictCsv(write("indice_vacio.csv",
                                                               "index,name,value\n"
                                                               ",uno,10\n"),
                                                         spec(3));

            expectRejected(csv, "indice vacio", "linea 2");
        }

        beginTest("Comentarios y lineas en blanco no cuentan como filas");
        {
            const auto csv = test_support::readStrictCsv(write("comentarios.csv",
                                                               "# cabecera comentada\n"
                                                               "\n"
                                                               "index,name,value\n"
                                                               "\n"
                                                               "1,uno,10\n"
                                                               "# nota intermedia, con comas, que no es fila\n"
                                                               "2,dos,20\n"
                                                               "\n"
                                                               "3,tres,30\n"
                                                               "# cola\n"),
                                                         spec(3));

            expect(csv.ok(), "los comentarios no son filas: " + csv.error);
            expectEquals((int)csv.rows.size(), 3, "quedan las tres filas reales");
            expectEquals(csv.lineNumbers[1], 7, "la segunda fila real es la linea 7");
        }

        beginTest("Una cabecera con otro ancho es un error");
        {
            const auto csv = test_support::readStrictCsv(write("cabecera_corta.csv",
                                                               "index,name\n"
                                                               "1,uno\n"),
                                                         spec(3));

            expectRejected(csv, "cabecera corta", "cabecera");
        }

        beginTest("Un CSV sin filas es un error");
        {
            const auto csv = test_support::readStrictCsv(
                write("solo_cabecera.csv", "index,name,value\n"), spec(3));

            expectRejected(csv, "solo cabecera", "sin filas");
        }

        beginTest("Un fichero que no existe es un error");
        {
            const auto csv = test_support::readStrictCsv(dir.getChildFile("no_existe.csv"), spec(3));

            expectRejected(csv, "fichero ausente", "no existe");
        }

        beginTest("La columna indice se puede elegir");
        {
            const auto file = write("indice_2.csv",
                                    "name,value,index\n"
                                    "uno,10,1\n"
                                    "dos,20,2\n"
                                    "tres,30,2\n");

            // Con el indice en la columna 0 no hay duplicados...
            expect(test_support::readStrictCsv(file, spec(3, 0)).ok(),
                   "con el indice en la columna 0 el fichero es valido");

            // ...pero si el indice es la columna 2, la ultima fila repite.
            expectRejected(test_support::readStrictCsv(file, spec(3, 2)),
                           "indice en la columna 2", "duplicado");
        }

        beginTest("Los tres fixtures reales pasan el lector estricto");
        {
            struct RealFixture
            {
                const char* path;
                int rows;
                int columns;
            };

            const RealFixture real[] = {
                {"Tests/fixtures/Juno60.csv", 56, 28},
                {"Tests/fixtures/KR106_J106.csv", 128, 27},
                {"Tests/fixtures/Juno6.csv", 14, 28}};

            for (const auto& r : real)
            {
                const auto file = test_support::findRepoFile(r.path);
                expect(file.existsAsFile(), juce::String(r.path) + " debe existir");

                if (!file.existsAsFile())
                    continue;

                test_support::StrictCsvSpec s;
                s.expectedColumns = r.columns;
                s.label           = r.path;

                const auto csv = test_support::readStrictCsv(file, s);
                expect(csv.ok(), juce::String(r.path) + ": " + csv.error);
                expectEquals((int)csv.rows.size(), r.rows,
                             juce::String(r.path) + ": numero de filas");
                expectEquals(csv.headers.size(), r.columns,
                             juce::String(r.path) + ": numero de columnas");
            }
        }
    }
};

static StrictCsvTests strictCsvTestsInstance;
