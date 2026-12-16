@echo off
rem S279: 2026-12-16_S279_at2_modell.cpp mit den Kopfdateien der S275-Proben gegen %TEMP%\lumiviz_s273_alphorn_obj bauen.
setlocal
set "HIER=%~dp0"
set "W=C:\Users\patri\source\repos\Visuals_Project\cmake\LumiViz"
set "PROBEN=%W%\projects\apps\LumiViz\docs\modellierung\lippe-rohr\proben"
set "OBJ=%TEMP%\lumiviz_s273_alphorn_obj"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul || exit /b 1
set "PATH=%VCINSTALLDIR%Tools\Llvm\x64\bin;%PATH%"
set INC=/I"%W%\projects\libs\InstrumentCore\include" /I"%W%\projects\libs\InstrumentModels\include" /I"%W%\projects\libs\InstrumentMeasure\include" /I"%W%\projects\libs\AudioCore\include" /I"%W%\externals\pocketfft" /I"%PROBEN%"
set SCHALTER=/nologo /std:c++20 /O2 /EHsc /MD /clang:-ffp-contract=off /clang:-fno-fast-math -D_CRT_SECURE_NO_WARNINGS -Wno-everything
clang-cl %SCHALTER% %INC% "%HIER%2026-12-16_S279_at2_modell.cpp" /Fo"%OBJ%\at2_modell.obj" /Fe"%HIER%at2_modell.exe" /link "%OBJ%\bibliotheken.lib" || exit /b 1
echo GEBAUT at2_modell
