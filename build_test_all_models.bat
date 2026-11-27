@echo off
setlocal enabledelayedexpansion

rem build_test_all_models.bat - Compila y ejecuta JunoUnitTests para 1, 2 y 3
rem en directorios limpios build_test_m1..3. Delega en run_j106_tests.bat.
rem Verificacion completa: verify_all_models.bat

set OVERALL_EXIT=0

rem --- Modelo 1 ---
set "BUILD_DIR=build_test_m1"
echo.
echo ========================================================
echo [MODEL 1] JunoUnitTests en !BUILD_DIR! (limpio)
echo ========================================================
if exist "!BUILD_DIR!" rmdir /s /q "!BUILD_DIR!"
set "JUNO_RUN_BUILD_DIR=!BUILD_DIR!"
set "JUNO_RUN_MODEL=1"
call "%~dp0run_j106_tests.bat"
if errorlevel 1 set "OVERALL_EXIT=1"

rem --- Modelo 2 ---
set "BUILD_DIR=build_test_m2"
echo.
echo ========================================================
echo [MODEL 2] JunoUnitTests en !BUILD_DIR! (limpio)
echo ========================================================
if exist "!BUILD_DIR!" rmdir /s /q "!BUILD_DIR!"
set "JUNO_RUN_BUILD_DIR=!BUILD_DIR!"
set "JUNO_RUN_MODEL=2"
call "%~dp0run_j106_tests.bat"
if errorlevel 1 set "OVERALL_EXIT=1"

rem --- Modelo 3 ---
set "BUILD_DIR=build_test_m3"
echo.
echo ========================================================
echo [MODEL 3] JunoUnitTests en !BUILD_DIR! (limpio)
echo ========================================================
if exist "!BUILD_DIR!" rmdir /s /q "!BUILD_DIR!"
set "JUNO_RUN_BUILD_DIR=!BUILD_DIR!"
set "JUNO_RUN_MODEL=3"
call "%~dp0run_j106_tests.bat"
if errorlevel 1 set "OVERALL_EXIT=1"

echo.
echo ========================================================
if !OVERALL_EXIT! EQU 0 (
    echo [SUCCESS] ALL MODELS PASSED
) else (
    echo [FAILURE] SOME MODELS HAD ERRORS
)
echo ========================================================
exit /b !OVERALL_EXIT!
