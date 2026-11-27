@echo off

rem ============================================================================
rem build_test_j106.bat - Alias historico de run_j106_tests.bat.
rem
rem Se conserva por compatibilidad: ya no duplica configure/build/run ni
rem mantiene un build_test_j106 propio. El camino canonico compila build_j106
rem (incremental) y solo ejecuta la suite si el build pasa.
rem
rem   build_test_j106.bat
rem   build_test_j106.bat --only="Calibration profile migration"
rem ============================================================================

call "%~dp0run_j106_tests.bat" %*
exit /b %ERRORLEVEL%
