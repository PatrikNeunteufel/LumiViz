@echo off
rem S331 (38-6): eine Messprobe der Floeten gegen die fertig gebauten Bibliotheken aus Release-clang bauen (Fassung von 2026-12-30_S326_atem_bau.bat).
rem   2027-01-01_S331_ansatz_bau.bat ^<ziel.exe^>
setlocal
if "%~1"=="" (echo Aufruf: %~nx0 ^<ziel.exe^> & exit /b 2)
set "HIER=%~dp0"
set "W=%HIER%..\..\..\..\..\..\.."
set "L=%W%\out\build\windows-ninja-release-clang\libs"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul || exit /b 1
set "PATH=%VCINSTALLDIR%Tools\Llvm\x64\bin;%PATH%"
clang-cl /nologo /std:c++20 /O2 /EHsc /MD /utf-8 /clang:-ffp-contract=off -D_CRT_SECURE_NO_WARNINGS ^
  /I"%W%\projects\libs\InstrumentCore\include" /I"%W%\projects\libs\InstrumentModels\include" ^
  /I"%W%\projects\libs\InstrumentMeasure\include" /I"%W%\projects\libs\AudioCore\include" ^
  "%HIER%2027-01-01_S331_ansatz.cpp" /Fo"%~dpn1.obj" /Fe"%~1" /link ^
  "%L%\InstrumentMeasure\lib\Release\InstrumentMeasure.lib" "%L%\InstrumentModels\lib\Release\InstrumentModels.lib" ^
  "%L%\InstrumentCore\lib\Release\InstrumentCore.lib" "%L%\AudioCore\lib\Release\AudioCore.lib"
exit /b %ERRORLEVEL%
