@echo off
rem bau.bat ^<quelle.cpp^> ^<ziel.exe^>  gegen die Bibliotheken aus Release-clang; pruef.cpp vorher mit einsetzen.py schreiben
setlocal
set "HIER=%~dp0"
set "W=%HIER%..\..\..\..\..\..\..\.."
set "L=%W%\out\build\windows-ninja-release-clang\libs"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul || exit /b 1
set "PATH=%VCINSTALLDIR%Tools\Llvm\x64\bin;%PATH%"
clang-cl /nologo /std:c++20 /O2 /arch:AVX2 /EHsc /MD /utf-8 /clang:-ffp-contract=off -D_CRT_SECURE_NO_WARNINGS ^
  /I"%W%\projects\libs\InstrumentCore\include" /I"%W%\projects\libs\InstrumentModels\include" ^
  /I"%W%\projects\libs\InstrumentMeasure\include" /I"%W%\projects\libs\AudioCore\include" ^
  /I"%HIER%." "%~1" /Fo"%~dpn2.obj" /Fe"%~2" /link ^
  "%L%\InstrumentMeasure\lib\Release\InstrumentMeasure.lib" "%L%\InstrumentModels\lib\Release\InstrumentModels.lib" ^
  "%L%\InstrumentCore\lib\Release\InstrumentCore.lib" "%L%\AudioCore\lib\Release\AudioCore.lib"
exit /b %ERRORLEVEL%

