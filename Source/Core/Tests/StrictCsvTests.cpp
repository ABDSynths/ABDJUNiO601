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

    static juce::File tempDir()
    {
        auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                       .getChildFile("ABDJUNiO601_strict_csv");
        dir.createDirectory();
        return dir;
    }

    static juce::File writeCsv(const juce::File& dir, const juce::String& name,
                               const juce::String& text)
    {
        const auto file = dir.getChildFile(name);
        file.replaceWithText(text);
        return file;
    }

    static test_support::StrictCsvSpec spec(int columns, int indexColumn = 0)
    {
        test_support::StrictCsvSpec s;
        s.expectedColumns = columns;
        s.indexColumn     = indexColumn;
        s.label           = "prueba.csv";
        return s;
    }

    void runTest() override
    {
        const auto dir = tempDir();

        beginTest("Un CSV bien formado se carga entero");
        {
            const auto file = writeCsv(dir, "ok.csv",
                                       "# banco de prueba\n"
                                       "index,name,value\n"
                                       "1,uno,10\n"
                                       "2,dos,20\n"
                                       "3,tres,30\n");

            const auto csv = test_support::readStrictCsv(file, spec(3));
            expect(csv.ok(), "no debe dar error: " + csv.error);
            expectEquals((int)csv.rows.size(), 3, "tres filas");
            expectEquals(csv.headers.size(), 3, "tres columnas de cabecera");
            expect(csv.headers[0].trim() == "index" && csv.headers[2].trim() == "value",
                   "cabecera leida en orden");
            expectEquals((int)csv.lineNumbers.size(), 3, "una linea por fila");
            expectEquals(csv.lineNumbers[0], 3, "la primera fila es la linea 3");
        }

        beginTest("Una fila truncada es un error, no una fila menos");
        {
            const auto file = writeCsv(dir, "truncado.csv",
                                       "index,name,value\n"
                                       "1,uno,10\n"
                                       "2,dos\n"
                                       "3,tres,30\n");

            const auto csv = test_support::readStrictCsv(file, spec(3));
            expect(!csv.ok(), "una fila corta no puede pasar");
            expect(csv.rows.empty(), "y no se entregan filas a medias");
            expect(csv.error.contains("linea 3"), "el error nombra la linea: " + csv.error);
            expect(csv.error.contains("2 columnas"), "y el ancho encontrado: " + csv.error);
            expect(csv.error.contains("3"), "y el esperado: " + csv.error);
        }

        beginTest("Una fila con columnas de mas es un error");
        {
            const auto file = writeCsv(dir, "extra.csv",
                                       "index,name,value\n"
                                       "1,uno,10\n"
                                       "2,dos,20,sobra\n");

            const auto csv = test_support::readStrictCsv(file, spec(3));
            expect(!csv.ok(), "una columna de mas no puede ignorarse");
            expect(csv.rows.empty(), "sin filas a medias");
            expect(csv.error.contains("linea 3"), "el error nombra la linea: " + csv.error);
            expect(csv.error.contains("4 columnas"), "y el ancho encontrado: " + csv.error);
        }

        beginTest("Un indice duplicado es un error");
        {
            const auto file = writeCsv(dir, "duplicado.csv",
                                       "index,name,value\n"
                                       "1,uno,10\n"
                                       "2,dos,20\n"
                                       "2,otro,30\n");

            const auto csv = test_support::readStrictCsv(file, spec(3));
            expect(!csv.ok(), "un indice repetido no puede pasar");
            expect(csv.rows.empty(), "sin filas a medias");
            expect(csv.error.contains("duplicado"), "el error lo dice: " + csv.error);
            expect(csv.error.contains("linea 4"), "y en que linea: " + csv.error);
        }

        beginTest("Un indice vacio es un error");
        {
            const auto file = writeCsv(dir, "indice_vacio.csv",
                                       "index,name,value\n"
                                       ",uno,10\n");

            const auto csv = test_support::readStrictCsv(file, spec(3));
            expect(!csv.ok(), "una fila sin indice no puede pasar");
            expect(csv.error.contains("indice vacio"), "el error lo dice: " + csv.error);
            expect(csv.error.contains("linea 2"), "y en que linea: " + csv.error);
        }

        beginTest("Comentarios y lineas en blanco no cuentan como filas");
        {
            const auto file = writeCsv(dir, "comentarios.csv",
                                       "# cabecera comentada\n"
                                       "\n"
                                       "index,name,value\n"
                                       "\n"
                                       "1,uno,10\n"
                                       "# nota intermedia, con comas, que no es fila\n"
                                       "2,dos,20\n"
                                       "\n"
                                       "3,tres,30\n"
                                       "# cola\n");

            const auto csv = test_support::readStrictCsv(file, spec(3));
            expect(csv.ok(), "los comentarios no son filas: " + csv.error);
            expectEquals((int)csv.rows.size(), 3, "quedan las tres filas reales");
            expectEquals(csv.lineNumbers[1], 7, "la segunda fila real es la linea 7");
        }

        beginTest("Una cabecera con otro ancho es un error");
        {
            const auto file = writeCsv(dir, "cabecera_corta.csv",
                                       "index,name\n"
                                       "1,uno\n");

            const auto csv = test_support::readStrictCsv(file, spec(3));
            expect(!csv.ok(), "la cabecera tiene que tener el ancho esperado");
            expect(csv.error.contains("cabecera"), "el error lo dice: " + csv.error);
        }

        beginTest("Un CSV sin filas es un error");
        {
            const auto file = writeCsv(dir, "solo_cabecera.csv", "index,name,value\n");

            const auto csv = test_support::readStrictCsv(file, spec(3));
            expect(!csv.ok(), "una cabecera sin filas no es un banco valido");
            expect(csv.error.contains("sin filas"), "el error lo dice: " + csv.error);
        }

        beginTest("Un fichero que no existe es un error");
        {
            const auto csv = test_support::readStrictCsv(dir.getChildFile("no_existe.csv"), spec(3));
            expect(!csv.ok(), "no existe tiene que ser un error");
            expect(csv.error.contains("no existe"), "el error lo dice: " + csv.error);
        }

        beginTest("La columna indice se puede elegir");
        {
            const auto file = writeCsv(dir, "indice_2.csv",
                                       "name,value,index\n"
                                       "uno,10,1\n"
                                       "dos,20,2\n"
                                       "tres,30,2\n");

            // Con el indice en la columna 0 no hay duplicados...
            expect(test_support::readStrictCsv(file, spec(3, 0)).ok(),
                   "con el indice en la columna 0 el fichero es valido");

            // ...pero si el indice es la columna 2, la ultima fila repite.
            const auto byThird = test_support::readStrictCsv(file, spec(3, 2));
            expect(!byThird.ok(), "el duplicado se detecta en la columna elegida");
            expect(byThird.error.contains("duplicado"), "y se reporta: " + byThird.error);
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
                {"Tests/fixtures/Juno6.csv", 10, 28}};

            for (const auto& r : real)
            {
                const auto file = test_support::findRepoFile(r.path);
                expect(file.existsAsFile(), juce::String(r.path) + " debe existir");

                if (!file.existsAsFile())
                    continue;

                // expectedColumns = 0: el ancho se toma de la cabecera y se exige
                // constante en todas las filas.
                test_support::StrictCsvSpec s;
                s.label = r.path;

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
