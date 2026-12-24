@echo off
rem Build Release-clang — in the environment of Visual Studio 18 (2026).
rem
rem   tools\build_clang.bat [target ...]
rem   tools\build_clang.bat --neu     (configure afresh once, e.g. after a new Clang)
rem
rem Without a target everything, otherwise e.g.: tools\build_clang.bat LumiViz.UnitTests (plus LumiViz.IntegrationTests,
rem LumiViz.ReferenceTests)
rem
rem Why this way (S105, CLAUDE.md): without this environment LumiViz.rc fails without
rem a message, with that of Visual Studio 2022 linking fails. Four jobs at a time:
rem with more, clang aborts with "out of memory" when building all tests.
rem An open tester or a running LumiViz locks files next to the exe —
rem then nothing is built (return value 3).
rem Clang comes from Visual Studio itself (VC\Tools\Llvm, decision Patrik BU1, S265): the
rem standard library of MSVC requires a matching Clang (14.52: Clang 22 or newer) -
rem Microsoft ships both together, so an update does not break the build.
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
