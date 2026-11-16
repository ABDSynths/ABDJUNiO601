#define JUCE_UNIT_TESTS 1
#include <JuceHeader.h>

#include "TestRepoFile.h"

// ============================================================================
// Politica de fixtures: raiz anclada y fail-closed
//
// Se comprueban dos contratos:
//
//  1) RAIZ EXPLICITA. Los ficheros se resuelven solo bajo la raiz del repo
//     (`JUNO_REPO_ROOT` o la marca `.repo-root`). No se sube desde el cwd
//     buscando el fichero: un cwd fuera del repo no resuelve nada, y un cwd
//     dentro de otro checkout resuelve el suyo, nunca el de este repo.
//
//  2) FAIL-CLOSED. Un fichero requerido ausente es un fallo; omitirlo exige
//     `JUNO_ALLOW_MISSING_FIXTURES=1`.
//
// Los casos de entorno se prueban con los parametros de `resolveRepoRoot` y
// `requireFixture` (no se toca el entorno del proceso); el caso "cwd fuera del
// repo" se prueba moviendo el cwd y restaurandolo en el mismo bloque.
// ============================================================================
class FixturePolicyTests : public juce::UnitTest
{
public:
    FixturePolicyTests()
        : juce::UnitTest("Fixture policy", "TestSupport") {}

    static juce::File tempRoot()
    {
        auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                       .getChildFile("ABDJUNiO601_fixture_policy");
        dir.createDirectory();
        return dir;
    }

    static bool samePath(const juce::File& a, const juce::File& b)
    {
        return a.getFullPathName() == b.getFullPathName();
    }

    void runTest() override
    {
        using namespace test_support;

        // ------------------------------------------------------------------
        // Raiz anclada
        // ------------------------------------------------------------------

        beginTest("La raiz se ancla en la marca .repo-root");
        {
            const auto root = resolveRepoRoot(juce::File::getCurrentWorkingDirectory(), {});

            expect(root.valid(), "el repo tiene que tener raiz");
            expect(root.source == juce::String(kRepoRootMarker),
                   "sin variable, la raiz sale de la marca");
            expect(root.dir.getChildFile(kRepoRootMarker).existsAsFile(),
                   "la raiz contiene la marca");
            expect(root.dir.getChildFile("CMakeLists.txt").existsAsFile(),
                   "y es la raiz real del repo");
        }

        beginTest("Desde un subdirectorio se llega a la misma raiz");
        {
            const auto root = resolveRepoRoot(juce::File::getCurrentWorkingDirectory(), {}).dir;
            expect(root.getFullPathName().isNotEmpty(), "hay raiz");

            const auto deep = resolveRepoRoot(root.getChildFile("Tests").getChildFile("fixtures"), {});
            expect(deep.valid(), "un subdirectorio del repo encuentra la marca");
            expect(samePath(deep.dir, root), "y da exactamente la raiz del repo");
        }

        beginTest("Un directorio fuera del repo no tiene raiz");
        {
            const auto outside = tempRoot().getChildFile("fuera_del_repo");
            outside.createDirectory();
            outside.getChildFile("Tests").getChildFile("fixtures").createDirectory();
            // Un fixture suelto que no debe servir: no hay marca.
            outside.getChildFile("Tests/fixtures/Juno60.csv").replaceWithText("# no es un repo\n");

            const auto root = resolveRepoRoot(outside, {});
            expect(!root.valid(), "sin marca por encima no hay raiz");

            const auto check = requireFixture("Tests/fixtures/Juno60.csv", false, outside);
            expect(check.missing && !check.skipAllowed,
                   "fuera de la raiz el fixture es un fallo, no un hallazgo");
        }

        beginTest("Con el cwd fuera del repo no se resuelve ningun fixture");
        {
            const auto saved   = juce::File::getCurrentWorkingDirectory();
            const auto outside = tempRoot().getChildFile("fuera_del_repo");

            const bool moved = outside.setAsCurrentWorkingDirectory();
            expect(moved, "se pudo mover el cwd a " + outside.getFullPathName());

            if (moved)
            {
                const auto root = resolveRepoRoot();
                expect(!root.valid(), "desde fuera del repo no hay raiz");

                const auto check = requireFixture("Tests/fixtures/Juno60.csv");
                expect(check.missing, "el fixture no se encuentra");
                expect(!check.skipAllowed, "y sin flag es un fallo");
                expect(check.message.contains("sin raiz de repo"),
                       "el mensaje debe decir que no hay raiz: " + check.message);

                if (repoRootEnvValue().isEmpty())
                {
                    expect(!findRepoFile("Tests/fixtures/Juno60.csv").existsAsFile(),
                           "no se resuelve un fixture desde fuera del repo");
                    expect(!findRepoFile("CMakeLists.txt").existsAsFile(),
                           "tampoco un fichero de la raiz");
                }
            }

            expect(saved.setAsCurrentWorkingDirectory(), "se restaura el cwd");
            expect(findRepoFile("CMakeLists.txt").existsAsFile(),
                   "y con el cwd restaurado vuelve a resolver");
        }

        beginTest("Un checkout ajeno resuelve su propio arbol, nunca el de este repo");
        {
            const auto foreign         = tempRoot().getChildFile("checkout_ajeno");
            const auto foreignTests    = foreign.getChildFile("Tests");
            const auto foreignFixtures = foreignTests.getChildFile("fixtures");
            foreignFixtures.createDirectory();

            foreign.getChildFile(kRepoRootMarker).replaceWithText("checkout ajeno\n");
            const auto foreignCsv = foreignFixtures.getChildFile("Juno60.csv");
            foreignCsv.replaceWithText("# decoy\n");

            const auto foreignRoot = resolveRepoRoot(foreign, {});
            expect(foreignRoot.valid(), "la marca del checkout ajeno define su raiz");
            expect(samePath(foreignRoot.dir, foreign), "y es ese directorio");

            const auto decoy = findRepoFile("Tests/fixtures/Juno60.csv", foreignRoot.dir);
            expect(decoy.existsAsFile(), "el checkout ajeno resuelve su fixture");
            expect(samePath(decoy, foreignCsv), "y es el suyo, no el del repo real");

            const auto real = findRepoFile("Tests/fixtures/Juno60.csv");
            if (real.existsAsFile())
                expect(!samePath(real, decoy),
                       "el repo real no toma el fichero del checkout ajeno");
        }

        beginTest("JUNO_REPO_ROOT manda sobre la marca y no cae a ella si es invalida");
        {
            const auto realRoot = resolveRepoRoot(juce::File::getCurrentWorkingDirectory(), {}).dir;
            expect(realRoot.getFullPathName().isNotEmpty(), "hay raiz real");

            const auto foreign = tempRoot().getChildFile("checkout_ajeno");

            const auto viaEnv = resolveRepoRoot(foreign, realRoot.getFullPathName());
            expect(viaEnv.valid(), "la variable resuelve la raiz");
            expect(viaEnv.source == juce::String(kRepoRootEnvVar),
                   "y se registra que vino de la variable");
            expect(samePath(viaEnv.dir, realRoot),
                   "ignora la marca del cwd y usa la raiz pedida");

            const auto bogus = resolveRepoRoot(foreign, "Z:/no/existe/ABDJUNiO601");
            expect(!bogus.valid(),
                   "una raiz explicita invalida no puede caer a la marca del cwd");

            const auto noMarker = tempRoot().getChildFile("sin_marca");
            noMarker.createDirectory();
            expect(!resolveRepoRoot(noMarker, noMarker.getFullPathName()).valid(),
                   "una raiz sin marca no se acepta");
        }

        beginTest("La resolucion no sale de la raiz");
        {
            const auto root = resolveRepoRoot(juce::File::getCurrentWorkingDirectory(), {}).dir;
            expect(root.getFullPathName().isNotEmpty(), "hay raiz");

            expect(!findRepoFile("../CMakeLists.txt", root).existsAsFile(),
                   "no se permite una ruta con '..'");
            expect(!findRepoFile(juce::String(), root).existsAsFile(),
                   "una ruta vacia no resuelve");
            expect(!findRepoFile(root.getChildFile("CMakeLists.txt").getFullPathName(), root)
                        .existsAsFile(),
                   "una ruta absoluta no se resuelve bajo la raiz");
        }

        // ------------------------------------------------------------------
        // Fail-closed
        // ------------------------------------------------------------------

        beginTest("Un fichero requerido ausente se detecta como ausente");
        {
            const auto check = requireFixture("Tests/fixtures/__no_existe__.csv");

            expect(check.missing, "un fixture inexistente tiene que marcar missing");
            expect(!check.file.existsAsFile(), "no debe devolver un File valido");
            expect(check.message.contains("Tests/fixtures/__no_existe__.csv"),
                   "el mensaje debe nombrar el fichero que falta");
            expect(check.message.contains(kAllowMissingFixturesEnv),
                   "el mensaje debe decir como se autoriza la omision");
        }

        beginTest("Sin flag explicito no se permite omitir (fail-closed)");
        {
            const auto strict = requireFixture("Tests/fixtures/__no_existe__.csv",
                                               /*allowMissingFlag*/ false);

            expect(strict.missing, "sigue siendo un fichero ausente");
            expect(!strict.skipAllowed,
                   "sin flag la prueba debe fallar en vez de omitirse");
            expect(strict.message.contains("fail-closed"),
                   "el mensaje debe indicar que es un fallo");
        }

        beginTest("Con el flag explicito se permite omitir");
        {
            const auto lenient = requireFixture("Tests/fixtures/__no_existe__.csv",
                                                /*allowMissingFlag*/ true);

            expect(lenient.missing, "sigue siendo un fichero ausente");
            expect(lenient.skipAllowed, "con el flag si se puede omitir");
            expect(lenient.message.contains(kAllowMissingFixturesEnv),
                   "el mensaje debe nombrar el flag que autorizo la omision");
        }

        beginTest("Un fichero presente no se marca como ausente");
        {
            const auto present = requireFixture("CMakeLists.txt");

            expect(!present.missing, "CMakeLists.txt esta en la raiz del repo");
            expect(present.file.existsAsFile(), "y el File devuelto es valido");
            expect(!present.file.getFullPathName().isEmpty(), "con ruta absoluta utilizable");
        }

        beginTest("Las fixtures y lineas base versionadas existen y se resuelven");
        {
            const char* const required[] = {
                "Tests/baseline/render_baseline.csv",
                "Tests/baseline/j60_patches_baseline.csv",
                "Tests/baseline/j106_patches_baseline.csv",
                "Tests/baseline/j106_kr_patches_baseline.csv",
                "Tests/baseline/j6_patches_baseline.csv",
                "Tests/baseline/j6_from_j60_patches_baseline.csv",
                "Tests/fixtures/Juno60.csv",
                "Tests/fixtures/KR106_J106.csv",
                "Tests/fixtures/Juno6.csv"};

            for (const auto* path : required)
            {
                const auto check = requireFixture(path);
                expect(!check.missing, juce::String(path) + " debe existir (esta versionado)");
            }
        }

        beginTest("findRepoFile devuelve un File invalido si no hay nada que encontrar");
        {
            expect(!findRepoFile("Tests/fixtures/__no_existe__.csv").existsAsFile(),
                   "una ruta ausente no puede resolver a un fichero");
            expect(!findRepoFile("__no_existe_en_ningun_sitio__/x.csv").existsAsFile(),
                   "tampoco desde un directorio inventado");
        }
    }
};

static FixturePolicyTests fixturePolicyTestsInstance;
