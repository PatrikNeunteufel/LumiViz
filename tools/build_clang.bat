@echo off
rem Release-clang bauen — in der Umgebung von Visual Studio 18 (2026).
rem
rem   tools\build_clang.bat [Ziel ...]
rem   tools\build_clang.bat --neu     (einmal frisch konfigurieren, etwa nach einem neuen Clang)
rem
rem Ohne Ziel alles, sonst etwa: tools\build_clang.bat LumiViz.UnitTests (dazu LumiViz.IntegrationTests, LumiViz.ReferenceTests)
rem
rem Warum so (S105, CLAUDE.md): ohne diese Umgebung scheitert LumiViz.rc ohne
rem Meldung, mit der von Visual Studio 2022 das Linken. Vier Auftraege zugleich:
rem mit mehr bricht clang beim Bau aller Tests mit "out of memory" ab.
rem Ein offener Tester oder ein laufendes LumiViz sperrt Dateien neben der Exe —
rem dann wird nicht gebaut (Rueckgabe 3).
rem Clang kommt aus Visual Studio selbst (VC\Tools\Llvm, Entscheid Patrik BU1, S265): die
rem Standardbibliothek von MSVC verlangt einen passenden Clang (14.52: Clang 22 oder neuer) -
rem Microsoft liefert beide zusammen aus, ein Update bricht den Bau so nicht.
setlocal
tasklist /FI "IMAGENAME eq Sichttest.exe" | find /I "Sichttest.exe" >nul && (echo LAEUFT: Sichttest - nicht gebaut & exit /b 3)
tasklist /FI "IMAGENAME eq LumiViz.exe" | find /I "LumiViz.exe" >nul && (echo LAEUFT: LumiViz - nicht gebaut & exit /b 3)
set "VCVARS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%VCVARS%" (echo Nicht gefunden: %VCVARS% & exit /b 2)
call "%VCVARS%" >nul || exit /b 2
if not exist "%VCINSTALLDIR%Tools\Llvm\x64\bin\clang++.exe" (echo Kein Clang in %VCINSTALLDIR%Tools\Llvm & exit /b 2)
set "PATH=%VCINSTALLDIR%Tools\Llvm\x64\bin;%PATH%"
cd /d "%~dp0.." || exit /b 2
if "%~1"=="--neu" (
    cmake --preset windows-ninja-release-clang --fresh
    exit /b
)
if "%~1"=="" (
    cmake --build --preset build-ninja-release-clang --parallel 4
) else (
    cmake --build --preset build-ninja-release-clang --parallel 4 --target %*
)
exit /b %ERRORLEVEL%
