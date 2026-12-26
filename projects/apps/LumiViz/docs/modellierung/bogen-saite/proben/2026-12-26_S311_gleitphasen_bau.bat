@echo off
rem S311: die Probe der Gleitphasen gegen die IC-Vorlage der Klasse 3 bauen.
rem
rem   2026-12-26_S311_gleitphasen_bau.bat <ziel.exe>
rem
rem Umgebung und Clang von Visual Studio 18 (BU1), Schalter wie IC. Bogen.cpp steckt in der Probe selbst.
setlocal
if "%~1"=="" (echo Aufruf: %~nx0 ^<ziel.exe^> & exit /b 2)
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 2
set "PATH=%VCINSTALLDIR%Tools\Llvm\x64\bin;%PATH%"
set "R=%~dp0..\..\..\..\..\..\.."
set "IC=%R%\harvest\instruments-calculation\rechnung"
set "K=%IC%\klassen"
set "G=%IC%\gemeinsam"
clang++ -std=c++20 -O2 -ffp-contract=off -fno-fast-math -I "%IC%" -isystem "%R%\externals\pocketfft" ^
  "%~dp02026-12-26_S311_gleitphasen.cpp" "%K%\03_bogen_saite\Vorgaben.cpp" ^
  "%G%\Rohr.cpp" "%G%\Rohrschleife.cpp" "%G%\Koerper.cpp" "%G%\Modal.cpp" "%G%\Reibung.cpp" "%G%\Balken.cpp" ^
  "%G%\Kurve.cpp" "%G%\Werkzeug.cpp" "%G%\Fft.cpp" "%G%\Eigenzerlegung.cpp" "%G%\Json.cpp" ^
  "%IC%\messung\Bausteine.cpp" -o "%~1"
exit /b %ERRORLEVEL%
