@echo off
setlocal EnableExtensions
chcp 65001 >nul

set "BUILD_TYPE=%~1"
if "%BUILD_TYPE%"=="" set "BUILD_TYPE=Release"
set "BUILD_JOBS=%YOKIPET_BUILD_JOBS%"
if "%BUILD_JOBS%"=="" set "BUILD_JOBS=2"
set "CLEAN_ARG="
if /I "%YOKIPET_CLEAN_BUILD%"=="1" set "CLEAN_ARG=-Clean"

where powershell.exe >nul 2>&1
if errorlevel 1 (
    echo Error: Windows PowerShell is required to show build progress.
    exit /b 1
)

powershell.exe -NoProfile -ExecutionPolicy Bypass ^
    -File "%~dp0scripts\build-windows.ps1" ^
    -Configuration "%BUILD_TYPE%" ^
    -BuildDir "%~dp0build" ^
    -Jobs %BUILD_JOBS% %CLEAN_ARG%

exit /b %ERRORLEVEL%
