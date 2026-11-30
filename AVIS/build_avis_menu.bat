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

echo [1/1] Compiling avis_menu.dll...
cl.exe /nologo /LD /O2 "%ROOT%\avis_menu.c" /Fe:"%ROOT%\avis_menu.dll" /Fo:"%ROOT%\avis_menu.obj" user32.lib gdi32.lib /link /DEF:"%ROOT%\avis_menu.def"
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_menu.dll
    pause
    exit /b 1
)

del /q "%ROOT%\avis_menu.obj" "%ROOT%\avis_menu.lib" "%ROOT%\avis_menu.exp" >nul 2>&1
echo [DONE] Built %ROOT%\avis_menu.dll
pause
endlocal
