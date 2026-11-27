@echo off
setlocal enabledelayedexpansion

rem ============================================================================
rem build_tests.bat - Compila y ejecuta JunoUnitTests y la suite standalone de SynthCore.
rem   build_tests.bat            compila y ejecuta ambas suites
rem   build_tests.bat --clean    borra build_supersix antes de compilar
rem La deteccion de Visual Studio / CMake vive en scripts\build_env.bat.
rem ============================================================================

call "%~dp0scripts\build_env.bat"
if errorlevel 1 exit /b 1

echo [INFO] VS:    %VS_PATH%
echo [INFO] CMake: %CMAKE_PATH%
call "%VC_VARS%" x64 >nul
if errorlevel 1 (
    echo [ERROR] No se pudo inicializar el entorno de Visual Studio.
    exit /b 1
)

set "BUILD_DIR=build_supersix"
set "MODEL=0"

if /i "%~1"=="--clean" (
    if exist "%BUILD_DIR%" (
        echo [INFO] Flag --clean detectado. Eliminando %BUILD_DIR%...
        rmdir /s /q "%BUILD_DIR%"
    )
)

echo.
echo === Building JunoUnitTests + ABDShared_SynthCore_Tests (Super Six model, JUNO_TARGET_MODEL=%MODEL%) ===
rem Las opciones de configure comunes viven en la subrutina; aqui solo las -D propias.
set "CMAKE_CONFIG_EXTRA=-DJUNO_TARGET_MODEL=%MODEL% -DABDSHARED_BUILD_SYNTHCORE_TESTS=ON"
call "%~dp0scripts\build_env.bat" :ConfigureRetry "." "%BUILD_DIR%" "[WARN] Configuracion fallida (cache de otra instalacion de VS?). Reintentando con --fresh..."
if !ERRORLEVEL! NEQ 0 (
    echo [ERROR] CMake configuration failed!
    exit /b 1
)

"%CMAKE_PATH%" --build "%BUILD_DIR%" --config Release --target JunoUnitTests ABDShared_SynthCore_Tests
if !ERRORLEVEL! NEQ 0 (
    echo [ERROR] Build failed!
    exit /b 1
)
echo [SUCCESS] Build OK.
echo.

echo === Running JunoUnitTests ===
set "TEST_EXE=%BUILD_DIR%\JunoUnitTests_artefacts\Release\JunoUnitTests.exe"
if not exist "!TEST_EXE!" (
    echo [ERROR] No se encontro !TEST_EXE!
    dir /s /b "%BUILD_DIR%\JunoUnitTests.exe" 2>nul
    exit /b 1
)

"%TEST_EXE%"
set "TEST_EXIT=!ERRORLEVEL!"
if !TEST_EXIT! EQU 0 (
    echo [SUCCESS] JunoUnitTests passed
) else (
    echo [FAILURE] JunoUnitTests failed ^(exit code: !TEST_EXIT!^)
)

echo.
echo === Running ABDShared_SynthCore_Tests ===
set "SYNTHCORE_TEST_EXE=%BUILD_DIR%\ABDShared_build\Release\ABDShared_SynthCore_Tests.exe"
if not exist "!SYNTHCORE_TEST_EXE!" (
    echo [ERROR] No se encontro !SYNTHCORE_TEST_EXE!
    dir /s /b "%BUILD_DIR%\ABDShared_SynthCore_Tests.exe" 2>nul
    exit /b 1
)

"%SYNTHCORE_TEST_EXE%"
set "SYNTHCORE_TEST_EXIT=!ERRORLEVEL!"
if !SYNTHCORE_TEST_EXIT! EQU 0 (
    echo [SUCCESS] ABDShared_SynthCore_Tests passed
) else (
    echo [FAILURE] ABDShared_SynthCore_Tests failed ^(exit code: !SYNTHCORE_TEST_EXIT!^)
)

set "OVERALL_EXIT=0"
if !TEST_EXIT! NEQ 0 set "OVERALL_EXIT=1"
if !SYNTHCORE_TEST_EXIT! NEQ 0 set "OVERALL_EXIT=1"

echo.
if !OVERALL_EXIT! EQU 0 (
    echo [SUCCESS] ALL TESTS PASSED
) else (
    echo [FAILURE] Tests failed
)
echo === Done ===
exit /b !OVERALL_EXIT!
