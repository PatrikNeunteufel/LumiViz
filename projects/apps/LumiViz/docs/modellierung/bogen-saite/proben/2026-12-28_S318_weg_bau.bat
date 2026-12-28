@echo off
rem S318 (36-6): die Probe zum Weg der Staerke bauen, gegen die Bibliotheken aus Release-clang.
rem   2026-12-28_S318_weg_bau.bat ^<ordner fuer Zwischendateien und weg.exe^>
rem Das Reibgesetz (BO6 a) zieht 2026-12-27_S316_reibung.py unveraendert aus dem Pruefstand von S312.
setlocal
if "%~1"=="" (echo Aufruf: %~nx0 ^<ordner^> & exit /b 2)
set "HIER=%~dp0"
set "W=%HIER%..\..\..\..\..\..\.."
set "L=%W%\out\build\windows-ninja-release-clang\libs"
C:\Users\patri\AppData\Local\Programs\Python\Python312\python.exe -X utf8 -B "%HIER%2026-12-27_S316_reibung.py" "%~1\2026-12-27_S316_reibung.inc" || exit /b 1
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul || exit /b 1
set "PATH=%VCINSTALLDIR%Tools\Llvm\x64\bin;%PATH%"
clang-cl /nologo /std:c++20 /O2 /arch:AVX2 /EHsc /MD /utf-8 /clang:-ffp-contract=off -D_CRT_SECURE_NO_WARNINGS ^
  /I"%W%\projects\libs\InstrumentCore\include" /I"%W%\projects\libs\InstrumentModels\include" /I"%~1" ^
  "%HIER%2026-12-28_S318_weg.cpp" /Fo"%~1\weg.obj" /Fe"%~1\weg.exe" /link ^
  "%L%\InstrumentModels\lib\Release\InstrumentModels.lib" "%L%\InstrumentCore\lib\Release\InstrumentCore.lib"
exit /b %ERRORLEVEL%
