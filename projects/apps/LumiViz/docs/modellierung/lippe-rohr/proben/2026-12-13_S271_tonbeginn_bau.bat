@echo off
rem S271 Tonbeginn: Probe bauen. %1 = Wurzel mit projects\libs und externals\pocketfft (Vorgabe: das Repo; gerechnet in S271
rem an einem Abzug von ec86ca0a), %2 = Ziel der Exe. Clang aus Visual Studio 18 (BU1), Schalter wie InstrumentModels (E1 a).
setlocal
set "HIER=%~dp0"
set "W=%~1"
if "%W%"=="" set "W=%HIER%..\..\..\..\..\..\.."
set "ZIEL=%~2"
if "%ZIEL%"=="" set "ZIEL=%HIER%tonbeginn.exe"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set "PATH=%VCINSTALLDIR%Tools\Llvm\x64\bin;%PATH%"
set "C=%W%\projects\libs\InstrumentCore\src"
set "M=%W%\projects\libs\InstrumentModels\src"
clang-cl /nologo /std:c++20 /O2 /EHsc /MD /clang:-ffp-contract=off /clang:-fno-fast-math -Wno-everything ^
  /I"%W%\projects\libs\InstrumentCore\include" /I"%W%\projects\libs\InstrumentModels\include" /I"%W%\externals\pocketfft" /I"%HIER%." ^
  "%HIER%2026-12-13_S271_tonbeginn.cpp" "%HIER%2026-12-13_S271_tonbeginn_blech.cpp" ^
  "%M%\blech\Bohrungen.cpp" "%M%\blech\Vorgaben.cpp" ^
  "%M%\gemeinsam\Rohr.cpp" "%M%\gemeinsam\Rohrschleife.cpp" "%M%\gemeinsam\Wellenschleife.cpp" "%M%\gemeinsam\Modalresonator.cpp" ^
  "%M%\gemeinsam\Avx.cpp" "%M%\gemeinsam\Skalarprodukt.cpp" "%M%\gemeinsam\Polbank.cpp" "%M%\gemeinsam\Umlauf.cpp" ^
  "%C%\Kurve.cpp" "%C%\Fft.cpp" "%C%\Pool.cpp" ^
  /Fo"%TEMP%\\" /Fe"%ZIEL%"
