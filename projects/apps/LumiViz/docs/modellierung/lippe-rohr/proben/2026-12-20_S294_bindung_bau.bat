@echo off
rem S294 (34m-10h): eine Probe 2026-12-20_S294_bindung_<probe>.cpp gegen die Bibliotheken vom Stand des Repos bauen
rem (eigener Objektordner %TEMP%\lumiviz_s294_obj; beim ersten Lauf werden alle Quellen der vier Bibliotheken gebaut).
rem   2026-12-20_S294_bindung_bau.bat <probe> [wurzel]      -> %TEMP%\lumiviz_s294_obj\bindung_<probe>.exe
rem Schalter wie 2026-12-14_S273_alphorn_bau.bat (Clang aus Visual Studio 18, E1 a).
setlocal enabledelayedexpansion
set "HIER=%~dp0"
set "W=%~2"
if "%W%"=="" set "W=%HIER%..\..\..\..\..\..\.."
set "OBJ=%TEMP%\lumiviz_s294_obj"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul || exit /b 1
set "PATH=%VCINSTALLDIR%Tools\Llvm\x64\bin;%PATH%"
set INC=/I"%W%\projects\libs\InstrumentCore\include" /I"%W%\projects\libs\InstrumentModels\include" /I"%W%\projects\libs\InstrumentMeasure\include" /I"%W%\projects\libs\AudioCore\include" /I"%W%\externals\pocketfft" /I"%HIER%."
set SCHALTER=/nologo /std:c++20 /O2 /EHsc /MD /clang:-ffp-contract=off /clang:-fno-fast-math -D_CRT_SECURE_NO_WARNINGS -Wno-everything
if not exist "%OBJ%\fertig" (
  if exist "%OBJ%" rmdir /s /q "%OBJ%"
  mkdir "%OBJ%"
  set /a N=0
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
clang-cl %SCHALTER% %INC% "%HIER%2026-12-20_S294_bindung_%~1.cpp" /Fo"%OBJ%\bindung_%~1.obj" /Fe"%OBJ%\bindung_%~1.exe" /link "%OBJ%\bibliotheken.lib" || exit /b 1
echo GEBAUT bindung_%~1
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
