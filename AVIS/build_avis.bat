@echo off
setlocal EnableDelayedExpansion
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"

where cl.exe >nul 2>&1
if errorlevel 1 (
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    if exist "!VSWHERE!" (
        for /f "usebackq tokens=*" %%I in (`"!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
            set "VS_PATH=%%I"
        )
    )
    if defined VS_PATH (
        if exist "!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat" (
            call "!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
        )
    )
)

where cl.exe >nul 2>&1
if errorlevel 1 (
    echo [ERROR] MSVC toolchain not found.
    pause
    exit /b 1
)

set "AVIS_RES="
if exist "%ROOT%\avis.rc" (
    echo [1/2] Compiling avis.rc...
    rc.exe /nologo /I"%ROOT%" /fo "%ROOT%\avis.res" "%ROOT%\avis.rc"
    if errorlevel 1 (
        echo [ERROR] Failed to compile avis.rc
        pause
        exit /b 1
    )
    set "AVIS_RES=%ROOT%\avis.res"
)

echo [2/2] Compiling avis.exe (avis_core.c + avis_eval.c + avis_main.c)...
cl.exe /nologo /O2 /W3 "%ROOT%\avis_core.c" "%ROOT%\avis_eval.c" "%ROOT%\avis_main.c" !AVIS_RES! /Fe:"%ROOT%\avis.exe" /Fo:"%ROOT%\\" user32.lib gdi32.lib shell32.lib /link /SUBSYSTEM:WINDOWS
if errorlevel 1 (
    echo [ERROR] Failed to compile avis.exe
    pause
    exit /b 1
)
del /q "%ROOT%\avis_core.obj" "%ROOT%\avis_eval.obj" "%ROOT%\avis_main.obj" "%ROOT%\avis.res" >nul 2>&1

echo.
echo [DONE] Ready: %ROOT%\avis.exe
pause
endlocal
