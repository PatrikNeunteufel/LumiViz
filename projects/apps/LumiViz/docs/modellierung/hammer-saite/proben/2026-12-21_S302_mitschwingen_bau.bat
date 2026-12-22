@echo off
rem S302 (31e-1): 2026-12-21_S302_mitschwingen_probe.cpp gegen InstrumentCore und den Hammer-Kern vom Stand des Repos bauen.
rem   2026-12-21_S302_mitschwingen_bau.bat <objektordner> [wurzel]      -> <objektordner>\probe.exe
rem Schalter wie 2026-12-20_S294_bindung_bau.bat (Clang aus Visual Studio 18); die Probe selbst mit AVX2, die Bibliotheken ohne.
setlocal enabledelayedexpansion
set "HIER=%~dp0"
set "OBJ=%~1"
if "%OBJ%"=="" exit /b 2
set "W=%~2"
if "%W%"=="" set "W=%HIER%..\..\..\..\..\..\.."
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul || exit /b 1
set "PATH=%VCINSTALLDIR%Tools\Llvm\x64\bin;%PATH%"
set INC=/I"%W%\projects\libs\InstrumentCore\include" /I"%W%\projects\libs\InstrumentModels\include" /I"%W%\projects\libs\InstrumentBody\include" /I"%W%\externals\pocketfft"
set SCHALTER=/nologo /std:c++20 /O2 /EHsc /MD /clang:-ffp-contract=off /clang:-fno-fast-math -D_CRT_SECURE_NO_WARNINGS -Wno-everything
if not exist "%OBJ%\fertig" (
  mkdir "%OBJ%\lib"
  clang-cl /c %SCHALTER% %INC% "%W%\projects\libs\InstrumentCore\src\*.cpp" /Fo"%OBJ%\lib\\" || exit /b 1
  clang-cl /c %SCHALTER% %INC% "%W%\projects\libs\InstrumentModels\src\hammer\*.cpp" /Fo"%OBJ%\lib\\" || exit /b 1
  echo.>"%OBJ%\fertig"
)
clang-cl %SCHALTER% /arch:AVX2 %INC% "%HIER%2026-12-21_S302_mitschwingen_probe.cpp" /Fo"%OBJ%\probe.obj" /Fe"%OBJ%\probe.exe" /link "%OBJ%\lib\*.obj" || exit /b 1
echo GEBAUT
