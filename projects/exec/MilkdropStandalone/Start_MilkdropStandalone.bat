@echo off
rem ============================================================================
rem MilkdropStandalone: start menu
rem
rem Asks for presets, run mode, audio and window size, shows the resulting
rem command and starts it. All options: MilkdropStandalone.md next to this file.
rem
rem Source: projects/exec/MilkdropStandalone/Start_MilkdropStandalone.bat - the build copies it next to
rem the exe, changes to the copy are lost.
rem ============================================================================
rem Delayed expansion stays off: preset names may contain an exclamation mark.
setlocal EnableExtensions DisableDelayedExpansion
title MilkdropStandalone

set "HERE=%~dp0"
set "EXE=%HERE%MilkdropStandalone.exe"
if not exist "%EXE%" goto no_exe

rem --- The repository: upward from the exe ------------------------------------
set "ROOT=%HERE%"
set /a UP=0
:find_root
if exist "%ROOT%asset\calibration\" goto have_root
set /a UP+=1
if %UP% gtr 10 goto no_root
for %%P in ("%ROOT%..") do set "ROOT=%%~fP\"
goto find_root
:no_root
set "ROOT="
echo The repository was not found above this folder. Only own files can be chosen.
:have_root

rem --- Presets ----------------------------------------------------------------
:presets
echo.
echo ============================================================
echo  MilkdropStandalone - which presets?
echo ============================================================
echo   1  Calibration set c1 (Enter)
echo   2  Calibration sets (choose a folder)
echo   3  MilkDrop presets (choose a folder)
echo   4  Own file or folder
echo   5  A/B run: switch between two presets and hash the frames
echo   0  Quit
echo.
set "K="
set "PRESET="
set "PRESET2="
set "SHOTS="
set "BASE="
set /p "K=Choice: "
if "%K%"=="" set "K=1"
if "%K%"=="0" goto end
if "%K%"=="4" goto own
if "%K%"=="5" goto ab
if not defined ROOT goto presets
if "%K%"=="1" set "PRESET=%ROOT%asset\calibration\milkdrop\c1"
if defined PRESET goto check_folder
if "%K%"=="2" set "BASE=%ROOT%asset\calibration\milkdrop"
if "%K%"=="3" set "BASE=%ROOT%asset\presets\milkdrop"
if defined BASE goto list
goto presets
:check_folder
if exist "%PRESET%\" goto mode
goto missing

rem --- A numbered list of the subfolders that hold presets --------------------
:list
set /a N=0
echo.
if not exist "%BASE%\" goto missing
for /f "delims=" %%D in ('dir /b /ad /on "%BASE%"') do call :list_item "%%D"
if %N% equ 0 goto missing
echo.
echo   0  back
echo.
set "K="
set /p "K=Folder: "
if "%K%"=="" goto list
if "%K%"=="0" goto presets
call :check_number
if not defined OK goto list
if %K% gtr %N% goto list
call set "PRESET=%%DIR%K%%%"
goto mode

:list_item
set "HIT="
for %%X in (milk) do if exist "%BASE%\%~1\*.%%X" set "HIT=1"
if not defined HIT exit /b
set /a N+=1
set "DIR%N%=%BASE%\%~1"
echo   %N%  %~1
exit /b

rem --- OK is set when K consists of digits only -------------------------------
:check_number
set "OK=1"
for /f "delims=0123456789" %%X in ("%K%") do set "OK="
exit /b

:missing
echo.
echo No presets found there.
goto presets

rem --- An own file or folder; dragging it into the window works too -----------
:own
echo.
set "PRESET="
set /p "PRESET=File or folder (type, or drag it here): "
if not defined PRESET goto presets
set "PRESET=%PRESET:"=%"
if not defined PRESET goto presets
if exist "%PRESET%" goto mode
echo Not found: "%PRESET%"
goto own

rem --- Two presets for the switch run -----------------------------------------
:ab
echo.
set /p "PRESET=First preset (type, or drag it here): "
if not defined PRESET goto presets
set "PRESET=%PRESET:"=%"
set /p "PRESET2=Second preset: "
if not defined PRESET2 goto presets
set "PRESET2=%PRESET2:"=%"
if not exist "%PRESET%" goto missing
if not exist "%PRESET2%" goto missing
set "FRAMES="
set /p "FRAMES=Frames before the switch (Enter = 120): "
if "%FRAMES%"=="" set "FRAMES=120"
set "SWAP="
set /p "SWAP=Old image at the switch, delete or keep (Enter = delete): "
if "%SWAP%"=="" set "SWAP=delete"
set MODE="%PRESET2%" --ab --frames %FRAMES% --swap %SWAP%
goto audio

rem --- Run mode ---------------------------------------------------------------
:mode
echo.
echo Run mode
echo   1  Watch (Enter)   keys: left/right preset, R reload, S screenshot,
echo                      G calibration grid, Esc quit
echo   2  Watch, start as in the app (seed and fade-in)
echo   3  Batch: every preset once, screenshots and statistics
echo   4  Batch with the translated GLSL sources
echo.
set "K="
set "MODE="
set "DUMP="
set /p "K=Choice: "
if "%K%"=="" set "K=1"
if "%K%"=="1" goto audio
if "%K%"=="2" set "MODE=--seed --blend"
if "%K%"=="2" goto audio
if "%K%"=="3" goto frames
if "%K%"=="4" set "DUMP=--dump-shaders"
if "%K%"=="4" goto frames
goto mode

:frames
set "FRAMES="
set /p "FRAMES=Frames per preset (Enter = 120): "
if "%FRAMES%"=="" set "FRAMES=120"
set "SHOTS=%HERE%screenshots"
set MODE=--auto %DUMP% --frames %FRAMES% --out "%SHOTS%"
goto audio

rem --- Audio ------------------------------------------------------------------
:audio
echo.
echo Audio
echo   1  Test signal: sine and beat pulse (Enter)
echo   2  Test signal: music pattern
echo   3  Test signal: strong beats, moving tone color
echo   4  Silence
echo   5  Own audio file (only for watching, not for reference comparisons)
echo.
set "K="
set "AUDIO="
set /p "K=Choice: "
if "%K%"=="" set "K=1"
if "%K%"=="1" set "AUDIO=--audio-pattern classic"
if "%K%"=="2" set "AUDIO=--audio-pattern music"
if "%K%"=="3" set "AUDIO=--audio-beat --tone-color"
if "%K%"=="4" set "AUDIO=--silence"
if "%K%"=="5" goto audio_file
if not defined AUDIO goto audio
goto size

:audio_file
echo.
set "SONG="
set /p "SONG=Audio file (type, or drag it here): "
if not defined SONG goto audio
set "SONG=%SONG:"=%"
if not defined SONG goto audio
if exist "%SONG%" goto audio_start
echo Not found: "%SONG%"
goto audio_file
:audio_start
set "START="
set /p "START=Start at second (Enter = 0): "
if "%START%"=="" set "START=0"
set "GAIN="
set /p "GAIN=Gain, real music is quieter than the test signal (Enter = 1): "
if "%GAIN%"=="" set "GAIN=1"
set AUDIO=--audio-file "%SONG%" --audio-start %START% --audio-gain %GAIN%
goto size

rem --- Window -----------------------------------------------------------------
:size
echo.
echo Window size
echo   1  800 x 600 (Enter)
echo   2  1280 x 720
echo   3  1920 x 1080
echo   4  other
echo.
set "K="
set "SIZE="
set /p "K=Choice: "
if "%K%"=="" set "K=1"
if "%K%"=="1" set "SIZE=800x600"
if "%K%"=="2" set "SIZE=1280x720"
if "%K%"=="3" set "SIZE=1920x1080"
if "%K%"=="4" set /p "SIZE=Width x height, e.g. 1024x768: "
if "%SIZE%"=="" goto size

rem --- Start ------------------------------------------------------------------
:extra
echo.
set "EXTRA="
set /p "EXTRA=Further options (Enter = none): "

echo.
echo MilkdropStandalone "%PRESET%" %MODE% %AUDIO% --size %SIZE% %EXTRA%
echo.
"%EXE%" "%PRESET%" %MODE% %AUDIO% --size %SIZE% %EXTRA%
set "RC=%ERRORLEVEL%"
echo.
if "%RC%"=="0" goto done
echo Exit code %RC% - the reason is in the lines above.
goto again
:done
if defined SHOTS echo Screenshots: "%SHOTS%"
if defined SHOTS if exist "%SHOTS%\" start "" "%SHOTS%"
:again
echo.
pause
goto presets

:no_exe
echo MilkdropStandalone.exe is not next to this file. Build it first.
pause
exit /b 1

:end
endlocal
exit /b 0
