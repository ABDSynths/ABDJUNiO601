#pragma once
#include "CalibrationParam.h"
#include <LutDSP/VoiceDispersionModel.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace juce
{
class DynamicObject;
}

namespace Cal
{
/** Diagnostico de la importacion de un perfil. `code` distingue el motivo para
    que la UI no tenga que adivinar con un bool; `table` es la clave de
    `_tables` afectada ("dacHz", "vcaGain", "lfoSpeed", "lfoRamp",
    "subLevel") e `index` la posicion del valor rechazado (-1 si el fallo no
    senala un valor concreto). */
struct ProfileImportResult
{
    enum class Code
    {
        ok,
        fileNotFound,
        invalidJson,
        modelMismatch,
        invalidTable,
        valueOutOfRange,
        saveFailed
    };

    Code code = Code::ok;
    std::string table;
    int index = -1;
    std::string detail;

    bool ok() const { return code == Code::ok; }
};

/** Identificador estable del codigo, para logs y para el JSON que ve la UI. */
inline const char* toString(ProfileImportResult::Code code)
{
    switch (code)
    {
        case ProfileImportResult::Code::ok:              return "ok";
        case ProfileImportResult::Code::fileNotFound:    return "file_not_found";
        case ProfileImportResult::Code::invalidJson:     return "invalid_json";
        case ProfileImportResult::Code::modelMismatch:   return "model_mismatch";
        case ProfileImportResult::Code::invalidTable:    return "invalid_table";
        case ProfileImportResult::Code::valueOutOfRange: return "value_out_of_range";
        case ProfileImportResult::Code::saveFailed:      return "save_failed";
    }

    return "unknown";
}
} // namespace Cal

class CalibrationSettings
{
public:
    /** `loadUserConfig=false` y `persistOnDestroy=false` permiten probar la
        resolucion por modelo sin leer ni escribir el calibration.json del usuario. */
    explicit CalibrationSettings(bool loadUserConfig = true, bool persistOnDestroy = true);
    virtual ~CalibrationSettings();

    float getValue(const std::string& id) const;
    float getValueForModel(const std::string& id, int model) const;
    void setValue(const std::string& id, float value, bool notify = true);

    Cal::CalibrationParam* getParam(const std::string& id);
    const std::vector<Cal::CalibrationParam>& getAllParams() const { return params; }

    void load();

    /** true si `load()` encontro un calibration.json ilegible: el fichero se
        aparto como corrupto y el guardado queda bloqueado hasta que el usuario
        decida. Asi el destructor no escribe defaults encima de la unica copia
        buena que pudiera quedar. */
    bool hasUnreadableProfile() const
    {
        return unreadableProfileState != UnreadableProfileState::none;
    }

    /** El usuario decide quedarse con el estado en memoria (el backup cargado
        o, si no habia, los defaults) y guardarlo en la ruta del perfil. Fuerza
        la escritura; si falla, el bloqueo se mantiene. */
    bool acceptRecoveredProfile();

    /** Escribe el perfil del usuario y dice si lo consiguio. No reescribe el
        fichero si el estado serializa igual que la ultima version guardada, y
        si la escritura falla el fichero anterior queda intacto.

        Si desde la ultima lectura otra instancia guardo el calibration.json,
        no lo pisa: devuelve false, avisa una vez por
        `setOnExternalChangeCallback` y deja intacto el fichero ajeno. Para
        adoptar el perfil externo se llama a `load()`; para imponer el estado
        local a proposito, `save(true)`. */
    bool save(bool force = false);

    /** true si el calibration.json en disco ya no coincide con el ultimo que
        esta instancia leyo o escribio (otra instancia lo guardo). */
    bool hasExternalChange() const;
    void resetToDefaults();
    void resetParam(const std::string& id);
    void resetCategory(const std::string& category);
    void hardResetToProfile(int profile);

    // External file support
    /** Importa un perfil completo de forma atomica: valida el modelo y todo
        `_tables` (forma, tipos, longitud y rango) antes de tocar el estado. Si
        algo falla no aplica nada: ni parametros, ni tablas, ni guardado. */
    Cal::ProfileImportResult importProfile(const std::string& path);

    /** Compatibilidad: true solo cuando `importProfile()` termina en `ok`. */
    bool loadFromPath(const std::string& path);
    bool saveToPath(const std::string& path);

    // DAC Table CSV Support
    bool importDacTableCsv(const std::string& path);
    bool exportDacTableCsv(const std::string& path);
    float getDacHz(int index) const;

    // Overrides de tabla (esquema v5): `save()` los guarda en calibration.json
    // bajo `_tables` y `load()` los restaura; sin override mandan las tablas de
    // fabrica. El bloque solo aparece si hay alguna tabla activa.
    std::array<float, 4096> customDacTable;
    bool hasCustomDacTable = false;

    // VCA Table CSV Support
    bool importVcaTableCsv(const std::string& path);
    bool exportVcaTableCsv(const std::string& path);
    float getVcaGain(int index) const;

    std::array<float, 256> customVcaTable;
    bool hasCustomVcaTable = false;

    // LFO Speed Table CSV (128 entries — ROM uPD7811G 0C60_lfoSpeedTbl).
    // Defaults come from LfoTables (single source, FW.8).
    bool importLfoSpeedTableCsv(const std::string& path);
    bool exportLfoSpeedTableCsv(const std::string& path);
    uint16_t getLfoSpeedCoeff(int index) const; // index 0..127

    std::array<uint16_t, 128> customLfoSpeedTable;
    bool hasCustomLfoSpeedTable = false;

    // LFO Ramp table CSV (8 entries — ROM 0B30_LfoDelayRampTbl).
    bool importLfoRampTableCsv(const std::string& path);
    bool exportLfoRampTableCsv(const std::string& path);
    uint16_t getLfoRampIncrement(int index) const; // index 0..7

    std::array<uint16_t, 8> customLfoRampTable;
    bool hasCustomLfoRampTable = false;

    // Sub-Osc Level Curve CSV (11 points — dcoSubLevel_j106, hardware-measured)
    bool importSubLevelTableCsv(const std::string& path);
    bool exportSubLevelTableCsv(const std::string& path);
    float getSubLevel(int index) const; // index 0..10

    std::array<float, 11> customSubLevelTable;
    bool hasCustomSubLevelTable = false;

    // Desactiva la tabla personalizada indicada sin tocar el resto del estado.
    // Elimina la entrada correspondiente de `_tables` y persiste; la proxima
    // carga vuelve a mandar las tablas de fabrica para ese recurso.
    void clearCustomDacTable();
    void clearCustomVcaTable();
    void clearCustomLfoSpeedTable();
    void clearCustomLfoRampTable();
    void clearCustomSubLevelTable();

    // Library path string (serialized separately from float params)
    void setLibraryPath(const std::string& path);
    std::string getLibraryPath() const { return libraryPath; }

    // Callback for real-time DSP updates
    using OnChangeCallback = std::function<void(std::string, float)>;
    void setOnChangeCallback(OnChangeCallback cb) { onChangeCallback = cb; }

    /** Aviso unico al detectar que otra instancia cambio el calibration.json.
        No se llama si la escritura se fuerza con `save(true)`. */
    using OnExternalChangeCallback = std::function<void()>;
    void setOnExternalChangeCallback(OnExternalChangeCallback cb)
    {
        onExternalChangeCallback = cb;
    }

    // Shared stochastic voice dispersion model (ABDSharedCode::LutDSP)
    abd::lutdsp::VoiceDispersionModel<6> sharedDispersion;

protected:
    /** Fichero que usan `load()` y `save()`. Es virtual para que una subclase
        pueda apuntar a otro perfil (los tests usan ficheros temporales); la
        API publica no expone ninguna ruta de test y el binario siempre usa el
        perfil del usuario. Si una subclase activa `loadUserConfig`, la carga
        del constructor se resuelve en la version base (no hay despacho virtual
        mientras se construye). */
    virtual std::string getConfigFile() const;

    /** Escrituras efectivas del perfil. Las pruebas comprueban con el que un
        import no guarda mas de una vez; el DSP no lo usa. */
    int profileWriteCount = 0;

private:
    /** Secuencia de publicacion de una tabla de calibracion (patron seqlock).
        El hilo de mensajes es el unico que escribe estas tablas: invalida la
        secuencia, copia valores y flag, y la vuelve a publicar. Los getters que
        usa el hilo de audio leen entre las dos marcas, asi que nunca ven media
        tabla nueva mezclada con media vieja (ni un import a medio copiar). */
    struct TableSequence
    {
        std::atomic<unsigned> ticket { 0 };

        void beginWrite() noexcept { ticket.fetch_add(1, std::memory_order_acq_rel); }
        void endWrite() noexcept { ticket.fetch_add(1, std::memory_order_release); }
        unsigned load() const noexcept { return ticket.load(std::memory_order_acquire); }
        static bool isValid(unsigned value) noexcept { return (value & 1u) == 0u; }
    };

    TableSequence dacTableSequence;
    TableSequence vcaTableSequence;
    TableSequence lfoSpeedTableSequence;
    TableSequence lfoRampTableSequence;
    TableSequence subLevelTableSequence;

    /** Publica la tabla y su flag de activacion juntos: cualquier lector ve la
        tabla anterior completa o la nueva completa. */
    template <typename T, std::size_t N>
    static void publishTable(TableSequence& sequence, std::array<T, N>& table, bool& active,
                             const std::array<T, N>& values, bool isActive)
    {
        sequence.beginWrite();
        table  = values;
        active = isActive;
        sequence.endWrite();
    }

    /** Cambia solo el flag, dentro de la misma secuencia. */
    static void publishActive(TableSequence& sequence, bool& active, bool isActive) noexcept
    {
        sequence.beginWrite();
        active = isActive;
        sequence.endWrite();
    }

    /** Aplica una tabla de `_tables`: ausente no toca nada, desactivada apaga
        la tabla y activada sustituye sus valores. */
    template <typename T, std::size_t N>
    static void applyTable(TableSequence& sequence, std::array<T, N>& table, bool& active,
                           const std::array<T, N>& staged, bool present, bool enabled)
    {
        if (! present)
            return;

        if (enabled)
            publishTable(sequence, table, active, staged, true);
        else
            publishActive(sequence, active, false);
    }

    /** Lee un valor de una tabla publicada: el de la tabla si esta activa, el de
        `factory` si no, pero solo si la secuencia no cambio durante la lectura.
        Si un import esta en curso y no acaba en unos pocos intentos, cae a
        `factory` (un estado valido) en vez de dejar el hilo de audio esperando. */
    template <typename T, std::size_t N, typename Factory>
    static T readPublished(const TableSequence& sequence, const std::array<T, N>& table,
                           const bool& active, std::size_t index, Factory&& factory)
    {
        // Un import mantiene la secuencia invalida solo durante la copia de la
        // tabla (16 KB en la DAC), asi que en la practica basta un reintento.
        // El limite evita que el hilo de audio espere para siempre si el hilo
        // de mensajes queda desalojado a mitad de la publicacion.
        constexpr int kAttempts = 1024;

        for (int attempt = 0; attempt < kAttempts; ++attempt)
        {
            const unsigned before = sequence.load();
            if (! TableSequence::isValid(before))
                continue;

            const T value = active ? table[index] : static_cast<T>(factory());
            if (sequence.load() == before)
                return value;
        }

        return static_cast<T>(factory());
    }

    /** Aplica las tablas leidas de `_tables`. `resetAbsent` distingue la carga
        del perfil del usuario (el fichero manda: una tabla ausente vuelve a
        fabrica) del import de un perfil (solo se tocan las mencionadas). */
    template <typename Staged>
    void applyStagedTables(const Staged& staged, bool resetAbsent);

    bool persistOnDestroy = true;
    std::string libraryPath;
    std::vector<Cal::CalibrationParam> params;
    std::map<std::string, int> idToIndex;
    OnChangeCallback onChangeCallback;
    OnExternalChangeCallback onExternalChangeCallback;

    void buildParameterList();

    bool externalChangeNotified = false;

    /** true cuando `lastSavedJson` refleja una lectura o escritura propia. Un
        objeto recien creado no tiene base contra la que comparar. */
    bool profileStateKnown = false;

    /** Texto del ultimo perfil leido o escrito. Es la base de dos decisiones:
        `save()` no toca el disco si serializa igual, y `hasExternalChange()`
        compara el contenido actual contra el para detectar otra instancia. */
    std::string lastSavedJson;

    void rememberProfileText(const std::string& text);

    /** Texto del calibration.json cuando declara una `_version` posterior a la
        actual: `save()` parte de ese arbol para conservar la version y las
        claves que esta build no entiende, en vez de degradarlo a la actual.
        Vacio cuando no hay guardia de version futura. */
    std::string futureProfileJson;

    /** Aparta a un `.corrupt-<fecha>.bak` un calibration.json que no se puede
        parsear, para que el `save()` posterior no borre la unica copia que el
        usuario tenia. Devuelve true si el texto ilegible sigue ocupando la ruta
        (solo se pudo copiar, o no se pudo apartar). */
    bool quarantineUnreadableProfile(const std::string& path);

    /** Aplica al estado un perfil ya parseado (parametros, herencia v4, tablas
        y `_strings`) sin guardar. Devuelve true si hubo migracion o herencia
        que deja el perfil en la version actual. */
    bool applyProfileObject(const juce::DynamicObject& obj, int fileVersion, bool notify);

    /** Escribe en `obj` los valores actuales de los parametros. */
    void writeActiveParamValues(juce::DynamicObject& obj) const;

    /** Escribe el bloque `_tables` en `obj`, conservando los campos
        desconocidos que ya traiga. No lo crea si no hay tablas activas. */
    void writeActiveTablesBlock(juce::DynamicObject& obj) const;

    /** Intenta cargar en memoria `<perfil>.bak` cuando el principal es
        ilegible. Ese backup es la copia del ultimo perfil valido que mantienen
        `load()` (si no existia ya) y `save()` (perfil anterior al reemplazar).
        Convencion: `calibration.json.bak` vive junto a `calibration.json` y
        solo se sobrescribe con un perfil valido; nunca con texto ilegible.
        No guarda nada: el usuario decide despues. */
    bool loadBackupProfile();

    /** Estado del perfil ilegible. `fileRemains` significa que el texto corrupto
        sigue ocupando la ruta: el siguiente `save()` no rota el backup con el.
        En ambos estados pendientes `save()` no escribe salvo que se fuerce. */
    enum class UnreadableProfileState
    {
        none,
        quarantined,
        fileRemains
    };

    UnreadableProfileState unreadableProfileState = UnreadableProfileState::none;

    /** v4: hereda en las copias `_J6/_J60/_J106` que falten el valor unico de
        un perfil anterior al reparto por modelo. `has` dice si el fichero traia
        el id base; el valor sale de `params`, que los llamadores ya cargaron
        migrado. Devuelve true si cambio algun valor (para guardar ya en la
        version actual). */
    bool inheritLegacyModelCopies(const std::function<bool(const std::string&)>& has,
                                  int fileVersion, bool notify);
};
