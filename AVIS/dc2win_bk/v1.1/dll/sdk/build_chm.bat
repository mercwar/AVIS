@echo off
setlocal
cd /d "%~dp0"

echo Compiling avis_sdk.chm from sdk_*.xml...
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0build_chm.ps1"

if %errorlevel% neq 0 (
    echo.
    echo [ERROR] CHM build failed.
    pause
    exit /b %errorlevel%
)

echo.
echo Launching avis_sdk.chm...
start "" "%~dp0avis_sdk.chm"
endlocal
