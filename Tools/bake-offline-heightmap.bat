@echo off
setlocal EnableExtensions
powershell -NoProfile -File "%~dp0bake-offline-heightmap.ps1" %*
set "EXIT_CODE=%ERRORLEVEL%"
if not defined NO_PAUSE pause
endlocal & exit /b %EXIT_CODE%
