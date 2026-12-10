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
    if defined VS_PATH if exist "!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat" (
        call "!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
    )
)

cl.exe /nologo /O2 /W3 ^
    "%ROOT%\test_avis_wv2_dll.c" ^
    /Fe:"%ROOT%\test_avis_wv2_dll.exe" /Fo:"%ROOT%\\" ^
    /link user32.lib ole32.lib /SUBSYSTEM:WINDOWS

if errorlevel 1 (
    pause
    exit /b 1
)

del /q "%ROOT%\*.obj" >nul 2>&1
start "" "%ROOT%\test_avis_wv2_dll.exe"
endlocal
pause