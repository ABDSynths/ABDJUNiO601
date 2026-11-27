#define JUCE_UNIT_TESTS 1
#include <JuceHeader.h>

#include <algorithm>
#include <vector>

#include "../../UI/WebView/CalibrationBridgeDispatch.h"
#include "CalibrationTestHelpers.h"
#include "TestRepoFile.h"

/**
 * Cableado de la accion de bridge `acceptRecoveredProfile`.
 *
 * `CalibrationSettings::acceptRecoveredProfile()` ya tiene sus pruebas, pero
 * ninguna ejecutaba lo que hay entre la UI y ese metodo: el nombre exacto de la
 * accion, el evento que recibe la UI y el payload `ok`/`pending`. Un cambio de
 * nombre o de evento dejaba el boton sin efecto y la suite en verde. Aqui se
 * despacha por la tabla del bridge (`CalibrationBridgeDispatch`), que es la que
 * consulta `BridgeService::serviceAction()` y la unica que guarda los nombres,
 * y se comprueba tambien el extremo JS, que es quien envia la accion.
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

        beginTest("La UI consume el estado y el borrado de las tablas personalizadas");
        {
            const auto uiFile = test_support::requireRepoFile(
                *this, "Source/UI/WebUI/ui-modals.js",
                "consumidores JS del estado de las tablas");
            if (!uiFile.existsAsFile())
                return;

            const juce::String ui = compact(uiFile.loadFileAsString());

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

        beginTest("La tabla de acciones es la unica fuente de los nombres");
        {
            std::vector<juce::String> names;

            expect(BridgeService::calibrationActionCount > 0,
                   "la tabla de acciones no puede estar vacia");

            for (const auto& entry : BridgeService::calibrationActions)
            {
                const juce::String name(entry.name);

                expect(name.isNotEmpty(), "ninguna entrada puede tener el nombre vacio");
                expect(std::find(names.begin(), names.end(), name) == names.end(),
                       "el nombre " + name + " no puede repetirse en la tabla");
                names.push_back(name);
            }

            expect(BridgeService::findCalibrationAction("acceptRecoveredProfile") != nullptr,
                   "la tabla conoce acceptRecoveredProfile");
            expect(BridgeService::findCalibrationAction("clearCustomDacTable") != nullptr,
                   "la tabla conoce clearCustomDacTable");
            expect(BridgeService::findCalibrationAction("acceptRecoveredProfileX") == nullptr,
                   "la tabla no conoce un nombre parecido");
            expect(BridgeService::findCalibrationAction("") == nullptr,
                   "la tabla no conoce la accion vacia");
        }

        beginTest("Cada accion que envia la UI de calibracion existe en la tabla");
        {
            const auto uiFile = test_support::requireRepoFile(
                *this, "Source/UI/WebUI/ui-modals.js",
                "acciones de calibracion que envia la UI");
            if (!uiFile.existsAsFile())
                return;

            const juce::String ui = compact(uiFile.loadFileAsString());
            // Las dos formas con que la UI nombra una accion: la que envia
            // (`action:'x'`) y la que guarda en su tabla de estado
            // (`clearAction:'x'`). Las dos tienen que existir en el bridge.
            const juce::String needles[] = {"action:'", "clearAction:'"};
            int seen                     = 0;

            for (const auto& needle : needles)
            {
                const int before = seen;
                int from         = 0;

                for (;;)
                {
                    const int at = ui.indexOf(from, needle);

                    if (at < 0)
                        break;

                    const int start = at + needle.length();
                    const int end   = ui.indexOfChar(start, '\'');

                    if (end < 0)
                        break;

                    const juce::String action = ui.substring(start, end);
                    from                      = end + 1;
                    ++seen;

                    expect(BridgeService::findCalibrationAction(action) != nullptr,
                           "la UI nombra " + action + " y la tabla del bridge no lo conoce");
                }

                expect(seen > before, "ui-modals.js debe usar la forma " + needle);
            }
        }

        beginTest("La tabla cumple lo que declara sobre quien atiende cada accion");
        {
            const auto workDir = dir.getChildFile("bridge_table_owners");
            workDir.deleteRecursively();
            expect(workDir.createDirectory(), "se crea la carpeta aislada de la tabla");

            const auto configFile = workDir.getChildFile("calibration.json");

            for (const auto& entry : BridgeService::calibrationActions)
            {
                ScopedConfigCalibration cal(configFile);
                cal.load();

                juce::DynamicObject::Ptr args = new juce::DynamicObject();
                args->setProperty("profile", 0);
                args->setProperty("id", "sawMixAmp");
                args->setProperty("category", "amp");
                args->setProperty("voice", 0);

                int dispatches     = 0;
                const bool handled = BridgeService::handleCalibrationAction(
                    entry.id, *args, cal,
                    [&dispatches](const juce::String&, const juce::var&) { ++dispatches; });

                const juce::String name(entry.name);

                expect(handled == entry.handledHere,
                       name + " declara handledHere=" + (entry.handledHere ? "true" : "false") + " y el handler devuelve " + (handled ? "true" : "false"));

                if (!entry.handledHere)
                    expect(dispatches == 0,
                           name + " la atiende el processor y la tabla no debe despachar nada");
            }

            workDir.deleteRecursively();
        }

        beginTest("Las acciones de calibracion se despachan por la tabla");
        {
            const auto workDir = dir.getChildFile("bridge_table_dispatch");
            workDir.deleteRecursively();
            expect(workDir.createDirectory(), "se crea la carpeta aislada del despacho");

            const auto configFile = workDir.getChildFile("calibration.json");

            ScopedConfigCalibration cal(configFile);
            cal.load();

            const float factory = cal.getValue("sawMixAmp");
            const float moved   = factory > 0.5f ? 0.25f : 0.75f;

            cal.setValue("sawMixAmp", moved);
            const auto resetAll = dispatch(cal, "resetToFactory");
            expect(resetAll.handled, "resetToFactory se atiende desde la tabla");
            expectWithinAbsoluteError(cal.getValue("sawMixAmp"), factory, 1.0e-4f,
                                      "resetToFactory devuelve el parametro a fabrica");

            cal.setValue("sawMixAmp", moved);
            juce::DynamicObject::Ptr resetArgs = new juce::DynamicObject();
            resetArgs->setProperty("id", "sawMixAmp");
            const auto resetOne = dispatch(cal, "resetParam", resetArgs);
            expect(resetOne.handled, "resetParam se atiende desde la tabla");
            expectWithinAbsoluteError(cal.getValue("sawMixAmp"), factory, 1.0e-4f,
                                      "resetParam devuelve solo ese parametro a fabrica");

            const auto cleared = dispatch(cal, "clearCustomDacTable");
            expect(cleared.handled, "clearCustomDacTable se atiende desde la tabla");
            expect(cleared.dispatches.size() == 1, "y despacha exactamente un evento");

            if (cleared.dispatches.size() == 1)
            {
                expect(cleared.dispatches.front().event == "onCustomTableCleared",
                       "el evento es onCustomTableCleared");
                auto* payload = cleared.dispatches.front().payload.getDynamicObject();
                expect(payload != nullptr && payload->getProperty("table").toString() == "dacHz",
                       "el payload dice que tabla se borro");
            }

            const auto state = dispatch(cal, "calibrationTableState");
            expect(state.handled, "calibrationTableState se atiende desde la tabla");
            auto* tableState = state.payload();
            expect(tableState != nullptr, "y despacha un unico objeto de estado");

            if (tableState != nullptr)
                for (const char* key : {"dacHz", "vcaGain", "lfoSpeed", "lfoRamp", "subLevel"})
                    expect(tableState->hasProperty(key),
                           juce::String("el estado de las tablas lleva ") + key);

            const auto ownedByProcessor = dispatch(cal, "toggleRecord");
            expect(!ownedByProcessor.handled, "toggleRecord la atiende el processor, no la tabla");
            expect(ownedByProcessor.dispatches.empty(),
                   "y la tabla no despacha nada por ella");

            workDir.deleteRecursively();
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

    /** Despacha la accion por la tabla real del bridge, la misma que consulta
        `BridgeService::serviceAction()`, y recoge lo despachado. Un nombre que
        cambie en la tabla deja de encontrarse aqui. */
    static ActionRun dispatch(CalibrationSettings& cal, const juce::String& action,
                              juce::DynamicObject* args = nullptr)
    {
        ActionRun run;

        const auto* entry = BridgeService::findCalibrationAction(action);

        if (entry == nullptr)
            return run;

        juce::DynamicObject::Ptr ownedArgs;

        if (args == nullptr)
        {
            ownedArgs = new juce::DynamicObject();
            args      = ownedArgs.get();
        }

        run.handled = BridgeService::handleCalibrationAction(
            entry->id,
            *args,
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
