#define JUCE_UNIT_TESTS 1
#include <JuceHeader.h>

#include <fstream>
#include <functional>
#include <utility>
#include <vector>

#include "../CalibrationMigration.h"
#include "../CalibrationSettings.h"
#include "../JunoConstants.h"
#include "CalibrationTestHelpers.h"
#include "TestRepoFile.h"

// ============================================================================
// Versionado y migracion de perfiles de calibracion
//
// Un perfil guardado antes de v3 lleva chorusDelayI = 3.2 ms (el default de
// entonces; chorusDelayII ya era 3.3). Ahora los dos comparten 3.3, asi que al
// cargar hay que mover ese default y dejar intacto lo que el usuario calibro a
// mano. Los ids son los de `regTriple`: _J6, _J60 y _J106.
//
// Todo se hace sobre ficheros temporales (ScopedConfigCalibration) para no tocar
// el calibration.json real del usuario.
// ============================================================================

class CalibrationMigrationTests : public juce::UnitTest
{
public:
    CalibrationMigrationTests()
        : juce::UnitTest("Calibration profile migration", "JunoPersistence") {}

private:
    /** Copia un fixture de `Tests/fixtures/calibration/` a la ruta de config de
        la prueba. Son perfiles reales de un Juno-106, asi que se cargan con
        `load()` y no con `importProfile()`: la migracion y la herencia son las
        mismas en cualquier modelo y el import rechazaria los demas builds por
        `model_mismatch`. Devuelve un File invalido si el fixture falta (fallo, o
        omision con `JUNO_ALLOW_MISSING_FIXTURES=1`). */
    juce::File fixtureAsConfig(const juce::File& dir, const char* fixtureName,
                               const juce::String& configName)
    {
        const auto fixture = test_support::requireFixture(
            juce::String("Tests/fixtures/calibration/") + fixtureName);

        if (fixture.missing)
        {
            expect(fixture.skipAllowed, fixture.message);
            return {};
        }

        const auto configFile = dir.getChildFile(configName);
        configFile.deleteFile();
        expect(fixture.file.copyFileTo(configFile),
               juce::String(fixtureName) + ": el fixture se copia a la ruta de config");
        return configFile;
    }

    void migratesV1Fixture(const juce::File& dir)
    {
        beginTest("v6: fixture v1 migra chorusDelayI a 3.3 en los tres modelos");
        {
            // Ruta anclada a la raiz del repo (no al cwd): el fixture es un
            // perfil v1 real, sin `_version`, guardado por una build anterior.
            // Se pide por la politica fail-closed: sin el fixture la prueba
            // falla, y solo se omite con `JUNO_ALLOW_MISSING_FIXTURES=1`.
            const auto fixture = test_support::requireFixture("Tests/fixtures/calibration/v1.json");

            // Un skip se anota: no cuenta como cobertura.
            test_support::recordCoverageFile(getName(), "Tests/fixtures/calibration/v1.json",
                                             !fixture.missing
                                                 ? "ok"
                                                 : (fixture.skipAllowed ? "omitido" : "ausente"));

            if (fixture.missing)
            {
                expect(fixture.skipAllowed, fixture.message);
                return;
            }

            const auto configFile = dir.getChildFile("fixture_v1_config.json");
            configFile.deleteFile();

            ScopedConfigCalibration cal(configFile);
            expect(cal.loadFromPath(fixture.file.getFullPathName().toStdString()),
                   "el fixture v1 debe importarse");

            for (int model = 0; model <= 2; ++model)
                expectWithinAbsoluteError(cal.getValueForModel("chorusDelayI", model),
                                          3.3f, 1.0e-4f,
                                          "el fixture v1 migra a 3.3 (modelo " + juce::String(model) + ")");

            // expected.json solo declara el coro en v1; el fixture tambien trae
            // `sawMixAmp` como id base, que la herencia reparte a las copias.
            for (int model = 0; model <= 2; ++model)
                expectWithinAbsoluteError(cal.getValueForModel("sawMixAmp", model), 0.55f, 1.0e-4f,
                                          "el fixture v1 hereda sawMixAmp 0.55 (modelo " + juce::String(model) + ")");
        }
    }

    void calibrationProfileDefaultFollowsBuild(const juce::File& dir)
    {
        beginTest("El default de calibrationProfile identifica el build");
        {
            // Tabla literal, no derivada de la misma formula que el codigo: si
            // una rama de `buildParameterList()` cambia de perfil, este caso lo
            // dice aunque el resto de la suite siga en verde. El build trae
            // `JUNO_TARGET_MODEL` por `add_compile_definitions`, el mismo valor
            // que compila `CalibrationSettings.cpp`.
            struct Expected
            {
                int targetModel; // JUNO_TARGET_MODEL del build
                const char* name;
                float profile;
            };

            const Expected expected[] = {
                {0, "Super Six", 3.0f},
                {1, "J-106", 2.0f},
                {2, "J-60", 1.0f},
                {3, "J-6", 0.0f},
            };

            const int buildModel  = (int)JUNO_TARGET_MODEL;
            const Expected* match = nullptr;

            for (const auto& candidate : expected)
                if (candidate.targetModel == buildModel)
                    match = &candidate;

            expect(match != nullptr,
                   "JUNO_TARGET_MODEL=" + juce::String(buildModel) + " no tiene perfil esperado en la tabla");

            if (match == nullptr)
                return;

            const auto configFile = dir.getChildFile("profile_default_config.json");
            configFile.deleteFile();

            ScopedConfigCalibration cal(configFile);

            const auto* profile = cal.getParam("calibrationProfile");
            expect(profile != nullptr, "existe el parametro calibrationProfile");

            if (profile == nullptr)
                return;

            const juce::String build(match->name);

            expectWithinAbsoluteError(profile->defaultValue, match->profile, 1.0e-6f,
                                      "el default de " + build + " es " + juce::String(match->profile));
            expectWithinAbsoluteError(profile->currentValue, match->profile, 1.0e-6f,
                                      "el build arranca en su perfil sin calibration.json");

            // Un perfil fraccionario no seria un perfil: el parametro es entero.
            expect(profile->isInteger, "calibrationProfile es un parametro entero");
        }
    }

    void fixtureMatrixMatchesExpectedValues(const juce::File& dir)
    {
        beginTest("Los fixtures v1..v5 cargan los valores que declara expected.json");
        {
            // `expected.json` es la tabla de casos: que valores tiene que sacar
            // cada perfil real de `Tests/fixtures/calibration/` al cargarlo.
            const auto expected = test_support::requireFixture("Tests/fixtures/calibration/expected.json");

            if (expected.missing)
            {
                expect(expected.skipAllowed, expected.message);
                return;
            }

            // El `var` del parseo tiene que sobrevivir a la consulta: pedir el
            // `DynamicObject` de un temporal deja el puntero colgando.
            const auto expectedJson = juce::JSON::parse(expected.file);
            const auto* table       = expectedJson.getDynamicObject();
            expect(table != nullptr, "expected.json es un objeto de casos");

            if (table == nullptr)
                return;

            struct FixtureCase
            {
                const char* key;
                const char* file;
            };

            const FixtureCase cases[] = {
                {"v1", "v1.json"},
                {"v2", "v2.json"},
                {"v3", "v3.json"},
                {"v4", "v4.json"},
                {"v5", "v5.json"},
            };

            for (const auto& c : cases)
            {
                const juce::String name(c.key);
                const auto fixture =
                    test_support::requireFixture("Tests/fixtures/calibration/" + juce::String(c.file));

                if (fixture.missing)
                {
                    expect(fixture.skipAllowed, fixture.message);
                    continue;
                }

                // Por nombre, no por `getProperty(const char*)`: el `var` de
                // cada caso es un objeto y se busca su entrada en la tabla.
                juce::var entryVar;
                for (const auto& candidate : table->getProperties())
                    if (candidate.name.toString() == name)
                        entryVar = candidate.value;

                juce::StringArray rootKeys;
                for (const auto& candidate : table->getProperties())
                    rootKeys.add(candidate.name.toString());

                const auto* entry = entryVar.getDynamicObject();
                expect(entry != nullptr,
                       name + ": expected.json declara el caso (claves: " + rootKeys.joinIntoString(",") + ")");

                if (entry == nullptr)
                    continue;

                const auto configFile = dir.getChildFile("fixture_" + name + "_config.json");
                configFile.deleteFile();
                expect(fixture.file.copyFileTo(configFile), name + ": se copia el fixture");

                ScopedConfigCalibration cal(configFile);
                cal.load();

                for (const auto& property : entry->getProperties())
                {
                    const auto id    = property.name.toString();
                    const auto value = (float)(double)property.value;

                    // La version se comprueba en el export: un v4 o un v5 sin
                    // cambios no reescribe el fichero al cargarlo.
                    if (id == "version")
                        continue;

                    if (id == "hasCustomDacTable")
                    {
                        expect(cal.hasCustomDacTable == (value != 0.0f),
                               name + ": hasCustomDacTable tras cargar");
                        continue;
                    }

                    expectWithinAbsoluteError(cal.getValue(id.toStdString()), value, 1.0e-4f,
                                              name + ": " + id + " cargado");
                }

                // Migrado o no, un perfil exportado va en la version actual.
                const auto exportFile = dir.getChildFile("fixture_" + name + "_export.json");
                expect(cal.saveToPath(exportFile.getFullPathName().toStdString()),
                       name + ": se exporta el perfil cargado");
                expectEquals(versionOf(exportFile), (int)(double)entry->getProperty("version"),
                             name + ": el export va en la version que declara expected.json");
            }
        }
    }

    void frozenProfileKeepsStringsAndTables(const juce::File& dir)
    {
        beginTest("v5_frozen: el perfil conserva su libraryPath y las tablas al recargar");
        {
            const auto fixture = test_support::requireFixture("Tests/fixtures/calibration/v5_frozen.json");

            if (fixture.missing)
            {
                expect(fixture.skipAllowed, fixture.message);
                return;
            }

            const auto configFile = dir.getChildFile("fixture_v5_frozen_config.json");
            configFile.deleteFile();
            expect(fixture.file.copyFileTo(configFile), "se copia v5_frozen a la ruta de config");

            ScopedConfigCalibration cal(configFile);
            cal.load();

            expect(cal.getLibraryPath() == "/tmp/lib", "la ruta de _strings se lee al cargar");
            expect(cal.hasCustomDacTable, "la tabla DAC del perfil queda activa");
            expectWithinAbsoluteError(cal.getDacHz(0), 1.0f, 1.0e-4f, "la DAC cargada es la del perfil");
            expectWithinAbsoluteError(cal.getDacHz(4095), 1.0f, 1.0e-4f, "y llega hasta el ultimo indice");

            // Un guardado real (un valor cambiado) conserva `_strings` y las tablas.
            cal.setValue("sawMixAmp_J6", 0.6f);

            const auto saved     = juce::JSON::parse(configFile);
            const auto* savedObj = saved.getDynamicObject();
            const auto* strings =
                savedObj != nullptr ? savedObj->getProperty("_strings").getDynamicObject() : nullptr;
            const auto* tables =
                savedObj != nullptr ? savedObj->getProperty("_tables").getDynamicObject() : nullptr;
            const auto* dac = tables != nullptr ? tables->getProperty("dacHz").getDynamicObject() : nullptr;

            expect(strings != nullptr && strings->getProperty("libraryPath").toString() == "/tmp/lib",
                   "el guardado conserva libraryPath");
            expect(dac != nullptr && (bool)dac->getProperty("enabled"),
                   "el guardado conserva la tabla DAC activa");
        }
    }

    void onlyChorusDelayIIdsMigrate()
    {
        beginTest("Solo el id de chorusDelayI entra en la migracion");
        {
            using namespace abd::calibration::migration;

            expect(isChorusDelayIId("chorusDelayI"), "el id base es de chorusDelayI");
            expect(isChorusDelayIId("chorusDelayI_J6"), "la copia del J6 es de chorusDelayI");
            expect(isChorusDelayIId("chorusDelayI_J60"), "la copia del J60 es de chorusDelayI");
            expect(isChorusDelayIId("chorusDelayI_J106"), "la copia del J106 es de chorusDelayI");
            expect(!isChorusDelayIId("chorusDelayII"), "el id base de II no se migra");
            expect(!isChorusDelayIId("chorusDelayII_J6"), "la copia de II no se migra");
            expect(!isChorusDelayIId("chorusLfoRate_J6"), "otro parametro del coro no se migra");
            expect(!isChorusDelayIId("chorusDelayI_X"), "un sufijo desconocido no se migra");
        }
    }

    void factoryDefaultMigrates()
    {
        beginTest("El default de fabrica 3.2 migra a 3.3 en los tres modelos");
        {
            using namespace abd::calibration::migration;

            expectWithinAbsoluteError(migrateValue("chorusDelayI_J6", 3.2f, 2),
                                      JunoConstants::kChorusDelayMs, 1.0e-6f, "J6: 3.2 -> 3.3");
            expectWithinAbsoluteError(migrateValue("chorusDelayI_J60", 3.2f, 2),
                                      JunoConstants::kChorusDelayMs, 1.0e-6f, "J60: 3.2 -> 3.3");
            expectWithinAbsoluteError(migrateValue("chorusDelayI_J106", 3.2f, 2),
                                      JunoConstants::kChorusDelayMs, 1.0e-6f, "J106: 3.2 -> 3.3");

            // Un fichero sin marca de version es aun mas antiguo: tambien migra.
            expectWithinAbsoluteError(migrateValue("chorusDelayI_J6", 3.2f, 1),
                                      JunoConstants::kChorusDelayMs, 1.0e-6f, "sin version: tambien migra");
        }
    }

    void customValuesSurvive()
    {
        beginTest("Los valores personalizados se conservan");
        {
            using namespace abd::calibration::migration;

            expectWithinAbsoluteError(migrateValue("chorusDelayI_J60", 2.8f, 2), 2.8f, 1.0e-6f,
                                      "un 2.8 del usuario no se toca");
            expectWithinAbsoluteError(migrateValue("chorusDelayI_J106", 3.55f, 2), 3.55f, 1.0e-6f,
                                      "un 3.55 del usuario no se toca");
            expectWithinAbsoluteError(migrateValue("chorusDelayI_J6", 1.5f, 2), 1.5f, 1.0e-6f,
                                      "un 1.5 del usuario no se toca");

            // Ya migrado: un 3.2 aqui es una eleccion posterior del usuario.
            expectWithinAbsoluteError(migrateValue("chorusDelayI_J6", 3.2f, 3), 3.2f, 1.0e-6f,
                                      "en v3 un 3.2 se respeta");

            // chorusDelayII nunca cambio de default.
            expectWithinAbsoluteError(migrateValue("chorusDelayII_J6", 3.3f, 1), 3.3f, 1.0e-6f,
                                      "chorusDelayII no se migra");
            expectWithinAbsoluteError(migrateValue("chorusDelayII_J106", 3.7f, 1), 3.7f, 1.0e-6f,
                                      "una calibracion de II se conserva");
        }
    }

    void legacyV2FixtureMigratesChorus(const juce::File& dir)
    {
        beginTest("v2.json: el coro migra a 3.3 y el perfil queda guardado en la version actual");
        {
            const auto configFile = fixtureAsConfig(dir, "v2.json", "fixture_v2_config.json");

            if (!configFile.existsAsFile())
                return;

            ScopedConfigCalibration cal(configFile);
            cal.load();

            // expected.json: v2 -> 3.3. El fixture trae el id base 3.2 y la
            // herencia por modelo reparte el valor ya migrado a las tres copias.
            for (int model = 0; model <= 2; ++model)
                expectWithinAbsoluteError(cal.getValueForModel("chorusDelayI", model),
                                          JunoConstants::kChorusDelayMs, 1.0e-4f,
                                          "v2: el default 3.2 pasa a 3.3 (modelo " + juce::String(model) + ")");

            expectWithinAbsoluteError(cal.getValueForModel("sawMixAmp", 0), 0.55f, 1.0e-4f,
                                      "v2: sawMixAmp hereda el 0.55 (J6)");

            // La migracion guarda: el fichero tiene que quedar en la version actual.
            expect(versionOf(configFile) == JunoConstants::kCurrentCalibrationVersion,
                   "tras migrar, el perfil queda en la version actual, no en " + juce::String(versionOf(configFile)));

            // Y recargar no vuelve a mover nada: el contenido no puede cambiar.
            const auto contentAfterReload = configFile.loadFileAsString();
            ScopedConfigCalibration reloaded(configFile);
            reloaded.load();
            expectWithinAbsoluteError(reloaded.getValueForModel("chorusDelayI", 2),
                                      JunoConstants::kChorusDelayMs, 1.0e-4f,
                                      "segunda carga: el guardado ya es 3.3");
            expect(configFile.loadFileAsString() == contentAfterReload,
                   "la segunda carga no reescribe el fichero: la migracion ya no tiene nada que hacer");
        }
    }

    void saveLoadKeepsPerModelValues(const juce::File& dir)
    {
        beginTest("Guardar y volver a cargar conserva la calibracion por modelo");
        {
            const auto configFile   = dir.getChildFile("roundtrip_config.json");
            const auto exportedFile = dir.getChildFile("roundtrip_export.json");

            ScopedConfigCalibration cal(configFile);

            cal.setValue("chorusDelayI_J6", 2.6f, false);
            cal.setValue("chorusDelayI_J60", JunoConstants::kChorusDelayMs, false);
            cal.setValue("chorusDelayI_J106", 4.15f, false);
            cal.setValue("chorusDelayII_J106", 3.9f, false);
            cal.save();

            expect(versionOf(configFile) == JunoConstants::kCurrentCalibrationVersion,
                   "save() marca la version actual");

            ScopedConfigCalibration loaded(configFile);
            loaded.load();

            expectWithinAbsoluteError(loaded.getValueForModel("chorusDelayI", 0), 2.6f, 1.0e-4f,
                                      "J6: 2.6 sobrevive al guardado");
            expectWithinAbsoluteError(loaded.getValueForModel("chorusDelayI", 1), JunoConstants::kChorusDelayMs,
                                      1.0e-4f, "J60: el default sobrevive al guardado");
            expectWithinAbsoluteError(loaded.getValueForModel("chorusDelayI", 2), 4.15f, 1.0e-4f,
                                      "J106: 4.15 sobrevive al guardado");
            expectWithinAbsoluteError(loaded.getValueForModel("chorusDelayII", 2), 3.9f, 1.0e-4f,
                                      "J106: 3.9 en II sobrevive al guardado");

            // Un perfil exportado tambien lleva la marca y se reimporta igual.
            expect(loaded.saveToPath(exportedFile.getFullPathName().toStdString()),
                   "el perfil exportado debe escribirse");
            expect(versionOf(exportedFile) == JunoConstants::kCurrentCalibrationVersion,
                   "saveToPath() marca la version actual");

            ScopedConfigCalibration imported(dir.getChildFile("roundtrip_imported_config.json"));
            expect(imported.loadFromPath(exportedFile.getFullPathName().toStdString()),
                   "el perfil exportado debe importarse");

            expectWithinAbsoluteError(imported.getValueForModel("chorusDelayI", 0), 2.6f, 1.0e-4f,
                                      "J6: 2.6 sobrevive al export/import");
            expectWithinAbsoluteError(imported.getValueForModel("chorusDelayI", 2), 4.15f, 1.0e-4f,
                                      "J106: 4.15 sobrevive al export/import");
        }
    }

    void v3FixtureKeepsUserValueAndInheritsCopies(const juce::File& dir)
    {
        beginTest("v3.json: el 3.2 del usuario se respeta y las copias se heredan en sitio");
        {
            const auto configFile = fixtureAsConfig(dir, "v3.json", "fixture_v3_config.json");

            if (!configFile.existsAsFile())
                return;

            ScopedConfigCalibration cal(configFile);
            cal.load();

            // expected.json: v3 -> 3.2. El cambio de default del coro fue en v3,
            // asi que un 3.2 en este fichero es una eleccion y no se migra.
            for (int model = 0; model <= 2; ++model)
                expectWithinAbsoluteError(cal.getValueForModel("chorusDelayI", model), 3.2f, 1.0e-4f,
                                          "v3: el 3.2 se respeta (modelo " + juce::String(model) + ")");

            // El fixture solo trae ids base: la herencia los reparte a las copias.
            for (int model = 0; model <= 2; ++model)
                expectWithinAbsoluteError(cal.getValueForModel("sawMixAmp", model), 0.55f, 1.0e-4f,
                                          "v3: sawMixAmp hereda el 0.55 (modelo " + juce::String(model) + ")");

            expect(versionOf(configFile) == JunoConstants::kCurrentCalibrationVersion,
                   "el fichero en sitio se reescribe ya en la version actual");
        }
    }

    void v3BaseIdInheritsPerModel(const juce::File& dir)
    {
        beginTest("Un perfil v3 sin copias por modelo las hereda al cargar");
        {
            // Perfil sintetico: los fixtures v3 solo llevan los ids base con el
            // valor del default. Aqui hace falta un valor propio (3.55) y otro
            // parametro (vcfEnvRange) para probar la herencia de cualquier id.
            juce::DynamicObject::Ptr flat = new juce::DynamicObject();
            flat->setProperty("chorusDelayI", 3.55);
            flat->setProperty("sawMixAmp", 0.55);
            flat->setProperty("vcfEnvRange", 3.0);

            const auto legacy     = writeFlatProfile(dir, "legacy_flat_v3.json", *flat, 3);
            const auto configFile = dir.getChildFile("legacy_flat_config.json");

            ScopedConfigCalibration cal(configFile);

            expect(cal.loadFromPath(legacy.getFullPathName().toStdString()),
                   "el perfil plano debe importarse");

            for (int model = 0; model <= 2; ++model)
            {
                const juce::String suffix = " (modelo " + juce::String(model) + ")";
                expectWithinAbsoluteError(cal.getValueForModel("chorusDelayI", model), 3.55f, 1.0e-4f,
                                          "chorusDelayI hereda el 3.55" + suffix);
                expectWithinAbsoluteError(cal.getValueForModel("sawMixAmp", model), 0.55f, 1.0e-4f,
                                          "sawMixAmp hereda el 0.55" + suffix);
                expectWithinAbsoluteError(cal.getValueForModel("vcfEnvRange", model), 3.0f, 1.0e-4f,
                                          "vcfEnvRange hereda el 3.0" + suffix);
            }

            expectWithinAbsoluteError(cal.getValue("sawMixAmp"), 0.55f, 1.0e-4f,
                                      "el id base conserva el valor del perfil");

            expect(versionOf(configFile) == JunoConstants::kCurrentCalibrationVersion,
                   "tras heredar, el fichero queda en la version actual");

            const auto saved = juce::JSON::parse(configFile);
            auto* savedObj   = saved.getDynamicObject();
            expect(savedObj != nullptr, "el fichero guardado es un objeto JSON");
            if (savedObj != nullptr)
                expect(savedObj->hasProperty("sawMixAmp_J6") && savedObj->hasProperty("sawMixAmp_J60") && savedObj->hasProperty("sawMixAmp_J106"),
                       "el guardado explicita las tres copias");
        }
    }

    void currentVersionDoesNotPropagateBaseId(const juce::File& dir)
    {
        beginTest("En la version actual, un id base sin copias no se propaga a los modelos");
        {
            // Perfil sintetico: el fixture v5 ya trae solo las copias, y este
            // caso necesita un id base en la version actual para probar que no
            // se propaga.
            juce::DynamicObject::Ptr flat = new juce::DynamicObject();
            flat->setProperty("sawMixAmp", 0.55);

            const auto modern = writeFlatProfile(dir, "flat_v4.json", *flat,
                                                 JunoConstants::kCurrentCalibrationVersion);
            ScopedConfigCalibration cal(dir.getChildFile("flat_v4_config.json"));

            expect(cal.loadFromPath(modern.getFullPathName().toStdString()), "el perfil v4 debe importarse");

            const auto* j6   = cal.getParam("sawMixAmp_J6");
            const auto* j60  = cal.getParam("sawMixAmp_J60");
            const auto* j106 = cal.getParam("sawMixAmp_J106");
            expect(j6 != nullptr && j60 != nullptr && j106 != nullptr,
                   "los tres parametros por modelo existen");
            if (j6 != nullptr && j60 != nullptr && j106 != nullptr)
            {
                expectWithinAbsoluteError(cal.getValueForModel("sawMixAmp", 0), j6->defaultValue, 1.0e-4f,
                                          "J6 conserva su default");
                expectWithinAbsoluteError(cal.getValueForModel("sawMixAmp", 1), j60->defaultValue, 1.0e-4f,
                                          "J60 conserva su default");
                expectWithinAbsoluteError(cal.getValueForModel("sawMixAmp", 2), j106->defaultValue, 1.0e-4f,
                                          "J106 conserva su default");
            }

            expectWithinAbsoluteError(cal.getValue("sawMixAmp"), 0.55f, 1.0e-4f,
                                      "el id base toma el 0.55 del fichero");
        }
    }

    void v4FixtureLoadsWithoutTables(const juce::File& dir)
    {
        beginTest("v4.json: carga sin tablas, conserva las copias por modelo y no se reescribe");
        {
            const auto configFile = fixtureAsConfig(dir, "v4.json", "fixture_v4_config.json");

            if (!configFile.existsAsFile())
                return;

            const auto before = configFile.loadFileAsString();

            ScopedConfigCalibration cal(configFile);
            cal.load();

            // expected.json: v4 -> sawMixAmp_J6 0.55. Y las copias del coro se
            // conservan tal cual: en v4 ya no hay migracion que las toque.
            expectWithinAbsoluteError(cal.getValue("sawMixAmp_J6"), 0.55f, 1.0e-4f,
                                      "v4: sawMixAmp_J6 se carga del fixture");
            expectWithinAbsoluteError(cal.getValue("chorusDelayI_J6"), 3.2f, 1.0e-4f,
                                      "v4: J6 conserva su 3.2");
            expectWithinAbsoluteError(cal.getValue("chorusDelayI_J60"), 2.8f, 1.0e-4f,
                                      "v4: J60 conserva su 2.8");
            expectWithinAbsoluteError(cal.getValue("chorusDelayI_J106"), 3.55f, 1.0e-4f,
                                      "v4: J106 conserva su 3.55");

            expect(!cal.hasCustomDacTable && !cal.hasCustomVcaTable && !cal.hasCustomLfoSpeedTable && !cal.hasCustomLfoRampTable && !cal.hasCustomSubLevelTable,
                   "un perfil sin _tables no activa ninguna tabla");
            expect(configFile.loadFileAsString() == before,
                   "cargar un v4 sin tablas no reescribe el fichero");
        }
    }

    void rejectsTruncatedTableWhole(const juce::File& dir)
    {
        beginTest("v6: un perfil con una tabla truncada se rechaza entero y nombra la tabla");
        {
            const auto configFile = dir.getChildFile("atomic_tables_config.json");
            configFile.deleteFile();

            juce::Array<juce::var> shortValues;
            shortValues.add(1.0);
            shortValues.add(2.0);
            shortValues.add(3.0);

            juce::DynamicObject::Ptr tables = new juce::DynamicObject();
            tables->setProperty("vcaGain", tableEntry(shortValues));

            juce::DynamicObject::Ptr flat = new juce::DynamicObject();
            flat->setProperty("sawMixAmp", 0.55);
            flat->setProperty("_tables", juce::var(tables.get()));

            const auto legacy = writeFlatProfile(dir, "atomic_tables_v5.json", *flat,
                                                 JunoConstants::kCurrentCalibrationVersion);
            ScopedConfigCalibration cal(configFile);
            const float before = cal.getValue("sawMixAmp");

            const auto result = cal.importProfile(legacy.getFullPathName().toStdString());
            expect(!result.ok(), "un perfil con una tabla truncada se rechaza");
            expect(result.code == Cal::ProfileImportResult::Code::invalidTable,
                   "el diagnostico distingue la tabla invalida");
            expect(result.table == "vcaGain", "el diagnostico nombra la tabla culpable");
            expectWithinAbsoluteError(cal.getValue("sawMixAmp"), before, 1.0e-4f,
                                      "ningun parametro se aplica antes de validar las tablas");
            expect(!cal.hasCustomVcaTable, "la tabla invalida no queda activa");
            expect(!configFile.existsAsFile(), "un import rechazado no escribe el perfil");
        }
    }

    void rejectsBadTableShape(const juce::File& dir)
    {
        beginTest("v6: una tabla con forma o tipos incorrectos es invalid_table");
        {
            const auto configFile = dir.getChildFile("shape_tables_config.json");
            configFile.deleteFile();

            std::vector<juce::var> badTables;

            // 1) La entrada de la tabla no es un objeto.
            {
                juce::DynamicObject::Ptr tables = new juce::DynamicObject();
                tables->setProperty("lfoRamp", juce::var("no soy una tabla"));
                badTables.push_back(juce::var(tables.get()));
            }
            // 2) `values` no es un array.
            {
                juce::DynamicObject::Ptr entry = new juce::DynamicObject();
                entry->setProperty("values", 8.0);
                juce::DynamicObject::Ptr tables = new juce::DynamicObject();
                tables->setProperty("lfoRamp", juce::var(entry.get()));
                badTables.push_back(juce::var(tables.get()));
            }
            // 3) `enabled` no es booleano.
            {
                juce::Array<juce::var> values;
                for (int i = 0; i < 8; ++i)
                    values.add(juce::var(40 + i));

                juce::DynamicObject::Ptr entry = new juce::DynamicObject();
                entry->setProperty("enabled", "si");
                entry->setProperty("values", juce::var(values));
                juce::DynamicObject::Ptr tables = new juce::DynamicObject();
                tables->setProperty("lfoRamp", juce::var(entry.get()));
                badTables.push_back(juce::var(tables.get()));
            }
            // 4) Un elemento de `values` no es numerico.
            {
                juce::Array<juce::var> values;
                for (int i = 0; i < 8; ++i)
                    values.add(i == 2 ? juce::var("alto") : juce::var(40 + i));

                juce::DynamicObject::Ptr tables = new juce::DynamicObject();
                tables->setProperty("lfoRamp", tableEntry(values));
                badTables.push_back(juce::var(tables.get()));
            }

            for (size_t i = 0; i < badTables.size(); ++i)
            {
                juce::DynamicObject::Ptr flat = new juce::DynamicObject();
                flat->setProperty("sawMixAmp", 0.55);
                flat->setProperty("_tables", badTables[i]);

                const auto profile = writeFlatProfile(
                    dir, "shape_tables_" + juce::String((int)i) + ".json", *flat,
                    JunoConstants::kCurrentCalibrationVersion);
                const juce::String label(" (forma " + juce::String((int)i + 1) + ")");

                ScopedConfigCalibration cal(configFile);
                const float before = cal.getValue("sawMixAmp");
                const auto result  = cal.importProfile(profile.getFullPathName().toStdString());

                expect(!result.ok(), "la forma incorrecta se rechaza" + label);
                expect(result.code == Cal::ProfileImportResult::Code::invalidTable,
                       "la forma incorrecta es invalid_table" + label);
                expect(result.table == "lfoRamp",
                       "el diagnostico nombra la tabla con forma incorrecta" + label);
                expectWithinAbsoluteError(cal.getValue("sawMixAmp"), before, 1.0e-4f,
                                          "la forma incorrecta no aplica el resto del perfil" + label);
            }

            expect(!configFile.existsAsFile(), "ninguna forma incorrecta escribe el perfil");
        }
    }

    void rejectsValueOutOfRange(const juce::File& dir)
    {
        beginTest("v6: un valor fuera de rango rechaza el perfil y senala indice y tabla");
        {
            const auto configFile = dir.getChildFile("range_tables_config.json");
            configFile.deleteFile();

            // 70000 no cabe en el uint16 de la tabla y esta en el indice 3.
            auto ramp = rampValues(40);
            ramp.set(3, juce::var(70000));

            const auto profile = writeRampTableProfile(dir, "range_tables.json", ramp);
            ScopedConfigCalibration cal(configFile);
            const float before = cal.getValue("sawMixAmp");

            const auto result = cal.importProfile(profile.getFullPathName().toStdString());
            expect(!result.ok(), "un valor fuera de rango rechaza el perfil");
            expect(result.code == Cal::ProfileImportResult::Code::valueOutOfRange,
                   "el diagnostico distingue el valor fuera de rango");
            expect(result.table == "lfoRamp", "el diagnostico nombra la tabla");
            expect(result.index == 3, "el diagnostico senala el indice culpable");
            expectWithinAbsoluteError(cal.getValue("sawMixAmp"), before, 1.0e-4f,
                                      "el valor fuera de rango no aplica el resto del perfil");
            expect(!cal.hasCustomLfoRampTable, "la tabla con el valor fuera de rango no se activa");
            expect(!configFile.existsAsFile(), "un valor fuera de rango no escribe el perfil");
        }
    }

    void distinguishesImportFailures(const juce::File& dir)
    {
        beginTest("v6: modelo incorrecto, JSON roto y fichero ausente se distinguen");
        {
            const auto configFile = dir.getChildFile("diagnostic_import_config.json");
            configFile.deleteFile();

            ScopedConfigCalibration cal(configFile);

            const auto broken = dir.getChildFile("broken_import.json");
            broken.replaceWithText("{ \"_version\": 5, esto no es JSON");
            expect(cal.importProfile(broken.getFullPathName().toStdString()).code == Cal::ProfileImportResult::Code::invalidJson,
                   "un JSON roto es invalid_json");

            const auto missing = dir.getChildFile("missing_import.json");
            missing.deleteFile();
            expect(cal.importProfile(missing.getFullPathName().toStdString()).code == Cal::ProfileImportResult::Code::fileNotFound,
                   "un fichero ausente es file_not_found");

            // Modelo que este binario no sabe interpretar: no se aplica nada.
            juce::DynamicObject::Ptr meta = new juce::DynamicObject();
            meta->setProperty("app", "ABDJUNiO601");
            meta->setProperty("model", "DX7");

            juce::DynamicObject::Ptr root = new juce::DynamicObject();
            root->setProperty("__metadata__", juce::var(meta.get()));
            root->setProperty("sawMixAmp", 0.55);

            const auto foreign = dir.getChildFile("foreign_model.json");
            foreign.replaceWithText(juce::JSON::toString(juce::var(root.get())));

            const float before = cal.getValue("sawMixAmp");
            const auto result  = cal.importProfile(foreign.getFullPathName().toStdString());
            expect(result.code == Cal::ProfileImportResult::Code::modelMismatch,
                   "un modelo desconocido es model_mismatch");
            expectWithinAbsoluteError(cal.getValue("sawMixAmp"), before, 1.0e-4f,
                                      "un perfil de otro modelo no aplica sus valores");
            expect(!configFile.existsAsFile(), "ningun rechazo deja un perfil nuevo en disco");
        }
    }

    void validTableNotAppliedWhenSiblingInvalid(const juce::File& dir)
    {
        beginTest("v6: una tabla valida no se aplica si otra entrada del perfil es invalida");
        {
            const auto configFile = dir.getChildFile("mixed_tables_config.json");
            configFile.deleteFile();

            juce::Array<juce::var> shortSubLevel;
            shortSubLevel.add(0.05);
            shortSubLevel.add(0.25);

            juce::DynamicObject::Ptr tables = new juce::DynamicObject();
            tables->setProperty("lfoRamp", tableEntry(rampValues(40)));
            tables->setProperty("subLevel", tableEntry(shortSubLevel));

            juce::DynamicObject::Ptr flat = new juce::DynamicObject();
            flat->setProperty("sawMixAmp", 0.55);
            flat->setProperty("_tables", juce::var(tables.get()));

            const auto profile = writeFlatProfile(dir, "mixed_tables.json", *flat,
                                                  JunoConstants::kCurrentCalibrationVersion);
            ScopedConfigCalibration cal(configFile);
            const int factoryRamp = cal.getLfoRampIncrement(0);

            const auto result = cal.importProfile(profile.getFullPathName().toStdString());
            expect(result.code == Cal::ProfileImportResult::Code::invalidTable && result.table == "subLevel",
                   "el fallo se atribuye a la tabla de sub-osc");
            expect(!cal.hasCustomLfoRampTable,
                   "la rampa valida no se aplica a medias cuando otra tabla falla");
            expect(cal.getLfoRampIncrement(0) == factoryRamp,
                   "la rampa sigue en su valor de fabrica");
        }
    }

    void saveFailureRollsBack(const juce::File& dir)
    {
        beginTest("v6: si no se puede guardar, el import se deshace y dice save_failed");
        {
            const auto blocked = dir.getChildFile("blocked_import_config.json");
            blocked.deleteRecursively();
            expect(blocked.createDirectory(), "se crea un directorio en la ruta del perfil");

            const auto profile = writeRampTableProfile(dir, "save_failed_import.json", rampValues(40));
            ScopedConfigCalibration cal(blocked);
            const float before = cal.getValue("sawMixAmp");

            const auto result = cal.importProfile(profile.getFullPathName().toStdString());
            expect(result.code == Cal::ProfileImportResult::Code::saveFailed,
                   "un perfil que no se puede guardar es save_failed");
            expectWithinAbsoluteError(cal.getValue("sawMixAmp"), before, 1.0e-4f,
                                      "los parametros se revierten si falla el guardado");
            expect(!cal.hasCustomLfoRampTable,
                   "la tabla se revierte si falla el guardado");

            blocked.deleteRecursively();
        }
    }

    void keepsFutureVersionOnLoadAndSave(const juce::File& dir)
    {
        beginTest("v6: un perfil de una version futura no se degrada al cargarlo ni al guardarlo");
        {
            const auto configFile = dir.getChildFile("future_version_config.json");
            configFile.deleteFile();

            // Perfil completo generado por esta build (mismo formato que save())
            // al que luego se le sube la version y se le anaden claves que esta
            // build no conoce.
            {
                ScopedConfigCalibration source(configFile);
                source.setValue("sawMixAmp", 0.55f, false);
                source.customDacTable.fill(0.0f);
                source.customDacTable[0] = 123.0f;
                source.hasCustomDacTable = true;
                expect(source.save(), "se escribe el perfil base de la prueba");
            }

            auto futureRoot = juce::JSON::parse(configFile);
            if (auto* rootObj = futureRoot.getDynamicObject())
            {
                rootObj->setProperty("_version", 99);
                rootObj->setProperty("futureKnob", 0.42);

                if (auto* strings = rootObj->getProperty("_strings").getDynamicObject())
                    strings->setProperty("futurePreset", "abc");

                if (auto* tables = rootObj->getProperty("_tables").getDynamicObject())
                {
                    if (auto* dac = tables->getProperty("dacHz").getDynamicObject())
                        dac->setProperty("futureNote", "no perder");

                    juce::Array<juce::var> futureValues;
                    futureValues.add(1);
                    futureValues.add(2);
                    juce::DynamicObject::Ptr futureTable = new juce::DynamicObject();
                    futureTable->setProperty("values", juce::var(futureValues));
                    tables->setProperty("futureTable", juce::var(futureTable.get()));
                }

                expect(configFile.replaceWithText(juce::JSON::toString(futureRoot)),
                       "el perfil futuro de prueba se escribe");
            }

            const auto futureText = configFile.loadFileAsString();

            ScopedConfigCalibration cal(configFile);
            cal.load();

            expectWithinAbsoluteError(cal.getValue("sawMixAmp"), 0.55f, 1.0e-4f,
                                      "los parametros conocidos del perfil futuro se cargan");
            expect(cal.hasCustomDacTable, "la tabla conocida del perfil futuro se carga");
            expect(configFile.loadFileAsString() == futureText,
                   "cargar un perfil futuro no reescribe el fichero");

            expect(cal.save(), "guardar un perfil futuro sin cambios responde ok");
            expect(configFile.loadFileAsString() == futureText,
                   "cerrar sin cambios no reescribe ni degrada el perfil futuro");

            // Un cambio real se guarda, pero sin perder version ni claves.
            cal.setValue("sawMixAmp", 0.65f, false);
            expect(cal.save(), "un cambio en un perfil futuro se guarda");

            const auto saved = juce::JSON::parse(configFile);
            auto* savedObj   = saved.getDynamicObject();
            expect(savedObj != nullptr, "el perfil futuro guardado sigue siendo un objeto");

            if (savedObj != nullptr)
            {
                expect((int)savedObj->getProperty("_version") == 99,
                       "la version futura se conserva y no se degrada a la actual");
                expect((int)savedObj->getProperty("_version") != JunoConstants::kCurrentCalibrationVersion,
                       "el perfil no se reescribe como la version actual");
                expectWithinAbsoluteError((float)savedObj->getProperty("futureKnob"), 0.42f,
                                          1.0e-4f,
                                          "las claves desconocidas de la raiz se conservan");

                auto* savedStrings = savedObj->getProperty("_strings").getDynamicObject();
                expect(savedStrings != nullptr && savedStrings->hasProperty("futurePreset"),
                       "las claves desconocidas de _strings se conservan");
                expect(savedStrings != nullptr && savedStrings->getProperty("libraryPath").toString() == juce::String(cal.getLibraryPath()),
                       "la ruta conocida de _strings se conserva");

                auto* savedTables = savedObj->getProperty("_tables").getDynamicObject();
                expect(savedTables != nullptr && savedTables->hasProperty("futureTable"),
                       "las tablas desconocidas de _tables se conservan");

                auto* savedDac = savedTables != nullptr
                                     ? savedTables->getProperty("dacHz").getDynamicObject()
                                     : nullptr;
                expect(savedDac != nullptr && savedDac->getProperty("futureNote").toString() == "no perder",
                       "los campos desconocidos de una tabla conocida se conservan");
                expect(savedDac != nullptr && savedDac->getProperty("values").getArray() != nullptr && savedDac->getProperty("values").getArray()->size() == 4096,
                       "la tabla conocida se guarda con su forma actual");
            }

            expectWithinAbsoluteError(cal.getValue("sawMixAmp"), 0.65f, 1.0e-4f,
                                      "el cambio del usuario sigue en memoria");
        }
    }

    void importOverFutureDoesNotDegrade(const juce::File& dir)
    {
        beginTest("v6: importar un perfil actual sobre uno futuro no degrada el perfil local");
        {
            const auto configFile = dir.getChildFile("future_import_config.json");
            configFile.deleteFile();

            {
                ScopedConfigCalibration source(configFile);
                source.setValue("sawMixAmp", 0.5f, false);
                expect(source.save(), "se escribe el perfil base");
            }

            {
                auto futureRoot = juce::JSON::parse(configFile);
                if (auto* rootObj = futureRoot.getDynamicObject())
                {
                    rootObj->setProperty("_version", 99);
                    rootObj->setProperty("futureKnob", 0.42);
                    expect(configFile.replaceWithText(juce::JSON::toString(futureRoot)),
                           "el perfil futuro de prueba se escribe");
                }
            }

            // La guardia la activa `load()`, no el import: el import tiene que
            // escribir encima del arbol del fichero y no degradarlo.
            ScopedConfigCalibration cal(configFile);
            cal.load();

            juce::DynamicObject::Ptr values = new juce::DynamicObject();
            values->setProperty("sawMixAmp", 0.61);
            const auto importFile = writeFlatProfile(dir, "future_import_source.json", *values,
                                                     JunoConstants::kCurrentCalibrationVersion);
            expect(importFile.existsAsFile(), "se escribe el perfil a importar");

            const auto result = cal.importProfile(importFile.getFullPathName().toStdString());
            expect(result.ok(), "importar un perfil de la version actual sobre uno futuro es ok");
            expectWithinAbsoluteError(cal.getValue("sawMixAmp"), 0.61f, 1.0e-4f,
                                      "el valor importado se aplica en memoria");

            const auto saved = juce::JSON::parse(configFile);
            auto* savedObj   = saved.getDynamicObject();
            expect(savedObj != nullptr, "el perfil futuro guardado sigue siendo un objeto");

            if (savedObj != nullptr)
            {
                expect((int)savedObj->getProperty("_version") == 99,
                       "el import no degrada la version futura del perfil local");
                expectWithinAbsoluteError((float)savedObj->getProperty("futureKnob"), 0.42f,
                                          1.0e-4f,
                                          "el import conserva las claves desconocidas de la raiz");
                expectWithinAbsoluteError((float)savedObj->getProperty("sawMixAmp"), 0.61f,
                                          1.0e-4f,
                                          "el valor importado llega al disco");
            }
        }
    }

    void importedFutureProfileKeepsItsTree(const juce::File& dir)
    {
        beginTest("v6: un perfil importado de una version futura conserva su arbol");
        {
            const auto configFile = dir.getChildFile("future_import_tree_config.json");
            configFile.deleteFile();

            // Perfil local de la version actual: al importar se sustituye por el
            // arbol del fichero importado, no se reescribe como actual.
            {
                ScopedConfigCalibration local(configFile);
                local.setValue("sawMixAmp", 0.5f, false);
                expect(local.save(), "se escribe el perfil local base");
            }

            juce::DynamicObject::Ptr ramp = new juce::DynamicObject();
            ramp->setProperty("enabled", true);
            ramp->setProperty("values", juce::var(rampValues(40)));
            ramp->setProperty("futureNote", "no perder");

            juce::Array<juce::var> futureValues;
            futureValues.add(1);
            futureValues.add(2);
            juce::DynamicObject::Ptr futureTable = new juce::DynamicObject();
            futureTable->setProperty("values", juce::var(futureValues));

            juce::DynamicObject::Ptr tables = new juce::DynamicObject();
            tables->setProperty("lfoRamp", juce::var(ramp.get()));
            tables->setProperty("futureTable", juce::var(futureTable.get()));

            juce::DynamicObject::Ptr strings = new juce::DynamicObject();
            strings->setProperty("libraryPath", dir.getFullPathName());
            strings->setProperty("futurePreset", "abc");

            juce::DynamicObject::Ptr values = new juce::DynamicObject();
            values->setProperty("sawMixAmp", 0.61);
            values->setProperty("futureKnob", 0.42);
            values->setProperty("_strings", juce::var(strings.get()));
            values->setProperty("_tables", juce::var(tables.get()));

            const auto importFile = writeFlatProfile(dir, "future_import_tree.json", *values, 99);
            expect(importFile.existsAsFile(), "se escribe el perfil futuro a importar");

            ScopedConfigCalibration cal(configFile);
            const int writesBefore = cal.profileWrites();
            const auto result      = cal.importProfile(importFile.getFullPathName().toStdString());
            expect(result.ok(), "importar un perfil de una version futura es ok");
            expectWithinAbsoluteError(cal.getValue("sawMixAmp"), 0.61f, 1.0e-4f,
                                      "el valor conocido del perfil futuro se aplica");
            expect(cal.hasCustomLfoRampTable, "la tabla conocida del perfil futuro se aplica");

            const auto saved = juce::JSON::parse(configFile);
            auto* savedObj   = saved.getDynamicObject();
            expect(savedObj != nullptr, "el perfil local sigue siendo un objeto JSON");

            if (savedObj != nullptr)
            {
                expect((int)savedObj->getProperty("_version") == 99,
                       "el perfil local adopta la version del importado");
                expectWithinAbsoluteError((float)savedObj->getProperty("sawMixAmp"), 0.61f,
                                          1.0e-4f,
                                          "el valor importado llega al disco");
                expectWithinAbsoluteError((float)savedObj->getProperty("futureKnob"), 0.42f,
                                          1.0e-4f,
                                          "la clave desconocida de la raiz no se descarta");

                auto* savedStrings = savedObj->getProperty("_strings").getDynamicObject();
                expect(savedStrings != nullptr && savedStrings->hasProperty("futurePreset"),
                       "las claves desconocidas de _strings se conservan");

                auto* savedTables = savedObj->getProperty("_tables").getDynamicObject();
                expect(savedTables != nullptr && savedTables->hasProperty("futureTable"),
                       "las tablas desconocidas de _tables se conservan");

                auto* savedRamp = savedTables != nullptr
                                      ? savedTables->getProperty("lfoRamp").getDynamicObject()
                                      : nullptr;
                expect(savedRamp != nullptr && savedRamp->getProperty("futureNote").toString() == "no perder",
                       "los campos desconocidos de una tabla conocida se conservan");
                expect(savedRamp != nullptr && savedRamp->getProperty("values").getArray() != nullptr && savedRamp->getProperty("values").getArray()->size() == 8,
                       "la tabla conocida se guarda con su forma actual");
            }

            expect(cal.profileWrites() == writesBefore + 1, "el import guarda una sola vez");
        }
    }

    void failedFutureImportKeepsLocalProfile(const juce::File& dir)
    {
        beginTest("v6: un import futuro que no se puede guardar no cambia el perfil local");
        {
            const auto blocked = dir.getChildFile("future_import_blocked.json");
            blocked.deleteRecursively();
            expect(blocked.createDirectory(), "se crea un directorio en la ruta del perfil");

            juce::DynamicObject::Ptr values = new juce::DynamicObject();
            values->setProperty("sawMixAmp", 0.61);
            values->setProperty("futureKnob", 0.42);
            const auto profile = writeFlatProfile(dir, "future_import_blocked_source.json",
                                                  *values, 99);
            ScopedConfigCalibration cal(blocked);
            const float before = cal.getValue("sawMixAmp");

            const auto result = cal.importProfile(profile.getFullPathName().toStdString());
            expect(result.code == Cal::ProfileImportResult::Code::saveFailed,
                   "un perfil futuro que no se puede guardar es save_failed");
            expectWithinAbsoluteError(cal.getValue("sawMixAmp"), before, 1.0e-4f,
                                      "el valor importado se revierte si falla el guardado");

            // El arbol futuro no puede quedar adoptado: el siguiente guardado
            // escribe el perfil local como la version actual, sin sus claves.
            blocked.deleteRecursively();
            expect(cal.save(), "se guarda el perfil local tras el import fallido");

            const auto saved = juce::JSON::parse(blocked);
            auto* savedObj   = saved.getDynamicObject();
            expect(savedObj != nullptr, "el perfil guardado es un objeto JSON");

            if (savedObj != nullptr)
            {
                expect((int)savedObj->getProperty("_version") == JunoConstants::kCurrentCalibrationVersion,
                       "un import fallido no deja adoptada la version futura");
                expect(!savedObj->hasProperty("futureKnob"),
                       "un import fallido no deja claves del perfil futuro");
            }
        }
    }

    void futureGuardResetsWithCurrentProfile(const juce::File& dir)
    {
        beginTest("v6: la guardia de version futura se apaga con un perfil de la version actual");
        {
            const auto configFile = dir.getChildFile("future_guard_reset.json");
            configFile.deleteFile();

            {
                ScopedConfigCalibration source(configFile);
                source.setValue("sawMixAmp", 0.5f, false);
                expect(source.save(), "se escribe el perfil base");
            }

            {
                auto futureRoot = juce::JSON::parse(configFile);
                if (auto* rootObj = futureRoot.getDynamicObject())
                {
                    rootObj->setProperty("_version", 99);
                    rootObj->setProperty("futureKnob", 0.42);
                    expect(configFile.replaceWithText(juce::JSON::toString(futureRoot)),
                           "el perfil futuro de prueba se escribe");
                }
            }

            ScopedConfigCalibration cal(configFile);
            cal.load();

            // El fichero se vuelve a escribir con la version actual (como al
            // importar o al restaurar factory) y se recarga en el mismo objeto.
            juce::DynamicObject::Ptr flat = new juce::DynamicObject();
            flat->setProperty("sawMixAmp", 0.5);
            writeFlatProfile(dir, "future_guard_reset.json", *flat,
                             JunoConstants::kCurrentCalibrationVersion);

            cal.load();
            cal.setValue("sawMixAmp", 0.6f, false);
            expect(cal.save(), "el perfil de la version actual se guarda");

            const auto saved = juce::JSON::parse(configFile);
            auto* savedObj   = saved.getDynamicObject();
            expect(savedObj != nullptr, "el perfil guardado es un objeto JSON");

            if (savedObj != nullptr)
            {
                expect((int)savedObj->getProperty("_version") == JunoConstants::kCurrentCalibrationVersion,
                       "un perfil de la version actual vuelve a escribirse como actual");
                expect(!savedObj->hasProperty("futureKnob"),
                       "la guardia no arrastra claves del perfil futuro anterior");
            }
        }
    }

    void externalChangeIsNotOverwritten(const juce::File& dir)
    {
        beginTest("v6: un cambio externo del perfil no se pisa y avisa una vez");
        {
            const auto configFile = dir.getChildFile("external_change_config.json");
            configFile.deleteFile();

            {
                ScopedConfigCalibration source(configFile);
                source.setValue("sawMixAmp", 0.5f, false);
                expect(source.save(), "se escribe el perfil base");
            }

            ScopedConfigCalibration mine(configFile);
            mine.load();

            int warnings = 0;
            mine.setOnExternalChangeCallback([&warnings] { ++warnings; });

            expect(!mine.hasExternalChange(), "sin cambios externos no hay aviso");

            // Otra instancia del plugin guarda el mismo perfil.
            {
                ScopedConfigCalibration other(configFile);
                other.load();
                other.setValue("sawMixAmp", 0.65f, false);
                expect(other.save(), "la otra instancia guarda su cambio");
            }

            const auto externalText = configFile.loadFileAsString();
            expect(mine.hasExternalChange(), "se detecta que el fichero cambio por fuera");

            mine.setValue("sawMixAmp", 0.8f, false);
            expect(!mine.save(), "la instancia obsoleta no pisa el perfil ajeno");
            expect(warnings == 1, "el cambio externo se avisa una vez");
            expect(configFile.loadFileAsString() == externalText,
                   "el perfil de la otra instancia queda intacto");
            expectWithinAbsoluteError(mine.getValue("sawMixAmp"), 0.8f, 1.0e-4f,
                                      "el estado local no se pierde al rechazar el guardado");

            expect(!mine.save(), "el rechazo se mantiene en intentos posteriores");
            expect(warnings == 1, "el aviso no se repite en cada intento");

            // Recargar adopta el perfil externo y limpia la deteccion.
            mine.load();
            expect(!mine.hasExternalChange(), "recargar limpia el cambio externo");
            expectWithinAbsoluteError(mine.getValue("sawMixAmp"), 0.65f, 1.0e-4f,
                                      "recargar adopta el valor de la otra instancia");
            expect(mine.save(), "tras recargar se puede guardar sin conflicto");

            // Un nuevo cambio externo solo se pisa cuando se pide con force.
            {
                ScopedConfigCalibration other(configFile);
                other.load();
                other.setValue("sawMixAmp", 0.85f, false);
                expect(other.save(), "la otra instancia guarda otro cambio");
            }

            mine.setValue("sawMixAmp", 0.7f, false);
            expect(!mine.save(), "sin force se sigue rechazando");
            expect(mine.save(true), "force sobrescribe el cambio externo");

            ScopedConfigCalibration reader(configFile);
            reader.load();
            expectWithinAbsoluteError(reader.getValue("sawMixAmp"), 0.7f, 1.0e-4f,
                                      "force deja el estado local en disco");
            expect(!mine.hasExternalChange(), "tras force no queda aviso pendiente");
        }
    }

    void crossModelImportSwitchesProfile(const juce::File& dir)
    {
        beginTest("v6: importar un perfil de otro modelo auto-cambia, avisa y guarda una vez");
        {
            const auto configFile = dir.getChildFile("auto_switch_config.json");
            configFile.deleteFile();

            ScopedConfigCalibration cal(configFile);
            cal.setValue("calibrationProfile", 2.0f, false); // Juno-106
            cal.setValue("sawMixAmp", 0.9f, false);
            expect(cal.save(), "se escribe el perfil local de Juno-106");

            // El perfil importado es de Juno-6 y solo trae un valor; el resto
            // debe quedar en los defaults del modelo al que se auto-cambia.
            juce::DynamicObject::Ptr values = new juce::DynamicObject();
            values->setProperty("sawMixAmp", 0.55);
            const auto importFile = writeFlatProfile(dir, "auto_switch_import.json", *values,
                                                     JunoConstants::kCurrentCalibrationVersion,
                                                     "Juno-6");
            expect(importFile.existsAsFile(), "se escribe el perfil Juno-6 a importar");

            const int writesBefore = cal.profileWrites();
            NoticeRecorder recorder(cal);

            const auto result = cal.importProfile(importFile.getFullPathName().toStdString());

            expect(result.ok(), "el import de otro modelo se acepta y auto-cambia el perfil");
            expect(cal.getValue("calibrationProfile") == 0.0f, "el perfil queda en Juno-6");
            expectWithinAbsoluteError(cal.getValue("sawMixAmp"), 0.55f, 1.0e-4f,
                                      "el valor importado manda sobre el default");
            expectWithinAbsoluteError(cal.getValue("hpfFreq2"), 269.0f, 1.0f,
                                      "un parametro ausente queda en el default de Juno-6");

            expect(!recorder.notices.empty(), "el import avisa de los valores cambiados");
            expect(cal.profileWrites() == writesBefore + 1,
                   "el auto-cambio y el import guardan una sola vez");
            expect(recorder.writesWhenFirstNotified == writesBefore + 1,
                   "el primer aviso sale despues del unico guardado");
            expect(recorder.eachOnceAndFinal(),
                   "cada valor reseteado se avisa una sola vez y ya con su valor final");
            expect(recorder.count("hpfFreq2") == 1,
                   "un parametro reseteado por el cambio de modelo se avisa una vez");
            expect(recorder.count("sawMixAmp") == 1,
                   "el parametro que trae el perfil se avisa una vez, no dos (reset y valor)");
        }
    }

    void crossModelImportKeepsTable(const juce::File& dir)
    {
        beginTest("v6: importar un perfil de otro modelo con tabla auto-cambia, avisa y guarda una vez");
        {
            const auto configFile = dir.getChildFile("auto_switch_tables_config.json");
            configFile.deleteFile();

            ScopedConfigCalibration cal(configFile);
            cal.setValue("calibrationProfile", 2.0f, false); // Juno-106
            cal.setValue("sawMixAmp", 0.9f, false);
            cal.customLfoRampTable.fill(0);
            for (int i = 0; i < 8; ++i)
                cal.customLfoRampTable[i] = (uint16_t)(100 + i);
            cal.hasCustomLfoRampTable = true;
            expect(cal.save(), "se escribe el perfil local de Juno-106");
            const int writesBefore = cal.profileWrites();

            const auto importFile = writeRampTableProfile(dir, "auto_switch_tables_import.json",
                                                          rampValues(200), "Juno-6");
            expect(importFile.existsAsFile(), "se escribe el perfil Juno-6 a importar");

            NoticeRecorder recorder(cal);

            const auto result = cal.importProfile(importFile.getFullPathName().toStdString());
            expect(result.ok(), "el import de otro modelo se acepta y auto-cambia el perfil");
            expect(cal.getValue("calibrationProfile") == 0.0f, "el perfil queda en Juno-6");
            expectWithinAbsoluteError(cal.getValue("sawMixAmp"), 0.55f, 1.0e-4f,
                                      "el valor importado manda sobre el default");
            expect(cal.hasCustomLfoRampTable, "la tabla del perfil importado queda activa");
            expect(cal.getLfoRampIncrement(0) == 200 && cal.getLfoRampIncrement(7) == 207,
                   "la tabla toma los valores del perfil importado");

            expect(!recorder.notices.empty(), "el import avisa de los valores cambiados");
            expect(cal.profileWrites() == writesBefore + 1,
                   "el auto-cambio y el import guardan una sola vez");
            expect(recorder.writesWhenFirstNotified == writesBefore + 1,
                   "el primer aviso sale despues del unico guardado");
            expect(recorder.eachOnceAndFinal(),
                   "cada valor reseteado se avisa una sola vez y ya con su valor final");
        }
    }

    void singleModelRejectsForeignProfile(const juce::File& dir)
    {
        beginTest("v6: en un build de un solo modelo un perfil de otro modelo se rechaza, incluso con tablas");
        {
            const auto configFile = dir.getChildFile("single_model_reject_tables_config.json");
            configFile.deleteFile();

            ScopedConfigCalibration cal(configFile);
            cal.setValue("calibrationProfile", 2.0f, false); // Juno-106
            cal.setValue("sawMixAmp", 0.9f, false);
            cal.customLfoRampTable.fill(0);
            for (int i = 0; i < 8; ++i)
                cal.customLfoRampTable[i] = (uint16_t)(100 + i);
            cal.hasCustomLfoRampTable = true;
            expect(cal.save(), "se escribe el perfil local");
            const auto savedProfile     = configFile.loadFileAsString();
            const float beforeProfile   = cal.getValue("calibrationProfile");
            const float beforeMix       = cal.getValue("sawMixAmp");
            const bool beforeRampActive = cal.hasCustomLfoRampTable;
            const uint16_t beforeRamp0  = cal.getLfoRampIncrement(0);

            const auto importFile = writeRampTableProfile(dir, "single_model_reject_tables_import.json",
                                                          rampValues(200), otherModelName());
            expect(importFile.existsAsFile(), "se escribe el perfil a importar");

            const int writesBefore = cal.profileWrites();
            NoticeRecorder recorder(cal);

            const auto result = cal.importProfile(importFile.getFullPathName().toStdString());
            expect(result.code == Cal::ProfileImportResult::Code::modelMismatch,
                   "un perfil de otro modelo es model_mismatch en un build de un solo modelo");
            expect(!result.ok(), "el import rechazado no es ok");
            expectWithinAbsoluteError(cal.getValue("calibrationProfile"), beforeProfile, 1.0e-4f,
                                      "el perfil activo no cambia");
            expectWithinAbsoluteError(cal.getValue("sawMixAmp"), beforeMix, 1.0e-4f,
                                      "el valor no se aplica");
            expect(cal.hasCustomLfoRampTable == beforeRampActive,
                   "la tabla no se activa ni desactiva al rechazar");
            expect(cal.getLfoRampIncrement(0) == beforeRamp0,
                   "la tabla conserva sus valores al rechazar");
            expect(configFile.loadFileAsString() == savedProfile,
                   "el rechazo no reescribe el perfil");
            expect(!cal.loadFromPath(importFile.getFullPathName().toStdString()),
                   "loadFromPath devuelve false si el modelo no coincide");
            expectWithinAbsoluteError(cal.getValue("calibrationProfile"), beforeProfile, 1.0e-4f,
                                      "loadFromPath no cambia el perfil activo");

            expect(cal.profileWrites() == writesBefore,
                   "el rechazo no guarda");
            expect(recorder.notices.empty(), "el rechazo no notifica cambios");
        }
    }

public:
    void runTest() override
    {
        const auto dir = calibrationTestDir();

        // El fixture v1 es de un Juno-106: en un build de un solo modelo de otro
        // modelo el import se rechaza por model_mismatch.
#if !defined(JUNO_TEST_SINGLE_MODEL) || JUNO_TEST_MODEL == 1
        migratesV1Fixture(dir);
#endif

        calibrationProfileDefaultFollowsBuild(dir);
        fixtureMatrixMatchesExpectedValues(dir);
        frozenProfileKeepsStringsAndTables(dir);
        onlyChorusDelayIIdsMigrate();
        factoryDefaultMigrates();
        customValuesSurvive();
        // v1..v4 se cargan de los fixtures reales. Los dos casos que siguen
        // generan su perfil porque ningun fixture tiene esa forma (un id base
        // con las copias por modelo ausentes y un valor que no es el default).
        legacyV2FixtureMigratesChorus(dir);
        saveLoadKeepsPerModelValues(dir);
        v3BaseIdInheritsPerModel(dir);
        v3FixtureKeepsUserValueAndInheritsCopies(dir);
        currentVersionDoesNotPropagateBaseId(dir);
        v4FixtureLoadsWithoutTables(dir);
        rejectsTruncatedTableWhole(dir);
        rejectsBadTableShape(dir);
        rejectsValueOutOfRange(dir);
        distinguishesImportFailures(dir);
        validTableNotAppliedWhenSiblingInvalid(dir);
        saveFailureRollsBack(dir);
        keepsFutureVersionOnLoadAndSave(dir);
        importOverFutureDoesNotDegrade(dir);
        importedFutureProfileKeepsItsTree(dir);
        failedFutureImportKeepsLocalProfile(dir);
        futureGuardResetsWithCurrentProfile(dir);
        externalChangeIsNotOverwritten(dir);

        // El auto-cambio de perfil solo existe donde el perfil se puede cambiar;
        // en un build de un solo modelo el perfil es fijo.
#if !defined(COMPILING_JUNO106) && !defined(COMPILING_JUNO60) && !defined(COMPILING_JUNO6) && !defined(JUNO_TEST_SINGLE_MODEL)
        crossModelImportSwitchesProfile(dir);
        crossModelImportKeepsTable(dir);
#endif

#if defined(JUNO_TEST_SINGLE_MODEL)
        singleModelRejectsForeignProfile(dir);
#endif
    }
};

static CalibrationMigrationTests calibrationMigrationTestsInstance;
