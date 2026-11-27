@echo off
setlocal EnableExtensions

rem run_supersix_tests.bat - JunoUnitTests para build_supersix (modelo 0).
rem Delega en run_j106_tests.bat. Argumentos se pasan tal cual.

set "JUNO_RUN_BUILD_DIR=build_supersix"
set "JUNO_RUN_MODEL=0"

call "%~dp0run_j106_tests.bat" %*
exit /b %ERRORLEVEL%
