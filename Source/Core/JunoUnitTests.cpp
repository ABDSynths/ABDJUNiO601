#define JUCE_UNIT_TESTS 1
#include <JuceHeader.h>
#include <cstdlib>

#include "JunoBuildStamp.h"
#include "Tests/TestRepoFile.h"

/**
 * JunoUnitTests — ConsoleRunner
 *
 * This file is the test runner entry point. All individual test classes
 * have been extracted to Source/Core/Tests/*.cpp.
 *
 * See:
 *   Source/Core/Tests/DCOTests.cpp              — JunoDCOTests, JunoSubOscTests, JunoNoiseTests
 *   Source/Core/Tests/ADSRTests.cpp             — JunoADSRTests, JunoADSRTimingTest
 *   Source/Core/Tests/VCFTests.cpp              — JunoVCFTests
 *   Source/Core/Tests/ChorusTests.cpp           — ChorusBBDTests
 *   Source/Core/Tests/SysExTests.cpp            — JunoSysExTests
 *   Source/Core/Tests/TapeTests.cpp             — JunoTapeTests
 *   Source/Core/Tests/FormatConverterTests.cpp  — JunoFormatConverterTests
 *   Source/Core/Tests/DCBCorrectorTests.cpp     — JunoDcbCorrectorTests
 *   Source/Core/Tests/SmartTapeTests.cpp        — JunoSmartTapeTests
 *   Source/Core/Tests/SmartImportHtmlTests.cpp  — JunoSmartImportHtmlTests
 *   Source/Core/Tests/MemoryTests.cpp           — JunoMemoryTests
 *   Source/Core/Tests/UnisonTests.cpp           — JunoUnisonTests
 *   Source/Core/Tests/PresetBrowserTests.cpp    — PresetBrowser layout tests
 *   Source/Core/Tests/ParameterLayoutTests.cpp  — 84 APVTS parameters / 27 Juno-60 patch IDs
 */

class ConsoleRunner : public juce::UnitTestRunner
{
    void logMessage(const juce::String& message) override
    {
        std::printf("%s\n", message.toRawUTF8());
    }
};

namespace
{
/** Filtro `--only=<subcadena>`: nombre vacio quiere decir "todas las pruebas". */
struct OnlyFilter
{
    juce::String needle;
    bool valid = true; // false: argumento desconocido o sin nombre
};

constexpr const char* kUsage =
    "Uso: JunoUnitTests [--only=<subcadena>]\n"
    "  --only=<subcadena>  ejecuta solo las pruebas cuyo nombre contiene\n"
    "                      <subcadena>, sin distinguir mayusculas\n"
    "                      (ej. --only=ADSR).\n"
    "  Sin argumentos ejecuta todas.\n";

OnlyFilter parseArgs(int argc, char* argv[])
{
    OnlyFilter filter;

    for (int i = 1; i < argc; ++i)
    {
        const juce::String arg(argv[i]);

        if (arg == "--only" && i + 1 < argc)
            filter.needle = juce::String(argv[++i]);
        else if (arg.startsWith("--only="))
            filter.needle = arg.fromFirstOccurrenceOf("=", false, false);
        else
        {
            std::printf("Argumento no reconocido: %s\n%s", arg.toRawUTF8(), kUsage);
            filter.valid = false;
            return filter;
        }

        filter.needle = filter.needle.trim();

        if (filter.needle.isEmpty())
        {
            std::printf("--only necesita un nombre (ej. --only=ADSR)\n%s", kUsage);
            filter.valid = false;
            return filter;
        }
    }

    return filter;
}

/** Pruebas registradas cuyo nombre contiene `needle` (sin distinguir mayusculas). */
juce::Array<juce::UnitTest*> testsMatching(const juce::String& needle)
{
    juce::Array<juce::UnitTest*> selected;

    for (auto* test : juce::UnitTest::getAllTests())
        if (test->getName().containsIgnoreCase(needle))
            selected.add(test);

    return selected;
}

/** Sello generado en build: modelo, commit, hash de las fuentes y fecha. */
void printBuildStamp()
{
    std::printf("--- BUILD: %s (modelo %d) | commit %s%s | fuentes %s | %s UTC ---\n",
                juno_build_stamp::kModelName,
                juno_build_stamp::kModel,
                juno_build_stamp::kCommit,
                juno_build_stamp::kDirty ? " (arbol sucio)" : "",
                juno_build_stamp::kSourceHash,
                juno_build_stamp::kBuildTimeUtc);
}

struct Freshness
{
    bool rootFound = false;
    bool stale     = false;
    juce::String newestPath;
    juce::Time newestTime;
    juce::Time binaryTime;
};

/**
 * Extensiones que el compilador consume.
 *
 * Solo un cambio en estas deja obsoleto el ejecutable. Los recursos de la
 * WebUI (.js/.css/.html) viven en Source/UI/WebUI pero NO se compilan en
 * JunoUnitTests: los embebe el target del plugin, y las pruebas de WebUI los
 * leen del disco en tiempo de ejecucion. Incluirlos hacia que tocar un .js
 * avisara de "BINARIO OBSOLETO" (y con JUNO_REQUIRE_FRESH=1 abortara) sin que
 * hubiera nada que recompilar en este target.
 *
 * Los headers se incluyen porque varias pruebas incluyen headers de
 * Source/UI (PresetBrowser.h, CalibrationBridgeAction.h): un header tocado
 * sin recompilar si deja el binario midiendo codigo viejo.
 */
bool isCompiledSource(const juce::File& file)
{
    static const juce::StringArray compiledExtensions{
        ".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx", ".inl", ".ipp"};

    return compiledExtensions.contains(file.getFileExtension().toLowerCase());
}

/** Compara la fecha del ejecutable con la del fichero compilado mas nuevo de Source/. */
Freshness checkFreshness()
{
    Freshness freshness;

    auto root = test_support::resolveRepoRoot();

    // Ejecutado fuera de la raiz (doble clic, IDE): se intenta desde el exe.
    if (!root.valid())
        root = test_support::resolveRepoRoot(
            juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory(), {});

    if (!root.valid())
        return freshness;

    const auto sourceDir = root.dir.getChildFile("Source");
    if (!sourceDir.isDirectory())
        return freshness;

    freshness.rootFound = true;

    juce::Array<juce::File> files;
    sourceDir.findChildFiles(files, juce::File::findFiles, true);

    for (const auto& file : files)
    {
        if (!isCompiledSource(file))
            continue;

        const auto time = file.getLastModificationTime();
        if (time > freshness.newestTime)
        {
            freshness.newestTime = time;
            freshness.newestPath = file.getFullPathName();
        }
    }

    freshness.binaryTime = juce::File::getSpecialLocation(juce::File::currentExecutableFile)
                               .getLastModificationTime();
    freshness.stale = freshness.newestTime > freshness.binaryTime;
    return freshness;
}

bool requireFreshBuild()
{
    return juce::SystemStats::getEnvironmentVariable("JUNO_REQUIRE_FRESH", "0").trim() == "1";
}
} // namespace

int main(int argc, char* argv[])
{
    printBuildStamp();

    const auto freshness       = checkFreshness();
    const bool freshnessNeeded = requireFreshBuild();

    if (!freshness.rootFound)
    {
        std::printf("--- FRESCURA: no se encontro la raiz del repo; no se puede comparar con las fuentes compiladas de Source/ ---\n");

        if (freshnessNeeded)
        {
            std::printf("--- JUNO_REQUIRE_FRESH=1: se aborta sin ejecutar pruebas ---\n");
            return 3;
        }
    }
    else if (freshness.stale)
    {
        std::printf("--- AVISO: BINARIO OBSOLETO: %s es de %s y el ejecutable es de %s ---\n",
                    freshness.newestPath.toRawUTF8(),
                    freshness.newestTime.formatted("%Y-%m-%d %H:%M:%S").toRawUTF8(),
                    freshness.binaryTime.formatted("%Y-%m-%d %H:%M:%S").toRawUTF8());

        if (freshnessNeeded)
        {
            std::printf("--- JUNO_REQUIRE_FRESH=1: se aborta antes de ejecutar pruebas ---\n");
            return 3;
        }

        std::printf("--- Recompila JunoUnitTests para medir el codigo actual ---\n");
    }
    else
    {
        std::printf("--- FRESCURA: ejecutable mas nuevo que las fuentes compiladas de Source/ ---\n");
    }

    const auto filter = parseArgs(argc, argv);

    if (!filter.valid)
        return 2;

    const auto& allTests                  = juce::UnitTest::getAllTests();
    juce::Array<juce::UnitTest*> selected = allTests;

    if (filter.needle.isNotEmpty())
    {
        selected = testsMatching(filter.needle);

        // Cero pruebas no es una suite que pase: es un nombre mal escrito (o
        // una prueba renombrada). Se falla en vez de salir en verde sin medir.
        if (selected.isEmpty())
        {
            std::printf("--- --only=%s no coincide con ninguna de las %d pruebas ---\n",
                        filter.needle.toRawUTF8(), allTests.size());
            return 2;
        }

        std::printf("--- filtro --only=%s: %d de %d pruebas ---\n",
                    filter.needle.toRawUTF8(), selected.size(), allTests.size());
    }

    std::printf("--- JUNO UNIT TESTS STARTING ---\n");
    ConsoleRunner runner;
    runner.setPassesAreLogged(true);
    runner.runTests(selected);

    int totalFailures = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        if (auto* r = runner.getResult(i))
        {
            totalFailures += r->failures;
        }
    }

    // Separa lo medido de lo que depende de un fixture local (un skip no es
    // cobertura). En una tirada filtrada no se imprime: el registro solo tiene
    // lo que ha tocado el filtro, y leerlo como cobertura del clon mentiria.
    if (filter.needle.isEmpty())
        std::printf("%s", test_support::coverageReport().toRawUTF8());
    else
        std::printf("--- COBERTURA: sin resumen en tirada filtrada (--only=%s) ---\n",
                    filter.needle.toRawUTF8());

    std::printf("--- JUNO UNIT TESTS FINISHED ---\n");
    return (totalFailures > 0) ? 1 : 0;
}
