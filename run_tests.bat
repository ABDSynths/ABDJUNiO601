@echo off
call "D:\desarrollos\ABDSynths\ABDJUNiO601\scripts\build_env.bat"
if errorlevel 1 exit /b 1
call "%VC_VARS%" x64
if errorlevel 1 exit /b 1
echo === BUILDING JunoUnitTests ===
D:\desarrollos\cmake\bin\cmake.exe --build D:\desarrollos\ABDSynths\ABDJUNiO601\build_j106 --config Release --target JunoUnitTests --parallel 8
if errorlevel 1 exit /b 1
echo === BUILD OK ===
D:\desarrollos\cmake\bin\ctest.exe --test-dir D:\desarrollos\ABDSynths\ABDJUNiO601\build_j106 -C Release -R "JunoUnitTests" --output-on-failure
if errorlevel 1 exit /b 1
echo === ALL TESTS PASSED ===
