@echo off
setlocal EnableExtensions

rem ============================================================================
rem check_stale_builds.bat - Alias de scripts\check_build_freshness.py.
rem
rem Recorre build, build-ci, build_j6, build_verify, build_supersix y
rem build_j106 y lista los binarios (.exe/.dll) anteriores al fichero mas
rem reciente de Source\. No borra ni recompila nada.
rem
rem Devuelve 0 si todos los binarios estan al dia, 1 si hay alguno obsoleto y
rem 2 si no se puede auditar (p. ej. falta Source\ o python). Los build dirs
rem que no existen se saltan con [SKIP].
rem
rem Uso:
rem   check_stale_builds.bat
rem   check_stale_builds.bat --source-dir Tests\fixtures
rem   check_stale_builds.bat --build-dirs build_j106 build_supersix
rem
rem Los argumentos se reenvian tal cual al script Python.
rem ============================================================================

where python >nul 2>&1
if errorlevel 1 (
    echo [ERROR] python no esta en PATH; no se puede auditar la frescura.
    exit /b 2
)

python "%~dp0scripts\check_build_freshness.py" %*
exit /b %ERRORLEVEL%
