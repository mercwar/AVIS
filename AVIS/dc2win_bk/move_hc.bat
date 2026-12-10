@echo off
setlocal
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "DEST=%ROOT%\dll\projects\win32"

if not exist "%DEST%" mkdir "%DEST%"

for %%F in (
    avis_hc.c
    avis_hc.exe
    avis_hc.h
    avis_hc.rc
    hc_emit.c
    hc_expr.c
    hc_main.c
    hc_parse.c
    windows_hdr.def
    windows_meta.c
) do (
    if exist "%ROOT%\%%F" move /y "%ROOT%\%%F" "%DEST%\%%F" >nul
)

if exist "%ROOT%\build_avis_hc.bat" del /q "%ROOT%\build_avis_hc.bat" >nul

echo [DONE] Moved header compiler project to %DEST%
pause
endlocal
