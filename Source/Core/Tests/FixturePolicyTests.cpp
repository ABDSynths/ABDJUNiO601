#define JUCE_UNIT_TESTS 1
#include <JuceHeader.h>

#include "TestRepoFile.h"

// ============================================================================
// Politica de fixtures: raiz anclada y fail-closed
//
// Se comprueban dos contratos:
//
//  1) RAIZ EXPLICITA. Los ficheros se resuelven solo bajo la raiz del repo
//     (`JUNO_REPO_ROOT` o la marca `.repo-root`). No se sube desde el directorio
//     de arranque buscando el fichero: un directorio fuera del repo no resuelve
//     nada, y uno dentro de otro checkout resuelve el suyo, nunca el de este repo.
//
//  2) FAIL-CLOSED. Un fichero requerido ausente es un fallo; omitirlo exige
//     `JUNO_ALLOW_MISSING_FIXTURES=1`.
//
// Todos los casos reciben el directorio de arranque, la raiz o los flags como
// argumentos (`resolveRepoRoot`, `findRepoFile`, `requireFixture`): ni el cwd ni
// las variables de entorno del proceso se tocan en ningun caso.
// ============================================================================
class FixturePolicyTests : public juce::UnitTest
{
public:
    FixturePolicyTests()
        : juce::UnitTest("Fixture policy", "TestSupport") {}

    /** Guarda el registro de cobertura al entrar y lo restaura al salir: un test
        no puede borrar las filas que ya midieron los bancos. */
    struct LedgerSnapshot
    {
        const size_t files   = test_support::coverageLedger().size();
        const size_t benches = test_support::benchLedger().size();

        ~LedgerSnapshot()
        {
            test_support::coverageLedger().resize(files);
            test_support::benchLedger().resize(benches);
        }
    };

    void runTest() override
    {
        using namespace test_support;

        const auto tempRoot = [] { return tempTestDir("ABDJUNiO601_fixture_policy"); };

        // Un arbol que parece un repo: `Tests/fixtures` con un CSV senuelo. La
        // marca `.repo-root` la pone cada caso, para distinguir "sin raiz" de
        // "checkout ajeno".
        const auto makeCheckout = [](const juce::File& dir)
        {
            dir.getChildFile("Tests/fixtures").createDirectory();
            dir.getChildFile("Tests/fixtures/Juno60.csv").replaceWithText("# senuelo\n");
            return dir;
        };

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
            expect(deep.dir == root, "y da exactamente la raiz del repo");
        }

        beginTest("Un directorio fuera del repo no tiene raiz ni resuelve el fixture suelto");
        {
            // Un fixture suelto que no debe servir: no hay marca.
            const auto outside = makeCheckout(tempRoot().getChildFile("fuera_del_repo"));

            // La raiz se pregunta por el directorio, no moviendo el cwd: la
            // respuesta no puede depender del estado global de la suite.
            const auto root = resolveRepoRoot(outside, {});
            expect(!root.valid(), "sin marca por encima no hay raiz");

            // El fixture suelto de ese directorio no puede servir al repo real.
            const auto real = requireFixture("Tests/fixtures/Juno60.csv",
                                               FixtureOptions{}.withAllowMissing(false));
            expect(!real.missing, "el fixture real del repo si existe");
            expect(real.file != outside.getChildFile("Tests/fixtures/Juno60.csv"),
                   "y no es el fixture suelto del directorio ajeno");
        }

        beginTest("Un checkout ajeno resuelve su propio arbol, nunca el de este repo");
        {
            const auto foreign = makeCheckout(tempRoot().getChildFile("checkout_ajeno"));
            foreign.getChildFile(kRepoRootMarker).replaceWithText("checkout ajeno\n");

            const auto foreignCsv = foreign.getChildFile("Tests/fixtures/Juno60.csv");

            const auto foreignRoot = resolveRepoRoot(foreign, {});
            expect(foreignRoot.valid(), "la marca del checkout ajeno define su raiz");
            expect(foreignRoot.dir == foreign, "y es ese directorio");

            const auto decoy = findRepoFile("Tests/fixtures/Juno60.csv", foreignRoot.dir);
            expect(decoy.existsAsFile(), "el checkout ajeno resuelve su fixture");
            expect(decoy == foreignCsv, "y es el suyo, no el del repo real");

            const auto real = findRepoFile("Tests/fixtures/Juno60.csv");
            if (real.existsAsFile())
                expect(real != decoy,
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
            expect(viaEnv.dir == realRoot,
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
            expect(!findRepoFile("Tests/fixtures/__no_existe__.csv", root).existsAsFile(),
                   "una ruta que no existe no resuelve a un fichero");
        }

        // ------------------------------------------------------------------
        // Fail-closed
        // ------------------------------------------------------------------

        beginTest("requireFixture decide entre fallo, omision y modo estricto");
        {
            // Las tres combinaciones del contrato: sin flag, con el flag de
            // permiso, y con `JUNO_REQUIRE_FIXTURES=1`, que prohibe omitir
            // incluso con el flag puesto.
            struct Case
            {
                bool allowMissing;
                bool strict;
                bool skipAllowed;
                const char* token;
            };

            const Case cases[] = {
                {false, false, false, kAllowMissingFixturesEnv},
                {true,  false, true,  kAllowMissingFixturesEnv},
                {true,  true,  false, kRequireFixturesEnv}};

            for (const auto& c : cases)
            {
                const auto check = requireFixture(
                    "Tests/fixtures/__no_existe__.csv",
                    FixtureOptions{}.withAllowMissing(c.allowMissing)
                        .withStrict(c.strict)
                        .withoutDeclarationCheck());
                const juce::String what = "allow=" + juce::String((int) c.allowMissing)
                                            + " strict=" + juce::String((int) c.strict);

                expect(check.missing, what + ": un fixture inexistente marca missing");
                expect(!check.file.existsAsFile(), what + ": sin File valido");
                expect(check.skipAllowed == c.skipAllowed, what + ": skipAllowed");
                expect(check.message.contains("Tests/fixtures/__no_existe__.csv"),
                       what + ": el mensaje nombra el fichero que falta");
                expect(check.message.contains(c.token),
                       what + ": el mensaje nombra la variable que decide");
                expect(check.message.contains("fail-closed") == ! c.skipAllowed,
                       what + ": dice si es un fallo o una omision");
            }
        }

        beginTest("Un fichero presente no se marca como ausente, ni con el modo estricto");
        {
            const auto present = requireFixture("CMakeLists.txt",
                                               FixtureOptions{}.withoutDeclarationCheck());
            expect(!present.missing, "CMakeLists.txt esta en la raiz del repo");
            expect(!present.file.getFullPathName().isEmpty(), "con ruta absoluta utilizable");

            const auto strict = requireFixture("CMakeLists.txt",
                                               FixtureOptions{}.withAllowMissing(true)
                                                   .withStrict(true)
                                                   .withoutDeclarationCheck());
            expect(!strict.missing, "el modo estricto no toca un fichero presente");
            expect(strict.file == present.file, "y resuelve el mismo fichero");
        }

        beginTest("Un artefacto pedido tiene que estar declarado en la tabla");
        {
            expect(isDeclaredArtifact("Tests/fixtures/Juno60.csv"),
                   "un fixture declarado se reconoce por su ruta");
            expect(isDeclaredArtifact("Tests\\fixtures\\Juno60.csv"),
                   "y tambien con separadores de Windows");

            expect(! isDeclaredArtifact("Tests/fixtures/__no_declarado__.csv"),
                   "una ruta que no esta en la tabla no se declara sola");
            expect(! isDeclaredArtifact("CMakeLists.txt"),
                   "el codigo del repo no es un artefacto");

            expect(isArtifactPath("Tests/fixtures/__no_declarado__.csv"),
                   "un CSV bajo Tests/fixtures es un artefacto");
            expect(! isArtifactPath("CMakeLists.txt"),
                   "CMakeLists.txt es codigo, no artefacto");

            const auto undeclared = requireFixture("Tests/fixtures/__no_declarado__.csv");

            expect(undeclared.missing, "un fixture no declarado no se da por medido");
            expect(undeclared.undeclared, "y se marca como no declarado");
            expect(! undeclared.skipAllowed,
                   "el flag de ausentes no puede tapar una ruta no declarada");
            expect(undeclared.message.contains("no esta declarado"), undeclared.message);

            const auto declared = requireFixture("Tests/fixtures/Juno60.csv");
            expect(! declared.undeclared, "un fixture declarado no se marca");
            expect(! declared.missing, "y si existe, se resuelve");

            expect(artifactDeclarationError("CMakeLists.txt").isEmpty(),
                   "el codigo del repo no exige declaracion");
            expect(artifactDeclarationError("Tests/fixtures/__no_declarado__.csv").isNotEmpty(),
                   "un artefacto de Tests/ no declarado si");
        }

        beginTest("La tabla de artefactos no repite rutas ni deja rutas vacias");
        {
            juce::StringArray seen;

            for (const auto& artifact : declaredArtifacts())
            {
                const juce::String path(artifact.path);

                expect(path.isNotEmpty(), "toda entrada declara ruta");
                expect(!seen.contains(path), "sin rutas repetidas: " + path);
                seen.add(path);
            }

            expect(seen.size() > 0, "la tabla no esta vacia");
        }

        beginTest("Solo los artefactos repo se exigen a un clon limpio");
        {
            juce::StringArray optional;

            for (const auto& artifact : declaredArtifacts())
            {
                const juce::String path(artifact.path);

                if (artifact.policy == ArtifactPolicy::repo)
                {
                    expect(!requireFixture(path).missing,
                           path + " esta declarado repo y tiene que existir");
                }
                else
                {
                    optional.add(path + (requireFixture(path).missing ? " (ausente)" : " (presente)"));
                }
            }

            // Los locales no se exigen: si faltan, el runner los reporta como
            // omitidos o como fallo, nunca como filas medidas.
            logMessage("artefactos locales opcionales: " + optional.joinIntoString(", "));
        }

        beginTest("El trackeo coincide con la politica repo/local");
        {
            // `resolveRepoRoot()` respeta `JUNO_REPO_ROOT`: si se apunta a otro
            // checkout, el trackeo se comprueba en ESE indice, no en el del cwd.
            const auto root = resolveRepoRoot().dir;
            expect(root.getFullPathName().isNotEmpty(), "hay raiz de repo");

            juce::StringArray declaredPaths;

            for (const auto& artifact : declaredArtifacts())
                declaredPaths.add(artifact.path);

            expect(declaredPaths.size() > 0, "la tabla declara al menos un artefacto");

            const auto snapshot = readTrackedArtifacts(root, declaredPaths);

            if (! snapshot.valid)
            {
                // Sin indice git (export sin .git, git fuera del PATH) no se
                // puede afirmar el trackeo: se dice una vez, sin inventar
                // cobertura ni repetir el aviso por artefacto.
                logMessage("SIN VERIFICAR (git): " + snapshot.detail);
            }
            else
            {
                juce::StringArray trackedLocals;

                for (const auto& artifact : declaredArtifacts())
                {
                    const juce::String path(artifact.path);

                    if (artifact.policy == ArtifactPolicy::repo)
                    {
                        expect(isTracked(snapshot, path),
                               path + " esta declarado repo: tiene que estar trackeado");
                    }
                    else if (isTracked(snapshot, path))
                    {
                        trackedLocals.add(path);
                    }
                }

                // La mitad simetrica: `local` significa opcional y fuera del
                // indice. Si esta trackeado, o se declara `repo` o sobra en git;
                // las dos cosas no pueden ser verdad a la vez.
                expect(trackedLocals.isEmpty(),
                       "artefacto(s) declarados local pero trackeados en git: "
                           + trackedLocals.joinIntoString(", ")
                           + " (o se declaran repo o salen del indice)");
            }
        }

        beginTest("La comprobacion distingue trackeado de no trackeado");
        {
            const auto sandbox = tempRoot().getChildFile("sandbox_git");
            sandbox.deleteRecursively();
            sandbox.createDirectory();

            const auto init = runGit(sandbox, { "init", "--quiet" });

            if (! init.started || init.exitCode != 0)
            {
                logMessage("SIN VERIFICAR (git init): " + init.output.trim());
                return;
            }

            const juce::String relative("Tests/fixtures/opcional.csv");
            sandbox.getChildFile("Tests/fixtures").createDirectory();
            expect(sandbox.getChildFile(relative).replaceWithText("# fixture local\n"),
                   "se pudo escribir el fichero de prueba en el sandbox");

            juce::StringArray requested;
            requested.add(relative);

            const auto before = readTrackedArtifacts(sandbox, requested);
            expect(before.valid && ! isTracked(before, relative),
                   "un fichero suelto no esta trackeado"
                       + (before.detail.isNotEmpty() ? " (" + before.detail + ")" : juce::String()));

            const auto add = runGit(sandbox, { "add", "--", relative });
            expect(add.exitCode == 0, "git add acepta el fichero: " + add.output.trim());

            const auto after = readTrackedArtifacts(sandbox, requested);
            expect(after.valid && isTracked(after, relative),
                   "tras git add si esta trackeado"
                       + (after.detail.isNotEmpty() ? " (" + after.detail + ")" : juce::String()));

            juce::StringArray fakePath;
            fakePath.add("Tests/baseline/no_existe.csv");

            const auto fake = readTrackedArtifacts(sandbox, fakePath);
            expect(fake.valid && fake.tracked.isEmpty(),
                   "una ruta inexistente tampoco esta trackeada");
        }

        beginTest("Un fichero ausente se reporta como omitido, nunca como cobertura");
        {
            const LedgerSnapshot snapshot;

            const auto strict = requireFixture("Tests/fixtures/__no_existe__.csv",
                                               FixtureOptions{}.withAllowMissing(false)
                                                   .withoutDeclarationCheck());
            recordCoverageFile("BenchDemo", "Tests/fixtures/__no_existe__.csv",
                               strict.skipAllowed ? "omitido" : "ausente");

            const auto lenient = requireFixture("Tests/fixtures/__no_existe__.csv",
                                                FixtureOptions{}.withAllowMissing(true)
                                                    .withStrict(false)
                                                    .withoutDeclarationCheck());
            recordCoverageFile("BenchDemo", "Tests/baseline/__no_existe__.csv",
                               lenient.skipAllowed ? "omitido" : "ausente");
            recordBenchRows("BenchDemo", "demo", 0);

            const auto report = coverageReport();

            expect(report.contains("COBERTURA: REPRODUCIBLE"), report);
            expect(report.contains("NO cuenta como cobertura"), report);
            expect(report.contains("Tests/baseline/__no_existe__.csv -> omitido"), report);
        }

        beginTest("El resumen separa las filas medidas de las omitidas");
        {
            const LedgerSnapshot snapshot;

            int savedRows = 0;
            for (const auto& bench : benchLedger())
                savedRows += bench.rows;

            recordCoverageFile("BenchDemo", "Tests/fixtures/Juno60.csv", "ok");
            recordBenchRows("BenchDemo", "j60", 56);

            const auto report = coverageReport();

            expect(report.contains("BenchDemo [j60]: 56 filas"), report);
            expect(report.contains("Filas comparadas contra linea base: " + juce::String(savedRows + 56)),
                   report);
        }

    }
};

static FixturePolicyTests fixturePolicyTestsInstance;
