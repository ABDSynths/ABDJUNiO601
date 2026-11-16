#pragma once

#include <JuceHeader.h>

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

// ============================================================================
// Politica fail-closed para fixtures y lineas base versionados
//
// `Tests/fixtures/*.csv` y `Tests/baseline/*.csv` estan commiteados: son parte
// del contrato de regresion del repo. Si falta uno, la prueba tiene que FALLAR,
// no omitirse en silencio (un skip oculto convierte una regresion en verde).
//
// Omitir solo se permite con el flag explicito `JUNO_ALLOW_MISSING_FIXTURES=1`,
// pensado para builds parciales o para regenerar una linea base desde cero.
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

struct FixtureCheck
{
    juce::File file; // valido solo si `missing` es false
    bool missing     = true;
    bool skipAllowed = false;
    juce::String message; // listo para pasar a expect()
};

/**
    Resuelve un fichero requerido del repo y prepara el mensaje de fallo.

    - `allowMissingFlag`: permite recorrer la rama del skip sin tocar el entorno
      (lo usan los tests de esta propia politica). Default: la variable.
    - `rootOverride`: raiz concreta para los tests; en produccion se deja vacio
      y manda `resolveRepoRoot()`.
*/
inline FixtureCheck requireFixture(const juce::String& relativePath,
                                   bool allowMissingFlag          = missingFixturesAllowed(),
                                   const juce::File& rootOverride = {})
{
    FixtureCheck check;
    check.file        = findRepoFile(relativePath, rootOverride);
    check.missing     = !check.file.existsAsFile();
    check.skipAllowed = allowMissingFlag;

    if (check.missing)
    {
        juce::String where;
        if (rootOverride.getFullPathName().isNotEmpty())
        {
            where = "bajo " + rootOverride.getFullPathName();
        }
        else
        {
            const auto root = resolveRepoRoot();
            if (root.valid())
            {
                where = "bajo la raiz " + root.dir.getFullPathName();
            }
            else
            {
                where = juce::String("sin raiz de repo (define ") + kRepoRootEnvVar + " o deja la marca " + kRepoRootMarker + " en la raiz)";
            }
        }

        check.message = "falta el fichero requerido '" + relativePath + "' " + where + (allowMissingFlag ? " (omitido: " + juce::String(kAllowMissingFixturesEnv) + "=1)" : " (fail-closed: define " + juce::String(kAllowMissingFixturesEnv) + "=1 solo si de verdad quieres omitirlo)");
    }

    return check;
}

} // namespace test_support
