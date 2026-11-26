#define JUCE_UNIT_TESTS 1
#include <JuceHeader.h>

#include <vector>

#include "../../UI/WebView/CalibrationBridgeAction.h"
#include "CalibrationTestHelpers.h"
#include "TestRepoFile.h"

/**
 * Cableado de la accion de bridge `acceptRecoveredProfile`.
 *
 * `CalibrationSettings::acceptRecoveredProfile()` ya tiene sus pruebas, pero
 * ninguna ejecutaba lo que hay entre la UI y ese metodo: el nombre exacto de la
 * accion, el evento que recibe la UI y el payload `ok`/`pending`. Un cambio de
 * nombre o de evento dejaba el boton sin efecto y la suite en verde. Aqui se
 * ejecuta la misma funcion que usa `BridgeService::serviceAction()` y se
 * comprueba tambien el extremo JS, que es quien envia la accion.
 */
class JunoCalibrationBridgeTests : public juce::UnitTest
{
public:
    JunoCalibrationBridgeTests()
        : juce::UnitTest("Juno calibration bridge actions", "JunoUI") {}

    void runTest() override
    {
        const auto dir = calibrationTestDir();

        beginTest("acceptRecoveredProfile reconoce la accion y despacha ok/pending");
        {
            const auto workDir = dir.getChildFile("bridge_accept_success");
            workDir.deleteRecursively();
            expect(workDir.createDirectory(), "se crea la carpeta aislada de la aceptacion");

            const auto configFile = workDir.getChildFile("calibration.json");

            juce::DynamicObject::Ptr backupValues = new juce::DynamicObject();
            backupValues->setProperty("sawMixAmp", 0.73);
            expect(writeFlatProfile(workDir, "calibration.json.bak",
                                    *backupValues,
                                    JunoConstants::kCurrentCalibrationVersion)
                       .existsAsFile(),
                   "se escribe el backup valido de prueba");
            expect(configFile.replaceWithText("{ esto no es JSON"),
                   "el perfil principal de prueba queda ilegible");

            ScopedConfigCalibration cal(configFile);
            cal.load();
            expect(cal.hasUnreadableProfile(),
                   "la aceptacion parte de un perfil recuperado pendiente");

            const auto run = dispatch(cal, "acceptRecoveredProfile");
            expect(run.handled, "el cableado reconoce el nombre acceptRecoveredProfile");
            expectPayload(run, true, false);

            expect(!cal.hasUnreadableProfile(), "aceptar levanta el bloqueo");

            ScopedConfigCalibration reloaded(configFile);
            reloaded.load();
            expectWithinAbsoluteError(reloaded.getValue("sawMixAmp"), 0.73f, 1.0e-4f,
                                      "el perfil aceptado sobrevive a una recarga");

            workDir.deleteRecursively();
        }

        beginTest("acceptRecoveredProfile despacha ok=false y pending=true si no puede guardar");
        {
            const auto workDir = dir.getChildFile("bridge_accept_failure");
            workDir.deleteRecursively();
            expect(workDir.createDirectory(), "se crea la carpeta aislada del fallo");

            const auto configFile = workDir.getChildFile("calibration.json");
            expect(configFile.replaceWithText("{ esto no es JSON"),
                   "el perfil principal de prueba queda ilegible");

            ScopedConfigCalibration cal(configFile);
            cal.load();
            expect(cal.hasUnreadableProfile(),
                   "la aceptacion parte de un perfil recuperado pendiente");
            expect(!configFile.existsAsFile(),
                   "el perfil ilegible se aparta y deja libre la ruta");

            // Un directorio en la ruta del perfil hace fallar la escritura.
            expect(configFile.createDirectory(),
                   "se ocupa la ruta del perfil con un directorio");

            const auto run = dispatch(cal, "acceptRecoveredProfile");
            expect(run.handled, "el cableado reconoce el nombre acceptRecoveredProfile");
            expectPayload(run, false, true);

            expect(cal.hasUnreadableProfile(), "un guardado fallido mantiene el bloqueo");

            configFile.deleteRecursively();
            workDir.deleteRecursively();
        }

        beginTest("Una accion con otro nombre no se atiende ni despacha");
        {
            ScopedConfigCalibration cal(dir.getChildFile("bridge_other_action.json"));

            const auto run = dispatch(cal, "acceptRecoveredProfileX");
            expect(!run.handled, "el cableado no atiende un nombre parecido");
            expect(run.dispatches.empty(), "una accion ajena no despacha ningun evento");
        }

        beginTest("La UI envia el nombre exacto y escucha el evento con ok/pending");
        {
            const auto uiFile = test_support::requireRepoFile(
                *this, "Source/UI/WebUI/ui-modals.js",
                "cableado JS de acceptRecoveredProfile");
            if (!uiFile.existsAsFile())
                return;

            const juce::String ui = compact(uiFile.loadFileAsString());

            expect(ui.contains("juce.serviceAction({action:'acceptRecoveredProfile'})"),
                   "la UI debe enviar el nombre exacto acceptRecoveredProfile");
            expect(ui.contains("listenEvent('onCalibrationRecoveredProfile'"),
                   "la UI debe escuchar el evento onCalibrationRecoveredProfile");
            expect(ui.contains("payload.ok"),
                   "la UI debe leer ok del payload");
            expect(ui.contains("payload.pending"),
                   "la UI debe leer pending del payload");
        }

        beginTest("La UI cablea las cinco clearCustom*Table y el badge de estado");
        {
            const auto uiFile = test_support::requireRepoFile(
                *this, "Source/UI/WebUI/ui-modals.js",
                "cableado JS de las tablas personalizadas");
            if (!uiFile.existsAsFile())
                return;

            const juce::String ui = compact(uiFile.loadFileAsString());

            for (const char* action : {"clearCustomDacTable", "clearCustomVcaTable",
                                       "clearCustomLfoSpeedTable", "clearCustomLfoRampTable",
                                       "clearCustomSubLevelTable"})
            {
                expect(ui.contains(juce::String("'") + action + "'"),
                       juce::String("la UI debe enviar la accion ") + action);
            }

            expect(ui.contains("action:'calibrationTableState'"),
                   "la UI debe pedir el estado real de las tablas al bridge");
            expect(ui.contains("listenEvent('onCustomTableState'"),
                   "la UI debe escuchar el estado real de las tablas");
            expect(ui.contains("listenEvent('onCustomTableCleared'"),
                   "la UI debe consumir onCustomTableCleared, no solo emitirlo el bridge");
        }

        beginTest("switchTab pide el estado de las tablas al abrir calibracion");
        {
            // La cadena `action:'calibrationTableState'` sola no demuestra nada:
            // vive en `requestCustomTableState()`, asi que borrar la llamada de
            // `switchTab` dejaria la suite en verde. Aqui se extrae el cuerpo
            // real de la funcion y la rama de calibracion, y se exige la
            // llamada dentro de esa rama.
            const auto uiFile = test_support::requireRepoFile(
                *this, "Source/UI/WebUI/ui-modals.js",
                "auto-request de calibrationTableState en switchTab");
            if (!uiFile.existsAsFile())
                return;

            const juce::String ui = compact(uiFile.loadFileAsString());

            const int tabStart = ui.indexOf("functionswitchTab(tabName)");
            expect(tabStart >= 0, "la UI debe definir switchTab(tabName)");

            if (tabStart < 0)
                return;

            const juce::String tabBody = bracedBlock(ui, tabStart);
            expect(tabBody.isNotEmpty(), "switchTab debe tener un cuerpo entre llaves");

            if (tabBody.isEmpty())
                return;

            const int branchAt = tabBody.indexOf("if(tabName==='calibration')");
            expect(branchAt >= 0, "switchTab debe abrir la rama de calibracion");

            if (branchAt < 0)
                return;

            const juce::String branch = bracedBlock(tabBody, branchAt);
            expect(branch.contains("requestCustomTableState();"),
                   "switchTab debe llamar a requestCustomTableState() dentro de la rama de calibracion");
        }

        beginTest("La UI pone un boton CLEAR por tabla");
        {
            const auto markup = test_support::requireRepoFile(
                *this, "Source/UI/WebUI/modals.js",
                "botones CLEAR de las tablas personalizadas");
            if (!markup.existsAsFile())
                return;

            const juce::String html = compact(markup.loadFileAsString());

            for (const char* key : {"dacHz", "vcaGain", "lfoSpeed", "lfoRamp", "subLevel"})
            {
                expect(html.contains(juce::String("clearCustomTable('") + key + "')"),
                       juce::String("la tabla ") + key + " debe tener su boton CLEAR");
            }
        }
    }

private:
    struct Dispatch
    {
        juce::String event;
        juce::var payload;
    };

    struct ActionRun
    {
        bool handled = false;
        std::vector<Dispatch> dispatches;

        juce::DynamicObject* payload() const
        {
            return dispatches.size() == 1 ? dispatches.front().payload.getDynamicObject()
                                          : nullptr;
        }
    };

    /** Ejecuta el cableado con la accion dada y recoge lo despachado. */
    static ActionRun dispatch(CalibrationSettings& cal, const juce::String& action)
    {
        ActionRun run;
        run.handled = BridgeService::handleAcceptRecoveredProfile(
            action,
            cal,
            [&run](const juce::String& event, const juce::var& payload) {
                run.dispatches.push_back({event, payload});
            });
        return run;
    }

    void expectPayload(const ActionRun& run, bool ok, bool pending)
    {
        expect(run.dispatches.size() == 1, "la accion despacha exactamente un evento");

        if (run.dispatches.size() != 1)
            return;

        expect(run.dispatches.front().event == "onCalibrationRecoveredProfile",
               "el evento despachado es onCalibrationRecoveredProfile");

        auto* state = run.payload();
        expect(state != nullptr, "el payload del evento es un objeto");

        if (state == nullptr)
            return;

        expect(state->hasProperty("ok") && ((bool)state->getProperty("ok")) == ok,
               juce::String("el payload lleva ok=") + (ok ? "true" : "false"));
        expect(state->hasProperty("pending") && ((bool)state->getProperty("pending")) == pending,
               juce::String("el payload lleva pending=") + (pending ? "true" : "false"));
    }

    /** Quita espacios, tabs y saltos para comparar codigo sin depender de formato. */
    static juce::String compact(const juce::String& s)
    {
        return s.removeCharacters(" \t\r\n");
    }

    /**
        Bloque entre la primera `{` desde `from` y la `}` que la equilibra.
        Permite quedarse con el cuerpo de una funcion o de una rama concreta
        sin depender del orden ni de los saltos de linea del fichero.
    */
    static juce::String bracedBlock(const juce::String& source, int from)
    {
        if (from < 0)
            return {};

        const int open = source.indexOfChar(from, '{');

        if (open < 0)
            return {};

        int depth = 0;

        for (int i = open; i < source.length(); ++i)
        {
            const auto c = source[i];

            if (c == '{')
                ++depth;
            else if (c == '}' && --depth == 0)
                return source.substring(open, i + 1);
        }

        return {};
    }
};

static JunoCalibrationBridgeTests junoCalibrationBridgeTests;
