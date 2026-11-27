@echo off
setlocal

set "MODEL=%~1"
if "%MODEL%"=="" set "MODEL=1"

set "BUILD_DIR=build_test_m%MODEL%"
echo [INFO] Modelo %MODEL% - directorio limpio: %BUILD_DIR%
if exist "%BUILD_DIR%" rmdir /s /q "%BUILD_DIR%"

set "JUNO_RUN_BUILD_DIR=%BUILD_DIR%"
set "JUNO_RUN_MODEL=%MODEL%"

call "%~dp0run_j106_tests.bat" %2 %3 %4 %5 %6 %7 %8 %9
exit /b %ERRORLEVEL%
