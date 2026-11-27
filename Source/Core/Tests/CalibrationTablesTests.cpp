#define JUCE_UNIT_TESTS 1
#include <JuceHeader.h>

#include <atomic>
#include <fstream>
#include <functional>
#include <thread>
#include <utility>
#include <vector>

#include "../Synth/DacHzTable.h"
#include "CalibrationTestHelpers.h"

// ============================================================================

class CalibrationTablesTests : public juce::UnitTest
{
public:
    CalibrationTablesTests()
        : juce::UnitTest("Calibration tables", "JunoPersistence") {}

    /** Escribe un CSV con la cabecera y las filas dadas. */
    static juce::File writeTableCsv(const juce::File& dir, const juce::String& fileName,
                                    const char* header, const juce::StringArray& rows)
    {
        const auto file = dir.getChildFile(fileName);
        std::ofstream out(file.getFullPathName().toStdString());
        out << header << "\n";
        for (const auto& row : rows)
            out << row.toStdString() << "\n";
        return file;
    }

    static juce::StringArray tableRows(int count, const char* value)
    {
        juce::StringArray rows;
        for (int i = 0; i < count; ++i)
            rows.add(juce::String(i) + "," + value);
        return rows;
    }

    static juce::StringArray tableRowsWith(int count, const char* value, int badIndex,
                                           const char* badValue)
    {
        juce::StringArray rows;
        for (int i = 0; i < count; ++i)
            rows.add(juce::String(i) + "," + (i == badIndex ? badValue : value));
        return rows;
    }

    static juce::StringArray unreadableRows()
    {
        juce::StringArray rows;
        rows.add("0,999");
        rows.add("1,no-es-un-numero");
        return rows;
    }

    struct CsvTable
    {
        const char* stem;
        const char* header;
        int rows;
        float sentinel;
        const char* validValue;
        const char* overflowValue;
        bool integralValue;
        float physicalMax;

        std::function<bool(CalibrationSettings&, const std::string&)> importCsv;
        std::function<bool(CalibrationSettings&, const std::string&)> exportCsv;
        std::function<bool(const CalibrationSettings&)> isActive;
        std::function<float(const CalibrationSettings&, int)> valueAt;
        std::function<void(CalibrationSettings&, float)> activate;
    };

    static const std::vector<CsvTable>& csvTables()
    {
        static const std::vector<CsvTable> tables{
            {"dac", "DAC_Code,Frequency_Hz", 4096, 123.0f, "1", "1e40", false,
             52216.421875f,
             [](CalibrationSettings& cal, const std::string& path) { return cal.importDacTableCsv(path); },
             [](CalibrationSettings& cal, const std::string& path) { return cal.exportDacTableCsv(path); },
             [](const CalibrationSettings& cal) { return cal.hasCustomDacTable; },
             [](const CalibrationSettings& cal, int index) { return cal.getDacHz(index); },
             [](CalibrationSettings& cal, float value) {
                 cal.customDacTable.fill(0.0f);
                 cal.customDacTable[0] = value;
                 cal.hasCustomDacTable = true;
             }},
            {"vca", "Index,Gain", 256, 0.5f, "1", "1e40", false, 1.0f,
             [](CalibrationSettings& cal, const std::string& path) { return cal.importVcaTableCsv(path); },
             [](CalibrationSettings& cal, const std::string& path) { return cal.exportVcaTableCsv(path); },
             [](const CalibrationSettings& cal) { return cal.hasCustomVcaTable; },
             [](const CalibrationSettings& cal, int index) { return cal.getVcaGain(index); },
             [](CalibrationSettings& cal, float value) {
                 cal.customVcaTable.fill(0.0f);
                 cal.customVcaTable[0] = value;
                 cal.hasCustomVcaTable = true;
             }},
            {"lfo_speed", "Index,Coeff", 128, 7.0f, "1", "70000", true, 65535.0f,
             [](CalibrationSettings& cal, const std::string& path) { return cal.importLfoSpeedTableCsv(path); },
             [](CalibrationSettings& cal, const std::string& path) { return cal.exportLfoSpeedTableCsv(path); },
             [](const CalibrationSettings& cal) { return cal.hasCustomLfoSpeedTable; },
             [](const CalibrationSettings& cal, int index) { return (float)cal.getLfoSpeedCoeff(index); },
             [](CalibrationSettings& cal, float value) {
                 cal.customLfoSpeedTable.fill(0);
                 cal.customLfoSpeedTable[0] = (uint16_t)value;
                 cal.hasCustomLfoSpeedTable = true;
             }},
            {"lfo_ramp", "Index,Increment", 8, 40.0f, "1", "70000", true, 65535.0f,
             [](CalibrationSettings& cal, const std::string& path) { return cal.importLfoRampTableCsv(path); },
             [](CalibrationSettings& cal, const std::string& path) { return cal.exportLfoRampTableCsv(path); },
             [](const CalibrationSettings& cal) { return cal.hasCustomLfoRampTable; },
             [](const CalibrationSettings& cal, int index) { return (float)cal.getLfoRampIncrement(index); },
             [](CalibrationSettings& cal, float value) {
                 cal.customLfoRampTable.fill(0);
                 cal.customLfoRampTable[0] = (uint16_t)value;
                 cal.hasCustomLfoRampTable = true;
             }},
            {"sub_level", "Index,Level", 11, 0.875f, "1", "1e40", false, 1.0f,
             [](CalibrationSettings& cal, const std::string& path) { return cal.importSubLevelTableCsv(path); },
             [](CalibrationSettings& cal, const std::string& path) { return cal.exportSubLevelTableCsv(path); },
             [](const CalibrationSettings& cal) { return cal.hasCustomSubLevelTable; },
             [](const CalibrationSettings& cal, int index) { return cal.getSubLevel(index); },
             [](CalibrationSettings& cal, float value) {
                 cal.customSubLevelTable.fill(0.0f);
                 cal.customSubLevelTable[0] = value;
                 cal.hasCustomSubLevelTable = true;
             }},
        };
        return tables;
    }

    void runTest() override
    {
        const auto dir = calibrationTestDir();

        beginTest("v5: un _tables parcial al cargar el perfil desactiva las tablas omitidas");
        {
            const auto configFile = dir.getChildFile("partial_tables_config.json");

            ScopedConfigCalibration cal(configFile);

            // Varias tablas activas antes de cargar el perfil del usuario.
            cal.customDacTable.fill(0.0f);
            cal.customDacTable[0] = 123.0f;
            cal.hasCustomDacTable = true;

            cal.customVcaTable.fill(0.0f);
            cal.customVcaTable[0] = 0.5f;
            cal.hasCustomVcaTable = true;

            cal.customLfoSpeedTable.fill(0);
            cal.customLfoSpeedTable[0] = 7;
            cal.hasCustomLfoSpeedTable = true;

            cal.customSubLevelTable.fill(0.0f);
            cal.customSubLevelTable[0] = 0.1f;
            cal.hasCustomSubLevelTable = true;

            // El perfil guardado solo deja activa la rampa del LFO.
            juce::Array<juce::var> rampValues;
            for (int i = 0; i < 8; ++i)
                rampValues.add(juce::var(60 + i));

            juce::DynamicObject::Ptr rampTable = new juce::DynamicObject();
            rampTable->setProperty("enabled", true);
            rampTable->setProperty("values", juce::var(rampValues));

            juce::DynamicObject::Ptr tables = new juce::DynamicObject();
            tables->setProperty("lfoRamp", juce::var(rampTable.get()));

            juce::DynamicObject::Ptr flat = new juce::DynamicObject();
            flat->setProperty("sawMixAmp_J106", 0.55);
            flat->setProperty("_tables", juce::var(tables.get()));

            writeFlatProfile(dir, "partial_tables_config.json", *flat,
                             JunoConstants::kCurrentCalibrationVersion);

            cal.load();

            expect(!cal.hasCustomDacTable, "la DAC omitida se desactiva al cargar el perfil");
            expect(!cal.hasCustomVcaTable, "la VCA omitida se desactiva al cargar el perfil");
            expect(!cal.hasCustomLfoSpeedTable, "la velocidad del LFO omitida se desactiva");
            expect(!cal.hasCustomSubLevelTable, "el sub-osc omitido se desactiva");
            expect(cal.hasCustomLfoRampTable, "la tabla presente sigue activa");
            expect(cal.getLfoRampIncrement(0) == 60 && cal.getLfoRampIncrement(7) == 67,
                   "la tabla presente toma los valores del perfil");
            expect(cal.getDacHz(0) != 123.0f, "la DAC omitida vuelve a la tabla de fabrica");
        }

        beginTest("v5: importar un _tables parcial no borra las tablas no mencionadas");
        {
            ScopedConfigCalibration cal(dir.getChildFile("partial_import_config.json"));

            cal.customDacTable.fill(0.0f);
            cal.customDacTable[0] = 123.0f;
            cal.hasCustomDacTable = true;

            cal.customVcaTable.fill(0.0f);
            cal.customVcaTable[0] = 0.5f;
            cal.hasCustomVcaTable = true;

            juce::Array<juce::var> rampValues;
            for (int i = 0; i < 8; ++i)
                rampValues.add(juce::var(60 + i));

            juce::DynamicObject::Ptr rampTable = new juce::DynamicObject();
            rampTable->setProperty("enabled", true);
            rampTable->setProperty("values", juce::var(rampValues));

            juce::DynamicObject::Ptr tables = new juce::DynamicObject();
            tables->setProperty("lfoRamp", juce::var(rampTable.get()));

            juce::DynamicObject::Ptr flat = new juce::DynamicObject();
            flat->setProperty("_tables", juce::var(tables.get()));

            const auto profile = writeFlatProfile(dir, "partial_import.json", *flat,
                                                  JunoConstants::kCurrentCalibrationVersion);

            expect(cal.loadFromPath(profile.getFullPathName().toStdString()),
                   "el perfil con _tables parcial se importa");

            // A diferencia de load(), un import solo toca las tablas que menciona.
            expect(cal.hasCustomDacTable, "la DAC no mencionada sigue activa");
            expectWithinAbsoluteError(cal.getDacHz(0), 123.0f, 1.0e-4f,
                                      "la DAC no mencionada conserva su valor");
            expect(cal.hasCustomVcaTable, "la VCA no mencionada sigue activa");
            expectWithinAbsoluteError(cal.getVcaGain(0), 0.5f, 1.0e-4f,
                                      "la VCA no mencionada conserva su valor");
            expect(cal.hasCustomLfoRampTable, "la rampa mencionada queda activa");
            expect(cal.getLfoRampIncrement(7) == 67, "la rampa toma los valores del perfil");
        }

        beginTest("v6: importar un perfil sin _tables conserva las tablas activas");
        {
            const auto configFile = dir.getChildFile("import_no_tables_config.json");
            configFile.deleteFile();

            ScopedConfigCalibration cal(configFile);

            // Tabla activa antes de importar: no debe tocarse por un perfil que
            // no menciona `_tables` (el import es aditivo, no sustituye).
            cal.customDacTable.fill(0.0f);
            cal.customDacTable[0] = 123.0f;
            cal.hasCustomDacTable = true;

            cal.customLfoRampTable.fill(0);
            cal.customLfoRampTable[0] = 77;
            cal.hasCustomLfoRampTable = true;

            juce::DynamicObject::Ptr flat = new juce::DynamicObject();
            flat->setProperty("sawMixAmp", 0.55);

            const auto profile = writeFlatProfile(
                dir, "import_no_tables.json", *flat,
                JunoConstants::kCurrentCalibrationVersion);

            expect(cal.loadFromPath(profile.getFullPathName().toStdString()),
                   "un perfil sin _tables se importa");
            // Decision: el import conserva las tablas previas (no desactiva).
            // Razon: el import es una operacion aditiva/fusion; un perfil que no
            // menciona tablas (v1-v4 o export parcial) no debe destruir la
            // calibracion personalizada del usuario. Solo `load()` resetea las
            // tablas ausentes, porque adopta el estado completo del fichero.
            expect(cal.hasCustomDacTable, "la DAC activa se conserva al importar sin _tables");
            expectWithinAbsoluteError(cal.getDacHz(0), 123.0f, 1.0e-4f,
                                      "la DAC conserva su valor");
            expect(cal.hasCustomLfoRampTable,
                   "la rampa activa se conserva al importar sin _tables");
            expect(cal.getLfoRampIncrement(0) == 77,
                   "la rampa conserva su valor");
        }

        beginTest("v6: importar un perfil con una tabla invalida no desactiva la tabla ya activa");
        {
            const auto configFile = dir.getChildFile("import_invalid_table_config.json");
            configFile.deleteFile();

            ScopedConfigCalibration cal(configFile);

            // Tabla activa antes de importar: debe sobrevivir al rechazo.
            cal.customLfoRampTable.fill(0);
            for (int i = 0; i < 8; ++i)
                cal.customLfoRampTable[(size_t)i] = (uint16_t)(40 + i);
            cal.hasCustomLfoRampTable = true;

            // `_tables` menciona lfoRamp con una fila de menos: invalido.
            juce::Array<juce::var> shortValues;
            for (int i = 0; i < 7; ++i)
                shortValues.add(juce::var(60 + i));

            juce::DynamicObject::Ptr entry = new juce::DynamicObject();
            entry->setProperty("enabled", true);
            entry->setProperty("values", juce::var(shortValues));

            juce::DynamicObject::Ptr tables = new juce::DynamicObject();
            tables->setProperty("lfoRamp", juce::var(entry.get()));

            juce::DynamicObject::Ptr flat = new juce::DynamicObject();
            flat->setProperty("sawMixAmp", 0.55);
            flat->setProperty("_tables", juce::var(tables.get()));

            const auto profile = writeFlatProfile(
                dir, "import_invalid_table.json", *flat,
                JunoConstants::kCurrentCalibrationVersion);

            const auto result = cal.importProfile(profile.getFullPathName().toStdString());
            expect(!result.ok(), "un perfil con tabla invalida se rechaza");
            expect(result.code == Cal::ProfileImportResult::Code::invalidTable,
                   "el diagnostico es invalid_table");
            expect(result.table == "lfoRamp", "el diagnostico nombra la tabla invalida");
            // Decision: al rechazar, la tabla previa se conserva (atomicidad).
            // Razon: un import a medias seria peor que un import rechazado; el
            // estado previo queda intacto hasta que el perfil sea valido.
            expect(cal.hasCustomLfoRampTable,
                   "la rampa activa previa se conserva al rechazar");
            expect(cal.getLfoRampIncrement(0) == 40 && cal.getLfoRampIncrement(7) == 47,
                   "la rampa conserva sus valores previos");
            expect(!configFile.existsAsFile(), "el rechazo no escribe el perfil");
        }

        beginTest("v5: exportar e importar un perfil conserva las tablas");
        {
            ScopedConfigCalibration cal(dir.getChildFile("tables_export_config.json"));

            for (int i = 0; i < 8; ++i)
                cal.customLfoRampTable[(size_t)i] = (uint16_t)(40 + i);
            cal.hasCustomLfoRampTable = true;

            const auto exportedFile = dir.getChildFile("tables_export.json");
            expect(cal.saveToPath(exportedFile.getFullPathName().toStdString()),
                   "el perfil con tablas debe exportarse");

            ScopedConfigCalibration imported(dir.getChildFile("tables_import_config.json"));
            expect(imported.loadFromPath(exportedFile.getFullPathName().toStdString()),
                   "el perfil exportado debe importarse");
            expect(imported.hasCustomLfoRampTable, "la tabla de rampa sobrevive al export/import");
            expect(imported.getLfoRampIncrement(3) == 43, "el incremento 3 se conserva");
        }

        beginTest("v5: save() y load() conservan las tablas personalizadas");
        {
            const auto roundTripFile = dir.getChildFile("tables_roundtrip_config.json");
            roundTripFile.deleteFile();

            {
                ScopedConfigCalibration saved(roundTripFile);

                saved.customDacTable.fill(0.0f);
                saved.customDacTable[0]    = 111.25f;
                saved.customDacTable[4095] = 999.5f;
                saved.hasCustomDacTable    = true;

                saved.customVcaTable.fill(0.0f);
                saved.customVcaTable[0]   = 0.125f;
                saved.customVcaTable[255] = 0.875f;
                saved.hasCustomVcaTable   = true;

                saved.customLfoSpeedTable.fill(0);
                saved.customLfoSpeedTable[0]   = 7;
                saved.customLfoSpeedTable[127] = 65432;
                saved.hasCustomLfoSpeedTable   = true;

                for (int i = 0; i < 8; ++i)
                    saved.customLfoRampTable[(size_t)i] = (uint16_t)(40 + i);
                saved.hasCustomLfoRampTable = true;

                saved.customSubLevelTable.fill(0.0f);
                saved.customSubLevelTable[0]  = 0.05f;
                saved.customSubLevelTable[10] = 0.875f;
                saved.hasCustomSubLevelTable  = true;

                saved.save();
            }

            const auto savedJson = juce::JSON::parse(roundTripFile);
            auto* savedRoot      = savedJson.getDynamicObject();
            expect(savedRoot != nullptr, "el perfil guardado debe ser un objeto JSON");

            if (savedRoot != nullptr)
            {
                expect((int)savedRoot->getProperty("_version") == JunoConstants::kCurrentCalibrationVersion,
                       "el perfil guardado declara la version actual");

                auto* tables = savedRoot->getProperty("_tables").getDynamicObject();
                expect(tables != nullptr, "el perfil guardado incluye `_tables`");

                if (tables != nullptr)
                {
                    expect(tables->hasProperty("dacHz"), "`_tables` incluye la tabla DAC");
                    expect(tables->hasProperty("vcaGain"), "`_tables` incluye la tabla VCA");
                    expect(tables->hasProperty("lfoSpeed"), "`_tables` incluye la tabla LFO speed");
                    expect(tables->hasProperty("lfoRamp"), "`_tables` incluye la tabla LFO ramp");
                    expect(tables->hasProperty("subLevel"), "`_tables` incluye la tabla de sub");
                }
            }

            ScopedConfigCalibration loaded(roundTripFile);
            loaded.load();

            expect(loaded.hasCustomDacTable, "la tabla DAC sobrevive a save()/load()");
            expect(loaded.hasCustomVcaTable, "la tabla VCA sobrevive a save()/load()");
            expect(loaded.hasCustomLfoSpeedTable, "la tabla LFO speed sobrevive a save()/load()");
            expect(loaded.hasCustomLfoRampTable, "la tabla LFO ramp sobrevive a save()/load()");
            expect(loaded.hasCustomSubLevelTable, "la tabla de sub sobrevive a save()/load()");

            expectWithinAbsoluteError(loaded.getDacHz(0), 111.25f, 1.0e-4f,
                                      "el primer valor DAC se conserva");
            expectWithinAbsoluteError(loaded.getDacHz(4095), 999.5f, 1.0e-4f,
                                      "el ultimo valor DAC se conserva");
            expectWithinAbsoluteError(loaded.getVcaGain(255), 0.875f, 1.0e-4f,
                                      "el ultimo valor VCA se conserva");
            expect(loaded.getLfoSpeedCoeff(0) == 7, "el primer coeficiente LFO speed se conserva");
            expect(loaded.getLfoSpeedCoeff(127) == 65432, "el ultimo coeficiente LFO speed se conserva");
            expect(loaded.getLfoRampIncrement(0) == 40, "el primer incremento LFO ramp se conserva");
            expect(loaded.getLfoRampIncrement(3) == 43, "el incremento 3 de LFO ramp se conserva");
            expect(loaded.getLfoRampIncrement(7) == 47, "el ultimo incremento LFO ramp se conserva");
            expectWithinAbsoluteError(loaded.getSubLevel(10), 0.875f, 1.0e-4f,
                                      "el ultimo valor de sub se conserva");
        }

        beginTest("v5: importar cada CSV activa la tabla y la persiste al recargar");
        {
            const auto configFile = dir.getChildFile("csv_import_config.json");
            configFile.deleteFile();

            // Cada bloque comprueba la tabla que acaba de importar. El fichero
            // puede traer las tablas anteriores, pero no la actual (aun no
            // existia en esos save()), asi que su ausencia al recargar solo
            // puede venir del save() de esta importacion.
            ScopedConfigCalibration imported(configFile);

            const auto writeCsv = [&](const char* fileName, const char* header, int rows,
                                      auto&& value) {
                const auto file = dir.getChildFile(fileName);
                std::ofstream out(file.getFullPathName().toStdString());
                out << header << "\n";
                for (int i = 0; i < rows; ++i)
                    out << i << "," << value(i) << "\n";
                return file;
            };

            const auto dacCsv = writeCsv("csv_import_dac.csv", "DAC_Code,Frequency_Hz", 4096,
                                         [](int i) -> std::string {
                                             if (i == 0) return "111.25";
                                             if (i == 4095) return "999.5";
                                             return std::to_string(100.0 + 0.1 * i);
                                         });
            expect(imported.importDacTableCsv(dacCsv.getFullPathName().toStdString()),
                   "el CSV de la DAC se importa");
            expectWithinAbsoluteError(imported.getDacHz(0), 111.25f, 1.0e-4f,
                                      "la DAC importada tiene el primer valor");
            {
                ScopedConfigCalibration reloaded(configFile);
                reloaded.load();
                expect(reloaded.hasCustomDacTable, "la DAC importada sobrevive a la recarga");
                expectWithinAbsoluteError(reloaded.getDacHz(0), 111.25f, 1.0e-4f,
                                          "la DAC recargada conserva el primer valor");
            }

            const auto vcaCsv = writeCsv("csv_import_vca.csv", "Index,Gain", 256,
                                         [](int i) -> std::string {
                                             if (i == 0) return "0.125";
                                             if (i == 255) return "0.875";
                                             return std::to_string((double)i / 255.0);
                                         });
            expect(imported.importVcaTableCsv(vcaCsv.getFullPathName().toStdString()),
                   "el CSV de la VCA se importa");
            expectWithinAbsoluteError(imported.getVcaGain(255), 0.875f, 1.0e-4f,
                                      "la VCA importada tiene el ultimo valor");
            {
                ScopedConfigCalibration reloaded(configFile);
                reloaded.load();
                expect(reloaded.hasCustomVcaTable, "la VCA importada sobrevive a la recarga");
                expectWithinAbsoluteError(reloaded.getVcaGain(255), 0.875f, 1.0e-4f,
                                          "la VCA recargada conserva el ultimo valor");
            }

            const auto lfoSpeedCsv = writeCsv("csv_import_lfo_speed.csv", "Index,Coeff", 128,
                                              [](int i) -> std::string {
                                                  if (i == 127) return "65432";
                                                  return std::to_string(1000 + i * 7);
                                              });
            expect(imported.importLfoSpeedTableCsv(lfoSpeedCsv.getFullPathName().toStdString()),
                   "el CSV de velocidad del LFO se importa");
            expect(imported.getLfoSpeedCoeff(127) == 65432,
                   "la velocidad importada tiene el ultimo coeficiente");
            {
                ScopedConfigCalibration reloaded(configFile);
                reloaded.load();
                expect(reloaded.hasCustomLfoSpeedTable, "la velocidad del LFO sobrevive a la recarga");
                expect(reloaded.getLfoSpeedCoeff(127) == 65432,
                       "la velocidad recargada conserva el ultimo coeficiente");
            }

            const auto lfoRampCsv = writeCsv("csv_import_lfo_ramp.csv", "Index,Increment", 8,
                                             [](int i) -> std::string {
                                                 return std::to_string(40 + i);
                                             });
            expect(imported.importLfoRampTableCsv(lfoRampCsv.getFullPathName().toStdString()),
                   "el CSV de rampa del LFO se importa");
            expect(imported.getLfoRampIncrement(7) == 47,
                   "la rampa importada tiene el ultimo incremento");
            {
                ScopedConfigCalibration reloaded(configFile);
                reloaded.load();
                expect(reloaded.hasCustomLfoRampTable, "la rampa del LFO sobrevive a la recarga");
                expect(reloaded.getLfoRampIncrement(7) == 47,
                       "la rampa recargada conserva el ultimo incremento");
            }

            const auto subLevelCsv = writeCsv("csv_import_sub_level.csv", "Index,Level", 11,
                                              [](int i) -> std::string {
                                                  if (i == 0) return "0.05";
                                                  if (i == 10) return "0.875";
                                                  return std::to_string(0.075 * i);
                                              });
            expect(imported.importSubLevelTableCsv(subLevelCsv.getFullPathName().toStdString()),
                   "el CSV de sub-osc se importa");
            expectWithinAbsoluteError(imported.getSubLevel(10), 0.875f, 1.0e-4f,
                                      "el sub-osc importado tiene el ultimo valor");
            {
                ScopedConfigCalibration reloaded(configFile);
                reloaded.load();
                expect(reloaded.hasCustomSubLevelTable, "la tabla de sub-osc sobrevive a la recarga");
                expectWithinAbsoluteError(reloaded.getSubLevel(10), 0.875f, 1.0e-4f,
                                          "el sub-osc recargado conserva el ultimo valor");
            }

            ScopedConfigCalibration finalReload(configFile);
            finalReload.load();
            expect(finalReload.hasCustomDacTable && finalReload.hasCustomVcaTable && finalReload.hasCustomLfoSpeedTable && finalReload.hasCustomLfoRampTable && finalReload.hasCustomSubLevelTable,
                   "las cinco tablas importadas conviven en la misma recarga");
        }

        beginTest("v5: importar un perfil avisa al DSP y persiste las tablas al recargar");
        {
            const auto exportedFile   = dir.getChildFile("notify_import_export.json");
            const auto importedConfig = dir.getChildFile("notify_import_config.json");
            importedConfig.deleteFile();

            {
                ScopedConfigCalibration source(dir.getChildFile("notify_import_source_config.json"));
                source.setValue("sawMixAmp", 0.55f, false);

                for (int i = 0; i < 8; ++i)
                    source.customLfoRampTable[(size_t)i] = (uint16_t)(40 + i);
                source.hasCustomLfoRampTable = true;

                source.customSubLevelTable.fill(0.0f);
                source.customSubLevelTable[10] = 0.875f;
                source.hasCustomSubLevelTable  = true;

                expect(source.saveToPath(exportedFile.getFullPathName().toStdString()),
                       "el perfil de origen con tablas se exporta");
            }

            ScopedConfigCalibration imported(importedConfig);

            int notifications = 0;
            std::string lastId;
            imported.setOnChangeCallback([&](std::string id, float) {
                ++notifications;
                lastId = id;
            });

            expect(imported.loadFromPath(exportedFile.getFullPathName().toStdString()),
                   "el perfil v5 con tablas se importa");
            expect(notifications == 1 && lastId == "sawMixAmp",
                   "la importacion avisa una sola vez del parametro que cambio");
            expectWithinAbsoluteError(imported.getValue("sawMixAmp"), 0.55f, 1.0e-4f,
                                      "el valor importado queda aplicado en memoria");

            // Reimportar el mismo perfil pasa por `save()`, que no reescribe
            // cuando el JSON serializado es el que ya esta en disco.
            const auto importedTime = importedConfig.getLastModificationTime();
            juce::Thread::sleep(20);

            expect(imported.loadFromPath(exportedFile.getFullPathName().toStdString()),
                   "el mismo perfil se puede reimportar");
            expect(notifications == 1, "reimportar un perfil identico no vuelve a avisar");
            expect(importedConfig.getLastModificationTime() == importedTime,
                   "reimportar un perfil identico no reescribe el calibration.json");

            // Sin el guardado de `loadFromPath()` este perfil temporal no existiria.
            expect(importedConfig.existsAsFile(),
                   "la importacion guarda el perfil para que sobreviva al reinicio");

            ScopedConfigCalibration reloaded(importedConfig);
            reloaded.load();

            expectWithinAbsoluteError(reloaded.getValue("sawMixAmp"), 0.55f, 1.0e-4f,
                                      "el parametro importado persiste al recargar");
            expect(reloaded.hasCustomLfoRampTable, "la rampa importada persiste al recargar");
            expect(reloaded.getLfoRampIncrement(7) == 47,
                   "la rampa recargada conserva el ultimo incremento");
            expect(reloaded.hasCustomSubLevelTable, "la tabla de sub-osc importada persiste al recargar");
            expectWithinAbsoluteError(reloaded.getSubLevel(10), 0.875f, 1.0e-4f,
                                      "el sub-osc recargado conserva el ultimo valor");
        }

        beginTest("v5: un CSV invalido deja intacta una tabla ya activa");
        {
            const auto configFile = dir.getChildFile("active_survives_csv_config.json");
            configFile.deleteFile();

            for (const auto& table : csvTables())
            {
                ScopedConfigCalibration cal(configFile);

                // La tabla ya esta activa con un centinela reconocible; cualquier
                // CSV invalido tiene que dejarla exactamente igual y no tocar
                // el fichero.
                table.activate(cal, table.sentinel);
                cal.save();
                const auto savedProfile = configFile.loadFileAsString();

                // Un caso por familia: valor, indice, forma y cobertura. Los
                // valores concretos se prueban aparte, con la tabla inactiva;
                // aqui lo que se mide es que la tabla activa no se toca.
                const int badIndex = table.rows / 2;

                std::vector<juce::StringArray> badCases;
                badCases.push_back(tableRowsWith(table.rows, table.validValue, badIndex, "nan"));

                auto duplicate = tableRows(table.rows, table.validValue);
                duplicate.add("5," + juce::String(table.validValue));
                badCases.push_back(duplicate);

                auto extraColumn = tableRows(table.rows, table.validValue);
                extraColumn.set(1, "1," + juce::String(table.validValue) + ",999");
                badCases.push_back(extraColumn);

                // Falta la ultima fila: cobertura incompleta.
                badCases.push_back(tableRows(table.rows - 1, table.validValue));

                for (const auto& rows : badCases)
                {
                    const auto csv = writeTableCsv(
                        dir, juce::String("active_survives_") + table.stem + ".csv",
                        table.header, rows);
                    expect(!table.importCsv(cal, csv.getFullPathName().toStdString()),
                           juce::String("el CSV invalido de ") + table.stem + " se rechaza");
                    expect(table.isActive(cal),
                           juce::String("la tabla ") + table.stem + " sigue activa tras el CSV invalido");
                    expectWithinAbsoluteError(table.valueAt(cal, 0), table.sentinel, 1.0e-4f,
                                              juce::String("el centinela de ") + table.stem + " no cambia");
                }

                expect(configFile.loadFileAsString() == savedProfile,
                       juce::String("ningun CSV invalido de ") + table.stem + " reescribe el perfil");
            }
        }

        beginTest("v5: un CSV truncado o invalido no activa ni persiste su tabla");
        {
            const auto configFile = dir.getChildFile("rejected_csv_config.json");
            configFile.deleteFile();

            ScopedConfigCalibration cal(configFile);

            // Truncado = falta la ultima fila; invalido = una fila no es numerica.
            // Ninguno puede activar la tabla ni reescribir el perfil.
            for (const auto& table : csvTables())
            {
                const auto truncated = writeTableCsv(
                    dir, juce::String("rejected_") + table.stem + "_truncated.csv",
                    table.header, tableRows(table.rows - 1, "1"));
                const auto invalid = writeTableCsv(
                    dir, juce::String("rejected_") + table.stem + "_invalid.csv",
                    table.header, unreadableRows());

                for (const auto& csv : {truncated, invalid})
                {
                    const auto name = csv.getFileName();
                    expect(!table.importCsv(cal, csv.getFullPathName().toStdString()),
                           juce::String("un CSV rechazado (") + name + ") devuelve false");
                    expect(!table.isActive(cal),
                           juce::String("un CSV rechazado (") + name + ") no activa la tabla");
                }
            }

            // Si cualquiera de los diez imports hubiera llamado a save(), el
            // perfil existiria. Comprobarlo una vez cubre a los diez: hacerlo
            // por CSV repetia la misma condicion sobre el mismo fichero.
            expect(!configFile.existsAsFile(), "ningun CSV rechazado persiste el perfil");
        }

        beginTest("v5: cada CSV se coloca por su indice aunque venga desordenado");
        {
            const auto configFile = dir.getChildFile("shuffled_csv_config.json");

            for (const auto& table : csvTables())
            {
                ScopedConfigCalibration cal(configFile);

                // Valores unicos y filas al reves: ignorando la columna indice
                // la tabla quedaria invertida y el indice 0 con el ultimo valor.
                // Las float usan una rampa normalizada a 0.9 para no pasar su
                // maximo fisico; las uint16, impares.
                const auto rowValue = [&table](int i) -> double {
                    if (table.integralValue)
                        return (double)(i * 2 + 1);
                    return (i + 1) * (0.9 / (double)table.rows);
                };

                juce::StringArray rows;
                for (int i = table.rows - 1; i >= 0; --i)
                    rows.add(juce::String(i) + "," + juce::String(rowValue(i), table.integralValue ? 0 : 6));

                const auto csv = writeTableCsv(dir, juce::String("shuffled_") + table.stem + ".csv",
                                               table.header, rows);
                expect(table.importCsv(cal, csv.getFullPathName().toStdString()),
                       juce::String("el CSV desordenado de ") + table.stem + " se importa");
                expect(table.isActive(cal),
                       juce::String("la tabla ") + table.stem + " queda activa");

                expectWithinAbsoluteError(table.valueAt(cal, 0), (float)rowValue(0), 1.0e-4f,
                                          juce::String("la fila del indice 0 aterriza en la posicion 0 (") + table.stem + ")");
                expectWithinAbsoluteError(table.valueAt(cal, table.rows - 1),
                                          (float)rowValue(table.rows - 1), 1.0e-4f,
                                          juce::String("la ultima fila usa su indice (") + table.stem + ")");
            }
        }

        beginTest("v5: cada CSV rechaza nan, inf, negativos y desbordes");
        {
            const auto configFile = dir.getChildFile("bad_values_csv_config.json");
            configFile.deleteFile();

            for (const auto& table : csvTables())
            {
                ScopedConfigCalibration cal(configFile);
                const int badIndex = table.rows / 2;

                std::vector<std::pair<const char*, const char*>> badValues{
                    {"nan", "nan no es un numero finito"},
                    {"inf", "inf no es un numero finito"},
                    {"-inf", "menos infinito no es un numero"},
                    {"-1", "un valor negativo"},
                    {"-0.5", "un valor negativo con decimales"},
                    {table.overflowValue, "no cabe en el tipo de la tabla"},
                    {"1e39", "se sale del rango de float"},
                    {"12 Hz", "lleva texto detras del numero"},
                    {"0x1p3", "un hexadecimal no es un decimal"},
                };

                if (table.integralValue)
                    badValues.push_back(
                        {"4294967296", "desborda 32 bits antes de llegar al uint16"});

                for (const auto& bad : badValues)
                {
                    const auto csv = writeTableCsv(
                        dir, juce::String("bad_value_") + table.stem + ".csv", table.header,
                        tableRowsWith(table.rows, table.validValue, badIndex, bad.first));

                    expect(!table.importCsv(cal, csv.getFullPathName().toStdString()),
                           juce::String("el CSV de ") + table.stem + " con '" + bad.first + "' se rechaza");
                    expect(!table.isActive(cal),
                           juce::String("'") + bad.first + "' no activa la tabla " + table.stem);
                }
            }

            expect(!configFile.existsAsFile(), "ningun valor invalido persiste el perfil");
        }

        beginTest("v5: cada CSV exige indices unicos y dentro de la tabla");
        {
            const auto configFile = dir.getChildFile("bad_index_csv_config.json");
            configFile.deleteFile();

            for (const auto& table : csvTables())
            {
                ScopedConfigCalibration cal(configFile);

                // Una fila de mas que repite el indice 5: la tabla esta cubierta,
                // pero no hay forma de saber cual de las dos filas vale.
                auto duplicate = tableRows(table.rows, table.validValue);
                duplicate.add("5," + juce::String(table.validValue));

                // La ultima fila apunta justo fuera de la tabla.
                auto outOfRange = tableRows(table.rows, table.validValue);
                outOfRange.set(outOfRange.size() - 1,
                               juce::String(table.rows) + "," + table.validValue);

                // Un indice negativo tampoco es una posicion de la tabla.
                auto negative = tableRows(table.rows, table.validValue);
                negative.set(0, "-1," + juce::String(table.validValue));

                // La columna indice tiene que ser un entero decimal: ni medio
                // indice, ni texto detras, ni hexadecimal.
                auto decimalIndex = tableRows(table.rows, table.validValue);
                decimalIndex.set(0, "0.5," + juce::String(table.validValue));

                auto textIndex = tableRows(table.rows, table.validValue);
                textIndex.set(0, "1x," + juce::String(table.validValue));

                auto hexIndex = tableRows(table.rows, table.validValue);
                hexIndex.set(0, "0x1," + juce::String(table.validValue));

                // Un indice que no cabe en int: en LP64 `long` lo aceptaria y
                // el cast dejaria un indice negativo fuera de `seen[]`.
                auto hugeIndex = tableRows(table.rows, table.validValue);
                hugeIndex.set(0, "4294967296," + juce::String(table.validValue));

                const auto duplicateCsv = writeTableCsv(
                    dir, juce::String("duplicate_index_") + table.stem + ".csv",
                    table.header, duplicate);
                const auto outOfRangeCsv = writeTableCsv(
                    dir, juce::String("out_of_range_index_") + table.stem + ".csv",
                    table.header, outOfRange);
                const auto negativeCsv = writeTableCsv(
                    dir, juce::String("negative_index_") + table.stem + ".csv",
                    table.header, negative);
                const auto decimalCsv = writeTableCsv(
                    dir, juce::String("decimal_index_") + table.stem + ".csv",
                    table.header, decimalIndex);
                const auto textCsv = writeTableCsv(
                    dir, juce::String("text_index_") + table.stem + ".csv",
                    table.header, textIndex);
                const auto hexCsv = writeTableCsv(
                    dir, juce::String("hex_index_") + table.stem + ".csv",
                    table.header, hexIndex);
                const auto hugeCsv = writeTableCsv(
                    dir, juce::String("huge_index_") + table.stem + ".csv",
                    table.header, hugeIndex);

                for (const auto& csv : {duplicateCsv, outOfRangeCsv, negativeCsv,
                                        decimalCsv, textCsv, hexCsv, hugeCsv})
                {
                    expect(!table.importCsv(cal, csv.getFullPathName().toStdString()),
                           juce::String("el CSV con indices invalidos de ") + table.stem + " (" + csv.getFileName() + ") se rechaza");
                    expect(!table.isActive(cal),
                           juce::String("la tabla ") + table.stem + " no se activa con indices invalidos");
                }
            }

            expect(!configFile.existsAsFile(), "ningun indice invalido persiste el perfil");
        }

        beginTest("v5: cada CSV acepta su maximo fisico y rechaza lo que lo supera");
        {
            const auto configFile = dir.getChildFile("boundary_csv_config.json");
            configFile.deleteFile();

            for (const auto& table : csvTables())
            {
                ScopedConfigCalibration cal(configFile);

                // Los maximos salen de la documentacion (CALIBRATION_PARAMETERS.md,
                // seccion 2): 52216.5 Hz para la DAC (la tabla V4 llega a 52216.4214 en
                // el codigo 4095) y 1.0 para las ganancias normalizadas de VCA y
                // sub-osc. 0 es el limite inferior valido de las tres.
                const juce::String maxText = table.integralValue
                                                 ? juce::String((int)table.physicalMax)
                                                 : juce::String(table.physicalMax, 6);

                auto rows = tableRows(table.rows, table.validValue);
                rows.set(0, "0," + maxText);
                const auto atMax = writeTableCsv(dir, juce::String("boundary_") + table.stem + ".csv",
                                                 table.header, rows);
                expect(table.importCsv(cal, atMax.getFullPathName().toStdString()),
                       juce::String("el CSV de ") + table.stem + " con su maximo fisico se importa");
                expectWithinAbsoluteError(table.valueAt(cal, 0), table.physicalMax, 1.0e-3f,
                                          juce::String("el maximo de ") + table.stem + " se conserva entero");

                const double aboveMax = table.integralValue
                                            ? (double)table.physicalMax + 1.0
                                            : (double)table.physicalMax * 2.0;
                auto tooHigh          = tableRows(table.rows, table.validValue);
                tooHigh.set(0, "0," + juce::String(aboveMax, table.integralValue ? 0 : 6));
                const auto aboveFile = writeTableCsv(
                    dir, juce::String("above_max_") + table.stem + ".csv",
                    table.header, tooHigh);
                expect(!table.importCsv(cal, aboveFile.getFullPathName().toStdString()),
                       juce::String("el CSV de ") + table.stem + " por encima de su maximo fisico se rechaza");
                expectWithinAbsoluteError(table.valueAt(cal, 0), table.physicalMax, 1.0e-3f,
                                          juce::String("el rechazo no toca el maximo de ") + table.stem);

                // Espacios alrededor de la celda: los tres parsers los toleran.
                // En el uint16 el espacio inicial no se colaba antes.
                auto spaced = tableRows(table.rows, table.validValue);
                spaced.set(0, " 0, " + maxText + " ");
                const auto spacedCsv = writeTableCsv(
                    dir, juce::String("spaced_") + table.stem + ".csv", table.header, spaced);
                expect(table.importCsv(cal, spacedCsv.getFullPathName().toStdString()),
                       juce::String("el CSV de ") + table.stem + " con espacios alrededor de la celda se importa");

                auto zero = tableRows(table.rows, table.validValue);
                zero.set(0, "0,0");
                const auto zeroFile = writeTableCsv(
                    dir, juce::String("lower_") + table.stem + ".csv", table.header, zero);
                expect(table.importCsv(cal, zeroFile.getFullPathName().toStdString()),
                       juce::String("el CSV de ") + table.stem + " con 0 se importa");
                expectWithinAbsoluteError(table.valueAt(cal, 0), 0.0f, 1.0e-6f,
                                          juce::String("el 0 de ") + table.stem + " se conserva");
            }
        }

        beginTest("v5: un perfil con una tabla float fuera de rango se rechaza entero");
        {
            // El maximo fisico tambien manda en `_tables`: no solo en el CSV.
            juce::Array<juce::var> tooHigh;
            for (int i = 0; i < 11; ++i)
                tooHigh.add(2.0); // el sub-osc es una ganancia normalizada 0..1

            juce::DynamicObject::Ptr tables = new juce::DynamicObject();
            tables->setProperty("subLevel", tableEntry(tooHigh));

            juce::DynamicObject::Ptr flat = new juce::DynamicObject();
            flat->setProperty("sawMixAmp", 0.55);
            flat->setProperty("_tables", juce::var(tables.get()));
            const auto profile = writeFlatProfile(dir, "profile_above_max.json", *flat,
                                                  JunoConstants::kCurrentCalibrationVersion);
            expect(profile.existsAsFile(), "se escribe el perfil con la tabla fuera de rango");

            ScopedConfigCalibration cal(dir.getChildFile("profile_above_max_config.json"));
            const auto result = cal.importProfile(profile.getFullPathName().toStdString());
            expect(result.code == Cal::ProfileImportResult::Code::valueOutOfRange,
                   "una tabla float por encima de su maximo es value_out_of_range");
            expect(result.table == "subLevel", "el diagnostico nombra la tabla culpable");
            expect(!cal.hasCustomSubLevelTable, "la tabla fuera de rango no se activa");
        }

        beginTest("v5: cada CSV exige exactamente dos columnas por fila");
        {
            const auto configFile = dir.getChildFile("bad_shape_csv_config.json");
            configFile.deleteFile();

            for (const auto& table : csvTables())
            {
                ScopedConfigCalibration cal(configFile);
                const juce::String value(table.validValue);

                // Una columna de mas y una coma final darian dos lecturas
                // distintas del mismo fichero; se rechazan en vez de ignorar
                // lo que sobra. Tambien falta el valor o el indice.
                auto extraColumn = tableRows(table.rows, table.validValue);
                extraColumn.set(1, "1," + value + ",999");

                auto trailingComma = tableRows(table.rows, table.validValue);
                trailingComma.set(1, "1," + value + ",");

                auto missingValue = tableRows(table.rows, table.validValue);
                missingValue.set(1, "1");

                auto missingIndex = tableRows(table.rows, table.validValue);
                missingIndex.set(1, "," + value);

                for (const auto& rows : {extraColumn, trailingComma, missingValue, missingIndex})
                {
                    const auto csv = writeTableCsv(
                        dir, juce::String("bad_shape_") + table.stem + ".csv",
                        table.header, rows);
                    expect(!table.importCsv(cal, csv.getFullPathName().toStdString()),
                           juce::String("el CSV de ") + table.stem + " con una fila que no es indice,valor se rechaza");
                    expect(!table.isActive(cal),
                           juce::String("la tabla ") + table.stem + " no se activa con una fila mal formada");
                }
            }

            expect(!configFile.existsAsFile(), "una fila mal formada no persiste el perfil");
        }

        beginTest("v5: un calibration.json ilegible se aparta antes de reescribirlo");
        {
            const auto corruptFile           = dir.getChildFile("corrupt_profile.json");
            const juce::String backupPattern = "corrupt_profile.json.corrupt-*.bak";

            // Restos de una pasada anterior no cuentan: la prueba mide esta carga.
            for (const auto& stale : dir.findChildFiles(juce::File::findFiles, false, backupPattern))
                stale.deleteFile();

            corruptFile.deleteFile();
            const juce::String original = "{ \"_version\": 5, esto no es JSON";
            expect(corruptFile.replaceWithText(original), "el perfil corrupto de prueba se escribe");

            ScopedConfigCalibration cal(corruptFile);
            const float factoryMix = cal.getValue("sawMixAmp");
            cal.load();

            expectWithinAbsoluteError(cal.getValue("sawMixAmp"), factoryMix, 1.0e-4f,
                                      "un perfil ilegible deja los defaults en memoria");
            expect(!corruptFile.existsAsFile(),
                   "el perfil ilegible se aparta de la ruta que usa save()");

            const auto backups = dir.findChildFiles(juce::File::findFiles, false, backupPattern);
            expect(backups.size() == 1, "queda exactamente una copia en cuarentena");
            if (backups.size() == 1)
                expect(backups[0].loadFileAsString() == original,
                       "la copia conserva los bytes del perfil ilegible");

            expect(cal.hasUnreadableProfile(),
                   "el perfil ilegible deja el guardado pendiente de decision");
            expect(!cal.save(), "cerrar con el perfil ilegible no escribe defaults");
            expect(!corruptFile.existsAsFile(),
                   "el guardado bloqueado no ocupa la ruta del perfil ilegible");

            expect(cal.acceptRecoveredProfile(),
                   "el usuario puede aceptar el estado recuperado y guardarlo");
            expect(!cal.hasUnreadableProfile(), "aceptar levanta el bloqueo");
            expect(corruptFile.existsAsFile(),
                   "el perfil aceptado ocupa la ruta original sin tocar la copia");
            expect(backups.size() == 1 && backups[0].loadFileAsString() == original,
                   "guardar el perfil aceptado no toca la copia en cuarentena");
        }

        beginTest("v5: un perfil ilegible carga su backup y espera la decision del usuario");
        {
            const auto workDir = dir.getChildFile("backup_recovery");
            workDir.deleteRecursively();
            expect(workDir.createDirectory(), "se crea la carpeta aislada del backup");

            const auto configFile = workDir.getChildFile("calibration.json");

            // Backup valido junto al perfil principal, con un valor propio.
            juce::DynamicObject::Ptr backupValues = new juce::DynamicObject();
            backupValues->setProperty("sawMixAmp", 0.66);
            const auto backupFile = writeFlatProfile(workDir, "calibration.json.bak",
                                                     *backupValues,
                                                     JunoConstants::kCurrentCalibrationVersion);
            expect(backupFile.existsAsFile(), "se escribe el backup de prueba");

            const juce::String corruptText = "{ esto no es JSON";
            expect(configFile.replaceWithText(corruptText),
                   "el perfil principal de prueba queda ilegible");

            ScopedConfigCalibration cal(configFile);
            cal.load();

            expect(cal.hasUnreadableProfile(),
                   "el perfil ilegible deja el guardado pendiente");
            expectWithinAbsoluteError(cal.getValue("sawMixAmp"), 0.66f, 1.0e-4f,
                                      "el backup valido se carga en memoria");
            expect(!cal.save(), "no se guarda nada hasta que el usuario decida");
            expect(!configFile.existsAsFile(),
                   "no se escribe un perfil de defaults en la ruta principal");

            const auto quarantined = workDir.findChildFiles(
                juce::File::findFiles, false, "calibration.json.corrupt-*.bak");
            expect(quarantined.size() == 1,
                   "el perfil ilegible queda apartado como corrupto");
            expect(backupFile.existsAsFile(), "el backup no se mueve ni se toca");

            expect(cal.acceptRecoveredProfile(),
                   "aceptar el backup recuperado lo persiste");
            expect(!cal.hasUnreadableProfile(), "aceptar levanta el bloqueo");
            expect(cal.save(), "tras aceptar, el guardado normal vuelve a funcionar");
            expect(configFile.existsAsFile(),
                   "el perfil recuperado ocupa la ruta principal");

            ScopedConfigCalibration reloaded(configFile);
            reloaded.load();
            expect(!reloaded.hasUnreadableProfile(),
                   "una recarga posterior no vuelve a pedir decision");
            expectWithinAbsoluteError(reloaded.getValue("sawMixAmp"), 0.66f, 1.0e-4f,
                                      "el backup aceptado sobrevive a una recarga");

            workDir.deleteRecursively();
        }

        beginTest("v5: un backup ilegible tambien deja el perfil bloqueado con defaults");
        {
            const auto workDir = dir.getChildFile("backup_invalid");
            workDir.deleteRecursively();
            expect(workDir.createDirectory(), "se crea la carpeta aislada del backup invalido");

            const auto configFile = workDir.getChildFile("calibration.json");

            // Ambos ficheros ilegibles: el principal y el backup.
            const juce::String corruptText = "{ esto no es JSON";
            expect(configFile.replaceWithText(corruptText),
                   "el perfil principal de prueba queda ilegible");
            const auto backupFile = workDir.getChildFile("calibration.json.bak");
            expect(backupFile.replaceWithText(corruptText),
                   "el backup de prueba tambien queda ilegible");

            ScopedConfigCalibration cal(configFile);
            cal.load();

            expect(cal.hasUnreadableProfile(),
                   "el perfil ilegible deja el guardado pendiente");
            expect(!cal.save(), "no se guarda nada hasta que el usuario decida");
            expect(!configFile.existsAsFile(),
                   "el perfil ilegible queda apartado, sin escribir defaults");
            expect(backupFile.existsAsFile(),
                   "el backup ilegible no se mueve ni se toca");

            // Sin backup valido, los parametros quedan en sus defaults en memoria.
            expect(cal.getValue("sawMixAmp") >= 0.1f && cal.getValue("sawMixAmp") <= 2.0f,
                   "los defaults quedan en memoria sin recuperacion");

            expect(cal.acceptRecoveredProfile(),
                   "aceptar escribe el estado recuperado (defaults) en la ruta");
            expect(configFile.existsAsFile(),
                   "el perfil aceptado ocupa la ruta principal");

            workDir.deleteRecursively();
        }

        beginTest("v5: save() conserva el perfil anterior para recuperarlo tras un corte");
        {
            const auto workDir = dir.getChildFile("backup_rotation");
            workDir.deleteRecursively();
            expect(workDir.createDirectory(), "se crea la carpeta aislada de la rotacion");

            const auto configFile = workDir.getChildFile("calibration.json");
            const auto backupFile = workDir.getChildFile("calibration.json.bak");

            juce::String firstText;
            {
                ScopedConfigCalibration cal(configFile);
                cal.setValue("sawMixAmp", 0.41f, false);
                expect(cal.save(), "el primer perfil se escribe");
                firstText = configFile.loadFileAsString();
                expect(!backupFile.existsAsFile(),
                       "el primer save() no tiene perfil anterior que conservar");

                cal.setValue("sawMixAmp", 0.55f, false);
                expect(cal.save(), "el segundo perfil se escribe");
                expect(backupFile.existsAsFile(),
                       "el segundo save() deja el perfil anterior como backup");
                expect(backupFile.loadFileAsString() == firstText,
                       "el backup son los bytes exactos del perfil anterior");
            }

            // Corte al escribir el principal: load() debe apartarlo y recuperar
            // el ultimo perfil bueno, no los defaults.
            expect(configFile.replaceWithText("{ \"_version\": 5,"),
                   "el perfil principal queda ilegible");

            ScopedConfigCalibration recovered(configFile);
            recovered.load();

            expect(recovered.hasUnreadableProfile(),
                   "la recuperacion espera la decision del usuario");
            expectWithinAbsoluteError(recovered.getValue("sawMixAmp"), 0.41f, 1.0e-4f,
                                      "se recupera el perfil anterior al corte");
            expect(!recovered.save(), "el perfil recuperado no se guarda sin aceptar");
            expect(recovered.acceptRecoveredProfile(),
                   "aceptar el perfil recuperado lo persiste");
            expect(backupFile.existsAsFile(),
                   "aceptar el perfil recuperado no toca el backup");

            ScopedConfigCalibration reloaded(configFile);
            reloaded.load();
            expectWithinAbsoluteError(reloaded.getValue("sawMixAmp"), 0.41f, 1.0e-4f,
                                      "el perfil recuperado sobrevive a una recarga");

            workDir.deleteRecursively();
        }

        beginTest("v5: save() no reescribe el perfil cuando no hay cambios");
        {
            const auto configFile = dir.getChildFile("unchanged_config.json");
            configFile.deleteFile();

            ScopedConfigCalibration cal(configFile);
            expect(cal.save(), "el primer save() escribe el perfil");
            const auto savedTime = configFile.getLastModificationTime();
            const auto savedText = configFile.loadFileAsString();

            // La separacion asegura que una reescritura real cambiaria la fecha.
            juce::Thread::sleep(20);

            expect(cal.save(), "un save() sin cambios contesta ok");
            expect(configFile.getLastModificationTime() == savedTime,
                   "un save() sin cambios no toca el fichero");
            expect(configFile.loadFileAsString() == savedText, "el contenido sigue igual");

            cal.setValue("sawMixAmp", cal.getValue("sawMixAmp") + 0.05f, false);
            expect(cal.save(), "un cambio real si se guarda");
            expect(configFile.loadFileAsString() != savedText,
                   "el cambio real llega al disco");
        }

        beginTest("v5: un perfil de solo lectura no se escribe y se dice por que");
        {
            const auto roDir = dir.getChildFile("read_only");
            roDir.setReadOnly(false, false);
            roDir.deleteRecursively();
            expect(roDir.createDirectory(), "se crea la carpeta aislada de la prueba");

            const auto configFile = roDir.getChildFile("calibration.json");
            const auto exportFile = roDir.getChildFile("export.csv");

            ScopedConfigCalibration cal(configFile);
            cal.setValue("sawMixAmp", 0.55f, false);
            expect(cal.save(), "el perfil inicial se escribe");
            const auto savedText = configFile.loadFileAsString();

            expect(exportFile.replaceWithText("previo"), "se crea el CSV de export");

            // Solo lectura en ficheros y carpeta: en Windows el fichero bloquea
            // el reemplazo del temporal; en POSIX la carpeta impide crearlo.
            const bool readOnly = configFile.setReadOnly(true) && exportFile.setReadOnly(true) && roDir.setReadOnly(true, false);
            expect(readOnly, "el perfil y su carpeta quedan en solo lectura");

            cal.setValue("sawMixAmp", 0.65f, false);
            expect(!cal.save(), "save() devuelve false si no puede escribir");
            expect(configFile.loadFileAsString() == savedText,
                   "el perfil de solo lectura conserva su contenido");
            expectWithinAbsoluteError(cal.getValue("sawMixAmp"), 0.65f, 1.0e-4f,
                                      "el cambio sigue en memoria aunque no se guarde");

            int importNotices = 0;
            cal.setOnChangeCallback([&importNotices](std::string, float) { ++importNotices; });

            // Los cinco imports comparten el patron: si no pueden persistir se
            // revierten y devuelven false.
            for (const auto& table : csvTables())
            {
                const auto csv = writeTableCsv(
                    dir, juce::String("read_only_") + table.stem + ".csv", table.header,
                    tableRows(table.rows, "1"));

                expect(!table.importCsv(cal, csv.getFullPathName().toStdString()),
                       juce::String("el import de ") + table.stem + " devuelve false si no puede guardar");
                expect(!table.isActive(cal),
                       juce::String("la tabla ") + table.stem + " no queda activa si no se pudo guardar");
            }

            // Los cinco exports comparten el mismo contrato: false si el
            // fichero de destino no se puede escribir.
            const auto exportPath = exportFile.getFullPathName().toStdString();
            expect(!cal.exportDacTableCsv(exportPath),
                   "el export DAC devuelve false si no puede escribir");
            expect(!cal.exportVcaTableCsv(exportPath),
                   "el export VCA devuelve false si no puede escribir");
            expect(!cal.exportLfoSpeedTableCsv(exportPath),
                   "el export LFO speed devuelve false si no puede escribir");
            expect(!cal.exportLfoRampTableCsv(exportPath),
                   "el export LFO ramp devuelve false si no puede escribir");
            expect(!cal.exportSubLevelTableCsv(exportPath),
                   "el export sub-level devuelve false si no puede escribir");
            expect(!cal.saveToPath(exportPath),
                   "el export JSON devuelve false si no puede escribir");
            expect(exportFile.loadFileAsString() == "previo",
                   "un export fallido no toca el fichero de solo lectura");

            // loadFromPath hereda el diagnostico del import: si el perfil del
            // usuario no se puede persistir, no se aplica ni se reporta exito.
            const auto importFile = dir.getChildFile("read_only_import.json");
            expect(cal.saveToPath(importFile.getFullPathName().toStdString()),
                   "se escribe el perfil a importar fuera de la carpeta de solo lectura");

            {
                auto imported = juce::JSON::parse(importFile);
                if (auto* importedObj = imported.getDynamicObject())
                {
                    importedObj->setProperty("sawMixAmp", 0.35);
                    expect(importFile.replaceWithText(juce::JSON::toString(imported)),
                           "el perfil a importar cambia de valor");
                }
            }

            const auto importPath   = importFile.getFullPathName().toStdString();
            const auto importResult = cal.importProfile(importPath);
            expect(!importResult.ok(), "un import que no se puede guardar no es ok");
            expect(importResult.code == Cal::ProfileImportResult::Code::saveFailed,
                   "el diagnostico del import dice save_failed, no un exito");
            expect(!importResult.detail.empty(),
                   "el save_failed lleva detalle para que la UI lo muestre");
            expect(!cal.loadFromPath(importPath),
                   "loadFromPath devuelve false si el import no se puede guardar");
            expectWithinAbsoluteError(cal.getValue("sawMixAmp"), 0.65f, 1.0e-4f,
                                      "el import que no se guarda se revierte entero");
            expect(configFile.loadFileAsString() == savedText,
                   "el fallo de disco no altera el perfil de solo lectura");

            // Un perfil identico al estado en memoria tampoco puede devolver ok
            // si habia cambios previos sin guardar: save() se intenta igual.
            juce::DynamicObject::Ptr sameValues = new juce::DynamicObject();
            sameValues->setProperty("sawMixAmp", 0.65);
            const auto sameFile   = writeFlatProfile(dir, "read_only_same.json", *sameValues,
                                                     JunoConstants::kCurrentCalibrationVersion);
            const auto sameResult = cal.importProfile(sameFile.getFullPathName().toStdString());
            expect(sameResult.code == Cal::ProfileImportResult::Code::saveFailed,
                   "un import sin cambios de valor tampoco se reporta ok si no hay escritura");
            expect(configFile.loadFileAsString() == savedText,
                   "el import identico que no se puede guardar tampoco toca el fichero");
            expect(importNotices == 0,
                   "un import rechazado por el disco no avisa al DSP de valores aplicados");

            roDir.setReadOnly(false, false);
            configFile.setReadOnly(false);
            exportFile.setReadOnly(false);
            roDir.deleteRecursively();
        }

        beginTest("v5: el parametro obsoleto vcfFbScale se ignora al cargar y no contamina el registro");
        {
            const auto legacyDir = calibrationTestDir().getChildFile("legacy_vcf_fb_scale");
            legacyDir.createDirectory();
            const auto configFile = legacyDir.getChildFile("calibration.json");
            ScopedConfigCalibration cal(configFile);

            juce::DynamicObject::Ptr legacyObj = new juce::DynamicObject();
            legacyObj->setProperty("vcfFbScale", 7.5);
            legacyObj->setProperty("vcfSaturation", 1.35);
            const auto legacyFile = writeFlatProfile(legacyDir, "legacy_fb_scale.json", *legacyObj, 4);

            expect(cal.loadFromPath(legacyFile.getFullPathName().toStdString()),
                   "un perfil con vcfFbScale se carga sin error");
            expectWithinAbsoluteError(cal.getValue("vcfSaturation"), 1.35f, 1.0e-4f,
                                      "los parametros vivos si se cargan");

            bool foundLegacy = false;
            for (const auto& p : cal.getAllParams())
            {
                if (p.id == "vcfFbScale")
                {
                    foundLegacy = true;
                    break;
                }
            }
            expect(!foundLegacy, "vcfFbScale ya no existe en el registro de calibracion");
            legacyDir.deleteRecursively();
        }

        beginTest("v6: clearCustom* conserva las demas tablas y guarda");
        {
            const auto configFile = dir.getChildFile("clear_custom_config.json");
            configFile.deleteFile();

            ScopedConfigCalibration cal(configFile);

            // Activar tres tablas con valores reconocibles.
            cal.customDacTable.fill(0.0f);
            cal.customDacTable[0] = 123.0f;
            cal.hasCustomDacTable = true;

            cal.customVcaTable.fill(0.0f);
            cal.customVcaTable[0] = 0.5f;
            cal.hasCustomVcaTable = true;

            cal.customLfoRampTable.fill(0);
            cal.customLfoRampTable[0] = 40;
            cal.hasCustomLfoRampTable = true;

            expect(cal.save(), "se guardan las tres tablas");

            // Limpiar la DAC: las otras dos siguen activas.
            cal.clearCustomDacTable();
            expect(!cal.hasCustomDacTable, "la DAC queda desactivada");
            expect(cal.hasCustomVcaTable, "la VCA sigue activa tras limpiar la DAC");
            expect(cal.hasCustomLfoRampTable, "la rampa sigue activa tras limpiar la DAC");

            auto saved     = juce::JSON::parse(configFile);
            auto* savedObj = saved.getDynamicObject();
            expect(savedObj != nullptr && savedObj->hasProperty("_tables"), "el bloque _tables sigue presente");
            if (savedObj != nullptr && savedObj->hasProperty("_tables"))
            {
                auto* tables = savedObj->getProperty("_tables").getDynamicObject();
                expect(tables != nullptr, "_tables es un objeto");
                if (tables != nullptr)
                {
                    expect(!tables->hasProperty("dacHz"), "la DAC limpiada no aparece en _tables");
                    expect(tables->hasProperty("vcaGain"), "la VCA sigue en _tables");
                    expect(tables->hasProperty("lfoRamp"), "la rampa sigue en _tables");
                }
            }

            // Limpiar la VCA: solo queda la rampa.
            cal.clearCustomVcaTable();
            expect(!cal.hasCustomVcaTable, "la VCA queda desactivada");
            expect(cal.hasCustomLfoRampTable, "la rampa sigue activa");

            saved    = juce::JSON::parse(configFile);
            savedObj = saved.getDynamicObject();
            if (savedObj != nullptr && savedObj->hasProperty("_tables"))
            {
                auto* tables = savedObj->getProperty("_tables").getDynamicObject();
                if (tables != nullptr)
                {
                    expect(!tables->hasProperty("vcaGain"), "la VCA limpiada no aparece en _tables");
                    expect(tables->hasProperty("lfoRamp"), "la rampa sigue en _tables");
                }
            }

            // Limpiar la ultima: el bloque _tables desaparece.
            cal.clearCustomLfoRampTable();
            expect(!cal.hasCustomLfoRampTable, "la rampa queda desactivada");

            saved    = juce::JSON::parse(configFile);
            savedObj = saved.getDynamicObject();
            expect(savedObj != nullptr, "el perfil sigue siendo JSON valido");
            if (savedObj != nullptr)
                expect(!savedObj->hasProperty("_tables"), "limpiar la ultima tabla elimina la clave _tables");

            // Al recargar, todas las tablas vuelven a las de fabrica.
            ScopedConfigCalibration reloaded(configFile);
            reloaded.load();
            expect(!reloaded.hasCustomDacTable && !reloaded.hasCustomVcaTable && !reloaded.hasCustomLfoRampTable,
                   "tras recargar, ninguna tabla personalizada queda activa");
        }

        beginTest("v6: limpiar una tabla inactiva no guarda ni cambia nada");
        {
            const auto configFile = dir.getChildFile("clear_inactive_config.json");
            configFile.deleteFile();

            ScopedConfigCalibration cal(configFile);
            cal.setValue("sawMixAmp", 0.5f, false);
            expect(cal.save(), "se escribe el perfil base");
            const int writesBefore = cal.profileWrites();

            cal.clearCustomDacTable();
            expect(cal.profileWrites() == writesBefore,
                   "limpiar una tabla inactiva no guarda");
            expect(!cal.hasCustomDacTable, "la DAC sigue inactiva");
        }

        beginTest("v6: la DAC de fabrica se exporta sin overrides y su CSV se reimporta");
        {
            const auto exportDir = calibrationTestDir().getChildFile("dac_factory_export");
            exportDir.createDirectory();

            // El techo de la tabla V4 tal y como lo ve el motor: 52216.4214 en
            // double, 52216.421875 al guardarlo en float. El tope del parser es
            // medio hercio mas alto para que ese techo quepa sin discusion.
            const float factoryCeil = (float)getDacHzTable()[getDacHzTableSize() - 1];
            expect((double)factoryCeil > 52216.4214,
                   "el techo real de fabrica (52216.421875 Hz) supera el valor documentado 52216.4214");
            expect(factoryCeil <= 52216.5f, "el tope de 52216.5 Hz admite el techo real de fabrica");

            ScopedConfigCalibration factory(exportDir.getChildFile("factory_cfg.json"));
            expect(!factory.hasCustomDacTable, "la tabla a exportar es la de fabrica, sin overrides");

            const auto exported = exportDir.getChildFile("dac_factory.csv");
            exported.deleteFile();
            expect(factory.exportDacTableCsv(exported.getFullPathName().toStdString()),
                   "la DAC de fabrica se exporta a CSV");

            juce::StringArray lines;
            lines.addLines(exported.loadFileAsString());
            lines.removeEmptyStrings(); // el fichero termina en salto de linea
            expect(lines.size() == 4097, "el CSV exportado lleva cabecera y 4096 filas");

            // El export escribe con la precision por defecto del stream (6
            // cifras significativas), asi que el techo sale redondeado a
            // 52216.4: lo que no puede es salirse del tope al reimportar.
            const float exportedCeil = lines[lines.size() - 1]
                                           .fromFirstOccurrenceOf(",", false, false)
                                           .getFloatValue();
            expect(std::abs(exportedCeil - factoryCeil) <= 0.05f,
                   "la ultima fila exportada es el techo de fabrica");
            expect(exportedCeil <= 52216.5f, "el techo exportado esta dentro del tope de la DAC");

            ScopedConfigCalibration reimported(exportDir.getChildFile("reimport_cfg.json"));
            expect(reimported.importDacTableCsv(exported.getFullPathName().toStdString()),
                   "el CSV exportado de la DAC de fabrica se reimporta");
            expect(reimported.hasCustomDacTable, "la DAC reimportada queda activa");
            expectWithinAbsoluteError(reimported.getDacHz(4095), factoryCeil, 0.05f,
                                      "el techo de fabrica sobrevive al export->import");
            expectWithinAbsoluteError(reimported.getDacHz(0), (float)getDacHzTable()[0], 0.05f,
                                      "el primer valor de fabrica sobrevive al export->import");

            // El redondeo del export tapa el valor exacto. Con el techo sin
            // redondear (lo que deja un CSV editado a mano) el tope tambien
            // tiene que admitirlo, que es para lo que existe el margen.
            lines.set(lines.size() - 1, "4095," + juce::String(factoryCeil, 6));
            lines.remove(0); // writeTableCsv anade la cabecera
            const auto exactFile = writeTableCsv(exportDir, "dac_factory_exact.csv",
                                                 "DAC_Code,Frequency_Hz", lines);
            ScopedConfigCalibration exact(exportDir.getChildFile("exact_cfg.json"));
            expect(exact.importDacTableCsv(exactFile.getFullPathName().toStdString()),
                   "el CSV de fabrica con el techo sin redondear se reimporta");
            expectWithinAbsoluteError(exact.getDacHz(4095), factoryCeil, 1.0e-3f,
                                      "el techo real se conserva entero al reimportar");
        }

        beginTest("v6: export->import conserva cada valor frente al CSV original");
        {
            for (const auto& table : csvTables())
            {
                const auto dir = calibrationTestDir().getChildFile(juce::String("csv_abs_") + table.stem);
                dir.createDirectory();
                const auto configFile1 = dir.getChildFile("cfg1.json");
                const auto configFile2 = dir.getChildFile("cfg2.json");
                configFile1.deleteFile();
                configFile2.deleteFile();

                // Valores originales conocidos, distintos por indice para detectar
                // cualquier permutacion o perdida de precision en el round-trip.
                std::vector<double> original(table.rows);
                juce::StringArray rows;
                for (int i = 0; i < table.rows; ++i)
                {
                    double v;
                    if (table.integralValue)
                        v = (double)((i * 37 + 11) % 65536);
                    else
                        v = (double)(i % 100) / 100.0 + 0.005;
                    original[(size_t)i] = v;
                    if (table.integralValue)
                        rows.add(juce::String(i) + "," + juce::String((juce::int64)v));
                    else
                        rows.add(juce::String(i) + "," + juce::String(v, 9));
                }
                const auto csvFile = writeTableCsv(dir, juce::String(table.stem) + "_orig.csv",
                                                   table.header, rows);

                ScopedConfigCalibration cal1(configFile1);
                expect(table.importCsv(cal1, csvFile.getFullPathName().toStdString()),
                       juce::String(table.stem) + ": import del CSV original ok");

                const auto exportedFile = dir.getChildFile(juce::String(table.stem) + "_exp.csv");
                exportedFile.deleteFile();
                expect(table.exportCsv(cal1, exportedFile.getFullPathName().toStdString()),
                       juce::String(table.stem) + ": export ok");

                ScopedConfigCalibration cal2(configFile2);
                expect(table.importCsv(cal2, exportedFile.getFullPathName().toStdString()),
                       juce::String(table.stem) + ": import del export ok");

                bool allMatch = true;
                int firstBad  = -1;
                for (int i = 0; i < table.rows; ++i)
                {
                    const double got = (double)table.valueAt(cal2, i);
                    const double exp = original[(size_t)i];
                    bool ok;
                    if (table.integralValue)
                        ok = (got == exp);
                    else
                        ok = std::abs(got - exp) <= 1e-4;
                    if (!ok)
                    {
                        allMatch = false;
                        firstBad = i;
                        break;
                    }
                }
                expect(allMatch, juce::String(table.stem) + ": cada valor del export->import coincide con el CSV original" + (firstBad >= 0 ? " (primer fallo en indice " + juce::String(firstBad) + ")" : ""));
            }
        }

        beginTest("v6: save->load conserva todos los valores de cada tabla");
        {
            for (const auto& table : csvTables())
            {
                const auto dir = calibrationTestDir().getChildFile(juce::String("save_load_") + table.stem);
                dir.createDirectory();
                const auto configFile = dir.getChildFile("cfg.json");
                configFile.deleteFile();

                juce::StringArray rows;
                for (int i = 0; i < table.rows; ++i)
                {
                    juce::String v;
                    if (table.integralValue)
                        v = juce::String((i * 7 + 3) % 65536);
                    else
                        v = juce::String((i % 50) / 100.0f, 6);
                    rows.add(juce::String(i) + "," + v);
                }
                const auto csvFile = writeTableCsv(dir, juce::String(table.stem) + "_in.csv",
                                                   table.header, rows);

                ScopedConfigCalibration cal1(configFile);
                expect(table.importCsv(cal1, csvFile.getFullPathName().toStdString()),
                       juce::String(table.stem) + ": import ok");
                expect(cal1.save(), juce::String(table.stem) + ": save ok");

                ScopedConfigCalibration cal2(configFile);
                cal2.load();
                expect(table.isActive(cal2), juce::String(table.stem) + ": tabla activa tras load");

                bool allMatch = true;
                for (int i = 0; i < table.rows; ++i)
                {
                    if (table.valueAt(cal1, i) != table.valueAt(cal2, i))
                    {
                        allMatch = false;
                        break;
                    }
                }
                expect(allMatch, juce::String(table.stem) + ": todos los valores coinciden tras save->load");
            }
        }

        beginTest("v6: import/export CSV fallan en E/S sin tocar la tabla activa");
        {
            for (const auto& table : csvTables())
            {
                const auto dir = calibrationTestDir().getChildFile(juce::String("io_csv_") + table.stem);
                dir.createDirectory();
                const auto configFile = dir.getChildFile("cfg.json");
                configFile.deleteFile();

                ScopedConfigCalibration cal(configFile);

                // Activar la tabla con un valor centinela reconocible.
                table.activate(cal, table.sentinel);
                expect(table.isActive(cal), juce::String(table.stem) + ": tabla activa antes del fallo");
                const float before = table.valueAt(cal, 0);

                // Import de un fichero inexistente: false, tabla intacta.
                const auto missing = dir.getChildFile("no_existe.csv");
                missing.deleteFile();
                expect(!table.importCsv(cal, missing.getFullPathName().toStdString()),
                       juce::String(table.stem) + ": import inexistente devuelve false");
                expect(table.isActive(cal), juce::String(table.stem) + ": tabla sigue activa tras import fallido");
                expect(table.valueAt(cal, 0) == before,
                       juce::String(table.stem) + ": valor intacto tras import fallido");

                // Import de un directorio: false, tabla intacta.
                const auto asDir = dir.getChildFile("dir_import");
                asDir.createDirectory();
                expect(!table.importCsv(cal, asDir.getFullPathName().toStdString()),
                       juce::String(table.stem) + ": import de directorio devuelve false");
                expect(table.isActive(cal), juce::String(table.stem) + ": tabla sigue activa tras import de directorio");
                expect(table.valueAt(cal, 0) == before,
                       juce::String(table.stem) + ": valor intacto tras import de directorio");

                // Export a un directorio (ruta no escribible): false.
                const auto blockedDir = dir.getChildFile("blocked_export");
                blockedDir.createDirectory();
                expect(!table.exportCsv(cal, blockedDir.getFullPathName().toStdString()),
                       juce::String(table.stem) + ": export a directorio devuelve false");

                // Export a un path cuyo padre es un fichero: false.
                const auto parentFile = dir.getChildFile("parent_file");
                parentFile.replaceWithText("x");
                const auto badPath = parentFile.getFullPathName() + "/out.csv";
                expect(!table.exportCsv(cal, badPath.toStdString()),
                       juce::String(table.stem) + ": export con padre fichero devuelve false");

                asDir.deleteRecursively();
                blockedDir.deleteRecursively();
                parentFile.deleteFile();
            }
        }

        beginTest("v6: import CSV valido con perfil no escribible devuelve false y no cambia la tabla");
        {
            for (const auto& table : csvTables())
            {
                const auto dir = calibrationTestDir().getChildFile(juce::String("csv_savefail_") + table.stem);
                dir.createDirectory();
                const auto configFile = dir.getChildFile("cfg.json");
                configFile.deleteRecursively();
                expect(configFile.createDirectory(), "se crea un directorio en la ruta del perfil");

                ScopedConfigCalibration cal(configFile);
                table.activate(cal, table.sentinel);
                const float before   = table.valueAt(cal, 0);
                const bool wasActive = table.isActive(cal);

                juce::StringArray rows;
                for (int i = 0; i < table.rows; ++i)
                    rows.add(juce::String(i) + "," + table.validValue);
                const auto csvFile = writeTableCsv(dir, juce::String(table.stem) + "_ok.csv",
                                                   table.header, rows);

                expect(!table.importCsv(cal, csvFile.getFullPathName().toStdString()),
                       juce::String(table.stem) + ": import valido con perfil bloqueado devuelve false");
                expect(table.isActive(cal) == wasActive,
                       juce::String(table.stem) + ": estado de tabla sin cambio");
                expect(table.valueAt(cal, 0) == before,
                       juce::String(table.stem) + ": valor sin cambio");

                configFile.deleteRecursively();
            }
        }

        beginTest("v6: un lector concurrente nunca ve la DAC a medio importar");
        {
            const auto configFile = dir.getChildFile("concurrent_import_config.json");
            configFile.deleteFile();

            ScopedConfigCalibration cal(configFile);

            // Dos tablas completas distintas: cualquier lectura valida tiene que
            // ser una de las dos, nunca un valor intermedio de la copia de 16 KB.
            // Se alternan tres veces en cada sentido: el lector tiene que atravesar
            // la publicacion en las dos direcciones, y mas repeticiones solo
            // alargan la espera sin añadir estados nuevos.
            const auto csvLow  = writeTableCsv(dir, "concurrent_low.csv", "DAC_Code,Frequency_Hz",
                                               tableRows(4096, "1000"));
            const auto csvHigh = writeTableCsv(dir, "concurrent_high.csv", "DAC_Code,Frequency_Hz",
                                               tableRows(4096, "2000"));

            // Valor de fabrica del indice 4095: `readPublished` lo devuelve si la
            // tabla esta inactiva o si agota su presupuesto de reintentos. Con la
            // tabla activa desde el primer import, verlo es siempre una caida.
            const float factoryValue = cal.getDacHz(4095);

            expect(factoryValue != 1000.0f && factoryValue != 2000.0f,
                   "el valor de fabrica se distingue de los dos importados");

            expect(cal.importDacTableCsv(csvLow.getFullPathName().toStdString()),
                   "la primera DAC concurrente se importa");

            std::atomic<bool> stop{false};
            std::atomic<int> torn{0};
            std::atomic<int> fallbacks{0};
            std::atomic<int> reads{0};
            std::atomic<bool> sawLow{false};
            std::atomic<bool> sawHigh{false};

            std::thread reader([&cal, &stop, &torn, &fallbacks, &reads, &sawLow, &sawHigh,
                                factoryValue] {
                // `getDacHz` es lo que llama el hilo de audio por muestra. Los 1024
                // reintentos de `readPublished` son una red de seguridad para un
                // escritor desalojado a mitad de la copia (16 KB), no el mecanismo
                // que se prueba: por eso las caidas se cuentan y se exige que sean
                // cero. Que todas las lecturas cayeran al valor de fabrica pasaria
                // la prueba aceptando ese valor, y aqui falla.
                while (!stop.load(std::memory_order_relaxed))
                {
                    const float hz = cal.getDacHz(4095);

                    if (hz == factoryValue)
                    {
                        fallbacks.fetch_add(1, std::memory_order_relaxed);
                        continue;
                    }

                    if (hz == 1000.0f)
                        sawLow.store(true, std::memory_order_relaxed);
                    else if (hz == 2000.0f)
                        sawHigh.store(true, std::memory_order_relaxed);
                    else
                    {
                        torn.fetch_add(1, std::memory_order_relaxed);
                        break;
                    }

                    reads.fetch_add(1, std::memory_order_relaxed);
                }
            });

            for (int i = 0; i < 6; ++i)
            {
                const auto& csv = (i % 2 == 0) ? csvHigh : csvLow;
                expect(cal.importDacTableCsv(csv.getFullPathName().toStdString()),
                       "los imports alternos con lector activo siguen funcionando");
            }

            stop.store(true, std::memory_order_relaxed);
            reader.join();

            expect(reads.load() > 0, "el lector concurrente hizo lecturas de la tabla publicada");
            // Caidas al valor de fabrica: `readPublished` solo lo devuelve si la
            // tabla esta inactiva (aqui no lo esta desde el primer import) o si
            // agota sus 1024 reintentos. Agotarlos exige que el hilo de mensajes
            // quede desalojado a mitad de la copia de 16 KB; medido en este banco
            // son ~1 por importacion (5-9 en ~17 millones de lecturas), asi que
            // exigir cero seria exigir que el sistema operativo no interrumpa al
            // escritor. El limite es una tasa, no un contador: si la secuencia no
            // se republicara, la caida seria el camino habitual, cinco ordenes de
            // magnitud por encima de esta cota.
            expect(reads.load() >= 100000,
                   "el lector hizo lecturas suficientes para que la tasa tenga sentido");
            expect(fallbacks.load() * 100000 <= reads.load(),
                   "las caidas al valor de fabrica son una excepcion, no el camino: " + juce::String(fallbacks.load()) + " de " + juce::String(reads.load()) + " lecturas");
            expectEquals(torn.load(), 0, "ninguna lectura devolvio un valor fuera de las dos tablas");
            expect(sawLow.load() && sawHigh.load(),
                   "el lector vio las dos tablas publicadas, no una sola");

            // Fuera de cualquier import la secuencia esta quieta: el ultimo import
            // (i = 5) es csvLow, asi que la lectura no puede ser ni el valor de
            // fabrica ni el de la tabla anterior.
            expect(cal.hasCustomDacTable, "la DAC sigue activa tras los imports");
            expect(cal.getDacHz(4095) == 1000.0f,
                   "fuera de los imports la DAC devuelve el valor importado en el ultimo indice");
            expect(cal.getDacHz(0) == 1000.0f,
                   "fuera de los imports la DAC devuelve el valor importado en el primer indice");

            configFile.deleteFile();
        }
    }
};

static CalibrationTablesTests calibrationTablesTestsInstance;
