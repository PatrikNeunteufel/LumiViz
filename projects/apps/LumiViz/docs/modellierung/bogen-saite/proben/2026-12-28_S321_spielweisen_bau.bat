@echo off
rem S321 (36-8a): die Probe zu den Spielweisen bauen, gegen die Bibliotheken aus Release-clang.
rem   2026-12-28_S321_spielweisen_bau.bat ^<ordner fuer Zwischendateien und spielweisen.exe^>
setlocal
if "%~1"=="" (echo Aufruf: %~nx0 ^<ordner^> & exit /b 2)
set "HIER=%~dp0"
set "W=%HIER%..\..\..\..\..\..\.."
set "L=%W%\out\build\windows-ninja-release-clang\libs"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul || exit /b 1
set "PATH=%VCINSTALLDIR%Tools\Llvm\x64\bin;%PATH%"
clang-cl /nologo /std:c++20 /O2 /arch:AVX2 /EHsc /MD /utf-8 /clang:-ffp-contract=off -D_CRT_SECURE_NO_WARNINGS ^
  /I"%W%\projects\libs\InstrumentCore\include" /I"%W%\projects\libs\InstrumentModels\include" /I"%W%\projects\libs\InstrumentMeasure\include" /I"%~1" ^
  "%HIER%2026-12-28_S321_spielweisen.cpp" /Fo"%~1\spielweisen.obj" /Fe"%~1\spielweisen.exe" /link ^
  "%L%\InstrumentMeasure\lib\Release\InstrumentMeasure.lib" "%L%\AudioCore\lib\Release\AudioCore.lib" ^
  "%L%\InstrumentModels\lib\Release\InstrumentModels.lib" "%L%\InstrumentCore\lib\Release\InstrumentCore.lib"
exit /b %ERRORLEVEL%
