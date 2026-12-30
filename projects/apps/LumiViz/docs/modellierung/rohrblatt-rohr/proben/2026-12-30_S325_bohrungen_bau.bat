@echo off
rem S325 (37-2): das Vergleichsprogramm der Bohrungen direkt aus den Quellen der Bibliothek bauen (nur Tube und Bores).
rem   2026-12-30_S325_bohrungen_bau.bat <ziel.exe>
setlocal
if "%~1"=="" (echo Aufruf: %~nx0 ^<ziel.exe^> & exit /b 2)
set "HIER=%~dp0"
set "M=%HIER%..\..\..\..\..\..\libs\InstrumentModels"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul || exit /b 1
set "PATH=%VCINSTALLDIR%Tools\Llvm\x64\bin;%PATH%"
clang-cl /nologo /std:c++20 /O2 /EHsc /MD /utf-8 /W4 /clang:-ffp-contract=off /I"%M%\..\InstrumentCore\include" /I"%M%\include" ^
  "%HIER%2026-12-30_S325_bohrungen_messung.cpp" "%M%\src\common\Tube.cpp" "%M%\src\woodwind\Bores.cpp" ^
  /Fo"%~dp1/" /Fe"%~1"
exit /b %ERRORLEVEL%
