#pragma once

#include <JuceHeader.h>

#include <fstream>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "../CalibrationMigration.h"
#include "../CalibrationSettings.h"
#include "../JunoConstants.h"

// Nombre del modelo de este build para los perfiles de prueba.
#if defined(JUNO_TEST_SINGLE_MODEL)
  #if JUNO_TEST_MODEL == 1
    #define TEST_MODEL_NAME "Juno-106"
  #elif JUNO_TEST_MODEL == 2
    #define TEST_MODEL_NAME "Juno-60"
  #elif JUNO_TEST_MODEL == 3
    #define TEST_MODEL_NAME "Juno-6"
  #else
    #define TEST_MODEL_NAME "Juno-106"
  #endif
#else
  #define TEST_MODEL_NAME "Juno-106"
#endif

/** Modelo distinto al del build, para los perfiles que deben rechazarse. */
inline juce::String otherModelName()
{
    return juce::String(TEST_MODEL_NAME) == "Juno-6" ? "Juno-106" : "Juno-6";
}

/** Directorio temporal comun a las suites de calibracion. No se borra: cuando
    un caso falla, el fichero queda para inspeccionarlo. */
inline juce::File calibrationTestDir()
{
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                   .getChildFile("ABDJUNiO601_tests");
    dir.createDirectory();
    return dir;
}

/** `CalibrationSettings` con el `calibration.json` desviado a un fichero temporal. */
class ScopedConfigCalibration : public CalibrationSettings
{
public:
    explicit ScopedConfigCalibration(const juce::File& configFile)
        : CalibrationSettings(false, false), file(configFile) {}

    int profileWrites() const { return profileWriteCount; }

protected:
    std::string getConfigFile() const override
    {
        return file.getFullPathName().toStdString();
    }

private:
    juce::File file;
};

/** Entrada de `_tables` con la forma que escribe `save()`. */
inline juce::var tableEntry(const juce::Array<juce::var>& values, bool enabled = true)
{
    juce::DynamicObject::Ptr entry = new juce::DynamicObject();
    entry->setProperty("enabled", enabled);
    entry->setProperty("values", juce::var(values));
    return juce::var(entry.get());
}

/** Los 8 incrementos consecutivos de una tabla `lfoRamp`. */
inline juce::Array<juce::var> rampValues(int first)
{
    juce::Array<juce::var> values;
    for (int i = 0; i < 8; ++i)
        values.add(juce::var(first + i));
    return values;
}

/** Perfil con la forma de un export. */
inline juce::File writeFlatProfile(const juce::File& dir, const juce::String& name,
                                   const juce::DynamicObject& values, int version,
                                   const juce::String& model = TEST_MODEL_NAME)
{
    juce::DynamicObject::Ptr root = new juce::DynamicObject();
    juce::DynamicObject::Ptr meta = new juce::DynamicObject();
    meta->setProperty("app", "ABDJUNiO601");
    meta->setProperty("model", model);

    root->setProperty("__metadata__", juce::var(meta));
    if (version >= 0)
        root->setProperty("_version", version);

    for (const auto& property : values.getProperties())
        root->setProperty(property.name, property.value);

    const auto file = dir.getChildFile(name);
    file.replaceWithText(juce::JSON::toString(juce::var(root.get())));
    return file;
}

/** Perfil con `sawMixAmp` y una unica tabla `lfoRamp` activa. */
inline juce::File writeRampTableProfile(const juce::File& dir, const juce::String& name,
                                        const juce::Array<juce::var>& ramp,
                                        const juce::String& model = TEST_MODEL_NAME)
{
    juce::DynamicObject::Ptr tables = new juce::DynamicObject();
    tables->setProperty("lfoRamp", tableEntry(ramp));

    juce::DynamicObject::Ptr values = new juce::DynamicObject();
    values->setProperty("sawMixAmp", 0.55);
    values->setProperty("_tables", juce::var(tables.get()));

    return writeFlatProfile(dir, name, *values, JunoConstants::kCurrentCalibrationVersion, model);
}

/** Recoge los avisos de `setOnChangeCallback` y comprueba que cada id se avisa
    una sola vez y ya con su valor final: un import no puede avisar primero del
    default del cambio de modelo y luego del valor importado. */
class NoticeRecorder
{
public:
    explicit NoticeRecorder(ScopedConfigCalibration& settings) : cal(settings)
    {
        cal.setOnChangeCallback([this](std::string id, float value)
        {
            if (writesWhenFirstNotified < 0)
                writesWhenFirstNotified = cal.profileWrites();
            notices.push_back({ std::move(id), value });
        });
    }

    int count(const char* id) const
    {
        int total = 0;
        for (const auto& notice : notices)
            if (notice.first == id)
                ++total;
        return total;
    }

    bool eachOnceAndFinal() const
    {
        for (size_t i = 0; i < notices.size(); ++i)
        {
            for (size_t j = i + 1; j < notices.size(); ++j)
                if (notices[i].first == notices[j].first)
                    return false;

            if (notices[i].second != cal.getValue(notices[i].first))
                return false;
        }

        return true;
    }

    std::vector<std::pair<std::string, float>> notices;
    int writesWhenFirstNotified = -1;

private:
    ScopedConfigCalibration& cal;
};

inline int versionOf(const juce::File& file)
{
    const auto json = juce::JSON::parse(file);
    if (auto* obj = json.getDynamicObject())
        return obj->hasProperty("_version") ? (int)obj->getProperty("_version") : -1;
    return -1;
}
