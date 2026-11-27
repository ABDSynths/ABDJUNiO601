#define JUCE_UNIT_TESTS 1
#include <JuceHeader.h>

#include "../BuildVersion.h"
#include "BaselineManifest.h"

// ============================================================================
// Manifiesto de lineas base
//
// Un CSV de linea base solo protege si se sabe con que se genero. Este test
// cruza cada linea base con `Tests/baseline/baseline_manifest.json`:
//
//   - el fixture declarado sigue siendo el mismo (SHA-256) y aporta las mismas
//     filas;
//   - la linea base tiene exactamente las filas y los escenarios declarados,
//     sin repetidos, de mas ni de menos, y en el mismo orden;
//   - las filas cuadran con el fixture (`compiled` cuenta como fixture).
//
// La configuracion de generacion (frecuencia, bloque, ventana, nota... y la
// version del motor) no se puede comprobar desde aqui sin duplicar las
// constantes del rig: la exige cada banco (`renderPatchBank` y el banco de
// render) contra la suya. La excepcion es `buildVersion`, que no depende del rig
// y se cruza aqui con todas las entradas del manifiesto.
//
// Un fixture local ausente se reporta como omitido/ausente segun la politica de
// siempre: nunca cuenta como filas verificadas.
// ============================================================================
class BaselineManifestTests : public juce::UnitTest
{
public:
    BaselineManifestTests()
        : juce::UnitTest("Baseline manifest", "TestSupport") {}

    static bool isRepoArtifact(const juce::String& path)
    {
        for (const auto& artifact : test_support::declaredArtifacts())
            if (juce::String(artifact.path) == path)
                return artifact.policy == test_support::ArtifactPolicy::repo;

        return false;
    }

    void runTest() override
    {
        using namespace test_support;

        beginTest("SHA-256 coincide con los vectores conocidos");
        {
            const juce::MemoryBlock abc("abc", 3);
            expectEquals(sha256Hex(abc.getData(), abc.getSize()),
                         juce::String("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"),
                         "SHA-256('abc')");

            // Cadena vacia: cubre el padding sin bloque de datos.
            expectEquals(sha256Hex("", 0),
                         juce::String("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"),
                         "SHA-256('')");
        }

        const auto root = resolveRepoRoot().dir;
        expect(root.getFullPathName().isNotEmpty(), "hay raiz de repo");

        const auto manifest = loadBaselineManifest();
        expect(manifest.ok, "el manifiesto carga: " + manifest.error);

        if (!manifest.ok)
            return;

        // Procedencia: los bancos contrastan la generacion completa de su linea
        // base con la del rig (`checkGenerationForBaseline`, en
        // RenderFingerprintTests). Aqui se cruza el unico campo que no depende de
        // las constantes del rig, `buildVersion`, con todas las entradas: asi el
        // desajuste no queda silencioso si el banco no corre (filtro) o su linea
        // base falta. El resto de la configuracion sigue en el banco.
        beginTest("Procedencia: version del motor declarada por las lineas base");
        {
            const juce::String build = juce::String(JUNO_BUILD_VERSION).trim();

            juce::StringArray verified, mismatched;

            for (const auto& entry : manifest.entries)
            {
                const auto problems = checkBuildVersion(entry.generation.buildVersion, build);

                if (problems.isEmpty())
                {
                    verified.add(entry.path);
                }
                else
                {
                    for (const auto& problem : problems)
                        mismatched.add(entry.path + ": " + problem);
                }
            }

            logMessage("BASELINE_PROVENANCE,buildVersion=" + build + ",verificadas=" + verified.joinIntoString(";"));

            if (!mismatched.isEmpty())
                logMessage("BASELINE_PROVENANCE_AVISO," + mismatched.joinIntoString(";"));

            expect(mismatched.isEmpty(),
                   "procedencia: " + mismatched.joinIntoString(" | "));
        }

        beginTest("El manifiesto declara cada linea base una sola vez");
        {
            juce::StringArray declared, duplicates;

            for (const auto& entry : manifest.entries)
            {
                if (declared.contains(entry.path))
                    duplicates.add(entry.path);

                declared.add(entry.path);
            }

            expect(duplicates.isEmpty(),
                   "sin entradas repetidas: " + duplicates.joinIntoString(", "));

            juce::StringArray expected;
            for (const auto& artifact : declaredArtifacts())
                if (juce::String(artifact.path).endsWith("_baseline.csv"))
                    expected.add(artifact.path);

            for (const auto& path : expected)
                expect(declared.contains(path), "el manifiesto declara " + path);

            for (const auto& path : declared)
                expect(expected.contains(path), "sin lineas base de mas: " + path);

            for (const auto& entry : manifest.entries)
            {
                expect(entry.bench.isNotEmpty(), entry.path + ": declara el banco que la genera");
                expect(entry.rows > 0, entry.path + ": declara filas");
                expect(!entry.scenarios.isEmpty(), entry.path + ": declara escenarios");
                expect(entry.rows == entry.scenarios.size(),
                       entry.path + ": filas (" + juce::String(entry.rows) + ") y escenarios (" + juce::String(entry.scenarios.size()) + ") cuadran");
                expect(entry.generation.sampleRate > 0.0, entry.path + ": declara sampleRate");
                expect(entry.generation.blockSize > 0, entry.path + ": declara blockSize");
                expect(entry.generation.seconds > 0.0, entry.path + ": declara la ventana");
                expect(entry.generation.models.size() > 0, entry.path + ": declara los modelos");
                expect(!entry.generation.buildVersion.isEmpty(),
                       entry.path + ": declara la version del motor (buildVersion)");
            }
        }

        beginTest("Cada fixture declarado coincide en hash y filas");
        {
            for (const auto& entry : manifest.entries)
            {
                const auto& fixture = entry.fixture;

                if (fixture.kind != "csv")
                {
                    const auto problems = checkManifestFixture(entry, root);
                    expect(problems.isEmpty(), entry.path + ": " + problems.joinIntoString(" | "));
                    continue;
                }

                const auto file = root.getChildFile(fixture.path);

                if (!file.existsAsFile())
                {
                    // Un fixture local ausente no es un hallazgo: se reporta
                    // como omitido (con flag) o como fallo de la politica.
                    const bool repo = isRepoArtifact(fixture.path);
                    recordCoverageFile("BaselineManifest", fixture.path,
                                       repo ? "ausente" : (missingFixturesAllowed() ? "omitido" : "ausente"));

                    expect(repo || missingFixturesAllowed(),
                           "falta el fixture '" + fixture.path + "' de " + entry.path + (repo ? " (declarado repo: no se puede omitir)" : " (fail-closed: define " + juce::String(kAllowMissingFixturesEnv) + "=1)"));
                    continue;
                }

                const auto problems = checkManifestFixture(entry, root);
                expect(problems.isEmpty(), entry.path + ": " + problems.joinIntoString(" | "));
            }
        }

        beginTest("Cada linea base coincide con su manifiesto");
        {
            for (const auto& entry : manifest.entries)
            {
                const auto check = requireFixture(entry.path);

                if (check.missing)
                {
                    recordCoverageFile("BaselineManifest", entry.path,
                                       check.skipAllowed ? "omitido" : "ausente");
                    expect(check.skipAllowed, check.message);
                    continue;
                }

                const auto problems = checkManifestBaseline(entry, check.file.loadFileAsString());
                expect(problems.isEmpty(), entry.path + ": " + problems.joinIntoString(" | "));
            }
        }
    }
};

static BaselineManifestTests baselineManifestTestsInstance;
