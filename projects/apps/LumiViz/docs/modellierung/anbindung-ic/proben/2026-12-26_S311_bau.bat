@echo off
rem S311: ein Messprogramm gegen die IC-Vorlagen der Klassen 3, 6, 8, 9, 11 bauen (harvest/instruments-calculation, wird
rem sonst nicht gebaut). Muster: docs/modellierung/lippe-rohr/proben/2026-12-06_S245_bau.bat.
rem
rem   2026-12-26_S311_bau.bat <quelle.cpp> <ziel.exe>
rem
rem Umgebung und Clang von Visual Studio 18 (BU1), Schalter wie IC (keine Kontraktion, kein fast-math).
setlocal
if "%~2"=="" (echo Aufruf: %~nx0 ^<quelle.cpp^> ^<ziel.exe^> & exit /b 2)
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 2
set "PATH=%VCINSTALLDIR%Tools\Llvm\x64\bin;%PATH%"
set "R=%~dp0..\..\..\..\..\..\.."
set "IC=%R%\harvest\instruments-calculation\rechnung"
set "K=%IC%\klassen"
set "G=%IC%\gemeinsam"
clang++ -std=c++20 -O2 -ffp-contract=off -fno-fast-math -I "%IC%" -isystem "%R%\externals\pocketfft" "%~1" ^
  "%K%\03_bogen_saite\Bogen.cpp" "%K%\03_bogen_saite\Vorgaben.cpp" ^
  "%K%\06_becken_gong\Becken.cpp" "%K%\06_becken_gong\Vorgaben.cpp" ^
  "%K%\08_rohrblatt_rohr\Rohrblatt.cpp" "%K%\08_rohrblatt_rohr\Vorgaben.cpp" ^
  "%K%\09_luftstrahl_rohr\Luftstrahl.cpp" "%K%\09_luftstrahl_rohr\Vorgaben.cpp" ^
  "%K%\11_tonrad\Orgel.cpp" ^
  "%G%\Rohr.cpp" "%G%\Rohrschleife.cpp" "%G%\Koerper.cpp" "%G%\Modal.cpp" "%G%\Reibung.cpp" "%G%\Balken.cpp" ^
  "%G%\Kurve.cpp" "%G%\Werkzeug.cpp" "%G%\Fft.cpp" "%G%\Eigenzerlegung.cpp" "%G%\Json.cpp" ^
  "%IC%\messung\Bausteine.cpp" -o "%~2"
exit /b %ERRORLEVEL%
