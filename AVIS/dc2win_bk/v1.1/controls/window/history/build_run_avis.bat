@echo off
setlocal
set "V11=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.1"
set "DLL=%V11%\ext\avis.dll"
set "WIN=%V11%\controls\window"

taskkill /f /im rundll32.exe >nul 2>&1
del /q "%WIN%\cmn_window.bin" "%WIN%\run_cmn_window.bin" >nul 2>&1

echo [1/2] Compiling cmn_window.bin...
rundll32.exe "%DLL%",Avis_Entry -c "%WIN%\cmn_window.avis" -o "%WIN%\cmn_window.bin" nopause
if not exist "%WIN%\cmn_window.bin" (echo [ERR] Failed to compile cmn_window.bin & pause & exit /b 1)

echo [2/2] Launching run_cmn_window.avis...
start "" rundll32.exe "%DLL%",Avis_Entry "%WIN%\run_cmn_window.avis" "web_browser.json" "main"
endlocal
