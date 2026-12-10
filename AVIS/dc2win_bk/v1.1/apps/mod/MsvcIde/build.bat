@echo off
setlocal
set "V11=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.1"
set "DLL=%V11%\ext\avis.dll"
set "MOD=%V11%\apps\mod\MsvcIde"

taskkill /f /im rundll32.exe >nul 2>&1
del /q "%MOD%\ide_ffi.bin" "%MOD%\ide_storage.bin" "%MOD%\ide_build.bin" "%MOD%\ide_app.bin" >nul 2>&1

echo [1/4] Compiling ide_ffi.bin...
rundll32.exe "%DLL%",Avis_Entry -c "%MOD%\ide_ffi.avis" -o "%MOD%\ide_ffi.bin" nopause
if not exist "%MOD%\ide_ffi.bin" (echo [ERR] Failed ide_ffi.bin & pause & exit /b 1)

echo [2/4] Compiling ide_storage.bin...
rundll32.exe "%DLL%",Avis_Entry -c "%MOD%\ide_storage.avis" -o "%MOD%\ide_storage.bin" nopause
if not exist "%MOD%\ide_storage.bin" (echo [ERR] Failed ide_storage.bin & pause & exit /b 1)

echo [3/4] Compiling ide_build.bin...
rundll32.exe "%DLL%",Avis_Entry -c "%MOD%\ide_build.avis" -o "%MOD%\ide_build.bin" nopause
if not exist "%MOD%\ide_build.bin" (echo [ERR] Failed ide_build.bin & pause & exit /b 1)

echo [4/4] Compiling ide_app.bin...
rundll32.exe "%DLL%",Avis_Entry -c "%MOD%\ide_app.avis" -o "%MOD%\ide_app.bin" nopause
if not exist "%MOD%\ide_app.bin" (echo [ERR] Failed ide_app.bin & pause & exit /b 1)

echo [DONE] All 4 MsvcIde modules compiled in %MOD%!
if /i not "%~1"=="nopause" pause
endlocal