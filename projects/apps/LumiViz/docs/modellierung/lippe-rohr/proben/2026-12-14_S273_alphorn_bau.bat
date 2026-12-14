@echo off
rem S273 (Seitensitzung LR11-1 a / RT1 a): eine Probe des Alphorns bauen.
rem   2026-12-14_S273_alphorn_bau.bat <probe> [wurzel]
rem <probe> = Name ohne Datum und Endung, etwa alphorn_spitze2. [wurzel] = Ordner mit projects\libs und
rem externals\pocketfft (Vorgabe: das Repo; gerechnet an einem Schnappschuss des Arbeitsstands vom 14.12.2026 auf 09315c6b
rem mit den Aenderungen der Hauptsitzung S273 an Blech.cpp, BlechKern.cpp, BlechStimmen.cpp, Tonkern.cpp).
rem Clang aus Visual Studio 18 (BU1), Schalter wie die Bibliotheken (E1 a). Alle Quellen der vier Bibliotheken werden
rem mitgebaut (je Ordner eigene Objekte: Vorgaben.cpp und Dynamik.cpp gibt es mehrfach), dann die Probe dagegen gelinkt.
setlocal enabledelayedexpansion
set "HIER=%~dp0"
set "W=%~2"
if "%W%"=="" set "W=%HIER%..\..\..\..\..\..\.."
set "OBJ=%TEMP%\lumiviz_s273_alphorn_obj"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul || exit /b 1
set "PATH=%VCINSTALLDIR%Tools\Llvm\x64\bin;%PATH%"
set INC=/I"%W%\projects\libs\InstrumentCore\include" /I"%W%\projects\libs\InstrumentModels\include" /I"%W%\projects\libs\InstrumentMeasure\include" /I"%W%\projects\libs\AudioCore\include" /I"%W%\externals\pocketfft" /I"%HIER%."
set SCHALTER=/nologo /std:c++20 /O2 /EHsc /MD /clang:-ffp-contract=off /clang:-fno-fast-math -D_CRT_SECURE_NO_WARNINGS -Wno-everything
if not exist "%OBJ%\fertig" (
  if exist "%OBJ%" rmdir /s /q "%OBJ%"
  mkdir "%OBJ%"
  set /a N=0
  rem S274: je Bibliothek ein Unterprogramm — `for /r` nimmt als Wurzel keine Variable einer aeusseren `for`-Schleife
  rem (mit "%W%\projects\libs\%%L\src" lief die Schleife leer, und eine leere Bibliothek galt als fertig).
  for %%L in (InstrumentCore InstrumentModels InstrumentMeasure AudioCore) do (
    call :bibliothek "%W%\projects\libs\%%L\src" || exit /b 1
  )
  if !N! EQU 0 (
    echo Keine Quellen unter "%W%\projects\libs" gefunden
    exit /b 1
  )
  set OBJS=
  for /r "%OBJ%" %%o in (*.obj) do set OBJS=!OBJS! "%%o"
  lib /nologo /OUT:"%OBJ%\bibliotheken.lib" !OBJS! || exit /b 1
  echo.>"%OBJ%\fertig"
)
clang-cl %SCHALTER% %INC% "%HIER%2026-12-14_S273_%~1.cpp" /Fo"%OBJ%\%~1.obj" /Fe"%HIER%%~1.exe" /link "%OBJ%\bibliotheken.lib" || exit /b 1
echo GEBAUT %~1
exit /b 0

:bibliothek
for /d /r "%~1" %%d in (.) do (
  if exist "%%d\*.cpp" (
    set /a N+=1
    mkdir "%OBJ%\!N!"
    clang-cl /c %SCHALTER% %INC% "%%d\*.cpp" /Fo"%OBJ%\!N!\\" || exit /b 1
  )
)
exit /b 0
