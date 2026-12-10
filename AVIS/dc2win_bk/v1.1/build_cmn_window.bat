@echo off
setlocal
set "V11=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.1"
set "AVIS_DLL=%V11%\ext\avis.dll"

set "BTN_SRC=%V11%\controls\button\btn_cmn_ocx.avis"
set "BTN_BIN=%V11%\controls\button\btn_cmn_ocx.bin"

set "WIN_SRC=%V11%\controls\window\cmn_window.avis"
set "WIN_BIN=%V11%\controls\window\cmn_window.bin"
set "RUN_SRC=%V11%\controls\window\run_cmn_window.avis"

if not exist "%V11%\controls\window" mkdir "%V11%\controls\window"
taskkill /f /im rundll32.exe >nul 2>&1
del /f /q "%BTN_BIN%" "%WIN_BIN%" >nul 2>&1

echo [1/3] Compiling btn_cmn_ocx.bin...
rundll32.exe "%AVIS_DLL%",Avis_Entry -c "%BTN_SRC%" -o "%BTN_BIN%"
if not exist "%BTN_BIN%" (
    echo [ERROR] Failed to compile btn_cmn_ocx.bin
    pause
    exit /b 1
)

echo [2/3] Compiling cmn_window.bin...
rundll32.exe "%AVIS_DLL%",Avis_Entry -c "%WIN_SRC%" -o "%WIN_BIN%"
if not exist "%WIN_BIN%" (
    echo [ERROR] Failed to compile cmn_window.bin
    pause
    exit /b 1
)

echo [3/3] Launching run_cmn_window.avis...
rundll32.exe "%AVIS_DLL%",Avis_Entry "%RUN_SRC%"
pause
endlocal
