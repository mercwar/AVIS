@echo off
setlocal
set "V11=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.1"
set "DLL=%V11%\ext\avis.dll"
set "WIN=%V11%\controls\window"

taskkill /f /im rundll32.exe >nul 2>&1
del /q "%WIN%\cmn_win_ffi.bin" "%WIN%\cmn_win_controls.bin" "%WIN%\cmn_win_dock.bin" "%WIN%\cmn_win_proc.bin" "%WIN%\cmn_window.bin" "%WIN%\cmn_launcher.bin" >nul 2>&1

echo [1/6] Compiling cmn_win_ffi.bin...
rundll32.exe "%DLL%",Avis_Entry -c "%WIN%\cmn_win_ffi.avis" -o "%WIN%\cmn_win_ffi.bin" nopause
if not exist "%WIN%\cmn_win_ffi.bin" (echo [ERR] Failed cmn_win_ffi.bin & pause & exit /b 1)

echo [2/6] Compiling cmn_win_controls.bin...
rundll32.exe "%DLL%",Avis_Entry -c "%WIN%\cmn_win_controls.avis" -o "%WIN%\cmn_win_controls.bin" nopause
if not exist "%WIN%\cmn_win_controls.bin" (echo [ERR] Failed cmn_win_controls.bin & pause & exit /b 1)

echo [3/6] Compiling cmn_win_dock.bin...
rundll32.exe "%DLL%",Avis_Entry -c "%WIN%\cmn_win_dock.avis" -o "%WIN%\cmn_win_dock.bin" nopause
if not exist "%WIN%\cmn_win_dock.bin" (echo [ERR] Failed cmn_win_dock.bin & pause & exit /b 1)

echo [4/6] Compiling cmn_win_proc.bin...
rundll32.exe "%DLL%",Avis_Entry -c "%WIN%\cmn_win_proc.avis" -o "%WIN%\cmn_win_proc.bin" nopause
if not exist "%WIN%\cmn_win_proc.bin" (echo [ERR] Failed cmn_win_proc.bin & pause & exit /b 1)

echo [5/6] Compiling cmn_window.bin...
rundll32.exe "%DLL%",Avis_Entry -c "%WIN%\cmn_window.avis" -o "%WIN%\cmn_window.bin" nopause
if not exist "%WIN%\cmn_window.bin" (echo [ERR] Failed cmn_window.bin & pause & exit /b 1)

echo [6/6] Compiling cmn_launcher.bin...
rundll32.exe "%DLL%",Avis_Entry -c "%WIN%\cmn_launcher.avis" -o "%WIN%\cmn_launcher.bin" nopause
if not exist "%WIN%\cmn_launcher.bin" (echo [ERR] Failed cmn_launcher.bin & pause & exit /b 1)

echo [DONE] All 6 window and launcher .bin modules compiled!
endlocal
pause
