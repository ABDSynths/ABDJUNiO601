@echo off
rem ============================================================================
rem build_env.bat - Deteccion unica de toolchain para ABDJUNiO601
rem ----------------------------------------------------------------------------
rem Detecta Visual Studio (BuildTools o Community/Professional/Enterprise, VS 17
rem o 18), CMake y el Emscripten SDK, y deja las variables listas para usar:
rem
rem   VS_PATH       instancia de Visual Studio encontrada
rem   VC_VARS       ...\VC\Auxiliary\Build\vcvarsall.bat
rem   VS_GENERATOR  generador de CMake acorde a la version instalada
rem   VS_INSTANCE   valor para -DCMAKE_GENERATOR_INSTANCE
rem   CMAKE_PATH    ejecutable de CMake (PATH o el que trae Visual Studio)
rem   EMSDK_PATH    raiz del emsdk (si existe)
rem   EMSDK_ENV     ...\emsdk_env.bat
rem   JUCE_PATH     raiz de JUCE (con CMakeLists.txt y modules\)
rem
rem Uso:  call "%~dp0scripts\build_env.bat"
rem       -> errorlevel 1 si no hay Visual Studio o CMake.
rem       Tambien expone :ConfigureRetry, la configuracion de CMake con
rem       reintento --fresh que usan todos los .bat de build.
rem No usa setlocal a proposito: las variables deben sobrevivir a la llamada.
rem ============================================================================

rem Despacho: los .bat llaman a este fichero con el label como primer argumento
rem porque 'call :label' no atraviesa ficheros.
if /i not "%~1"==":ConfigureRetry" goto :DetectEnv
shift
goto :ConfigureRetry

:DetectEnv
rem ProgramFiles(x86) se expande a variables simples: el nombre con parentesis
rem rompe el parseo de cualquier bloque if/for en el que se use directamente.
set "PF=%ProgramFiles%"
set "PF86=%ProgramFiles(x86)%"

rem --- Visual Studio ----------------------------------------------------------
set "VSWHERE=%PF86%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VS_PATH="
if exist "%VSWHERE%" call :VsWhere
if not defined VS_PATH call :ProbeVsPaths
if not defined VS_PATH (
    echo [ERROR] Visual Studio con herramientas C++ ^(MSVC^) no encontrado.
    exit /b 1
)
set "VC_VARS=%VS_PATH%\VC\Auxiliary\Build\vcvarsall.bat"

rem --- vswhere en PATH --------------------------------------------------------
rem VsDevCmd.bat invoca 'vswhere.exe' sin ruta y sin buscar en el directorio
rem actual (NoDefaultCurrentDirectoryInExePath). Con el Installer en PATH el
rem aviso desaparece sin tocar los .bat de Microsoft; solo si no esta ya.
set "VS_INSTALLER=%PF86%\Microsoft Visual Studio\Installer"
set "PATH_HAS_INSTALLER="
for %%P in ("%PATH:;=" "%") do if /i "%%~P"=="%VS_INSTALLER%" set "PATH_HAS_INSTALLER=1"
if exist "%VS_INSTALLER%\vswhere.exe" if not defined PATH_HAS_INSTALLER set "PATH=%VS_INSTALLER%;%PATH%"
set "PATH_HAS_INSTALLER="

rem --- VSCMD_START_DIR ---------------------------------------------------------
rem VsDevCmd.bat acaba con 'cd /d "%VSCMD_START_DIR%"' sin comprobar la ruta
rem (vsdevcmd_end.bat): una carpeta borrada hace que cmd avise en cada vcvarsall.
if defined VSCMD_START_DIR if not exist "%VSCMD_START_DIR%" set "VSCMD_START_DIR="

rem El generador tiene que coincidir con la version instalada; si no, CMake
rem aborta con "could not find specified instance of Visual Studio".
set "VS_GENERATOR=Visual Studio 18 2026"
set "VS_PROBE=%VS_PATH:\18\=%"
if "%VS_PROBE%"=="%VS_PATH%" set "VS_GENERATOR=Visual Studio 17 2022"
set "VS_INSTANCE=%VS_PATH%"

rem --- CMake ------------------------------------------------------------------
set "CMAKE_PATH="
for /f "delims=" %%C in ('where cmake 2^>nul') do if not defined CMAKE_PATH set "CMAKE_PATH=%%C"
if not defined CMAKE_PATH if exist "%VS_PATH%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" set "CMAKE_PATH=%VS_PATH%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if not defined CMAKE_PATH (
    echo [ERROR] CMake no encontrado ^(ni en PATH ni en Visual Studio^).
    exit /b 1
)

rem --- Emscripten -------------------------------------------------------------
rem Regla de la casa, la misma que con JUCE: variable de entorno primero y,
rem si no vale, una carpeta relativa a este repo. Nada de letras de disco:
rem antes se probaban D:\desarrollos\emsdk y C:\emsdk, y en otra maquina el
rem configure caia sin decir por que.
rem   1. EMSDK_ROOT, EMSDK y EMSDK_PATH: la raiz puesta a mano o por un
rem      emsdk_env.bat ya activo en esta consola. Se prueban las tres, en ese
rem      orden, y gana la primera que tenga emsdk_env.bat dentro: una variable
rem      que apunte a otro sitio no puede tapar a la siguiente que si sirve.
rem   2. ..\..\emsdk y ..\..\..\emsdk: la instalacion junto a la suite, dos y
rem      tres niveles por encima de scripts\.
rem Las comillas se quitan porque estas variables llegan a veces con ellas
rem literales (set EMSDK="D:\...") y entonces exist no acierta nunca.
rem EMSDK_PATH es a la vez entrada y salida: se guarda antes de limpiarla.
set "EMSDK_CAND="
if defined EMSDK_PATH set "EMSDK_CAND=%EMSDK_PATH:"=%"
set "EMSDK_PATH="
if defined EMSDK_ROOT call :EmsdkTry "%EMSDK_ROOT%"
if defined EMSDK call :EmsdkTry "%EMSDK%"
if defined EMSDK_CAND call :EmsdkTry "%EMSDK_CAND%"
set "EMSDK_CAND="
for %%I in ("%~dp0..\..\emsdk" "%~dp0..\..\..\emsdk") do if not defined EMSDK_PATH if exist "%%~fI\emsdk_env.bat" set "EMSDK_PATH=%%~fI"
set "EMSDK_ENV="
if defined EMSDK_PATH set "EMSDK_ENV=%EMSDK_PATH%\emsdk_env.bat"

rem --- JUCE -------------------------------------------------------------------
rem Orden: JUCE_PATH del entorno y, si no vale, la copia del repo (..\JUCE).
rem No hay rutas con letra de disco: antes se colaban D:\desarrollos\juce y
rem C:\JUCE, y en otra maquina el configure caia sin decir por que.
rem Los .bat lo pasan a CMake como -DJUCE_PATH para que no se use en silencio
rem una copia distinta del repo.
if defined JUCE_PATH set JUCE_PATH=%JUCE_PATH:"=%
set "JUCE_REPO="
if exist "%~dp0..\JUCE\CMakeLists.txt" for %%I in ("%~dp0..\JUCE") do set "JUCE_REPO=%%~fI"
if not defined JUCE_PATH if defined JUCE_REPO set "JUCE_PATH=%JUCE_REPO%"
if not defined JUCE_PATH (
    echo [ERROR] No se encontro JUCE.
    echo   Define JUCE_PATH con la raiz de JUCE, o deja la copia en JUCE\
    echo   dentro de este repo. Sin JUCE, CMake no configura.
    exit /b 1
)

exit /b 0

rem ============================================================================
rem Subrutinas
rem ============================================================================

:EmsdkTry
rem %1 = raiz candidata de emsdk. Deja EMSDK_PATH puesta si ahi vive
rem emsdk_env.bat, y no la toca si ya estaba: la primera raiz que vale gana.
if defined EMSDK_PATH goto :eof
set "_EMSDK_TRY=%~1"
set "_EMSDK_TRY=%_EMSDK_TRY:"=%"
if "%_EMSDK_TRY:~-1%"=="\" set "_EMSDK_TRY=%_EMSDK_TRY:~0,-1%"
if exist "%_EMSDK_TRY%\emsdk_env.bat" set "EMSDK_PATH=%_EMSDK_TRY%"
set "_EMSDK_TRY="
goto :eof

:ConfigureRetry
rem CMake configure con reintento --fresh. %1 = -S, %2 = -B, %3 = aviso previo;
rem las -D propias van en CMAKE_CONFIG_EXTRA (en variable, no como argumento,
rem porque 'call' parte los argumentos por '='). Devuelve 0 si algun intento
rem configura y, si fallan los dos, el codigo del ultimo.
set "_CFG_SRC=%~1"
set "_CFG_DIR=%~2"
set "_CFG_WARN=%~3"

"%CMAKE_PATH%" -S "%_CFG_SRC%" -B "%_CFG_DIR%" -G "%VS_GENERATOR%" -A x64 -DCMAKE_GENERATOR_INSTANCE="%VS_INSTANCE%" -DJUCE_PATH="%JUCE_PATH%" %CMAKE_CONFIG_EXTRA%
if "%ERRORLEVEL%"=="0" goto :ConfigureRetryOk

echo %_CFG_WARN%
if exist "%_CFG_DIR%\_juce" rmdir /s /q "%_CFG_DIR%\_juce"
"%CMAKE_PATH%" --fresh -S "%_CFG_SRC%" -B "%_CFG_DIR%" -G "%VS_GENERATOR%" -A x64 -DCMAKE_GENERATOR_INSTANCE="%VS_INSTANCE%" -DJUCE_PATH="%JUCE_PATH%" %CMAKE_CONFIG_EXTRA%
if "%ERRORLEVEL%"=="0" goto :ConfigureRetryOk

rem Se devuelve el codigo del ultimo intento, no un 1 fijo: los mensajes de error
rem de los llamantes lo imprimen tal cual.
set "_CFG_RC=%ERRORLEVEL%"
set "_CFG_SRC="
set "_CFG_DIR="
set "_CFG_WARN="
exit /b %_CFG_RC%

:ConfigureRetryOk
set "_CFG_RC="
set "_CFG_SRC="
set "_CFG_DIR="
set "_CFG_WARN="
exit /b 0

:VsWhere
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
    if not defined VS_PATH set "VS_PATH=%%i"
)
goto :eof

:ProbeVsPaths
for %%V in (
    "%PF%\Microsoft Visual Studio\18\Community"
    "%PF%\Microsoft Visual Studio\18\Professional"
    "%PF%\Microsoft Visual Studio\18\Enterprise"
    "%PF86%\Microsoft Visual Studio\18\BuildTools"
    "%PF%\Microsoft Visual Studio\17\Community"
    "%PF%\Microsoft Visual Studio\17\Professional"
    "%PF86%\Microsoft Visual Studio\17\BuildTools"
) do (
    if not defined VS_PATH if exist "%%~V\VC\Auxiliary\Build\vcvarsall.bat" set "VS_PATH=%%~V"
)
goto :eof
