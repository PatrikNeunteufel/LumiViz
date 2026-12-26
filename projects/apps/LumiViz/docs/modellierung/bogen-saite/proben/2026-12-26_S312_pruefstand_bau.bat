@echo off
rem S312 (36-3): den Pruefstand der gestrichenen Saite bauen (eigenstaendig, ohne Bibliotheken).
rem   2026-12-26_S312_pruefstand_bau.bat <ziel.exe>
setlocal
if "%~1"=="" (echo Aufruf: %~nx0 ^<ziel.exe^> & exit /b 2)
set "HIER=%~dp0"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul || exit /b 1
set "PATH=%VCINSTALLDIR%Tools\Llvm\x64\bin;%PATH%"
clang-cl /nologo /std:c++20 /O2 /arch:AVX2 /EHsc /MD /utf-8 /clang:-ffp-contract=off -D_CRT_SECURE_NO_WARNINGS ^
  "%HIER%2026-12-26_S312_pruefstand.cpp" /Fo"%~dpn1.obj" /Fe"%~1"
exit /b %ERRORLEVEL%
