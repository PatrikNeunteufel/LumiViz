@echo off
rem Beleg 34m-1 (S247): abdruck_blech.cpp gegen die IC-Vorlage der Klasse 7 bauen und laufen lassen.
rem
rem   abdruck_blech.bat Ausgabeordner [IC-rechnung]
rem
rem Ohne zweiten Ordner gilt die Vorlage im Repo: harvest\instruments-calculation\rechnung.
rem Seit S298 (34m-11) ist klassen\07_lippe_rohr dort archiviert: die Vorlage aus dem Git-Verlauf holen, etwa
rem   git archive bd29255e harvest/instruments-calculation/rechnung | tar -x -C <ordner>
rem und <ordner>\harvest\instruments-calculation\rechnung als zweiten Ordner angeben.
rem Baut mit MSVC (cl /O2 /fp:precise /MD) in der Umgebung von Visual Studio 18 - die Plattform von IC
rem werte/abdruck_msvc.txt - und schreibt blech_ic.txt in den Ausgabeordner. Die Vorlage bleibt unberuehrt.
rem Endet mit 1, wenn die drei IC-Abdruecke nicht gleich abdruck_msvc.txt sind.
rem Nur ASCII in dieser Datei: cmd liest sie in der Codepage der Konsole.
setlocal
if "%~1"=="" (echo Aufruf: abdruck_blech.bat Ausgabeordner [IC-rechnung] & exit /b 2)
set "AUS=%~f1"
if "%~2"=="" (set "IC=%~dp0..\..\..\..\..\..\harvest\instruments-calculation\rechnung") else (set "IC=%~2")
for %%I in ("%IC%") do set "IC=%%~fI"
set "PF=%IC%\..\..\..\externals\pocketfft"
for %%I in ("%PF%") do set "PF=%%~fI"
set "VCVARS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
call "%VCVARS%" >nul || exit /b 2
if not exist "%AUS%" mkdir "%AUS%"
pushd "%AUS%"
cl /nologo /std:c++20 /O2 /DNDEBUG /MD /EHsc /fp:precise /utf-8 /I"%IC%" /I"%PF%" "%~dp0abdruck_blech.cpp" "%IC%\klassen\07_lippe_rohr\Blech.cpp" "%IC%\klassen\07_lippe_rohr\Vorgaben.cpp" "%IC%\gemeinsam\Rohr.cpp" "%IC%\gemeinsam\Rohrschleife.cpp" "%IC%\gemeinsam\Kurve.cpp" "%IC%\gemeinsam\Werkzeug.cpp" "%IC%\gemeinsam\Fft.cpp" "%IC%\gemeinsam\Eigenzerlegung.cpp" "%IC%\gemeinsam\Balken.cpp" "%IC%\messung\Bausteine.cpp" /Fe:abdruck_blech.exe > bau.log
set "RC=%ERRORLEVEL%"
popd
if not "%RC%"=="0" (type "%AUS%\bau.log" & exit /b 1)
"%AUS%\abdruck_blech.exe" > "%AUS%\blech_ic.txt" || (echo IC-Abdruecke ungleich, siehe %AUS%\blech_ic.txt & exit /b 1)
echo geschrieben: %AUS%\blech_ic.txt
exit /b 0
