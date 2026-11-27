@echo off
setlocal EnableExtensions

rem run_j106_tests.bat - Runner canonico de JunoUnitTests.
rem Configura el build dir si falta la cache o es de otro modelo, compila en
rem Release y solo entonces ejecuta la suite. Si configure o build fallan, sale
rem con error SIN lanzar la suite.
rem Uso:
rem   run_j106_tests.bat
rem   run_j106_tests.bat --only ADSR
rem   run_j106_tests.bat --only="Calibration profile migration"
rem Override interno (no es argumento de la suite): JUNO_RUN_BUILD_DIR /
rem JUNO_RUN_MODEL, fijados por run_supersix_tests.bat y build_test_*.bat.

pushd "%~dp0" >nul
if errorlevel 1 (
    echo [ERROR] No se pudo entrar en la raiz del repositorio.
    exit /b 1
)

set "BUILD_DIR=build_j106"
set "MODEL=1"
if defined JUNO_RUN_BUILD_DIR set "BUILD_DIR=%JUNO_RUN_BUILD_DIR%"
if defined JUNO_RUN_MODEL set "MODEL=%JUNO_RUN_MODEL%"

set "TEST_EXE=%BUILD_DIR%\JunoUnitTests_artefacts\Release\JunoUnitTests.exe"

call "%~dp0scripts\build_env.bat"
if errorlevel 1 (
    echo [ERROR] No se encontro Visual Studio / CMake.
    popd
    exit /b 1
)

call "%VC_VARS%" x64 >nul
if errorlevel 1 (
    echo [ERROR] No se pudo inicializar el entorno de Visual Studio.
    popd
    exit /b 1
)

rem Cache ausente o de otro modelo -> reconfigurar.
set "NEED_CONFIGURE=1"
if exist "%BUILD_DIR%\CMakeCache.txt" (
    findstr /R /C:"^JUNO_TARGET_MODEL:.*=%MODEL%" "%BUILD_DIR%\CMakeCache.txt" >nul 2>&1
    if not errorlevel 1 set "NEED_CONFIGURE="
)

if not defined NEED_CONFIGURE goto :build

echo [Step 1] Configurando %BUILD_DIR% (JUNO_TARGET_MODEL=%MODEL%)...
set "CMAKE_CONFIG_EXTRA=-DJUNO_TARGET_MODEL=%MODEL%"
call "%~dp0scripts\build_env.bat" :ConfigureRetry "." "%BUILD_DIR%" "[WARN] Configuracion fallida; reintentando con --fresh..."
if errorlevel 1 (
    echo [ERROR] CMake configure failed; no se ejecutan pruebas.
    popd
    exit /b 1
)

:build
echo [Step 2] Compilando JunoUnitTests en %BUILD_DIR% (modelo %MODEL%)...
"%CMAKE_PATH%" --build "%BUILD_DIR%" --config Release --target JunoUnitTests
if errorlevel 1 (
    echo [ERROR] Build failed; no se ejecutan pruebas.
    popd
    exit /b 1
)

if not exist "%TEST_EXE%" (
    echo [ERROR] No se encontro %TEST_EXE%; no se ejecutan pruebas.
    popd
    exit /b 1
)

echo [Step 3] Ejecutando JunoUnitTests desde la raiz del repositorio...
"%TEST_EXE%" %*
set "TEST_EXIT=%ERRORLEVEL%"

echo.
if "%TEST_EXIT%"=="0" (
    echo [SUCCESS] JunoUnitTests passed - JUNO_TARGET_MODEL=%MODEL%
) else (
    echo [FAILURE] JunoUnitTests failed - exit code: %TEST_EXIT%
)

popd
exit /b %TEST_EXIT%
