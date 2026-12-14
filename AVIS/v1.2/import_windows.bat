@echo off
setlocal EnableDelayedExpansion

set "DEST=%~dp0windows.h"

:: Try %INCLUDE% first (if running inside a VS Developer prompt)
if defined INCLUDE (
    set "INC_LIST=%INCLUDE:;=" "%"
    for %%I in ("!INC_LIST!") do (
        if exist "%%~I\windows.h" (
            copy /y "%%~I\windows.h" "%DEST%" >nul
            echo Copied from: %%~I\windows.h
            goto :done
        )
    )
)

:: Fallback: search Windows Kits 10 Include folder directly
for /f "delims=" %%F in ('dir /b /s /o-n "%ProgramFiles(x86)%\Windows Kits\10\Include\windows.h" 2^>nul') do (
    copy /y "%%F" "%DEST%" >nul
    echo Copied from: %%F
    goto :done
)

echo [ERROR] windows.h not found.
pause
exit /b 1

:done
echo Saved to: %DEST%
pause