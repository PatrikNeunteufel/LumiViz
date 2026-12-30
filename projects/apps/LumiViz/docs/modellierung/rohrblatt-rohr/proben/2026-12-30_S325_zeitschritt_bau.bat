@echo off
rem S325 (37-4): ein Programm des Pruefstands im Zeitbereich gegen die Bibliotheken aus Release-clang bauen.
rem   2026-12-30_S325_zeitschritt_bau.bat <quelle.cpp> <ziel.exe>
setlocal
if "%~2"=="" (echo Aufruf: %~nx0 ^<quelle.cpp^> ^<ziel.exe^> & exit /b 2)
set "HIER=%~dp0"
set "W=%HIER%..\..\..\..\..\..\.."
set "L=%W%\out\build\windows-ninja-release-clang\libs"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul || exit /b 1
set "PATH=%VCINSTALLDIR%Tools\Llvm\x64\bin;%PATH%"
clang-cl /nologo /std:c++20 /O2 /EHsc /MD /utf-8 /W4 /clang:-ffp-contract=off -D_CRT_SECURE_NO_WARNINGS ^
  /I"%W%\projects\libs\InstrumentCore\include" /I"%W%\projects\libs\InstrumentModels\include" ^
  "%HIER%%~1" /Fo"%~dpn2.obj" /Fe"%~2" /link ^
  "%L%\InstrumentModels\lib\Release\InstrumentModels.lib" "%L%\InstrumentCore\lib\Release\InstrumentCore.lib"
exit /b %ERRORLEVEL%
