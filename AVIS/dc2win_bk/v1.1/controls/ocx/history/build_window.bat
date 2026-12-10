@echo off
setlocal

set "V11=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.1"
set "AVIS_DLL=%V11%\ext\avis.dll"
set "BOOT_LOG=%V11%\ext\dll_boot.log"
set "OCX_DIR=%V11%\controls\ocx"
set "WIN_DIR=%V11%\controls\win"

set "DOCK_SRC=%OCX_DIR%\window_dock.avis"
set "WIN_SRC=%OCX_DIR%\window.avis"
set "WIN_BIN=%OCX_DIR%\window.bin"

if not exist "%AVIS_DLL%" (
    echo [ERROR] Missing avis.dll at: %AVIS_DLL%
    if /i not "%~1"=="nopause" pause
    exit /b 1
)

for %%F in ("%DOCK_SRC%" "%WIN_SRC%") do (
    if not exist "%%~F" (
        echo [ERROR] Missing source file: %%~F
        if /i not "%~1"=="nopause" pause
        exit /b 1
    )
)

if not exist "%WIN_DIR%" mkdir "%WIN_DIR%"

taskkill /f /im rundll32.exe >nul 2>&1
del /f /q "%WIN_BIN%" "%BOOT_LOG%" >nul 2>&1

echo [1/1] Compiling controls\ocx\window.bin...
rundll32.exe "%AVIS_DLL%",Avis_Entry -c "%WIN_SRC%" -o "%WIN_BIN%"

if not exist "%WIN_BIN%" (
    echo [ERROR] Failed to produce %WIN_BIN%
    if exist "%BOOT_LOG%" type "%BOOT_LOG%"
    if /i not "%~1"=="nopause" pause
    exit /b 1
)

echo [OK] Built %WIN_BIN%
if /i not "%~1"=="nopause" pause
exit /b 0
