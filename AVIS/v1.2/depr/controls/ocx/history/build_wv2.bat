@echo off
setlocal

set "V11=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.1"
set "AVIS_DLL=%V11%\ext\avis.dll"
set "BOOT_LOG=%V11%\ext\dll_boot.log"
set "OCX_DIR=%V11%\controls\ocx"

set "BRIDGE_SRC=%OCX_DIR%\wv2_bridge.avis"
set "WV2_SRC=%OCX_DIR%\wv2.avis"
set "WV2_BIN=%OCX_DIR%\wv2.bin"

if not exist "%AVIS_DLL%" (
    echo [ERROR] Missing avis.dll at: %AVIS_DLL%
    if /i not "%~1"=="nopause" pause
    exit /b 1
)

for %%F in ("%BRIDGE_SRC%" "%WV2_SRC%") do (
    if not exist "%%~F" (
        echo [ERROR] Missing source file: %%~F
        if /i not "%~1"=="nopause" pause
        exit /b 1
    )
)

taskkill /f /im rundll32.exe >nul 2>&1
del /f /q "%WV2_BIN%" "%BOOT_LOG%" >nul 2>&1

echo [1/1] Compiling controls\ocx\wv2.bin...
rundll32.exe "%AVIS_DLL%",Avis_Entry -c "%WV2_SRC%" -o "%WV2_BIN%"

if not exist "%WV2_BIN%" (
    echo [ERROR] Failed to produce %WV2_BIN%
    if exist "%BOOT_LOG%" type "%BOOT_LOG%"
    if /i not "%~1"=="nopause" pause
    exit /b 1
)

echo [OK] Built %WV2_BIN%
if /i not "%~1"=="nopause" pause
exit /b 0
