@echo off
setlocal EnableDelayedExpansion

set "V11=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.1"
set "AVIS_DLL=%V11%\ext\avis.dll"
set "BOOT_LOG=%V11%\ext\dll_boot.log"

if not exist "%AVIS_DLL%" (
    echo [ERROR] Missing avis.dll at: %AVIS_DLL%
    pause
    exit /b 1
)

taskkill /f /im rundll32.exe >nul 2>&1

set "BTN_SRC=%V11%\controls\button\custom_button.avis"
set "BTN_BIN=%V11%\controls\button\custom_button.bin"

set "WV2_SRC=%V11%\controls\wv2\wv2_reader_panel.avis"
set "WV2_BIN=%V11%\controls\wv2\wv2_reader_panel.bin"

set "SRV_SRC=%V11%\controls\wv2_host\wv2_local_server.avis"
set "LAY_SRC=%V11%\controls\wv2_host\wv2_host_layout.avis"
set "HOST_SRC=%V11%\controls\wv2_host\wv2_json_host.avis"
set "HOST_BIN=%V11%\controls\wv2_host\wv2_json_host.bin"

set "MDI_FFI_SRC=%V11%\controls\mdi\mdi_win32_ffi.avis"
set "MDI_FFI_BIN=%V11%\controls\mdi\mdi_win32_ffi.bin"

set "MDI_WS_SRC=%V11%\controls\mdi\mdi_workspace.avis"
set "MDI_WS_BIN=%V11%\controls\mdi\mdi_workspace.bin"

set "MDI_SRC=%V11%\controls\mdi\mdi_host.avis"

for %%F in ("%BTN_SRC%" "%WV2_SRC%" "%SRV_SRC%" "%LAY_SRC%" "%HOST_SRC%" "%MDI_FFI_SRC%" "%MDI_WS_SRC%" "%MDI_SRC%") do (
    if not exist "%%~F" (
        echo [ERROR] Missing source file: %%~F
        pause
        exit /b 1
    )
)

del /f /q "%BTN_BIN%" "%WV2_BIN%" "%HOST_BIN%" "%MDI_FFI_BIN%" "%MDI_WS_BIN%" "%BOOT_LOG%" >nul 2>&1

echo [1/6] Compiling custom_button.bin...
rundll32.exe "%AVIS_DLL%",Avis_Entry -c "%BTN_SRC%" -o "%BTN_BIN%"
if not exist "%BTN_BIN%" (
    echo [ERROR] Failed to produce %BTN_BIN%
    if exist "%BOOT_LOG%" type "%BOOT_LOG%"
    pause
    exit /b 1
)

echo [2/6] Compiling wv2_reader_panel.bin...
rundll32.exe "%AVIS_DLL%",Avis_Entry -c "%WV2_SRC%" -o "%WV2_BIN%"
if not exist "%WV2_BIN%" (
    echo [ERROR] Failed to produce %WV2_BIN%
    if exist "%BOOT_LOG%" type "%BOOT_LOG%"
    pause
    exit /b 1
)

echo [3/6] Compiling wv2_json_host.bin...
rundll32.exe "%AVIS_DLL%",Avis_Entry -c "%HOST_SRC%" -o "%HOST_BIN%"
if not exist "%HOST_BIN%" (
    echo [ERROR] Failed to produce %HOST_BIN%
    if exist "%BOOT_LOG%" type "%BOOT_LOG%"
    pause
    exit /b 1
)

echo [4/6] Compiling mdi_win32_ffi.bin...
rundll32.exe "%AVIS_DLL%",Avis_Entry -c "%MDI_FFI_SRC%" -o "%MDI_FFI_BIN%"
if not exist "%MDI_FFI_BIN%" (
    echo [ERROR] Failed to produce %MDI_FFI_BIN%
    if exist "%BOOT_LOG%" type "%BOOT_LOG%"
    pause
    exit /b 1
)

echo [5/6] Compiling mdi_workspace.bin...
rundll32.exe "%AVIS_DLL%",Avis_Entry -c "%MDI_WS_SRC%" -o "%MDI_WS_BIN%"
if not exist "%MDI_WS_BIN%" (
    echo [ERROR] Failed to produce %MDI_WS_BIN%
    if exist "%BOOT_LOG%" type "%BOOT_LOG%"
    pause
    exit /b 1
)

echo [6/6] Launching mdi_host.avis...
rundll32.exe "%AVIS_DLL%",Avis_Entry "%MDI_SRC%"

if exist "%BOOT_LOG%" (
    echo.
    echo [LOG] %BOOT_LOG%:
    type "%BOOT_LOG%"
)

pause
endlocal
