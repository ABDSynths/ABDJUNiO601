#include "CalibrationSettings.h"
#include "../Synth/DacHzTable.h"
#include "../Synth/J106VCATable.h"
#include "CalibrationMigration.h"
#include "JunoConstants.h"
#include "PwmModelRules.h"
#include "LfoTables.h"
#include <JuceHeader.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <limits>
#include <sstream>
#include <vector>

namespace
{
/** Version del formato que declara un perfil. Sin `_version` es anterior al
    versionado (v1). */
int profileVersionOf(const juce::DynamicObject& obj)
{
    return obj.hasProperty("_version") ? (int) obj.getProperty("_version") : 1;
}

/** v5: las tablas personalizadas (DAC, VCA, LFO y sub-osc) vivian solo en
    memoria y se perdian al reiniciar. Ahora se guardan en el mismo
    calibration.json bajo `_tables`, una entrada por tabla con la forma
    `{ "enabled": true, "values": [...] }`. Es un bloque aditivo: un perfil sin
    overrides no escribe la clave y los ficheros v1-v4 siguen cargando igual. */
constexpr char kTablesKey[] = "_tables";

/** Maximos fisicos de las tablas float, segun CALIBRATION_PARAMETERS.md (seccion 2):
    - DAC: mapa codigo->Hz del VCF. La tabla V4 de fabrica llega a 52216.4214 Hz
      en el codigo 4095 (documentado como 52 216 Hz); se admite medio hercio
      mas para que el export redondeado de la propia tabla se pueda reimportar.
    - VCA y sub-osc: ganancias normalizadas 0..1 (`kVCATableHW` normaliza
      gain(1.0)=1.0 y `kDefaultSubLevelTbl` termina en 1.0). Para subir de ahi
      estan `vcaMasterGain` y `subMixAmp`, no la tabla. */
constexpr double kDacMaxHz    = 52216.5;
constexpr double kVcaMaxGain  = 1.0;
constexpr double kSubLevelMax = 1.0;

/** Entero maximo de las tablas uint16 (LFO speed y LFO ramp). */
constexpr double kUint16Max = 65535.0;

/** Escribe las tablas activas en `tables`. Si la entrada ya existe se
    actualiza en su sitio y se conservan sus campos desconocidos (un fichero
    de una version futura puede llevar mas cosas); solo se pisan `enabled` y
    `values`, que son lo unico que esta version sabe interpretar. */
void writeActiveCustomTables(const CalibrationSettings& settings, juce::DynamicObject& tables)
{
    const auto writeTable = [&tables](const char* key, const auto& values)
    {
        juce::DynamicObject::Ptr entry;
        if (auto* existing = tables.getProperty(key).getDynamicObject())
            entry = existing;
        else
            entry = new juce::DynamicObject();

        juce::Array<juce::var> serialized;
        serialized.ensureStorageAllocated((int) values.size());
        for (const auto value : values)
            serialized.add(juce::var(static_cast<double>(value)));

        entry->setProperty("enabled", true);
        entry->setProperty("values", juce::var(serialized));
        tables.setProperty(key, juce::var(entry.get()));
    };

    if (settings.hasCustomDacTable)
        writeTable("dacHz", settings.customDacTable);
    if (settings.hasCustomVcaTable)
        writeTable("vcaGain", settings.customVcaTable);
    if (settings.hasCustomLfoSpeedTable)
        writeTable("lfoSpeed", settings.customLfoSpeedTable);
    if (settings.hasCustomLfoRampTable)
        writeTable("lfoRamp", settings.customLfoRampTable);
    if (settings.hasCustomSubLevelTable)
        writeTable("subLevel", settings.customSubLevelTable);
}

/** Valores de `_tables` ya validados, sin tocar aun el estado: la importacion
    de un perfil es todo o nada y no puede dejar media tabla aplicada mientras
    descubre que otra entrada esta rota. `present` distingue "el perfil no
    menciona la tabla" (se conserva la activa) de "la menciona" (manda el
    fichero, aunque sea para desactivarla). */
struct StagedCustomTables
{
    std::array<float, 4096> dac {};
    std::array<float, 256> vca {};
    std::array<uint16_t, 128> lfoSpeed {};
    std::array<uint16_t, 8> lfoRamp {};
    std::array<float, 11> subLevel {};

    bool dacPresent = false, dacEnabled = false;
    bool vcaPresent = false, vcaEnabled = false;
    bool lfoSpeedPresent = false, lfoSpeedEnabled = false;
    bool lfoRampPresent = false, lfoRampEnabled = false;
    bool subLevelPresent = false, subLevelEnabled = false;
};

Cal::ProfileImportResult tableFailure(Cal::ProfileImportResult::Code code, const char* key,
                                      int index, const std::string& detail)
{
    Cal::ProfileImportResult result;
    result.code   = code;
    result.table  = key != nullptr ? key : "";
    result.index  = index;
    result.detail = detail;
    return result;
}

/** Lee y valida una entrada de `_tables` sin aplicarla. Una tabla ausente no es
    un error (el import no la toca); una entrada presente tiene que ser un
    objeto con `values` del tamano exacto y numeros finitos dentro del rango
    fisico de la tabla: enteros 0..65535 en las uint16 y 0..`maxValue` en las
    float. */
template <typename T, size_t N>
Cal::ProfileImportResult readCustomTable(const juce::DynamicObject* tables, const char* key,
                                         bool integral, double maxValue,
                                         std::array<T, N>& parsed,
                                         bool& present, bool& enabled)
{
    present = false;
    enabled = false;

    if (tables == nullptr || ! tables->hasProperty(key))
        return {};

    present = true;

    auto* tableObj = tables->getProperty(key).getDynamicObject();
    if (tableObj == nullptr)
        return tableFailure(Cal::ProfileImportResult::Code::invalidTable, key, -1,
                            "la entrada no es un objeto");

    if (tableObj->hasProperty("enabled"))
    {
        const auto& flag = tableObj->getProperty("enabled");
        if (! flag.isBool())
            return tableFailure(Cal::ProfileImportResult::Code::invalidTable, key, -1,
                                "\"enabled\" no es booleano");

        if (! static_cast<bool>(flag))
            return {}; // desactivada a proposito: es una orden valida
    }

    auto* values = tableObj->getProperty("values").getArray();
    if (values == nullptr)
        return tableFailure(Cal::ProfileImportResult::Code::invalidTable, key, -1,
                            "falta el array \"values\"");

    if (values->size() != (int) N)
        return tableFailure(Cal::ProfileImportResult::Code::invalidTable, key, -1,
                            "se esperaban " + std::to_string((int) N) + " valores y hay "
                                + std::to_string(values->size()));

    // Primero se valida entero y solo despues se escribe en `parsed`: una
    // tabla rota a mitad no deja media tabla aplicada. Sin copia temporal en
    // la pila (4096 floats son 16 KB que no caben en cualquier contexto).
    for (int i = 0; i < (int) N; ++i)
    {
        const auto& value = (*values)[i];
        if (! value.isInt() && ! value.isInt64() && ! value.isDouble())
            return tableFailure(Cal::ProfileImportResult::Code::invalidTable, key, i,
                                "el valor no es numerico");

        const double number = static_cast<double>(value);
        if (! std::isfinite(number))
            return tableFailure(Cal::ProfileImportResult::Code::valueOutOfRange, key, i,
                                "el valor no es finito");

        if (integral)
        {
            if (number != std::floor(number) || number < 0.0 || number > maxValue)
                return tableFailure(Cal::ProfileImportResult::Code::valueOutOfRange, key, i,
                                    "no es un entero entre 0 y "
                                        + std::to_string((int) maxValue));
        }
        else
        {
            if (number < 0.0)
                return tableFailure(Cal::ProfileImportResult::Code::valueOutOfRange, key, i,
                                    "el valor es negativo");

            if (number > maxValue)
                return tableFailure(Cal::ProfileImportResult::Code::valueOutOfRange, key, i,
                                    "supera el maximo fisico de la tabla");
        }
    }

    for (int i = 0; i < (int) N; ++i)
        parsed[(size_t) i] = static_cast<T>(static_cast<double>((*values)[i]));

    enabled = true;
    return {};
}

/** Valida las cinco tablas. Devuelve el primer fallo pero sigue leyendo el
    resto: `load()` aprovecha las entradas validas y descarta solo la rota,
    mientras que `importProfile()` usa el fallo para rechazar el perfil entero
    sin aplicar lo ya leido. */
Cal::ProfileImportResult readCustomTables(const juce::DynamicObject* tables, StagedCustomTables& staged)
{
    Cal::ProfileImportResult firstError;

    const auto check = [&firstError](const Cal::ProfileImportResult& result)
    {
        if (! result.ok() && firstError.ok())
            firstError = result;
    };

    check(readCustomTable(tables, "dacHz", false, kDacMaxHz, staged.dac,
                          staged.dacPresent, staged.dacEnabled));
    check(readCustomTable(tables, "vcaGain", false, kVcaMaxGain, staged.vca,
                          staged.vcaPresent, staged.vcaEnabled));
    check(readCustomTable(tables, "lfoSpeed", true, kUint16Max, staged.lfoSpeed,
                          staged.lfoSpeedPresent, staged.lfoSpeedEnabled));
    check(readCustomTable(tables, "lfoRamp", true, kUint16Max, staged.lfoRamp,
                          staged.lfoRampPresent, staged.lfoRampEnabled));
    check(readCustomTable(tables, "subLevel", false, kSubLevelMax, staged.subLevel,
                          staged.subLevelPresent, staged.subLevelEnabled));

    return firstError;
}

/** Serializa solo las tablas activas, para que un perfil sin overrides no
    gane una clave vacia ni cambie de forma respecto a v4. */
juce::var activeCustomTablesToVar(const CalibrationSettings& settings)
{
    juce::DynamicObject::Ptr tables = new juce::DynamicObject();
    writeActiveCustomTables(settings, *tables);

    if (tables->getProperties().isEmpty())
        return {};

    return juce::var(tables.get());
}

/** Nombre del modelo para `__metadata__.model`: lo fija el define en los builds
    de un solo modelo y sale del perfil de calibracion en Super Six. */
std::string currentModelName(float calibrationProfile)
{
    // En los builds de un solo modelo el perfil no decide nada.
    juce::ignoreUnused(calibrationProfile);

#if defined(COMPILING_JUNO106) || (defined(JUNO_TEST_SINGLE_MODEL) && JUNO_TEST_MODEL == 1)
    return "Juno-106";
#elif defined(COMPILING_JUNO60) || (defined(JUNO_TEST_SINGLE_MODEL) && JUNO_TEST_MODEL == 2)
    return "Juno-60";
#elif defined(COMPILING_JUNO6) || (defined(JUNO_TEST_SINGLE_MODEL) && JUNO_TEST_MODEL == 3)
    return "Juno-6";
#else
    const int profile = (int) std::round(calibrationProfile);
    if (profile == 0) return "Juno-6";
    if (profile == 1) return "Juno-60";
    return "Juno-106";
#endif
}

/** Una celda float del CSV es decimal y `stof` va mas alla: acepta
    hexadecimales con exponente binario ("0x1p3" = 8.0), que no existen en el
    formato de la tabla y colarian como frecuencias validas. */
bool isHexFloat(const std::string& text)
{
    std::size_t i = text.find_first_not_of(" \t\r\n");
    if (i == std::string::npos)
        return false;

    if (text[i] == '+' || text[i] == '-')
        ++i;

    return i + 1 < text.size() && text[i] == '0'
           && (text[i + 1] == 'x' || text[i + 1] == 'X');
}

/** Numero de una celda float de los CSV de calibracion: solo decimal, sin
    texto sobrante ("1.2.3" o "12 Hz" no son validos), finito, no negativo y
    como mucho `maxValue`, el maximo fisico de la tabla. `stof` acepta tambien
    "nan" e "inf"; `isfinite` los rechaza, igual que un desbordamiento
    ("1e40"). */
bool parseFloatUpTo(const std::string& text, float& value, double maxValue)
{
    if (isHexFloat(text))
        return false;

    try
    {
        std::size_t used = 0;
        const float parsed = std::stof(text, &used);

        while (used < text.size() && std::isspace(static_cast<unsigned char>(text[used])))
            ++used;

        if (used != text.size() || ! std::isfinite(parsed) || parsed < 0.0f
            || (double) parsed > maxValue)
            return false;

        value = parsed;
        return true;
    }
    catch (...)
    {
        return false;
    }
}

/** Parsers de las tres tablas float; `importIndexedCsvTable` los recibe como
    funcion. Cada uno aplica el maximo fisico de su tabla. */
bool parseDacHz(const std::string& text, float& value)
{
    return parseFloatUpTo(text, value, kDacMaxHz);
}

bool parseVcaGain(const std::string& text, float& value)
{
    return parseFloatUpTo(text, value, kVcaMaxGain);
}

bool parseSubLevel(const std::string& text, float& value)
{
    return parseFloatUpTo(text, value, kSubLevelMax);
}

/** Coeficiente o incremento de las tablas uint16: entero, no negativo y que
    quepa en 16 bits. `stoul` convierte "-1" en un valor enorme, asi que el
    limite superior tambien descarta los negativos. */
bool parseUnsigned16(const std::string& text, uint16_t& value)
{
    // `std::stoul` acepta "nan"/"inf" en algunas implementaciones (devolviendo
    // 0) y convierte los negativos en valores enormes; se exige que el texto
    // (sin espacios alrededor, igual que en los otros dos parsers) sean
    // digitos decimales, lo que rechaza nan, inf, negativos y cualquier
    // basura, y luego se valida el rango 0..65535.
    std::size_t begin = 0;
    while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin])))
        ++begin;

    std::size_t end = text.size();
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])))
        --end;

    if (begin == end)
        return false;
    for (std::size_t i = begin; i < end; ++i)
        if (! std::isdigit(static_cast<unsigned char>(text[i])))
            return false;

    try
    {
        const unsigned long parsed = std::stoul(text.substr(begin, end - begin));

        if (parsed > 0xFFFFUL)
            return false;

        value = static_cast<uint16_t>(parsed);
        return true;
    }
    catch (...)
    {
        return false;
    }
}

bool parseIndex(const std::string& text, int& index)
{
    try
    {
        std::size_t used = 0;
        const long parsed = std::stol(text, &used);

        while (used < text.size() && std::isspace(static_cast<unsigned char>(text[used])))
            ++used;

        // El limite superior de la tabla lo pone el llamador (`index >=
        // rowCount`); aqui solo se exige que quepa en int. En LP64 `long` es
        // de 64 bits, asi que sin esta comprobacion el cast dejaria un indice
        // negativo que `seen[]` no puede validar.
        if (used != text.size() || parsed < 0
            || parsed > (long) std::numeric_limits<int>::max())
            return false;

        index = static_cast<int>(parsed);
        return true;
    }
    catch (...)
    {
        return false;
    }
}

/** Lee un CSV de calibracion (cabecera + `indice,valor`) y coloca cada fila en
    la posicion que declara su indice, no en el orden en que aparece: esos
    ficheros los edita una persona y una fila movida corromperia la tabla en
    silencio. Se rechaza entero si un indice se sale de la tabla, se repite o
    falta alguna fila, o si algun valor no pasa `parseValue`. */
template <typename Value, typename ParseValue>
bool readIndexedCsv(const juce::File& file, Value* parsed, int rowCount, ParseValue parseValue)
{
    std::ifstream in(file.getFullPathName().toStdString());
    if (! in.is_open())
        return false;

    std::vector<bool> seen(static_cast<size_t>(rowCount), false);
    int filled = 0;

    std::string line;
    std::getline(in, line); // cabecera

    while (std::getline(in, line))
    {
        if (line.find_first_not_of(" \t\r") == std::string::npos)
            continue; // linea en blanco (incluye el \r final de CRLF)

        // Una fila es exactamente `indice,valor`. Una columna de mas, una coma
        // final o una coma dentro del numero no son formatos que este lector
        // sepa interpretar: se rechazan en vez de adivinar cual es el valor.
        if (std::count(line.begin(), line.end(), ',') != 1)
            return false;

        std::stringstream ss(line);
        std::string indexText, valueText;
        if (! std::getline(ss, indexText, ',') || ! std::getline(ss, valueText, ','))
            return false;

        int index = 0;
        Value value {};
        if (! parseIndex(indexText, index) || index >= rowCount
            || ! parseValue(valueText, value))
            return false;

        if (seen[static_cast<size_t>(index)])
            return false; // dos filas para el mismo indice: no se puede elegir

        seen[static_cast<size_t>(index)] = true;
        parsed[index] = value;
        ++filled;
    }

    // Como los duplicados ya se rechazaron, `rowCount` filas validas dentro de
    // 0..rowCount-1 implican cobertura exacta: ni huecos ni filas de mas.
    return filled == rowCount;
}

/** Sustituye una tabla activa desde un CSV, pero solo si el fichero esta entero
    y valido y el perfil se puede guardar. Si el guardado falla se restaura la
    tabla anterior: devolver true dejaria una tabla activa en memoria que se
    pierde al cerrar, y un OK falso en la UI. `publish` aplica la tabla entera en
    una sola publicacion; `previous` es la copia que se republica al fallar,
    porque la tabla publicada ya no se puede leer para restaurarla. */
template <typename Table, typename ParseValue, typename Publish, typename Saver>
bool importIndexedCsvTable(const juce::File& file, int rowCount, ParseValue parseValue,
                           const Table& previous, bool wasActive, Publish&& publish,
                           Saver&& save)
{
    if (! file.existsAsFile())
        return false;

    Table parsed {};
    if (! readIndexedCsv(file, parsed.data(), rowCount, parseValue))
        return false;

    publish(parsed, true);

    if (! save())
    {
        publish(previous, wasActive);
        return false;
    }

    return true;
}

/** Escribe una cabecera y una fila `indice,valor` por elemento de la tabla. */
template <typename ValueAt>
bool writeIndexedCsv(const std::string& path, const char* header, int rowCount, ValueAt valueAt)
{
    std::ofstream out(path);
    if (! out.is_open())
        return false;

    out << header << "\n";
    for (int i = 0; i < rowCount; ++i)
        out << i << "," << valueAt(i) << "\n";

    // `close()` es donde el sistema puede rechazar los ultimos bytes (disco
    // lleno, cuota, fichero de solo lectura): un flush correcto no lo garantiza.
    out.close();
    return ! out.fail();
}
} // namespace

/** Aplica al estado lo que el fichero menciona publicando cada tabla de golpe:
    un lector del hilo de audio ve la tabla anterior o la nueva, nunca la copia a
    medias. `resetAbsent` es la diferencia entre `load()` (el fichero manda: la
    tabla ausente vuelve a fabrica) y el import de un perfil (las ausentes se
    conservan, un export v1-v4 no borra las activas). */
template <typename Staged>
void CalibrationSettings::applyStagedTables(const Staged& staged, const bool resetAbsent)
{
    if (resetAbsent && ! staged.dacPresent)
        publishActive(dacTableSequence, hasCustomDacTable, false);
    if (resetAbsent && ! staged.vcaPresent)
        publishActive(vcaTableSequence, hasCustomVcaTable, false);
    if (resetAbsent && ! staged.lfoSpeedPresent)
        publishActive(lfoSpeedTableSequence, hasCustomLfoSpeedTable, false);
    if (resetAbsent && ! staged.lfoRampPresent)
        publishActive(lfoRampTableSequence, hasCustomLfoRampTable, false);
    if (resetAbsent && ! staged.subLevelPresent)
        publishActive(subLevelTableSequence, hasCustomSubLevelTable, false);

    applyTable(dacTableSequence, customDacTable, hasCustomDacTable,
               staged.dac, staged.dacPresent, staged.dacEnabled);
    applyTable(vcaTableSequence, customVcaTable, hasCustomVcaTable,
               staged.vca, staged.vcaPresent, staged.vcaEnabled);
    applyTable(lfoSpeedTableSequence, customLfoSpeedTable, hasCustomLfoSpeedTable,
               staged.lfoSpeed, staged.lfoSpeedPresent, staged.lfoSpeedEnabled);
    applyTable(lfoRampTableSequence, customLfoRampTable, hasCustomLfoRampTable,
               staged.lfoRamp, staged.lfoRampPresent, staged.lfoRampEnabled);
    applyTable(subLevelTableSequence, customSubLevelTable, hasCustomSubLevelTable,
               staged.subLevel, staged.subLevelPresent, staged.subLevelEnabled);
}

CalibrationSettings::CalibrationSettings(bool loadUserConfig, bool persistOnDestroyIn)
    : persistOnDestroy(persistOnDestroyIn)
{
    buildParameterList();
    if (loadUserConfig)
        load();

    // [Super Six] Force calibrationProfile to 3.0 regardless of saved file.
    // This ensures Super Six builds always start in Super Six profile,
    // even if the user previously saved calibration.json with profile 2.0 (J-106).
    // We use setValue() instead of direct assignment so that all routing params
    // (modelDCO, modelVCF, etc.) get soft-updated to their Super Six defaults.
#if JUNO_TARGET_MODEL == 0
    {
        auto it = idToIndex.find("calibrationProfile");
        if (it != idToIndex.end() && params[it->second].currentValue != 3.0f)
        {
            setValue("calibrationProfile", 3.0f, true);
        }
    }
#endif
}

CalibrationSettings::~CalibrationSettings()
{
    if (persistOnDestroy)
        save();
}

void CalibrationSettings::buildParameterList()
{
    // Simplified registration call
    auto reg = [this](std::string id, std::string label, std::string category, std::string unit, std::string tooltip, float def, float min, float max, float step, bool isInt = false) {
        Cal::CalibrationParam p;
        p.id           = id;
        p.label        = label;
        p.category     = category;
        p.unit         = unit;
        p.tooltip      = tooltip;
        p.defaultValue = def;
        p.currentValue = def;
        p.minValue     = min;
        p.maxValue     = max;
        p.stepSize     = step;
        p.isInteger    = isInt;
        idToIndex[id]  = (int)params.size();
        params.push_back(p);
    };

    // Helper for triple registration (creates _J6, _J60, and _J106 copies for model-specific tuning)
    auto regTriple = [this, &reg](std::string id, std::string label, std::string category, std::string unit, std::string tooltip, float def, float min, float max, float step, bool isInt = false) {
        reg(id, label, category, unit, tooltip, def, min, max, step, isInt);
        reg(id + "_J6", label + " (J6)", category, unit, tooltip + " [Juno-6 Model]", def, min, max, step, isInt);
        reg(id + "_J60", label + " (J60)", category, unit, tooltip + " [Juno-60 Model]", def, min, max, step, isInt);
        reg(id + "_J106", label + " (J106)", category, unit, tooltip + " [Juno-106 Model]", def, min, max, step, isInt);
    };

    // Helper for triple registration with custom default values for J6, J60, and J106
    auto regTripleWithDefaults = [this, &reg](std::string id, std::string label, std::string category, std::string unit, std::string tooltip, float defJ6, float defJ60, float defJ106, float min, float max, float step, bool isInt = false) {
        reg(id, label, category, unit, tooltip, defJ106, min, max, step, isInt); // Base defaults to J106
        reg(id + "_J6", label + " (J6)", category, unit, tooltip + " [Juno-6 Model]", defJ6, min, max, step, isInt);
        reg(id + "_J60", label + " (J60)", category, unit, tooltip + " [Juno-60 Model]", defJ60, min, max, step, isInt);
        reg(id + "_J106", label + " (J106)", category, unit, tooltip + " [Juno-106 Model]", defJ106, min, max, step, isInt);
    };

    // --- GENERAL PREFERENCES ---
#if JUNO_TARGET_MODEL == 0
    // Super Six build: default to Super Six profile (3) so Space Echo features are active
    reg("calibrationProfile", "Profile", "GENERAL", "", "Sets the default calibration profile (0=Juno-6, 1=Juno-60, 2=Juno-106, 3=Super Six).", 3.0f, 0.0f, 3.0f, 1.0f, true);
#else
    // Single-model build: default to that model's profile (J-6 = 0, J-60 = 1, J-106 = 2)
#if JUNO_TARGET_MODEL == 3
    reg("calibrationProfile", "Profile", "GENERAL", "", "Sets the default calibration profile (0=Juno-6, 1=Juno-60, 2=Juno-106, 3=Super Six).", 0.0f, 0.0f, 3.0f, 1.0f, true);
#elif JUNO_TARGET_MODEL == 2
    reg("calibrationProfile", "Profile", "GENERAL", "", "Sets the default calibration profile (0=Juno-6, 1=Juno-60, 2=Juno-106, 3=Super Six).", 1.0f, 0.0f, 3.0f, 1.0f, true);
#else
    reg("calibrationProfile", "Profile", "GENERAL", "", "Sets the default calibration profile (0=Juno-6, 1=Juno-60, 2=Juno-106, 3=Super Six).", 2.0f, 0.0f, 3.0f, 1.0f, true);
#endif
#endif
    reg("skinType", "UI Skin Theme", "GENERAL", "", "Selects the UI theme (0 = Classic Blue, 1 = Juno-60 Classic, 2 = Juno-6 Analog, 3 = Juno-106 Classic, 4 = Juno-106S Dark, 5 = TR-808, 6 = DeepMind, 7 = Space Echo, 8 = ARP 2600).", 0.0f, 0.0f, 8.0f, 1.0f, true);
    reg("midiChannel", "Global MIDI Channel", "GENERAL", "", "Global MIDI input channel (1-16, 0=OMNI).", 1.0f, 0.0f, 16.0f, 1.0f, true);
    reg("numVoices", "Maximum Polyphony", "GENERAL", "voices", "Maximum number of simultaneous voices.", 16.0f, 1.0f, 16.0f, 1.0f, true);
    reg("benderRange", "Bender Pitch Range", "GENERAL", "semis", "Maximum pitch bend range in semitones.", 2.0f, 1.0f, 12.0f, 1.0f, true);
    reg("velocitySens", "Velocity Sensitivity", "GENERAL", "%", "Global multiplier for touch velocity influence.", 0.5f, 0.0f, 1.0f, 0.01f);
    reg("aftertouchToVCF", "Aftertouch to VCF", "GENERAL", "%", "Sensitivity of the filter cutoff to keyboard pressure.", 0.5f, 0.0f, 1.0f, 0.01f);
    reg("lcdBrightness", "LCD Brightness", "GENERAL", "%", "Intensity of the hardware-emulated LCD display backlight.", 0.8f, 0.0f, 1.0f, 0.1f);
    reg("masterOutputGain", "Master Output Gain", "GENERAL", "dB", "Global gain trim applied to the final output stage.", 0.0f, -12.0f, 12.0f, 0.1f);
    reg("masterPitchCents", "Master Pitch Offset", "GENERAL", "cents", "Global pitch fine-tuning offset (applied to all oscillators).", 0.0f, -100.0f, 100.0f, 0.1f);
    reg("midiFunction", "MIDI SysEx Mode", "GENERAL", "", "Sets the depth of MIDI data transmission (I=Note, II=Patch, III=All/SysEx).", 1.0f, 0.0f, 2.0f, 1.0f, true);
    reg("unisonWidth", "Unison Stereo Width", "GENERAL", "%", "Stereo separation of voices during UNISON mode.", 1.0f, 0.0f, 1.0f, 0.01f);
    reg("unisonDetune", "Unison Detune Amt", "GENERAL", "%", "Pitch micro-detuning intensity in UNISON mode.", 0.35f, 0.0f, 1.0f, 0.01f);
    reg("sustainMode", "Sustain Pedal Mode", "GENERAL", "", "Behavior of the sustain pedal (0=Normal, 1=SOS, 2=Toggle).", 0.0f, 0.0f, 2.0f, 0.0f, true);
    reg("enableLogging", "System Logging", "GENERAL", "", "Enables/Disables diagnostic logging in the console (OFF by default).", 0.0f, 0.0f, 1.0f, 1.0f, true);

    // --- DCO ---
    regTriple("dcoMixerGain", "DCO Mixer Gain", "DCO", "", "Level of DCO output before VCF.", 0.70f, 0.1f, 1.5f, 0.05f);
    regTriple("subGainScale", "Sub-Osc Gain Scale", "DCO", "x", "Master gain multiplier for the sub-oscillator circuit.", 1.25f, 0.5f, 2.0f, 0.05f);
    regTriple("noiseGainScale", "Noise Gain Scale", "DCO", "x", "Master gain multiplier for the white noise generator.", 0.45f, 0.1f, 1.5f, 0.01f);
    regTriple("masterClockHz", "Oscillator Master Clock", "DCO", "Hz", "Frequency of the master high-speed clock used for DCO dividers (factory=8MHz).", 8000000.0f, 7000000.0f, 9000000.0f, 1.0f);
    regTriple("noiseGain", "Noise Level Trim", "DCO", "", "Level of the white noise generator relative to DCOs.", 1.0f, 0.1f, 2.0f, 0.05f);
    regTriple("pwmCenterDuty", "PWM Center Duty", "DCO", "%", "Calibration of the 50% center point for pulse width.", PwmModelRules::kDutyCenter, 0.4f, 0.6f, 0.01f);
    regTriple("pwmMaxDuty", "PWM Maximum Duty", "DCO", "%", "Calibration of the maximum pulse width (factory=95%).", PwmModelRules::kDutyMax, 0.9f, 0.99f, 0.01f);
    regTriple("pwmMinDuty", "PWM Minimum Duty", "DCO", "%", "Lower safety clamp for LFO/ENV pulse width; with the 50% center no branch reaches 5%.", PwmModelRules::kDutyMin, 0.01f, 0.1f, 0.01f);
    regTriple("pwmOffset", "PWM Tuning Offset", "DCO", "%", "Shifts the center point of the Pulse Width modulation.", 0.0f, -10.0f, 10.0f, 0.5f);
    regTripleWithDefaults("sawMixAmp", "Saw Wave Mix Level", "DCO", "x", "Mix amplitude for Sawtooth.", 0.50f, 0.50f, 0.60f, 0.1f, 2.0f, 0.05f);
    regTripleWithDefaults("pulseMixAmp", "Pulse Wave Mix Level", "DCO", "x", "Mix amplitude for Pulse wave.", 0.50f, 0.50f, 0.50f, 0.1f, 2.0f, 0.05f);
    regTripleWithDefaults("subMixAmp", "Sub-Osc Mix Level", "DCO", "x", "Mix amplitude for Sub-oscillator.", 0.5942f, 0.5942f, 0.75f, 0.1f, 2.0f, 0.05f);
    regTripleWithDefaults("noiseMixAmp", "Noise Mix Level", "DCO", "x", "Mix amplitude for Noise gen.", 1.00f, 1.00f, 1.20f, 0.1f, 3.0f, 0.05f);
    regTriple("audioTaperScale", "Audio Taper Scale", "DCO", "", "Exp scale for sub/noise taper: (exp(k*x)-1)/(exp(k)-1), factory k=3.", 3.0f, 1.0f, 6.0f, 0.1f);
    regTriple("dcoLfoShuntK", "DCO-LFO Shunt Factor", "DCO", "", "Taper denominator: k=Rpot/Rshunt (50K/10K=5, factory).", 5.0f, 1.0f, 10.0f, 0.5f);
    regTriple("dcoLfoMaxSemitones", "DCO-LFO Max Depth", "DCO", "st", "Max pitch mod depth at full slider (J106 factory: ±4 st).", 4.0f, 1.0f, 12.0f, 0.5f);
    regTriple("oscSwitchRampMs", "Osc Switch Ramp Time", "DCO", "ms", "Crossfade time for waveform on/off switching (factory: 1.45ms).", 1.45f, 0.1f, 10.0f, 0.1f);
    regTriple("dcoSawCurvature", "DCO Sawtooth Curvature", "DCO", "", "Non-linear charge curve of the analog integrators (Factory 0.15).", 0.15f, 0.0f, 0.5f, 0.01f);

    // --- VCA ---
    regTriple("vcaMasterGain", "VCA Master Gain", "VCA", "", "Overall gain trim for each voice.", 1.0f, 0.1f, 3.0f, 0.05f);
    regTriple("vcaBleed", "VCA Bleed Level", "VCA", "dB", "Constant signal leakage from oscillators even when VCA is closed.", -85.0f, -100.0f, -60.0f, 0.5f);
    regTriple("vcaVelSensScale", "VCA Velocity Scale", "VCA", "", "Master multiplier for velocity sensitivity.", 1.0f, 0.0f, 2.0f, 0.1f);
    regTriple("vcaSagAmt", "VCA Power Sag", "VCA", "", "Sensitivity of global volume drop when multiple voices are active.", 0.025f, 0.0f, 0.1f, 0.005f);
    regTriple("vcaKillThreshold", "Voice Kill Threshold", "VCA", "", "Threshold below which a voice is considered silent and freed.", 0.004f, 0.001f, 0.02f, 0.001f);
    regTriple("vcaDcOffset", "DC Offset Correction", "VCA", "", "Per-voice DC offset compensation (simulates analog VCA imbalance).", 0.0f, -0.01f, 0.01f, 0.0001f);
    regTriple("vcaOffset", "VCA Bias Offset", "VCA", "", "Simulates per-voice hardware bias variance.", 0.0f, -0.05f, 0.05f, 0.005f);
    regTriple("vcaSlewMs", "VCA Analog Slew", "VCA", "ms", "Analog slew filter time constant for VCA CV (Original: 0.687ms).", 0.687f, 0.0f, 20.0f, 0.1f);
    regTripleWithDefaults("vcaCurveType", "VCA Curve Model", "VCA", "", "VCA transfer curve: 0=Juno-106 HW (Boaris), 1=Juno-6/60 Shockley, 2=Linear.", 1.0f, 1.0f, 0.0f, 0.0f, 2.0f, 1.0f, true);

    // --- ADSR CALIBRATION ---
    regTriple("adsrSlewMs", "ADSR Output Smoothing", "ADSR", "ms", "Slew time to prevent digital step clicks.", 1.5f, 0.1f, 10.0f, 0.1f);
    regTriple("adsrAttackFactor", "ADSR Attack Factor", "ADSR", "", "Curvature of the attack stage.", 0.35f, 0.1f, 1.0f, 0.01f);
    regTriple("adsrMcuRate", "Env MCU Speed", "ADSR", "ms", "Internal refresh rate of the envelope microprocessor (original 106 clock was ~4.23ms).", 4.2335f, 0.5f, 10.0f, 0.0001f);
    regTripleWithDefaults("adsrDacSteps", "Env DAC Resolution", "ADSR", "steps", "Quantization of the envelope output DAC; 0 = continuous analog (IR3R01 on J6/J60), 256 = 8-bit DAC (IC37 on J106).", 0.0f, 0.0f, 256.0f, 0.0f, 16384.0f, 1.0f, true);
    regTriple("adsrOvershoot", "Attack Overshoot", "ADSR", "V", "Voltage spike at the end of the attack phase due to capacitor charging inertia.", 1.08f, 1.0f, 1.25f, 0.01f);
    regTriple("adsrVariance", "ADSR Time Variance", "AGING", "%", "Static timing variance of the envelope components between voices.", 0.05f, 0.0f, 0.15f, 0.01f);

    // --- CHORUS ---
    regTriple("chorusMix", "Chorus Dry/Wet Mix", "CHORUS", "%", "BBD signal summed onto the dry arm (IC6). 1.0 = hardware sum, 0 = dry only; the dry arm keeps calGainDry, so this is not a wet-only crossfade.", 1.0f, 0.0f, 1.0f, 0.01f);
    regTriple("chorusHiss", "Analog Hiss Level", "CHORUS", "dB", "Baseline analog noise level of the BBD delay lines.", -68.0f, -96.0f, -30.0f, 0.5f);
    // Numeros en JunoConstants (una sola copia). Los dos mandos existen para poder calibrar
    // cada modo por separado si algun dia se mide en hardware.
    regTriple("chorusDelayI", "Chorus I Base Delay", "CHORUS", "ms", "Base delay for Chorus I mode (factory value measured from hardware click timing).", JunoConstants::kChorusDelayMs, 1.0f, 10.0f, 0.1f);
    regTriple("chorusDelayII", "Chorus II Base Delay", "CHORUS", "ms", "Base delay for Chorus II mode: same center as mode I by measurement; modes differ in speed and depth, not in delay.", JunoConstants::kChorusDelayMs, 2.0f, 20.0f, 0.1f);
    regTriple("chorusGainDry", "Chorus Dry Gain (IC6)", "CHORUS", "x", "Dry signal gain multiplier at IC6 summing stage (Factory 0.863).", 0.863f, 0.5f, 1.5f, 0.001f);
    regTriple("chorusGainWet", "Chorus Wet Gain (IC6)", "CHORUS", "x", "Wet/BBD signal gain multiplier at IC6 summing stage (Factory 1.257).", 1.257f, 0.5f, 2.0f, 0.001f);
    // Las tres tasas ya se registran por modelo (_J6/_J60/_J106) y ProcessorState
    // las resuelve con getValueForModel(p.modelChorus). Hoy los defaults siguen
    // compartidos para no cambiar el sonido; los candidatos del 106 (0.863/9.75)
    // quedan pendientes de medida y se aplicarian solo en las entradas _J106.
    regTriple("chorusLfoRate", "Chorus I LFO Frequency", "CHORUS", "Hz", "Internal hardware LFO rate for chorus modulation (measured on J106; lfrancis).", JunoConstants::kChorusRateIHz, 0.1f, 2.0f, 0.01f);
    regTriple("chorusLfoRateII", "Chorus II LFO Frequency", "CHORUS", "Hz", "Second internal LFO rate for chorus modulation (measured on J6).", JunoConstants::kChorusRateIIHz, 0.1f, 2.0f, 0.01f);
    regTriple("chorusBothRate", "Chorus I+II Frequency", "CHORUS", "Hz", "Accelerated LFO rate when both I and II are pressed (measured on J6).", JunoConstants::kChorusBothRateHz, 1.0f, 15.0f, 0.1f);
    regTriple("chorusModDepth", "Chorus Mod Depth", "CHORUS", "ms", "Maximum LFO sweep width in milliseconds.", 1.5f, 0.1f, 5.0f, 0.1f);
    regTriple("chorusSatBoost", "Chorus Saturation", "CHORUS", "", "Analog warmth boost and subtle clipping (1.0 = clean).", 1.2f, 0.5f, 2.0f, 0.05f);
    regTriple("chorusFilterCutoff", "Chorus Filter Cutoff", "CHORUS", "Hz", "Post-BBD reconstruction filter frequency range.", 8000.0f, 2000.0f, 15000.0f, 100.0f);
    regTriple("chorusHissColor", "Hiss Filter Color", "CHORUS", "", "Spectral character (Pink/White/Dark) of the BBD noise floor.", 0.4f, 0.05f, 1.0f, 0.05f);
    regTriple("chorusHissLvl", "Chorus Hiss Level (Cal)", "CHORUS", "dB", "Direct BBD noise floor trim.", -68.0f, -96.0f, -30.0f, 0.5f);
    regTriple("bbdHissColoration", "BBD Hiss Coloration", "CHORUS", "", "Tone character of the BBD noise floor (higher = brighter).", 0.4f, 0.05f, 1.0f, 0.05f);
    regTriple("bbdClockTrim", "BBD Clock Trim", "CHORUS", "", "Clock speed imbalance between Left and Right BBD lines.", 0.015f, 0.0f, 0.1f, 0.001f);

    // --- LFO ---
    regTriple("lfoMaxRate", "LFO Max Frequency", "LFO", "Hz", "Max frequency at slider 10.", 30.0f, 1.0f, 100.0f, 0.5f);
    regTriple("lfoMinRate", "LFO Min Frequency", "LFO", "Hz", "Min frequency at slider 0.", 0.1f, 0.01f, 5.0f, 0.05f);
    // Global, no por modelo: es el recorrido que JunoEngine pasa a setDelayMax.
    // La ley RC del delay del 6/60 vive en JunoLfoProfile, no en este parametro;
    // por eso no se registran _J6/_J60/_J106 (serian palancas enganosas).
    reg("lfoDelayMax", "LFO Max DelayTime", "LFO", "s", "Recorrido global de conversion del mando de delay; la ley RC del 6/60 vive en JunoLfoProfile. No tiene copias por modelo.", JunoConstants::kLfoDelayMaxSeconds, 0.1f, 10.0f, 0.1f);
    regTriple("lfoResolution", "LFO DAC Steps (7.5=4bit)", "LFO", "", "Resolution of LFO (higher = cleaner).", 7.5f, 1.0f, 128.0f, 0.5f);
    regTriple("lfoTickRateMs", "LFO MCU Tick Period", "LFO", "ms", "Firmware main-loop period driving LFO steps (calibrated: 4.2335ms = 236.2Hz).", 4.2335f, 1.0f, 10.0f, 0.001f);
    regTriple("lfoAccumMax", "LFO Accumulator Max", "LFO", "", "LFO 16-bit accumulator ceiling (firmware: 0x1FFF = 8191).", 8191.0f, 4095.0f, 16383.0f, 1.0f, true);
    regTriple("lfoHoldoffThresh", "LFO Holdoff Threshold", "LFO", "", "Accumulator value at which Holdoff ends (firmware: 0x4000 = 16384).", 16384.0f, 4096.0f, 32767.0f, 1.0f, true);
    // Provenance (master ROM ic37): 0x1FFF appears at 0x0792 (and 0x3FFF at
    // 0x073E/0x077E, 0x2000 at 0x0766/0x07A2). The 14-bit accumulator wraps
    // modulo 0x4000, so 16384 is the wrap modulus rather than a value the
    // running accumulator can reach. Revisit before changing the default (FW.3).

    // --- LFO Extended (SuperSix / ABDShared LfoAnalog) ---
    regTriple("lfoTempoSync", "LFO Tempo Sync", "LFO", "", "Sync LFO frequency to host DAW tempo (0=Free/Hz, 1=Host Sync).", 0.0f, 0.0f, 1.0f, 1.0f, true);
    regTriple("lfoSyncDivision", "LFO Sync Division", "LFO", "", "Host tempo sync division index (0..19, default 7 = 1/4 note).", 7.0f, 0.0f, 19.0f, 1.0f, true);
    regTriple("lfoKeySyncMode", "LFO KeySync Mode", "LFO", "", "LFO phase trigger mode: 0=Voice (poly retrigger), 1=Beat (song pos), 2=Free (vintage).", 2.0f, 0.0f, 2.0f, 1.0f, true);
    regTriple("lfoWaveform", "LFO Extended Shape", "LFO", "", "LFO waveform: 0=Sine, 1=Triangle, 2=Square, 3=RampUp, 4=RampDown, 5=S&H, 6=Glide, 7=Pulse25.", 1.0f, 0.0f, 7.0f, 1.0f, true);
    regTriple("lfoBipolar", "LFO Polar Mode", "LFO", "", "LFO polarity: 1=Bipolar [-1..+1], 0=Unipolar [0..+1].", 1.0f, 0.0f, 1.0f, 1.0f, true);

    // --- VCF ---
    regTriple("vcfSelfOscThreshold", "VCF Self-Osc Point", "VCF", "", "Resonance level where self-oscillation begins.", 0.95f, 0.85f, 1.0f, 0.01f);
    regTriple("vcfSaturation", "VCF OTA Saturation", "VCF", "", "Amount of non-linear drive in the filter stages.", 1.2f, 0.1f, 4.0f, 0.05f);
    regTriple("vcfResoComp", "VCF Resonance Comp", "VCF", "", "Base gain compensation level when resonance is high (Hardware stabilized).", 0.35f, 0.0f, 1.5f, 0.05f);
    regTriple("vcfResoCompBoost", "Reso Comp Global Boost", "VCF", "", "Additional multiplier for resonance compensation (useful for Organ patches).", 1.5f, 1.0f, 3.0f, 0.1f);
    regTriple("vcfLfoDepth", "LFO Filter Depth", "VCF", "", "Sensitivity of the VCF cutoff to the master LFO modulation.", 0.3f, 0.05f, 1.0f, 0.05f);
    regTriple("vcfEnvRange", "Env Filter Range", "VCF", "", "Maximum sweep range of the envelope generator on the VCF cutoff.", 2.0f, 0.5f, 4.0f, 0.1f);
    regTriple("vcfSelfOscInt", "Self-Osc Intensity", "VCF", "", "Intensity of the self-oscillating feedback loop at maximum resonance.", 0.5f, 0.1f, 2.0f, 0.05f);
    regTriple("vcfWidth", "VCF Tracking Width", "VCF", "", "V/oct scaling accuracy (simulates VCF Width trim pot).", 1.0f, 0.8f, 1.2f, 0.01f);
    regTriple("vcfSlewMs", "VCF Analog Slew", "VCF", "ms", "Analog slew filter time constant for VCF CV (Original: 0.522ms).", 0.522f, 0.0f, 20.0f, 0.1f);
    regTriple("vcfResPolK", "VCF Res Polynomial K", "VCF", "", "Scale factor for ResK_J106 polynomial curve fitting (Factory 1.24).", 1.24f, 0.5f, 2.0f, 0.01f);
    regTriple("vcfResKModel", "VCF ResK Model Curve", "VCF", "", "Resonance feedback curve model: 0=Juno-60 (IR3109), 1=Juno-106 (80017A).", 1.0f, 0.0f, 1.0f, 1.0f, true);

    // --- HPF ---
    regTripleWithDefaults("hpfFreq1", "HPF Pos 1 Frequency", "HPF", "Hz", "HPF cutoff at pos 1 (CD4051B selects C=.022µF). Hardware: 122 Hz.", 122.0f, 122.0f, 0.0f, 0.0f, 500.0f, 1.0f);
    regTripleWithDefaults("hpfFreq2", "HPF Pos 2 Frequency", "HPF", "Hz", "HPF cutoff at pos 2 (C=.015µF, R_eff=44.9K). Hardware: 236 Hz.", 269.0f, 269.0f, 236.0f, 50.0f, 1000.0f, 1.0f);
    regTripleWithDefaults("hpfFreq3", "HPF Pos 3 Frequency", "HPF", "Hz", "HPF cutoff at pos 3 (C=.0047µF, R_eff=44.9K). Hardware: 754 Hz.", 571.0f, 571.0f, 754.0f, 300.0f, 2500.0f, 5.0f);
    regTriple("hpfBassBoostGain", "Bass Boost Output Scale", "HPF", "x", "Post-gain scale for Bass Boost (pos 0). 1.0 = hardware (+10.5 dB DC, ~59 Hz shelf). Increase for more bass.", 1.0f, 0.1f, 3.0f, 0.05f);

    // --- THERMAL DRIFT ---
    regTriple("thermalIntensity", "Thermal Intensity Scale", "THERMAL", "x", "Global scale for thermal pitch drift instability.", 1.5f, 0.1f, 3.0f, 0.1f);
    regTriple("thermalDrift", "Global Thermal Intensity", "THERMAL", "%", "Global scope of the pitch instability due to component heat.", 100.0f, 0.0f, 200.0f, 1.0f);
    regTriple("thermalInertia", "Thermal Inertia", "THERMAL", "samples", "Samples between drift updates (higher = slower drift).", 1024.0f, 64.0f, 8192.0f, 64.0f, true);
    regTriple("thermalMigration", "Thermal Migration Rate", "THERMAL", "", "Speed of the random pitch wandering over time.", 0.0005f, 0.0001f, 0.01f, 0.0001f);

    // --- ANALOG AGING & FIDELITY ---
    regTriple("vcaCrosstalk", "Voice Crosstalk", "AGING", "", "Amount of signal leakage between internal voice circuits.", 0.007f, 0.0f, 0.05f, 0.001f);
    regTriple("masterNoise", "Global Noise Floor", "AGING", "dB", "Analog output stage background noise floor.", -80.0f, -100.0f, -40.0f, 0.5f);
    regTriple("stereoBleed", "Stereo Cross-bleeding", "AGING", "", "Analog leakage between Left and Right output channels.", 0.03f, 0.0f, 0.15f, 0.005f);
    regTriple("voiceVariance", "Voice Pitch Variance", "AGING", "cents", "Static pitch difference between voices (pre-thermal).", 2.0f, 0.0f, 10.0f, 0.1f);
    regTriple("unisonSpread", "Unison Spread Scale", "AGING", "", "Master multiplier for the Unison detune amount.", 1.0f, 0.1f, 2.0f, 0.1f);
    regTriple("dcoGlobalDrift", "Master Clock Drift", "AGING", "cents", "Shared pitch instability across all voices (Master Clock variations).", 0.5f, 0.0f, 5.0f, 0.1f);
    regTriple("dcoVoiceDrift", "Voice Drift Amount", "AGING", "cents", "Individual voice pitch wandering due to thermal noise in DCO dividers.", 0.3f, 0.0f, 3.0f, 0.1f);
    regTriple("vcaRippleDepth", "VCA Ripple Depth", "AGING", "", "Depth of the envelope-induced power supply ripple noise (VCA crosstalk).", 0.0005f, 0.0f, 0.005f, 0.0001f);
    regTriple("dcoDriftRate", "Master Drift Rate", "AGING", "Hz", "Speed of the pitch wandering (random walk frequency).", 0.008f, 0.001f, 0.05f, 0.001f);
    regTriple("dcoLfoPitchDepth", "DCO Vibrato Depth", "DCO", "", "Sensitivity of the DCO pitch to the master LFO (vibrato depth).", 0.4f, 0.1f, 1.0f, 0.05f);
    regTriple("pwmOffThreshold", "PWM Cut-off Threshold", "DCO", "", "Point where pulse width becomes silent (Factory 0.05).", PwmModelRules::kOffThreshold, 0.0f, 0.15f, 0.01f);
    regTriple("pwmSlewRateManual", "PWM Manual Slew", "DCO", "", "Mechanical lag simulation for manual PWM.", 0.05f, 0.005f, 0.2f, 0.005f);
    regTriple("pwmSlewRateLFO", "PWM LFO Slew", "DCO", "", "Smoothing for LFO-driven PWM.", 0.1f, 0.01f, 0.5f, 0.01f);

    // --- ADDITIONAL REGISTRATIONS ---
    regTriple("noiseFloorMul", "Analog Noise Floor Multiplier", "AGING", "x", "User-adjustable analog broadband noise floor multiplier.", 1.0f, 0.0f, 5.0f, 0.1f);
    regTriple("mainsRippleMul", "Mains Ripple Multiplier", "AGING", "x", "User-adjustable mains ripple amplitude multiplier.", 1.0f, 0.0f, 5.0f, 0.1f);
    regTriple("voiceVcfFrqSpread", "VCF Cutoff Voice Spread", "AGING", "counts", "VCF Cutoff frequency fixed trim offset spread (J106: ±10 DAC counts).", 10.0f, 0.0f, 100.0f, 1.0f);
    regTriple("voiceVcfWidthSpread", "VCF Width Voice Spread", "AGING", "cents/oct", "VCF tracking width fixed trim offset spread (J106: ±10 cents/oct).", 10.0f, 0.0f, 100.0f, 1.0f);
    regTriple("voiceVcaGainSpread", "VCA Gain Voice Spread", "AGING", "%", "VCA gain fixed voice tolerance spread (J106: ±2.4% gain).", 0.024f, 0.0f, 0.1f, 0.001f);
    regTriple("driftWalkIntensity", "Drift Walk Intensity", "THERMAL", "cents", "Dynamic random drift walk max cents (J106: ±3 cents).", 3.0f, 0.0f, 10.0f, 0.1f);

    // --- SPACE ECHO (Super Six only) ---
    reg("delayInputLevel", "Space Echo Input Level", "SPACE ECHO", "", "Input gain into the tape echo processor.", 0.8f, 0.0f, 1.0f, 0.01f);
    reg("delayWetDry", "Space Echo Wet/Dry Mix", "SPACE ECHO", "", "Balance between dry signal and tape echo output.", 0.5f, 0.0f, 1.0f, 0.01f);
    reg("delayReverbType", "Space Echo Reverb Type", "SPACE ECHO", "", "Reverb algorithm type: 0=Waveguide (Spring), 1=Schroeder (Dark), 2=Schroeder (Hybrid).", 0.0f, 0.0f, 2.0f, 1.0f, true);

    // --- Tape Modulation (Wow, Flutter, Scrape) ---
    reg("delayWowRate", "Wow LFO Speed", "SPACE ECHO", "Hz", "Speed of slow tape-speed wow oscillation (RE-201 factory: 0.5 Hz).", 0.5f, 0.1f, 5.0f, 0.1f);
    reg("delayFlutterRate", "Flutter LFO Speed", "SPACE ECHO", "Hz", "Speed of rapid tape-speed flutter oscillation (RE-201 factory: 8 Hz).", 8.0f, 2.0f, 20.0f, 0.1f);
    reg("delayTapeScrapeRate", "Tape Scrape LFO Speed", "SPACE ECHO", "Hz", "Speed of micro-jitter scrape modulation (RE-201 factory: 12 Hz).", 12.0f, 5.0f, 30.0f, 0.1f);
    reg("delayWowAmp", "Wow Modulation Depth", "SPACE ECHO", "", "Maximum depth of the slow wow modulation (RE-201 factory: 0.003).", 0.003f, 0.000f, 0.010f, 0.0005f);
    reg("delayFlutterAmp", "Flutter Modulation Depth", "SPACE ECHO", "", "Maximum depth of the rapid flutter modulation (RE-201 factory: 0.001).", 0.001f, 0.000f, 0.005f, 0.0001f);
    reg("delayTapeScrapeAmp", "Tape Scrape Depth", "SPACE ECHO", "", "Maximum depth of tape-scrape micro-jitter (RE-201 factory: 0.0005).", 0.0005f, 0.0000f, 0.0030f, 0.0001f);
    reg("delayWowFlutterScale", "Wow/Flutter Knob Scale", "SPACE ECHO", "x", "Global multiplier applied to the front-panel WOW/FLUTTER knob value.", 2.0f, 0.5f, 5.0f, 0.1f);

    // --- Tape Saturation & Head Ratios ---
    reg("delaySaturationInputGain", "Tape Saturation Drive", "SPACE ECHO", "x", "Input drive into the tape tanh() saturator (RE-201 factory: 1.5).", 1.5f, 0.5f, 3.0f, 0.1f);
    reg("delayHead2Ratio", "Playhead 2 Ratio", "SPACE ECHO", "x", "Delay time ratio of playhead 2 relative to head 1 (RE-201 factory: 2.0).", 2.0f, 1.1f, 2.9f, 0.05f);
    reg("delayHead3Ratio", "Playhead 3 Ratio", "SPACE ECHO", "x", "Delay time ratio of playhead 3 relative to head 1 (RE-201 factory: 3.0).", 3.0f, 2.0f, 4.0f, 0.05f);

    // --- Tone Stack & Feedback Filters ---
    reg("delayBassFreq", "Delay Bass Frequency", "SPACE ECHO", "Hz", "Bass shelving filter centre frequency in the delay tone stack (factory: 300 Hz).", 300.0f, 50.0f, 1000.0f, 5.0f);
    reg("delayTrebleFreq", "Delay Treble Frequency", "SPACE ECHO", "Hz", "Treble shelving filter centre frequency in the delay tone stack (factory: 3000 Hz).", 3000.0f, 1000.0f, 8000.0f, 50.0f);
    reg("delayFeedbackLpfBase", "Feedback LPF Base", "SPACE ECHO", "Hz", "Baseline cutoff of the feedback loop low-pass filter (factory: 5000 Hz).", 5000.0f, 1000.0f, 10000.0f, 100.0f);
    reg("delayFeedbackLpfRange", "Feedback LPF Range Scale", "SPACE ECHO", "Hz", "Dynamic cutoff range added by repeat-rate position (factory: 10000 Hz).", 10000.0f, 0.0f, 15000.0f, 100.0f);

    // --- Reverb Engine Calibration ---
    reg("delaySpringGain", "Spring Reverb Output Gain", "SPACE ECHO", "x", "Output gain of the waveguide spring reverb (Type 0, factory: 3.0).", 3.0f, 0.5f, 5.0f, 0.1f);
    reg("delaySpringReflectionScale", "Spring Reflection Scale", "SPACE ECHO", "x", "Per-waveguide averaging/attenuation factor for the spring (factory: 0.25).", 0.25f, 0.10f, 0.50f, 0.01f);
    reg("delaySchroederLpf", "Schroeder Reverb LPF Cutoff", "SPACE ECHO", "Hz", "Comb-filter damping LPF cutoff for Schroeder reverbs types 1/2 (factory: 8000 Hz).", 8000.0f, 2000.0f, 15000.0f, 100.0f);
    reg("delaySchroederGain", "Schroeder Reverb Output Gain", "SPACE ECHO", "x", "Output gain of the Schroeder-Moorer reverb (types 1/2, factory: 1.5).", 1.5f, 0.5f, 3.0f, 0.1f);
    reg("delaySchroederSatDrive", "Schroeder Saturation Drive", "SPACE ECHO", "x", "Input drive to the Schroeder reverb output saturator (factory: 1.5).", 1.5f, 0.5f, 3.0f, 0.1f);

    // --- SYSTEM ---
    regTriple("a4Reference", "A4 Reference Pitch", "SYSTEM", "Hz", "Master tuning reference frequency (Standard=440Hz).", 440.0f, 400.0f, 480.0f, 1.0f);
    regTriple("oversampling", "Internal Oversampling", "SYSTEM", "x", "Audio engine oversampling rate (1x=Normal, 2x=Hi-Fi, 4x=Extreme).", 1.0f, 1.0f, 4.0f, 1.0f, true);
    regTripleWithDefaults("staggeredUpdateMaxMs", "Staggered Update Max Delay", "SYSTEM", "ms", "Maximum micro-delay across all voices (staggered CV update; 8049 loop on J6/J60 ~0.35ms, 7811 refresh on J106 2.0ms).", 0.35f, 0.35f, 2.0f, 0.0f, 4.0f, 0.1f);
    regTriple("arpClockRelaxation", "Arp Clock Relaxation", "SYSTEM", "", "Schmitt-trigger clock hysteresis relaxation coefficient.", 0.5f, 0.0f, 1.0f, 0.01f);
}

float CalibrationSettings::getValue(const std::string& id) const
{
    auto it = idToIndex.find(id);
    if (it != idToIndex.end())
        return params[it->second].currentValue;
    return 0.0f;
}

float CalibrationSettings::getValueForModel(const std::string& id, int model) const
{
    std::string suffix = "";
    if (model == 0)
        suffix = "_J6";
    else if (model == 1)
        suffix = "_J60";
    else if (model == 2)
        suffix = "_J106";

    std::string specificId = id + suffix;
    auto it                = idToIndex.find(specificId);
    if (it != idToIndex.end())
        return params[it->second].currentValue;

    return getValue(id);
}

void CalibrationSettings::setValue(const std::string& id, float value, bool notify)
{
    auto it = idToIndex.find(id);
    if (it != idToIndex.end())
    {
        if (id == "calibrationProfile")
        {
            float prevValue = params[it->second].currentValue;
            int prevProfile = (int)std::round(prevValue);
            int newProfile  = (int)std::round(value);

            params[it->second].currentValue = value;

            if (newProfile == 0 || newProfile == 1 || newProfile == 2)
            {
                // Force a hard reset for non-hybrid profiles
                for (auto& p : params)
                {
                    if (p.id == "calibrationProfile") continue;

                    float targetDefault = p.defaultValue;
                    std::string j6Id    = p.id + "_J6";
                    std::string j60Id   = p.id + "_J60";
                    std::string j106Id  = p.id + "_J106";

                    if (idToIndex.find(j6Id) != idToIndex.end())
                    {
                        if (newProfile == 0)
                            targetDefault = params[idToIndex[j6Id]].defaultValue;
                        else if (newProfile == 1)
                            targetDefault = params[idToIndex[j60Id]].defaultValue;
                        else
                            targetDefault = params[idToIndex[j106Id]].defaultValue;
                    }

                    p.currentValue = targetDefault;
                    if (notify && onChangeCallback) onChangeCallback(p.id, p.currentValue);
                }
                if (notify) save();
                return;
            }

            // Soft update if switching to Super Six (3)
            for (auto& p : params)
            {
                if (p.id == "calibrationProfile") continue;

                float prevDefault  = p.defaultValue;
                std::string j6Id   = p.id + "_J6";
                std::string j60Id  = p.id + "_J60";
                std::string j106Id = p.id + "_J106";

                if (idToIndex.find(j6Id) != idToIndex.end())
                {
                    if (prevProfile == 0)
                        prevDefault = params[idToIndex[j6Id]].defaultValue;
                    else if (prevProfile == 1)
                        prevDefault = params[idToIndex[j60Id]].defaultValue;
                    else
                        prevDefault = params[idToIndex[j106Id]].defaultValue;
                }

                float newDefault = p.defaultValue;
                if (idToIndex.find(j6Id) != idToIndex.end())
                {
                    if (newProfile == 0)
                        newDefault = params[idToIndex[j6Id]].defaultValue;
                    else if (newProfile == 1)
                        newDefault = params[idToIndex[j60Id]].defaultValue;
                    else
                        newDefault = params[idToIndex[j106Id]].defaultValue;
                }

                // If it was at the previous default (not changed by hand), update to new default
                if (p.currentValue == prevDefault)
                {
                    p.currentValue = newDefault;
                    if (notify && onChangeCallback) onChangeCallback(p.id, p.currentValue);
                }
            }
            if (notify) save();
            return;
        }

        params[it->second].currentValue = value;
        if (notify)
        {
            if (onChangeCallback) onChangeCallback(id, value);
            save();
        }
    }
}

void CalibrationSettings::hardResetToProfile(int profile)
{
    setValue("calibrationProfile", (float)profile, false);

    for (auto& p : params)
    {
        if (p.id == "calibrationProfile") continue;

        float targetDefault = p.defaultValue;
        std::string j6Id    = p.id + "_J6";
        std::string j60Id   = p.id + "_J60";
        std::string j106Id  = p.id + "_J106";

        if (idToIndex.find(j6Id) != idToIndex.end())
        {
            if (profile == 0)
                targetDefault = params[idToIndex[j6Id]].defaultValue;
            else if (profile == 1)
                targetDefault = params[idToIndex[j60Id]].defaultValue;
            else
                targetDefault = params[idToIndex[j106Id]].defaultValue;
        }

        p.currentValue = targetDefault;
        if (onChangeCallback) onChangeCallback(p.id, p.currentValue);
    }
    save();
}

Cal::CalibrationParam* CalibrationSettings::getParam(const std::string& id)
{
    auto it = idToIndex.find(id);
    if (it != idToIndex.end())
        return &params[it->second];
    return nullptr;
}

std::string CalibrationSettings::getConfigFile() const
{
    juce::File f = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                       .getChildFile("ABDJUNiO601")
                       .getChildFile("calibration.json");
    return f.getFullPathName().toStdString();
}

/** Recuerda el texto del perfil tal como quedo tras una lectura o escritura
    propia. `hasExternalChange()` compara el contenido actual contra el. */
void CalibrationSettings::rememberProfileText(const std::string& text)
{
    lastSavedJson          = text;
    profileStateKnown      = true;
    externalChangeNotified = false;
}

bool CalibrationSettings::hasExternalChange() const
{
    if (! profileStateKnown)
        return false; // sin lectura ni escritura previa no hay base que comparar

    juce::File f(getConfigFile());
    if (! f.existsAsFile())
        return false; // si desaparecio no hay nada que pisar

    // El contenido decide: un mtime distinto sin cambios no rechaza el guardado.
    return f.loadFileAsString().toStdString() != lastSavedJson;
}

void CalibrationSettings::writeActiveParamValues(juce::DynamicObject& obj) const
{
    for (const auto& p : params)
        obj.setProperty(juce::Identifier(p.id), p.currentValue);
}

void CalibrationSettings::writeActiveTablesBlock(juce::DynamicObject& obj) const
{
    if (auto* existingTables = obj.getProperty(kTablesKey).getDynamicObject())
    {
        writeActiveCustomTables(*this, *existingTables);
    }
    else
    {
        const auto tables = activeCustomTablesToVar(*this);
        if (! tables.isVoid())
            obj.setProperty(kTablesKey, tables);
    }
}

bool CalibrationSettings::quarantineUnreadableProfile(const std::string& path)
{
    juce::File file(path);
    if (!file.existsAsFile())
        return false;

    const auto stamp = juce::Time::getCurrentTime().formatted("%Y%m%d-%H%M%S");
    auto backup = file.getSiblingFile(file.getFileName() + ".corrupt-" + stamp + ".bak");

    // Dos cargas en el mismo segundo no pueden pisarse la copia.
    for (int i = 1; backup.existsAsFile(); ++i)
        backup = file.getSiblingFile(file.getFileName() + ".corrupt-" + stamp + "-"
                                     + juce::String(i) + ".bak");

    // Se mueve para dejar libre la ruta del perfil; si el move falla, al menos
    // se conserva una copia y el original se queda donde estaba.
    if (!file.moveFileTo(backup) && !file.copyFileTo(backup))
    {
        juce::Logger::writeToLog("[JUNiO] No se pudo apartar el calibration.json ilegible: "
                                 + file.getFullPathName());
        return true; // sigue en su sitio y no hay copia: no se puede rotar el backup
    }

    juce::Logger::writeToLog("[JUNiO] calibration.json ilegible conservado en: "
                             + backup.getFullPathName());

    // Con move la ruta queda libre; con solo copia el texto ilegible sigue en
    // ella y el `save()` posterior no debe rotar el backup con el.
    return file.existsAsFile();
}

bool CalibrationSettings::inheritLegacyModelCopies(const std::function<bool(const std::string&)>& has,
                                                   int fileVersion, bool notify)
{
    if (fileVersion >= JunoConstants::kCurrentCalibrationVersion)
        return false; // el fichero ya trae el reparto por modelo

    bool changed = false;

    for (size_t baseIndex = 0; baseIndex < params.size(); ++baseIndex)
    {
        const auto& base = params[baseIndex];

        // Solo las bases de un triple: a una copia nunca le sigue otra copia.
        if (idToIndex.find(base.id + "_J6") == idToIndex.end())
            continue;

        if (!has(base.id))
            continue;

        // `params` ya trae la base migrada: los dos llamadores cargan los valores
        // antes de heredar, asi que releerla del fichero la migraria dos veces.
        const float value = base.currentValue;

        for (const char* suffix : {"_J6", "_J60", "_J106"})
        {
            const std::string copyId = base.id + suffix;
            if (has(copyId))
                continue; // la copia venia en el perfil: manda el fichero

            const auto it = idToIndex.find(copyId);
            if (it == idToIndex.end())
                continue;

            auto& copy = params[(size_t)it->second];
            if (copy.currentValue == value)
                continue;

            copy.currentValue = value;
            if (notify && onChangeCallback)
                onChangeCallback(copyId, value);
            changed = true;
        }
    }

    return changed;
}

bool CalibrationSettings::applyProfileObject(const juce::DynamicObject& obj, int fileVersion,
                                             bool notify)
{
    bool migrated = false;
    for (auto& p : params)
    {
        if (! obj.hasProperty(juce::Identifier(p.id)))
            continue;

        const float raw   = (float) obj.getProperty(juce::Identifier(p.id));
        const float value = abd::calibration::migration::migrateValue(p.id, raw, fileVersion);
        migrated          = migrated || (value != raw);
        p.currentValue    = value;
    }

    // v4: un perfil anterior al reparto por modelo solo trae el id base.
    // El motor lee las copias `_J6/_J60/_J106`, asi que sin esta herencia
    // el valor guardado se quedaria en la base y cada modelo caeria en el
    // default: las entradas nuevas ocultarian la calibracion del usuario.
    const bool inherited = inheritLegacyModelCopies(
        [&obj](const std::string& id) { return obj.hasProperty(juce::Identifier(id)); },
        fileVersion, notify);

    // v5: el fichero manda; si no trae `_tables` no hay tablas personalizadas y
    // las de fabrica vuelven a aplicarse. La carga es tolerante: una tabla rota
    // se descarta y se aplica el resto del bloque.
    {
        const bool hasTables     = obj.hasProperty(kTablesKey);
        const auto* tablesObject = hasTables ? obj.getProperty(kTablesKey).getDynamicObject()
                                             : nullptr;

        StagedCustomTables staged;
        readCustomTables(tablesObject, staged); // el diagnostico se ignora: load() es tolerante
        applyStagedTables(staged, true);
    }

    if (obj.hasProperty("_strings"))
    {
        auto* strObj = obj.getProperty("_strings").getDynamicObject();
        if (strObj != nullptr && strObj->hasProperty("libraryPath"))
            libraryPath = strObj->getProperty("libraryPath").toString().toStdString();
    }

    return migrated || inherited;
}

bool CalibrationSettings::loadBackupProfile()
{
    const juce::File config(getConfigFile());
    const juce::File backup = config.getSiblingFile(config.getFileName() + ".bak");
    if (! backup.existsAsFile())
        return false;

    const auto text = backup.loadFileAsString();
    const auto json = juce::JSON::parse(text);
    auto* obj       = json.getDynamicObject();
    if (obj == nullptr)
    {
        juce::Logger::writeToLog("[JUNiO] El backup del calibration.json tampoco es valido: "
                                 + backup.getFullPathName());
        return false;
    }

    const int fileVersion = profileVersionOf(*obj);

    // Si el backup es de una version futura, al aceptarlo hay que conservar su
    // version y las claves que esta build no entiende, igual que el principal.
    if (fileVersion > JunoConstants::kCurrentCalibrationVersion)
        futureProfileJson = text.toStdString();
    else
        futureProfileJson.clear();

    applyProfileObject(*obj, fileVersion, false);

    juce::Logger::writeToLog("[JUNiO] calibration.json ilegible; backup cargado en memoria: "
                             + backup.getFullPathName());
    return true;
}

bool CalibrationSettings::acceptRecoveredProfile()
{
    // La decision es explicita: `save(true)` escribe aunque el perfil siga
    // marcado como ilegible y solo levanta el bloqueo si la escritura funciona.
    return save(true);
}

void CalibrationSettings::load()
{
    unreadableProfileState = UnreadableProfileState::none;

    juce::File f(getConfigFile());
    if (!f.existsAsFile())
    {
        rememberProfileText({});
        futureProfileJson.clear();
        return;
    }

    const auto text = f.loadFileAsString();
    auto json = juce::JSON::parse(text);
    if (auto* obj = json.getDynamicObject())
    {
        rememberProfileText(text.toStdString());

        // Convencion de backup: `calibration.json.bak` es la copia del ultimo
        // perfil valido, usada por `loadBackupProfile()` si el principal queda
        // ilegible. Se crea aqui solo si no existe ya, para no pisar la
        // rotacion que hace `save()` (que conserva el perfil anterior al
        // reemplazar). Best-effort: un fallo no impide cargar.
        auto bak = f.getSiblingFile(f.getFileName() + ".bak");
        if (!bak.existsAsFile())
            (void) f.copyFileTo(bak);

        // Un fichero sin `_version` es anterior al versionado de perfiles.
        const int fileVersion = profileVersionOf(*obj);

        // Guardia de version futura: un perfil de un build mas nuevo no se
        // reescribe como la version actual. Se conserva su texto para que
        // `save()` escriba encima sin perder `_version` ni claves que esta
        // build no entiende (incluidas las de `_tables`).
        if (fileVersion > JunoConstants::kCurrentCalibrationVersion)
            futureProfileJson = text.toStdString();
        else
            futureProfileJson.clear();

        // Se deja el perfil ya en la version actual para no volver a migrarlo
        // (y se guarda aqui, no dentro del bucle, para no perder `_strings` ni el
        // `_version` recien subido a v5).
        const bool needsSave = applyProfileObject(*obj, fileVersion, false);
        if (needsSave)
        {
            if (!save())
                juce::Logger::writeToLog(
                    "[JUNiO] No se pudo guardar el calibration.json migrado.");
        }
    }
    else
    {
        // Un perfil ilegible no se puede reescribir sin perder la unica copia:
        // se aparta antes de que el destructor deje los defaults encima. El
        // texto corrupto es la base hasta que el usuario decida: si la
        // cuarentena no pudo moverlo, no cuenta como cambio externo.
        rememberProfileText(text.toStdString());
        futureProfileJson.clear();
        const bool fileRemains = quarantineUnreadableProfile(getConfigFile());

        // Se intenta el backup que el usuario tenga al lado. Si vale, queda en
        // memoria; si no, quedan los defaults. En ambos casos no se guarda
        // nada hasta que el usuario acepte explicitamente el estado recuperado.
        loadBackupProfile();
        unreadableProfileState = fileRemains ? UnreadableProfileState::fileRemains
                                             : UnreadableProfileState::quarantined;
    }
}

bool CalibrationSettings::save(bool force)
{
    // Con un perfil ilegible apartado no se escriben defaults encima de la
    // unica copia hasta que el usuario decida (`acceptRecoveredProfile()`) o
    // fuerce la escritura explicitamente.
    if (unreadableProfileState != UnreadableProfileState::none && ! force)
        return false;

    // Otra instancia del plugin (u otro editor) puede haber guardado este mismo
    // calibration.json desde nuestra ultima lectura. Sin `force` no se pisa:
    // se avisa una vez y se devuelve false, dejando intacto el fichero ajeno y
    // el estado local en memoria. `load()` adopta lo externo.
    if (! force && hasExternalChange())
    {
        if (! externalChangeNotified)
        {
            externalChangeNotified = true;
            juce::Logger::writeToLog(
                "[JUNiO] calibration.json cambio en otra instancia; no se sobrescribe. "
                "Recarga el perfil o usa save(true) para pisarlo.");

            if (onExternalChangeCallback != nullptr)
                onExternalChangeCallback();
        }

        return false;
    }

    // Con guardia de version futura se escribe sobre el arbol del fichero: su
    // `_version` y las claves que esta build no entiende se conservan. Sin
    // guardia se parte de un objeto vacio, como siempre.
    juce::DynamicObject::Ptr obj;
    if (! futureProfileJson.empty())
    {
        const auto base = juce::JSON::parse(juce::String(futureProfileJson));
        if (auto* baseObj = base.getDynamicObject())
            obj = baseObj;
    }

    if (obj == nullptr)
        obj = new juce::DynamicObject();

    writeActiveParamValues(*obj);

    // Version del formato. v3 migro el default antiguo de chorusDelayI (3.2 ms);
    // v4 hereda en las copias por modelo el valor unico de los perfiles viejos;
    // v5 persiste las tablas personalizadas bajo `_tables`. La guardia solo
    // existe con una `_version` futura, asi que si esta puesta el arbol ya trae
    // la suya y no se degrada a la actual.
    if (futureProfileJson.empty())
        obj->setProperty("_version", JunoConstants::kCurrentCalibrationVersion);

    // v5: tablas personalizadas. Con guardia se actualizan encima del bloque
    // del fichero: se conservan las tablas y los campos de una version futura,
    // y las entradas conocidas que no estan activas se dejan como vinieran.
    writeActiveTablesBlock(*obj);

    // Save string properties: se conservan las claves desconocidas de `_strings`
    // y solo se actualiza la ruta que esta version conoce.
    juce::DynamicObject::Ptr strObj;
    if (auto* existingStrings = obj->getProperty("_strings").getDynamicObject())
        strObj = existingStrings;
    else
        strObj = new juce::DynamicObject();

    strObj->setProperty("libraryPath", juce::String(libraryPath));
    obj->setProperty("_strings", juce::var(strObj.get()));

    const juce::String text = juce::JSON::toString(juce::var(obj.get()));

    juce::File f(getConfigFile());

    // P2: un destructor o un setValue sin efecto no reescriben 150 KB ni
    // cambian la fecha del perfil. La comparacion es contra la ultima version
    // leida o escrita; si el fichero desaparecio, se vuelve a escribir.
    if (text.toStdString() == lastSavedJson && f.existsAsFile())
        return true;

    f.getParentDirectory().createDirectory();

    // Convencion de backup: antes de reemplazar, el perfil actual se copia a
    // `calibration.json.bak` (ultimo perfil valido), para que `load()` pueda
    // recuperarlo si el nuevo queda ilegible. Solo si la ruta no esta ocupada
    // por un perfil ilegible (si no, se machacaria la unica copia buena).
    // Es best-effort: no poder copiarlo no impide guardar.
    if (f.existsAsFile() && unreadableProfileState != UnreadableProfileState::fileRemains)
        (void) f.copyFileTo(f.getSiblingFile(f.getFileName() + ".bak"));

    if (!f.replaceWithText(text))
        return false;

    rememberProfileText(text.toStdString());
    unreadableProfileState = UnreadableProfileState::none;
    ++profileWriteCount;
    return true;
}

void CalibrationSettings::setLibraryPath(const std::string& path)
{
    libraryPath = path;
    save();
}

void CalibrationSettings::resetToDefaults()
{
    for (auto& p : params)
    {
        p.currentValue = p.defaultValue;
        if (onChangeCallback) onChangeCallback(p.id, p.currentValue);
    }
    save();
}

void CalibrationSettings::clearCustomDacTable()
{
    if (!hasCustomDacTable) return;
    publishActive(dacTableSequence, hasCustomDacTable, false);
    save();
}

void CalibrationSettings::clearCustomVcaTable()
{
    if (!hasCustomVcaTable) return;
    publishActive(vcaTableSequence, hasCustomVcaTable, false);
    save();
}

void CalibrationSettings::clearCustomLfoSpeedTable()
{
    if (!hasCustomLfoSpeedTable) return;
    publishActive(lfoSpeedTableSequence, hasCustomLfoSpeedTable, false);
    save();
}

void CalibrationSettings::clearCustomLfoRampTable()
{
    if (!hasCustomLfoRampTable) return;
    publishActive(lfoRampTableSequence, hasCustomLfoRampTable, false);
    save();
}

void CalibrationSettings::clearCustomSubLevelTable()
{
    if (!hasCustomSubLevelTable) return;
    publishActive(subLevelTableSequence, hasCustomSubLevelTable, false);
    save();
}

void CalibrationSettings::resetParam(const std::string& id)
{
    auto it = idToIndex.find(id);
    if (it != idToIndex.end())
    {
        params[it->second].currentValue = params[it->second].defaultValue;
        if (onChangeCallback) onChangeCallback(id, params[it->second].currentValue);
        save();
    }
}

void CalibrationSettings::resetCategory(const std::string& category)
{
    for (auto& p : params)
    {
        if (p.category == category)
        {
            p.currentValue = p.defaultValue;
            if (onChangeCallback) onChangeCallback(p.id, p.currentValue);
        }
    }
    save();
}

Cal::ProfileImportResult CalibrationSettings::importProfile(const std::string& path)
{
    const auto fail = [](Cal::ProfileImportResult::Code code, const std::string& detail)
    {
        Cal::ProfileImportResult result;
        result.code   = code;
        result.detail = detail;
        return result;
    };

    juce::File file(path);
    if (! file.existsAsFile())
        return fail(Cal::ProfileImportResult::Code::fileNotFound, "el fichero no existe");

    const auto text = file.loadFileAsString();
    const auto json = juce::JSON::parse(text);
    auto* rootObj   = json.getDynamicObject();
    if (rootObj == nullptr)
        return fail(Cal::ProfileImportResult::Code::invalidJson,
                    "el fichero no es un objeto JSON");

    // Un perfil de otro modelo no se aplica ni a medias. En los builds de un
    // solo modelo es un rechazo; en Super Six se conserva el cambio de perfil
    // de siempre, pero solo cuando el modelo declarado se reconoce.
    int profileToSwitch = -1;

    if (rootObj->hasProperty("__metadata__"))
    {
        auto* metaObj = rootObj->getProperty("__metadata__").getDynamicObject();
        if (metaObj == nullptr)
            return fail(Cal::ProfileImportResult::Code::invalidJson,
                        "\"__metadata__\" no es un objeto");

        if (metaObj->hasProperty("model"))
        {
            const auto modelVar = metaObj->getProperty("model");
            if (! modelVar.isString())
                return fail(Cal::ProfileImportResult::Code::modelMismatch,
                            "\"model\" no es texto");

            const juce::String fileModel = modelVar.toString();
            const std::string currentName = currentModelName(getValue("calibrationProfile"));

            if (fileModel != "Juno-6" && fileModel != "Juno-60" && fileModel != "Juno-106")
                return fail(Cal::ProfileImportResult::Code::modelMismatch,
                            "modelo desconocido: " + fileModel.toStdString());

            if (fileModel != juce::String(currentName))
            {
#if defined(COMPILING_JUNO106) || defined(COMPILING_JUNO60) || defined(COMPILING_JUNO6) || defined(JUNO_TEST_SINGLE_MODEL)
                return fail(Cal::ProfileImportResult::Code::modelMismatch,
                            "el perfil es para " + fileModel.toStdString()
                                + " y este build es " + currentName);
#else
                profileToSwitch = fileModel == "Juno-6" ? 0 : (fileModel == "Juno-60" ? 1 : 2);
#endif
            }
        }
    }

    // `_tables` se valida entero antes de tocar el estado: una tabla truncada,
    // con tipos raros o con un valor fuera de rango rechaza el import completo.
    const bool importedTables = rootObj->hasProperty(kTablesKey);
    const auto* tablesObject  = importedTables
                                   ? rootObj->getProperty(kTablesKey).getDynamicObject()
                                   : nullptr;

    if (importedTables && tablesObject == nullptr)
        return tableFailure(Cal::ProfileImportResult::Code::invalidTable, "", -1,
                            "\"_tables\" no es un objeto");

    StagedCustomTables staged;
    if (const auto tableResult = readCustomTables(tablesObject, staged); ! tableResult.ok())
        return tableResult;

    // Foto del estado: si el guardado falla se restaura entero, porque un
    // import a medias seria peor que un import rechazado.
    const auto previousFutureJson = futureProfileJson;
    std::vector<float> previousValues;
    previousValues.reserve(params.size());
    for (const auto& p : params)
        previousValues.push_back(p.currentValue);

    const auto previousDacTable      = customDacTable;
    const auto previousVcaTable      = customVcaTable;
    const auto previousLfoSpeedTable = customLfoSpeedTable;
    const auto previousLfoRampTable  = customLfoRampTable;
    const auto previousSubLevelTable = customSubLevelTable;
    const bool previousDacActive      = hasCustomDacTable;
    const bool previousVcaActive      = hasCustomVcaTable;
    const bool previousLfoSpeedActive = hasCustomLfoSpeedTable;
    const bool previousLfoRampActive  = hasCustomLfoRampTable;
    const bool previousSubLevelActive = hasCustomSubLevelTable;

    if (profileToSwitch >= 0)
    {
        // Sin notificar ni guardar aqui: el cierre avisa de lo cambiado y guarda
        // una sola vez, con las tablas ya aplicadas.
        setValue("calibrationProfile", (float) profileToSwitch, false);
        juce::Logger::writeToLog("[JUNiO] Calibration import auto-switched profile to: "
                                 + juce::String(currentModelName(getValue("calibrationProfile"))));
    }

    // Tambien los perfiles exportados pueden venir de una version anterior.
    const int fileVersion = profileVersionOf(*rootObj);

    // Un perfil importado de una version futura se adopta como arbol base, igual
    // que en `load()`: al guardar se conservan su `_version` y las claves que
    // esta build no entiende. Sin esto el import reescribiria el perfil local
    // como la version actual y descartaria en silencio lo que no conoce.
    if (fileVersion > JunoConstants::kCurrentCalibrationVersion)
        futureProfileJson = text.toStdString();

    // Aplicar sin notificar evita reescribir el JSON una vez por parametro; el
    // aviso final sale solo si el import se puede guardar.
    for (auto& p : params)
    {
        if (! rootObj->hasProperty(juce::Identifier(p.id)))
            continue;

        const float raw = (float) rootObj->getProperty(juce::Identifier(p.id));
        p.currentValue  = abd::calibration::migration::migrateValue(p.id, raw, fileVersion);
    }

    // v4: mismo criterio que en `load()` para los perfiles importados.
    inheritLegacyModelCopies(
        [rootObj](const std::string& id) { return rootObj->hasProperty(juce::Identifier(id)); },
        fileVersion, false);

    // v5: solo se tocan las tablas que el perfil menciona; las ausentes se
    // conservan. `_tables` ya paso la validacion, asi que aqui no hay sorpresas.
    applyStagedTables(staged, false);

    // Se intenta guardar siempre que el import se acepta, aunque el perfil no
    // cambie ningun valor: puede haber cambios anteriores sin guardar (un
    // save() fallido) y el disco no reflejaria el estado actual. Si de verdad
    // no hay nada que escribir, save() contesta true sin tocar el fichero. Con
    // un cambio externo pendiente tambien un import sin cambios es saveFailed:
    // save() no pisa el fichero ajeno y el disco no refleja este estado.
    if (! save())
    {
        futureProfileJson = previousFutureJson;

        for (size_t i = 0; i < params.size(); ++i)
            params[i].currentValue = previousValues[i];

        publishTable(dacTableSequence, customDacTable, hasCustomDacTable,
                     previousDacTable, previousDacActive);
        publishTable(vcaTableSequence, customVcaTable, hasCustomVcaTable,
                     previousVcaTable, previousVcaActive);
        publishTable(lfoSpeedTableSequence, customLfoSpeedTable, hasCustomLfoSpeedTable,
                     previousLfoSpeedTable, previousLfoSpeedActive);
        publishTable(lfoRampTableSequence, customLfoRampTable, hasCustomLfoRampTable,
                     previousLfoRampTable, previousLfoRampActive);
        publishTable(subLevelTableSequence, customSubLevelTable, hasCustomSubLevelTable,
                     previousSubLevelTable, previousSubLevelActive);

        return fail(Cal::ProfileImportResult::Code::saveFailed,
                    hasExternalChange()
                        ? "otra instancia cambio el calibration.json; no se sobrescribe"
                        : "no se pudo guardar el perfil importado");
    }

    // El DSP se entera despues del guardado: si el import se rechaza, nadie vio
    // valores que nunca llegaron a disco.
    if (onChangeCallback)
        for (size_t i = 0; i < params.size(); ++i)
            if (params[i].currentValue != previousValues[i])
                onChangeCallback(params[i].id, params[i].currentValue);

    return {};
}

bool CalibrationSettings::loadFromPath(const std::string& path)
{
    return importProfile(path).ok();
}

bool CalibrationSettings::saveToPath(const std::string& path)
{
    juce::File file(path);
    juce::DynamicObject::Ptr rootObj = new juce::DynamicObject();

    // Create metadata
    juce::DynamicObject::Ptr metaObj = new juce::DynamicObject();
    metaObj->setProperty("app", "ABDJUNiO601");

    metaObj->setProperty("model", juce::String(currentModelName(getValue("calibrationProfile"))));
    metaObj->setProperty("calibrationProfile", getValue("calibrationProfile"));

    rootObj->setProperty("__metadata__", juce::var(metaObj));
    // Version del formato, para que un perfil exportado tambien se pueda migrar.
    rootObj->setProperty("_version", JunoConstants::kCurrentCalibrationVersion);

    writeActiveParamValues(*rootObj);
    writeActiveTablesBlock(*rootObj);

    return file.replaceWithText(juce::JSON::toString(juce::var(rootObj.get())));
}

float CalibrationSettings::getDacHz(int index) const
{
    if (index < 0) index = 0;
    if (index > 4095) index = 4095;

    // Lectura validada: el hilo de audio nunca ve la tabla a medio importar.
    return readPublished(dacTableSequence, customDacTable, hasCustomDacTable, (std::size_t) index,
                         [index] { return static_cast<float>(getDacHzTable()[index]); });
}

bool CalibrationSettings::importDacTableCsv(const std::string& path)
{
    // Copia previa: si el perfil no se puede guardar se republica tal cual.
    const auto previous  = customDacTable;
    const bool wasActive = hasCustomDacTable;

    return importIndexedCsvTable(
        juce::File(path), 4096, parseDacHz, previous, wasActive,
        [this](const std::array<float, 4096>& values, bool active) {
            publishTable(dacTableSequence, customDacTable, hasCustomDacTable, values, active);
        },
        [this] { return save(); });
}

bool CalibrationSettings::exportDacTableCsv(const std::string& path)
{
    const auto* factory = getDacHzTable();

    return writeIndexedCsv(path, "DAC_Code,Frequency_Hz", 4096, [this, factory](int i) {
        return hasCustomDacTable ? customDacTable[(size_t) i]
                                 : static_cast<float>(factory[i]);
    });
}

float CalibrationSettings::getVcaGain(int index) const
{
    if (index < 0) index = 0;
    if (index > 255) index = 255;

    return readPublished(vcaTableSequence, customVcaTable, hasCustomVcaTable, (std::size_t) index,
                         [index] { return kr106::kVCATableHW[(std::size_t) index]; });
}

bool CalibrationSettings::importVcaTableCsv(const std::string& path)
{
    const auto previous  = customVcaTable;
    const bool wasActive = hasCustomVcaTable;

    return importIndexedCsvTable(
        juce::File(path), 256, parseVcaGain, previous, wasActive,
        [this](const std::array<float, 256>& values, bool active) {
            publishTable(vcaTableSequence, customVcaTable, hasCustomVcaTable, values, active);
        },
        [this] { return save(); });
}

bool CalibrationSettings::exportVcaTableCsv(const std::string& path)
{
    return writeIndexedCsv(path, "Index,Gain", 256, [this](int i) {
        return hasCustomVcaTable ? customVcaTable[(size_t) i] : kr106::kVCATableHW[(size_t) i];
    });
}

// The LFO speed (0x0C60) and delay-ramp (0x0B30) tables live in
// Source/Core/LfoTables.cpp as the single source of truth (FW.8).
// This class only stores optional CSV overrides on top of them.

// hardware-measured dcoSubLevel_j106
static constexpr float kDefaultSubLevelTbl[11] = {
    0.00154f, 0.01251f, 0.10875f, 0.22125f, 0.33576f, 0.45206f,
    0.55750f, 0.67178f, 0.78447f, 0.91132f, 1.00000f};

uint16_t CalibrationSettings::getLfoSpeedCoeff(int index) const
{
    if (index < 0) index = 0;
    if (index > 127) index = 127;
    return readPublished(lfoSpeedTableSequence, customLfoSpeedTable, hasCustomLfoSpeedTable,
                         (std::size_t) index, [index] { return LfoTables::getLfoSpeedCoeff(index); });
}

bool CalibrationSettings::importLfoSpeedTableCsv(const std::string& path)
{
    const auto previous  = customLfoSpeedTable;
    const bool wasActive = hasCustomLfoSpeedTable;

    return importIndexedCsvTable(
        juce::File(path), 128, parseUnsigned16, previous, wasActive,
        [this](const std::array<uint16_t, 128>& values, bool active) {
            publishTable(lfoSpeedTableSequence, customLfoSpeedTable, hasCustomLfoSpeedTable,
                         values, active);
        },
        [this] { return save(); });
}

bool CalibrationSettings::exportLfoSpeedTableCsv(const std::string& path)
{
    return writeIndexedCsv(path, "Index,Coeff", 128, [this](int i) {
        return hasCustomLfoSpeedTable ? customLfoSpeedTable[(size_t) i]
                                      : LfoTables::kDefaultLfoSpeedTbl[(size_t) i];
    });
}

uint16_t CalibrationSettings::getLfoRampIncrement(int index) const
{
    if (index < 0) index = 0;
    if (index > 7) index = 7;
    return readPublished(lfoRampTableSequence, customLfoRampTable, hasCustomLfoRampTable,
                         (std::size_t) index, [index] { return LfoTables::getLfoRampIncrement(index); });
}

bool CalibrationSettings::importLfoRampTableCsv(const std::string& path)
{
    const auto previous  = customLfoRampTable;
    const bool wasActive = hasCustomLfoRampTable;

    return importIndexedCsvTable(
        juce::File(path), 8, parseUnsigned16, previous, wasActive,
        [this](const std::array<uint16_t, 8>& values, bool active) {
            publishTable(lfoRampTableSequence, customLfoRampTable, hasCustomLfoRampTable,
                         values, active);
        },
        [this] { return save(); });
}

bool CalibrationSettings::exportLfoRampTableCsv(const std::string& path)
{
    return writeIndexedCsv(path, "Index,Increment", 8, [this](int i) {
        return hasCustomLfoRampTable ? customLfoRampTable[(size_t) i]
                                     : LfoTables::kDefaultLfoRampTbl[(size_t) i];
    });
}

float CalibrationSettings::getSubLevel(int index) const
{
    if (index < 0) index = 0;
    if (index > 10) index = 10;
    return readPublished(subLevelTableSequence, customSubLevelTable, hasCustomSubLevelTable,
                         (std::size_t) index, [index] { return kDefaultSubLevelTbl[index]; });
}

bool CalibrationSettings::importSubLevelTableCsv(const std::string& path)
{
    const auto previous  = customSubLevelTable;
    const bool wasActive = hasCustomSubLevelTable;

    return importIndexedCsvTable(
        juce::File(path), 11, parseSubLevel, previous, wasActive,
        [this](const std::array<float, 11>& values, bool active) {
            publishTable(subLevelTableSequence, customSubLevelTable, hasCustomSubLevelTable,
                         values, active);
        },
        [this] { return save(); });
}

bool CalibrationSettings::exportSubLevelTableCsv(const std::string& path)
{
    return writeIndexedCsv(path, "Index,Level", 11, [this](int i) {
        return hasCustomSubLevelTable ? customSubLevelTable[(size_t) i]
                                      : kDefaultSubLevelTbl[(size_t) i];
    });
}
