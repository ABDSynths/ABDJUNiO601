@echo off
setlocal

rem ============================================================================
rem verify_all_models.bat - Verificacion completa de J-106, J-60, J-6 y Super Six.
rem
rem Para cada modelo:
rem   1) configura su build dir si hace falta;
rem   2) compila los targets reales del plugin (Standalone + VST3) y
rem      JunoUnitTests en Release;
rem   3) ejecuta JunoUnitTests desde la raiz;
rem
rem y UNA sola vez por pasada, detras del primer modelo, ejecuta
rem ABDShared_SynthCore_Tests: el nucleo compartido no depende de
rem JUNO_TARGET_MODEL, asi que correrla en los cuatro modelos media lo mismo
rem cuatro veces. La opcion ABDSHARED_BUILD_SYNTHCORE_TESTS=ON sigue activa en
rem los cuatro configures (el target existe y se compila igual en cada build
rem dir); lo que no se repite es la ejecucion.
rem
rem Usa los directorios existentes build_j106, build_j60, build_j6 y
rem build_supersix y no los borra: es una verificacion incremental. Devuelve 1
rem si falla cualquier build o cualquier suite.
rem
rem Si hace falta partir de cero (cache rota, build dir en mal estado) la via es
rem build_test_all_models.bat (2 y 3) o run_j106_tests.bat (J-106, build_j106).
rem Esos no compilan plugins ni SynthCore, asi que esta sigue siendo la
rem verificacion de referencia.
rem
rem Opcional: --check-stale audita al final, sin borrar nada, los binarios
rem (.exe/.dll) de build, build-ci, build_j6, build_verify, build_supersix y
rem build_j106 que sean anteriores a Source\ (scripts\check_build_freshness.py). Si hay
rem alguno, la pasada termina en error aunque builds y suites hayan ido bien.
rem Sin el flag no se ejecuta nada de eso.
rem
rem Deteccion de VS/CMake en scripts\build_env.bat.
rem ============================================================================

set "CHECK_STALE=0"
set "STALE_ONLY="

rem La auditoria opcional vive en scripts\check_build_freshness.py. Se mira
rem una sola vez si python existe, no en cada modelo.
set "PYTHON_CMD="
where python >nul 2>&1 && set "PYTHON_CMD=python"

rem Un flag desconocido se rechaza antes de compilar nada.
for %%A in (%*) do (
    if /I "%%~A"=="--check-stale" (
        set "CHECK_STALE=1"
    ) else (
        if /I "%%~A"=="/check-stale" (
            set "CHECK_STALE=1"
        ) else (
            echo [ERROR] Argumento no reconocido: %%~A
            echo Uso: verify_all_models.bat [--check-stale]
            exit /b 1
        )
    )
)

call "%~dp0scripts\build_env.bat"
if errorlevel 1 exit /b 1

pushd "%~dp0"
call "%VC_VARS%" x64 >nul
if errorlevel 1 (
    echo [ERROR] No se pudo inicializar el entorno de Visual Studio.
    popd
    exit /b 1
)

set "JOBS=%NUMBER_OF_PROCESSORS%"
set "OVERALL_EXIT=0"

rem Un checkout sin Tests/fixtures no puede salir verde: el modo estricto
rem convierte en fallo el skip autorizado por JUNO_ALLOW_MISSING_FIXTURES.
rem Se aplica a las suites de esta pasada, no solo a un script aparte.
set "JUNO_REQUIRE_FIXTURES=1"

rem Ruta de la suite compartida: siempre la del primer modelo, que es el que
rem compila el .exe antes de que se ejecute (ver el bloque de mas abajo).
set "SYNTHCORE_TEST_EXE=build_j106\ABDShared_build\Release\ABDShared_SynthCore_Tests.exe"

echo ============================================================
echo VERIFICACION COMPLETA: PLUGINS + JUNOUNITTESTS + SYNTHCORETESTS
echo Modelos: J-106, J-60, J-6 y Super Six (modelo 0)
echo ============================================================
echo [INFO] VS:    %VS_PATH%
echo [INFO] CMake: %CMAKE_PATH%
echo.

call :VerifyModel 1 build_j106 "JUNiO 601 (J-106)"
if errorlevel 1 set "OVERALL_EXIT=1"

rem Suite compartida: ABDShared es el mismo nucleo en los cuatro modelos, asi
rem que repetirla por modelo media cuatro veces lo mismo. Va detras del primer
rem modelo para que el .exe ya exista; si ese modelo no compilo no hay nada
rem que medir, y el script sigue con los otros tres para no ocultar sus fallos.
set "SUITE_CONTEXT=pasada compartida, build_j106"
if "%OVERALL_EXIT%"=="0" (
    echo.
    echo [SUITE COMPARTIDA] ABDShared_SynthCore_Tests, una vez por pasada, desde la raiz del proyecto...
    call :RunSuite "%SYNTHCORE_TEST_EXE%" ABDShared_SynthCore_Tests
    if errorlevel 1 set "OVERALL_EXIT=1"
)

call :VerifyModel 2 build_j60 "JUNiO 06 (J-60)"
if errorlevel 1 set "OVERALL_EXIT=1"

call :VerifyModel 3 build_j6 "JUNiO SIX (J-6)"
if errorlevel 1 set "OVERALL_EXIT=1"

call :VerifyModel 0 build_supersix "Super Six (modelo 0)"
if errorlevel 1 set "OVERALL_EXIT=1"

rem Auditoria opcional: se hace al final para que diga que build dirs siguen
rem obsoletos DESPUES de la pasada (incluidos los que esta no reconstruye).
if "%CHECK_STALE%"=="1" (
    echo.
    echo [CHECK] Binarios anteriores a Source\ en los build dirs...
    if not defined PYTHON_CMD (
        echo [ERROR] python no esta en PATH; no se puede auditar la frescura.
        set "OVERALL_EXIT=1"
    ) else (
        %PYTHON_CMD% "%~dp0scripts\check_build_freshness.py"
        if errorlevel 1 (
            rem No es un fallo de build ni de tests: se marca aparte para que el
            rem resumen no confunda las causas.
            if "%OVERALL_EXIT%"=="0" set "STALE_ONLY=1"
            set "OVERALL_EXIT=1"
        )
    )
)

echo.
echo ============================================================
if "%OVERALL_EXIT%"=="0" (
    echo [SUCCESS] LOS CUATRO MODELOS COMPILAN Y LAS SUITES PASAN; SYNTHCORETESTS, UNA VEZ
    goto :summary_done
)
if "%STALE_ONLY%"=="1" (
    echo [STALE] BUILD Y SUITES OK, PERO HAY BINARIOS ANTERIORES A Source\
    echo         Reconstruye el build dir afectado o usa build_test_all_models.bat.
    goto :summary_done
)
echo [FAILURE] ALGUN MODELO FALLO EN BUILD O EN TESTS

:summary_done
echo ============================================================

popd
exit /b %OVERALL_EXIT%

rem ============================================================================
rem :VerifyModel <modelo> <build_dir> <nombre>
rem ============================================================================
:VerifyModel
setlocal
set "MODEL=%~1"
set "BUILD_DIR=%~2"
set "MODEL_NAME=%~3"

rem Contexto para :RunSuite: el mensaje de fallo dice sobre que se estaba
rem midiendo, sin que la subrutina tenga que saber de modelos.
set "SUITE_CONTEXT=model %MODEL%"

echo ============================================================
echo [MODEL %MODEL%] %MODEL_NAME%
echo Build dir: %BUILD_DIR%
echo ============================================================

echo.
echo [1/3] Configurando CMake con JUNO_TARGET_MODEL=%MODEL%...
rem Las opciones de configure comunes viven en la subrutina; aqui solo las -D propias.
set "CMAKE_CONFIG_EXTRA=-DJUNO_TARGET_MODEL=%MODEL% -DABDSHARED_BUILD_SYNTHCORE_TESTS=ON"
call "%~dp0scripts\build_env.bat" :ConfigureRetry "." "%BUILD_DIR%" "[WARN] Configuracion fallida; reintentando con --fresh..."
if errorlevel 1 (
    echo [ERROR] CMake configure failed for model %MODEL%.
    endlocal & exit /b 1
)
echo [OK] CMake configurado.

echo.
echo [2/3] Compilando Standalone + VST3 + JunoUnitTests + ABDShared_SynthCore_Tests...
"%CMAKE_PATH%" --build "%BUILD_DIR%" --config Release --parallel %JOBS% --target ABDSimpleJuno106_Standalone ABDSimpleJuno106_VST3 JunoUnitTests ABDShared_SynthCore_Tests
if errorlevel 1 (
    echo [ERROR] Build failed for model %MODEL%.
    endlocal & exit /b 1
)
echo [OK] Targets de plugin y tests compilados.

echo.
echo [3/3] Ejecutando JunoUnitTests desde la raiz del proyecto...
call :RunSuite "%BUILD_DIR%\JunoUnitTests_artefacts\Release\JunoUnitTests.exe" JunoUnitTests
if errorlevel 1 (
    endlocal & exit /b 1
)

echo [SUCCESS] %MODEL_NAME%: plugins compilados y JunoUnitTests pasado.
echo.
endlocal & exit /b 0

rem ============================================================================
rem :RunSuite <ruta_exe> <nombre_suite>
rem
rem Camino unico para las dos suites: aborta si el .exe no existe, lo ejecuta
rem desde la raiz del proyecto y devuelve 1 si falla. Antes cada suite tenia su
rem copia del mismo bloque (comprobar existe, ejecutar, mirar errorlevel), asi
rem que una podia perder el guard que la otra conservaba.
rem
rem No hace endlocal: el scope lo decide el llamador. Dentro de :VerifyModel
rem aborta el modelo; en la pasada compartida marca OVERALL_EXIT=1 y sigue.
rem ============================================================================
:RunSuite
if not exist "%~1" (
    echo [ERROR] %~2 executable not found: %~1
    exit /b 1
)

"%~1"
if errorlevel 1 (
    echo [FAILURE] %~2 failed, %SUITE_CONTEXT%.
    exit /b 1
)
exit /b 0
