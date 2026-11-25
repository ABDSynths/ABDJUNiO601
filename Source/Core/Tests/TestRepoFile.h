#pragma once

#include <JuceHeader.h>

#include <vector>

namespace test_support
{
// ============================================================================
// Raiz del repositorio: explicita, no "la primera que aparezca"
//
// Antes se subia desde el cwd buscando el fichero concreto. Eso resolvia a
// cualquier cosa: un cwd dentro de otro checkout, un ancestro con un `Tests/`
// suelto o un build lejano podian satisfacer la ruta sin que fuera este repo.
//
// Ahora la raiz se fija una vez y los ficheros se resuelven SOLO bajo ella:
//   1) `JUNO_REPO_ROOT`, si esta definida (manda sobre todo lo demas);
//   2) si no, el directorio ascendente que contenga la marca `.repo-root`.
// Sin raiz no hay fichero: no se busca en ningun otro sitio.
// ============================================================================

/** Variable de entorno con la raiz explicita. Gana sobre la marca. */
inline constexpr const char* kRepoRootEnvVar = "JUNO_REPO_ROOT";

/** Marca versionada que vive en la raiz del repo. */
inline constexpr const char* kRepoRootMarker = ".repo-root";

struct RepoRoot
{
    juce::File dir;      // vacio si no hay raiz
    juce::String source; // kRepoRootEnvVar, kRepoRootMarker o vacio

    bool valid() const { return dir.getFullPathName().isNotEmpty(); }
};

inline bool hasRootMarker(const juce::File& dir)
{
    return dir.isDirectory() && dir.getChildFile(kRepoRootMarker).existsAsFile();
}

/** Valor actual de `JUNO_REPO_ROOT` (vacio si no esta definida). */
inline juce::String repoRootEnvValue()
{
    return juce::SystemStats::getEnvironmentVariable(kRepoRootEnvVar, {}).trim();
}

/**
    Resuelve la raiz a partir de un directorio de arranque y de un valor de
    variable ya leido. Las dos cosas son parametros para poder probar los casos
    "cwd fuera del repo" y "checkout ajeno" sin tocar el entorno del proceso.

    Una raiz explicita invalida NO cae a la marca: si pediste una raiz concreta
    y no sirve, el resultado es "sin raiz" (fail-closed).
*/
inline RepoRoot resolveRepoRoot(const juce::File& startDir, const juce::String& envRoot)
{
    RepoRoot root;

    if (envRoot.isNotEmpty())
    {
        const juce::File dir(envRoot);
        if (hasRootMarker(dir))
        {
            root.dir    = dir;
            root.source = kRepoRootEnvVar;
        }
        return root;
    }

    auto dir = startDir.getFullPathName().isNotEmpty()
                   ? startDir
                   : juce::File::getCurrentWorkingDirectory();

    if (!dir.isDirectory())
        dir = dir.getParentDirectory();

    for (;;)
    {
        if (hasRootMarker(dir))
        {
            root.dir    = dir;
            root.source = kRepoRootMarker;
            return root;
        }

        const auto parent = dir.getParentDirectory();
        if (parent == dir || parent.getFullPathName().isEmpty())
            break;

        dir = parent;
    }

    return root;
}

/** Raiz real del proceso: `JUNO_REPO_ROOT` o la marca subiendo desde el cwd. */
inline RepoRoot resolveRepoRoot()
{
    return resolveRepoRoot(juce::File::getCurrentWorkingDirectory(), repoRootEnvValue());
}

/**
    Resuelve una ruta relativa a la raiz. Nunca sale de la raiz ni busca en
    ancestros: si el fichero no esta ahi, el resultado es un File invalido.
*/
inline juce::File findRepoFile(const juce::String& relativePath,
                               const juce::File& rootOverride = {})
{
    if (relativePath.isEmpty() || juce::File::isAbsolutePath(relativePath) || relativePath.contains(".."))
        return {};

    const juce::File root = rootOverride.getFullPathName().isNotEmpty()
                                ? rootOverride
                                : resolveRepoRoot().dir;

    if (root.getFullPathName().isEmpty())
        return {};

    const auto candidate = root.getChildFile(relativePath);
    return candidate.existsAsFile() ? candidate : juce::File();
}

/**
    Fichero de `docs/` (grabaciones de cinta): material OPCIONAL, no fixture.
    `docs/` esta en `.gitignore`, asi que un clon limpio nunca lo tiene y exigirlo
    volveria el gate rojo por material que no viaja con el codigo. Se resuelve
    bajo la misma raiz anclada que los fixtures, y si falta devuelve un File
    invalido para que el test avise en vez de inventar una ruta.
*/
inline juce::File findDocsFile(const juce::String& relativePath)
{
    return findRepoFile("docs/" + relativePath);
}

/** Donde se ha buscado, para los mensajes de fallo. */
inline juce::String describeRoot()
{
    const auto root = resolveRepoRoot();

    return root.valid()
               ? "bajo la raiz " + root.dir.getFullPathName()
               : juce::String("sin raiz de repo (define ") + kRepoRootEnvVar
                     + " o deja la marca " + kRepoRootMarker + " en la raiz)";
}

/**
    Fichero del repo que un test necesita para comprobar un contrato (fuente,
    `CMakeLists.txt`, HTML, JS...). No es un fixture: los CSV y los WAV son
    datos de medida, esto es codigo del repo, asi que la ausencia se reporta
    SIEMPRE como fallo (no la tapa `JUNO_ALLOW_MISSING_FIXTURES`) y el mensaje
    ancla donde se busco. Devuelve el File, invalido si faltaba.
*/
// Definidas mas abajo, junto a la tabla de artefactos; se declaran aqui porque
// `requireRepoFile` y `requireFixture` tienen que rechazar rutas no declaradas.
inline bool isDeclaredArtifact(const juce::String& relativePath);
inline juce::String artifactDeclarationError(const juce::String& relativePath);

inline juce::File requireRepoFile(juce::UnitTest& test, const juce::String& relativePath,
                                  const juce::String& why)
{
    // Los ficheros de codigo (CMakeLists, HTML, fuentes) no son artefactos y no
    // se declaran. Si un test pide un fixture o una linea base por aqui, tiene
    // que estar en la tabla como cualquier otro.
    const auto declarationError = artifactDeclarationError(relativePath);

    if (declarationError.isNotEmpty())
    {
        test.expect(false, why + ": " + declarationError);
        return {};
    }

    const auto file = findRepoFile(relativePath);

    test.expect(file.existsAsFile(), why + ": falta '" + relativePath + "' " + describeRoot());

    return file;
}

// ============================================================================
// Politica fail-closed para fixtures y lineas base versionados
//
// `Tests/fixtures/*.csv` y `Tests/baseline/*.csv` estan commiteados: son parte
// del contrato de regresion del repo. Si falta uno, la prueba tiene que FALLAR,
// no omitirse en silencio (un skip oculto convierte una regresion en verde).
//
// Omitir solo se permite con el flag explicito `JUNO_ALLOW_MISSING_FIXTURES=1`,
// pensado para builds parciales o para regenerar una linea base desde cero.
// `JUNO_REQUIRE_FIXTURES=1` convierte en fallo incluso ese skip: es el modo con
// el que un checkout sin fixtures no puede salir en verde.
// Los bancos opcionales que NO estan versionados (p. ej. `juno6.patches`) no
// pasan por aqui: siguen teniendo su propio opt-in por variable de entorno.
// ============================================================================

/** Variable de entorno que autoriza omitir una prueba con ficheros ausentes. */
inline constexpr const char* kAllowMissingFixturesEnv = "JUNO_ALLOW_MISSING_FIXTURES";

/** true solo si el flag vale exactamente "1". */
inline bool missingFixturesAllowed()
{
    return juce::SystemStats::getEnvironmentVariable(kAllowMissingFixturesEnv, "0").trim() == "1";
}

/**
    Variable que prohibe omitir aunque el flag de permiso este puesto.

    Un checkout sin `Tests/fixtures` no puede salir en verde: con el modo
    estricto activo, la ausencia de un fichero requerido es un fallo y no un
    skip, aunque tambien este definido `JUNO_ALLOW_MISSING_FIXTURES=1`.
*/
inline constexpr const char* kRequireFixturesEnv = "JUNO_REQUIRE_FIXTURES";

/** true solo si el modo estricto vale exactamente "1". */
inline bool fixturesRequired()
{
    return juce::SystemStats::getEnvironmentVariable(kRequireFixturesEnv, "0").trim() == "1";
}

struct FixtureCheck
{
    juce::File file; // valido solo si `missing` es false
    bool missing     = true;
    bool skipAllowed = false;
    bool undeclared  = false; // la ruta no figura en declaredArtifacts()
    juce::String message; // listo para pasar a expect()
};

/** Opciones de `requireFixture`, con nombre en el call site.

    Los valores iniciales son los del entorno, que es el comportamiento por
    defecto de la funcion. `withAllowMissing`/`withStrict` los sobrescriben
    para los tests de la politica; `withoutDeclarationCheck` permite resolver
    rutas que no son fixtures declarados (solo para esos tests).
*/
struct FixtureOptions
{
    bool allowMissing    = missingFixturesAllowed();
    bool strict          = fixturesRequired();
    bool requireDeclared = true;

    FixtureOptions withAllowMissing(bool value) const
    {
        auto options         = *this;
        options.allowMissing = value;
        return options;
    }

    FixtureOptions withStrict(bool value) const
    {
        auto options   = *this;
        options.strict = value;
        return options;
    }

    FixtureOptions withoutDeclarationCheck() const
    {
        auto options            = *this;
        options.requireDeclared = false;
        return options;
    }
};

/**
    Resuelve un fichero requerido del repo y prepara el mensaje de fallo.

    - `options.allowMissing`: permite recorrer la rama del skip sin tocar el
      entorno (lo usan los tests de esta propia politica).
    - `options.strict`: convierte el skip en fallo aunque `allowMissing` diga
      que si.
    - `options.requireDeclared`: exige que la ruta figure en la tabla de
      artefactos; se desactiva solo en los tests de la politica.

    Los valores por defecto son los del entorno y `requireDeclared = true`.
*/
inline FixtureCheck requireFixture(const juce::String& relativePath,
                                   FixtureOptions options = {})
{
    FixtureCheck check;

    // Un fixture o una linea base que no esta en la tabla no se mide: aunque el
    // fichero exista en este disco, un clon limpio no lo tendria y la cobertura
    // seria la de este checkout, no la del contrato. Es un error de programacion,
    // no una ausencia de entorno, asi que el flag de ausentes no lo tapa.
    if (options.requireDeclared && ! isDeclaredArtifact(relativePath))
    {
        check.missing     = true;
        check.skipAllowed = false;
        check.undeclared  = true;
        check.message     = "'" + relativePath + "' no esta declarado en declaredArtifacts()"
                            " (Source/Core/Tests/TestRepoFile.h); anadelo con su"
                            " politica repo/local";
        return check;
    }

    check.file        = findRepoFile(relativePath);
    check.missing     = !check.file.existsAsFile();
    // El modo estricto gana al flag de permiso: se decide al final, para que
    // activarlo baste en cualquier entorno.
    check.skipAllowed = options.allowMissing && ! options.strict;

    if (check.missing)
    {
        const juce::String reason =
            options.strict
                ? " (fail-closed: " + juce::String(kRequireFixturesEnv)
                      + "=1 no permite omitir; un checkout sin fixtures no puede salir en verde)"
                : (options.allowMissing
                       ? " (omitido: " + juce::String(kAllowMissingFixturesEnv) + "=1)"
                       : " (fail-closed: define " + juce::String(kAllowMissingFixturesEnv)
                             + "=1 solo si de verdad quieres omitirlo)");

        check.message = "falta el fichero requerido '" + relativePath + "' " + describeRoot() + reason;
    }

    return check;
}

// ============================================================================
// Inventario declarativo: que artefacto es del repo y cual es local
//
// Un artefacto declarado `repo` es un contrato: viaja en el indice de git, asi
// que un clon limpio lo tiene y la prueba puede exigirlo. Los `local` son
// material del banco (capturas, lineas base regeneradas a mano): siguen siendo
// opcionales, y si faltan el runner los reporta como omitidos, nunca como filas
// medidas.
//
// La distincion no se adivina en runtime: sale de esta tabla, la unica fuente
// de verdad. `FixturePolicyTests` comprueba que cada entrada `repo` este de
// verdad trackeada (una sola llamada a `git ls-files` para todas las rutas),
// no solo que el fichero exista en este disco. Ademas, `requireFixture` (y `requireRepoFile` para las
// rutas bajo `Tests/`) rechazan cualquier fixture o linea base que no figure
// aqui: anadir un CSV sin declararlo falla en el banco que lo pide.
// ============================================================================

enum class ArtifactPolicy
{
    repo, // versionado y requerido en un clon limpio
    local // opcional: puede no estar en este clon
};

struct RepoArtifact
{
    const char* path; // ruta relativa a la raiz del repo
    ArtifactPolicy policy;
};

/** Tabla unica de fixtures y lineas base con su politica. */
inline const std::vector<RepoArtifact>& declaredArtifacts()
{
    static const std::vector<RepoArtifact> table {
        { "Tests/fixtures/Juno60.csv",                       ArtifactPolicy::repo },
        // Perfiles de calibracion (formato v1..v5, el congelado y el resultado
        // esperado): viajan con el codigo, asi que un clon limpio los tiene y
        // el gate los exige; `CalibrationMigrationTests` consume v1.
        { "Tests/fixtures/calibration/expected.json",        ArtifactPolicy::repo },
        { "Tests/fixtures/calibration/v1.json",              ArtifactPolicy::repo },
        { "Tests/fixtures/calibration/v2.json",              ArtifactPolicy::repo },
        { "Tests/fixtures/calibration/v3.json",              ArtifactPolicy::repo },
        { "Tests/fixtures/calibration/v4.json",              ArtifactPolicy::repo },
        { "Tests/fixtures/calibration/v5.json",              ArtifactPolicy::repo },
        { "Tests/fixtures/calibration/v5_frozen.json",       ArtifactPolicy::repo },
        { "Tests/baseline/render_baseline.csv",              ArtifactPolicy::repo },
        { "Tests/baseline/j60_patches_baseline.csv",         ArtifactPolicy::repo },
        { "Tests/baseline/baseline_manifest.json",            ArtifactPolicy::repo },
        { "J106_Factory_Bank.csv",                           ArtifactPolicy::repo },
        { "Tests/fixtures/Juno6.csv",                        ArtifactPolicy::repo },
        { "Tests/fixtures/KR106_J106.csv",                    ArtifactPolicy::repo },
        { "Tests/baseline/j6_patches_baseline.csv",          ArtifactPolicy::repo },
        { "Tests/baseline/j6_from_j60_patches_baseline.csv", ArtifactPolicy::repo },
        { "Tests/baseline/j106_patches_baseline.csv",        ArtifactPolicy::repo },
        { "Tests/baseline/j106_kr_patches_baseline.csv",     ArtifactPolicy::repo },
        // Las grabaciones de cinta de `docs/` no se declaran aqui: son material
        // opcional que no se versiona, y los tests las resuelven con
        // `findDocsFile` (ver Tests/baseline/README.md).
    };

    return table;
}

/** Ruta canonica para comparar con la tabla: separadores `/`, sin `./` inicial. */
inline juce::String canonicalArtifactPath(juce::String path)
{
    path = path.replaceCharacter('\\', '/');

    while (path.startsWith("./"))
        path = path.substring(2);

    return path;
}

/** true si `relativePath` figura en `declaredArtifacts()`. */
inline bool isDeclaredArtifact(const juce::String& relativePath)
{
    const auto path = canonicalArtifactPath(relativePath);

    for (const auto& artifact : declaredArtifacts())
        if (path == artifact.path)
            return true;

    return false;
}

/** true si la ruta esta bajo `Tests/fixtures` o `Tests/baseline`. */
inline bool isArtifactPath(const juce::String& relativePath)
{
    const auto path = canonicalArtifactPath(relativePath);

    return path.startsWith("Tests/fixtures/") || path.startsWith("Tests/baseline/");
}

/**
    Error si `relativePath` es un fixture o una linea base y no esta declarado.
    Vacio para las rutas declaradas y para el codigo del repo (fuentes, HTML,
    CMakeLists...), que no son artefactos y no pasan por la tabla.
*/
inline juce::String artifactDeclarationError(const juce::String& relativePath)
{
    if (! isArtifactPath(relativePath) || isDeclaredArtifact(relativePath))
        return {};

    return "'" + relativePath + "' es un artefacto y no esta declarado en"
           " declaredArtifacts() (Source/Core/Tests/TestRepoFile.h); anadelo"
           " con su politica repo/local";
}

struct GitCommandResult
{
    bool started = false; // false: no se pudo lanzar git
    int exitCode = -1;
    juce::String output;
};

/** Tope de espera para cualquier git del gate: no puede colgar la suite. */
inline constexpr int kGitTimeoutMs = 10000;

/** Ejecuta `git -C <repoRoot> <args>` y devuelve salida y codigo. */
inline GitCommandResult runGit(const juce::File& repoRoot, const juce::StringArray& args)
{
    GitCommandResult result;

    juce::StringArray command { "git", "-C", repoRoot.getFullPathName() };
    command.addArray(args);

    juce::ChildProcess git;

    if (! git.start(command, juce::ChildProcess::wantStdOut | juce::ChildProcess::wantStdErr))
    {
        result.output = "no se pudo lanzar git (no esta en el PATH?)";
        return result;
    }

    result.started = true;

    // Un git colgado (hook, indice bloqueado, PATH raro) no puede colgar la
    // suite: se mata y se trata como "no verificado", nunca como verde.
    if (! git.waitForProcessToFinish(kGitTimeoutMs))
    {
        git.kill();
        result.output   = "git no termino en " + juce::String(kGitTimeoutMs) + " ms";
        result.exitCode = -1;
        return result;
    }

    result.output   = git.readAllProcessOutput();
    result.exitCode = git.getExitCode();
    return result;
}

/** Conjunto trackeado que devuelve una sola invocacion de `git ls-files`. */
struct GitTrackSnapshot
{
    bool valid = false;        // git respondio: el conjunto es fiable
    juce::StringArray tracked; // rutas relativas normalizadas
    juce::String detail;       // por que no es valido, si no lo es
};

/**
    Lee de una vez el estado de todas las rutas: una sola invocacion de
    `git ls-files`, con las rutas como pathspec, y la comparacion se hace en
    memoria. La salida queda acotada a esas rutas, asi que no depende del
    tamano del repo ni de leer el indice entero.

    Sin `-z`: `ChildProcess::readAllProcessOutput()` devuelve un `String` y se
    corta en el primer NUL, asi que la salida binaria perderia todas las rutas.
    Una ruta por linea es texto y nuestras rutas no llevan saltos ni comillas.
*/
inline GitTrackSnapshot readTrackedArtifacts(const juce::File& repoRoot,
                                             const juce::StringArray& relativePaths)
{
    GitTrackSnapshot snapshot;

    if (! repoRoot.isDirectory() || relativePaths.isEmpty())
    {
        snapshot.detail = "sin raiz o sin rutas que comprobar";
        return snapshot;
    }

    juce::StringArray args { "ls-files", "--" };

    for (const auto& path : relativePaths)
        args.add(canonicalArtifactPath(path));

    const auto git = runGit(repoRoot, args);

    if (! git.started)
    {
        snapshot.detail = git.output;
        return snapshot;
    }

    if (git.exitCode != 0)
    {
        snapshot.detail = git.output.isNotEmpty()
                              ? git.output.trim()
                              : "git ls-files salio con " + juce::String(git.exitCode);
        return snapshot;
    }

    snapshot.valid = true;

    for (const auto& line : juce::StringArray::fromLines(git.output))
    {
        const auto path = canonicalArtifactPath(line.trim());

        if (path.isNotEmpty())
            snapshot.tracked.add(path);
    }

    return snapshot;
}

/** true si `relativePath` esta en el conjunto de `readTrackedArtifacts`. */
inline bool isTracked(const GitTrackSnapshot& snapshot, const juce::String& relativePath)
{
    return snapshot.tracked.contains(canonicalArtifactPath(relativePath));
}

// ============================================================================
// Registro de cobertura: lo medido vs lo que depende de un fixture local
//
// Un skip no es cobertura. Los ficheros requeridos que faltan se registran aqui
// para que el runner pueda separar, al final, las filas que este clon ha medido
// de las que no (con el flag `JUNO_ALLOW_MISSING_FIXTURES=1`) o de las que han
// fallado (sin el flag).
// ============================================================================

struct CoverageRecord
{
    juce::String bench;  // clase de test que pidio el fichero
    juce::String file;   // fixture o linea base
    juce::String status; // "ok", "omitido" (flag) o "ausente" (fallo)
};

// Un vector por funcion: una sola instancia para todo el binario, aunque el
// header lo incluyan varias unidades de compilacion.
inline std::vector<CoverageRecord>& coverageLedger()
{
    static std::vector<CoverageRecord> ledger;
    return ledger;
}

struct BenchCoverage
{
    juce::String bench;
    juce::String label;
    int rows = 0;
};

inline std::vector<BenchCoverage>& benchLedger()
{
    static std::vector<BenchCoverage> ledger;
    return ledger;
}

/** Anota el estado de un fichero requerido (el ultimo gana, sin duplicados). */
inline void recordCoverageFile(const juce::String& bench, const juce::String& file,
                               const juce::String& status)
{
    for (auto& record : coverageLedger())
    {
        if (record.bench == bench && record.file == file)
        {
            record.status = status;
            return;
        }
    }

    coverageLedger().push_back({bench, file, status});
}

/** Anota cuantas filas ha comparado un banco contra su linea base. */
inline void recordBenchRows(const juce::String& bench, const juce::String& label, int rows)
{
    benchLedger().push_back({bench, label, rows});
}

/**
    Resumen para el runner: primero lo reproducible aqui, despues lo que no.
    `skipped` vacio significa que este clon tiene todos los ficheros requeridos.
*/
inline juce::String coverageReport()
{
    juce::String text;
    text += "--- COBERTURA: REPRODUCIBLE VS DEPENDE DE FIXTURE LOCAL ---\n";

    int totalRows = 0;
    int benchesWithRows = 0;
    text += "Bancos medidos en este clon:\n";
    for (const auto& bench : benchLedger())
    {
        totalRows += bench.rows;

        // Un banco que no ha comparado ni una fila no aporta cobertura: su
        // fixture o su linea base falta y aparece abajo, en el bloque omitido.
        if (bench.rows <= 0)
            continue;

        text += "  " + bench.bench + " [" + bench.label + "]: " + juce::String(bench.rows) + " filas\n";
        ++benchesWithRows;
    }

    if (benchesWithRows == 0)
        text += "  (ninguno)\n";
    text += "Filas comparadas contra linea base: " + juce::String(totalRows) + "\n";

    juce::StringArray skipped;
    for (const auto& record : coverageLedger())
        if (record.status != "ok")
            skipped.add("  " + record.bench + ": " + record.file + " -> " + record.status);

    if (skipped.isEmpty())
    {
        text += "No reproducible en este clon: ninguno (todos los ficheros requeridos estan).\n";
    }
    else
    {
        text += "No reproducible en este clon (NO cuenta como cobertura):\n";
        for (int i = 0; i < skipped.size(); ++i)
            text += skipped[i] + "\n";
    }

    return text;
}

// ============================================================================
// Ficheros temporales de los tests
//
// Un directorio por suite bajo el temporal del sistema, creado si no existe. No
// se borra: cuando un caso falla, el fichero queda para inspeccionarlo.
// ============================================================================

inline juce::File tempTestDir(const juce::String& name)
{
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile(name);
    dir.createDirectory();
    return dir;
}

} // namespace test_support
