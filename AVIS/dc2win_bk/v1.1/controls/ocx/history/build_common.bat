@echo off
setlocal

set "V11=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.1"
set "AVIS_DLL=%V11%\ext\avis.dll"
set "BOOT_LOG=%V11%\ext\dll_boot.log"
set "OCX_DIR=%V11%\controls\ocx"

set "FFI_SRC=%OCX_DIR%\common_ffi.avis"
set "TYPES_SRC=%OCX_DIR%\common_types.avis"
set "COMMON_SRC=%OCX_DIR%\common.avis"
set "COMMON_BIN=%OCX_DIR%\common.bin"

if not exist "%AVIS_DLL%" (
    echo [ERROR] Missing avis.dll at: %AVIS_DLL%
    if /i not "%~1"=="nopause" pause
    exit /b 1
)

for %%F in ("%FFI_SRC%" "%TYPES_SRC%" "%COMMON_SRC%") do (
    if not exist "%%~F" (
        echo [ERROR] Missing source file: %%~F
        if /i not "%~1"=="nopause" pause
        exit /b 1
    )
)

taskkill /f /im rundll32.exe >nul 2>&1
del /f /q "%COMMON_BIN%" "%BOOT_LOG%" >nul 2>&1

echo [1/1] Compiling controls\ocx\common.bin...
rundll32.exe "%AVIS_DLL%",Avis_Entry -c "%COMMON_SRC%" -o "%COMMON_BIN%"

if not exist "%COMMON_BIN%" (
    echo [ERROR] Failed to produce %COMMON_BIN%
    if exist "%BOOT_LOG%" type "%BOOT_LOG%"
    if /i not "%~1"=="nopause" pause
    exit /b 1
)

echo [OK] Built %COMMON_BIN%
if /i not "%~1"=="nopause" pause
exit /b 0
