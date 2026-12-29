@echo off
rem S323: die Probe zum Tremolo bauen, gegen die Bibliotheken aus Release-clang.
rem   2026-12-29_S323_tremolo_bau.bat ^<ordner fuer Zwischendateien und tremolo.exe^>
setlocal
if "%~1"=="" (echo Aufruf: %~nx0 ^<ordner^> & exit /b 2)
set "HIER=%~dp0"
set "W=%HIER%..\..\..\..\..\..\.."
set "L=%W%\out\build\windows-ninja-release-clang\libs"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul || exit /b 1
set "PATH=%VCINSTALLDIR%Tools\Llvm\x64\bin;%PATH%"
clang-cl /nologo /std:c++20 /O2 /arch:AVX2 /EHsc /MD /utf-8 /clang:-ffp-contract=off -D_CRT_SECURE_NO_WARNINGS ^
  /I"%W%\projects\libs\InstrumentCore\include" /I"%W%\projects\libs\InstrumentModels\include" ^
  "%HIER%2026-12-29_S323_tremolo.cpp" /Fo"%~1\tremolo.obj" /Fe"%~1\tremolo.exe" /link ^
  "%L%\InstrumentModels\lib\Release\InstrumentModels.lib" "%L%\InstrumentCore\lib\Release\InstrumentCore.lib"
exit /b %ERRORLEVEL%
