@echo off
rem S279: 2026-12-16_S279_at1_messung.cpp gegen die Bibliotheken aus %TEMP%\lumiviz_s273_alphorn_obj bauen (wie 2026-12-14_S275_k1_bau.bat).
setlocal
set "HIER=%~dp0"
set "W=C:\Users\patri\source\repos\Visuals_Project\cmake\LumiViz"
set "OBJ=%TEMP%\lumiviz_s273_alphorn_obj"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul || exit /b 1
set "PATH=%VCINSTALLDIR%Tools\Llvm\x64\bin;%PATH%"
set INC=/I"%W%\projects\libs\InstrumentCore\include" /I"%W%\projects\libs\InstrumentModels\include" /I"%W%\projects\libs\InstrumentMeasure\include" /I"%W%\projects\libs\AudioCore\include" /I"%W%\externals\pocketfft"
set SCHALTER=/nologo /std:c++20 /O2 /EHsc /MD /clang:-ffp-contract=off /clang:-fno-fast-math -D_CRT_SECURE_NO_WARNINGS -Wno-everything
clang-cl %SCHALTER% %INC% "%HIER%2026-12-16_S279_at1_messung.cpp" /Fo"%OBJ%\at1_messung.obj" /Fe"%HIER%at1_messung.exe" /link "%OBJ%\bibliotheken.lib" || exit /b 1
echo GEBAUT at1_messung
