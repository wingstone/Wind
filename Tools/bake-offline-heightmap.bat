@echo off
setlocal EnableExtensions

rem ===========================================================================
rem  Bake the OfflineHeightMap of one or more maps.
rem
rem  Usage:
rem      Tools\bake-offline-heightmap.bat MapPath [extra commandlet args]
rem
rem  MapPath may be a long package name (/Game/ArtLab/Rain/Demo_Rain), a .umap
rem  file on disk, a comma separated list of maps, or * for every map in the
rem  project. Quote anything containing spaces. The map must contain an
rem  AOfflineHeightMapActor, otherwise the builder does nothing.
rem
rem  Extra arguments are forwarded to the commandlet, e.g. -Verbose.
rem
rem  Exit code 0 means the bake succeeded; anything else is a failure (the log
rem  names the cause). Set NO_PAUSE=1 when calling this from automation.
rem
rem  Prerequisites:
rem    * WindEditor must be built:
rem        Engine\Build\BatchFiles\Build.bat WindEditor Win64 Development Wind.uproject
rem    * The map should be closed in the editor, the baker saves over it.
rem    * Needs a GPU: the builder captures the scene, so -nullrhi cannot be used.
rem
rem  The engine root is read from local.config, written by Tools\setup-vscode.ps1.
rem ===========================================================================

for %%I in ("%~dp0..") do set "PROJECT_ROOT=%%~fI"

set "UE_ROOT="
if not exist "%PROJECT_ROOT%\local.config" goto :no_config
for /f "usebackq tokens=1,* delims==" %%A in ("%PROJECT_ROOT%\local.config") do (
    if /i "%%A"=="UE_ROOT" call :set_trimmed UE_ROOT "%%B"
)
if not defined UE_ROOT goto :no_config

set "EDITOR_CMD=%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
set "UPROJECT=%PROJECT_ROOT%\Wind.uproject"

if not exist "%EDITOR_CMD%" goto :no_editor
if not exist "%UPROJECT%" goto :no_uproject
if "%~1"=="" goto :usage

echo [bake-offline-heightmap] Project: %UPROJECT%
echo [bake-offline-heightmap] Engine:  %UE_ROOT%
echo.

"%EDITOR_CMD%" "%UPROJECT%" -run=WorldPartitionBuilderCommandlet %* -Builder=WorldPartitionOfflineHeightMapBuilder -unattended -nopause -nosplash -AllowCommandletRendering -stdout -FullStdOutLogOutput
set "EXIT_CODE=%ERRORLEVEL%"

echo.
if not "%EXIT_CODE%"=="0" (
    echo [bake-offline-heightmap] FAILED with exit code %EXIT_CODE%.
    echo [bake-offline-heightmap] Check the log: %PROJECT_ROOT%\Saved\Logs\Wind.log
    echo [bake-offline-heightmap] Grep it for LogWorldPartitionOfflineHeightMapBuilder.
) else (
    echo [bake-offline-heightmap] Succeeded.
)
goto :finish

:set_trimmed
rem Strip the trailing whitespace of a local.config value: %1 name, %2 raw value.
set "_trim_value=%~2"
:trim_loop
if not defined _trim_value goto :trim_done
if not "%_trim_value:~-1%"==" " goto :trim_done
set "_trim_value=%_trim_value:~0,-1%"
goto :trim_loop
:trim_done
set "%~1=%_trim_value%"
set "_trim_value="
goto :eof

:usage
echo Usage: %~nx0 ^<MapPath^> [extra commandlet args]
echo.
echo   %~nx0 /Game/ArtLab/Rain/Demo_Rain
echo   %~nx0 /Game/ArtLab/Rain/Demo_Rain -Verbose
echo.
set "EXIT_CODE=2"
goto :finish

:no_config
echo [bake-offline-heightmap] ERROR: UE_ROOT not found in "%PROJECT_ROOT%\local.config".
echo [bake-offline-heightmap] Run Tools\setup-vscode.ps1 once to create it.
set "EXIT_CODE=3"
goto :finish

:no_editor
echo [bake-offline-heightmap] ERROR: not found: %EDITOR_CMD%
set "EXIT_CODE=4"
goto :finish

:no_uproject
echo [bake-offline-heightmap] ERROR: not found: %UPROJECT%
set "EXIT_CODE=5"
goto :finish

:finish
rem Keep the window open so a double-clicked run can be read. Automation must
rem set NO_PAUSE=1, otherwise this waits for a key press.
if not defined NO_PAUSE (
    echo.
    pause
)

endlocal & exit /b %EXIT_CODE%
