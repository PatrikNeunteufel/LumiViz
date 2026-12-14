@echo off
rem S274 (ZR1 a): eine Probe 2026-12-14_S274_<probe>.cpp gegen die Bibliotheken bauen, die
rem 2026-12-14_S273_alphorn_bau.bat in %TEMP%\lumiviz_s273_alphorn_obj abgelegt hat (dieses Skript zuerst einmal laufen
rem lassen, etwa mit alphorn_stimmen_hf). Schalter wie dort.
rem   2026-12-14_S274_alphorn_bau.bat <probe> [wurzel]
setlocal
set "HIER=%~dp0"
set "W=%~2"
if "%W%"=="" set "W=%HIER%..\..\..\..\..\..\.."
set "OBJ=%TEMP%\lumiviz_s273_alphorn_obj"
if not exist "%OBJ%\bibliotheken.lib" (
  echo Bibliotheken fehlen: zuerst 2026-12-14_S273_alphorn_bau.bat alphorn_stimmen_hf
  exit /b 1
)
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul || exit /b 1
set "PATH=%VCINSTALLDIR%Tools\Llvm\x64\bin;%PATH%"
set INC=/I"%W%\projects\libs\InstrumentCore\include" /I"%W%\projects\libs\InstrumentModels\include" /I"%W%\projects\libs\InstrumentMeasure\include" /I"%W%\projects\libs\AudioCore\include" /I"%W%\externals\pocketfft" /I"%HIER%."
set SCHALTER=/nologo /std:c++20 /O2 /EHsc /MD /clang:-ffp-contract=off /clang:-fno-fast-math -D_CRT_SECURE_NO_WARNINGS -Wno-everything
clang-cl %SCHALTER% %INC% "%HIER%2026-12-14_S274_%~1.cpp" /Fo"%OBJ%\%~1.obj" /Fe"%HIER%%~1.exe" /link "%OBJ%\bibliotheken.lib" || exit /b 1
echo GEBAUT %~1
