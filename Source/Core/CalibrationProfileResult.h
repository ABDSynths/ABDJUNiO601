#pragma once
#include <string>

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
        case ProfileImportResult::Code::ok:
            return "ok";
        case ProfileImportResult::Code::fileNotFound:
            return "file_not_found";
        case ProfileImportResult::Code::invalidJson:
            return "invalid_json";
        case ProfileImportResult::Code::modelMismatch:
            return "model_mismatch";
        case ProfileImportResult::Code::invalidTable:
            return "invalid_table";
        case ProfileImportResult::Code::valueOutOfRange:
            return "value_out_of_range";
        case ProfileImportResult::Code::saveFailed:
            return "save_failed";
    }

    return "unknown";
}
} // namespace Cal
