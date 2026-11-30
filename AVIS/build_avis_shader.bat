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
    echo [ERROR] MSVC cl.exe not found.
    pause
    exit /b 1
)

echo [1/1] Compiling avis_shader.dll...
cl.exe /nologo /LD /O2 "%ROOT%\avis_shader.c" /Fe:"%ROOT%\avis_shader.dll" /Fo:"%ROOT%\avis_shader.obj" user32.lib d3d11.lib d3dcompiler.lib /link /DEF:"%ROOT%\avis_shader.def"
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_shader.dll
    pause
    exit /b 1
)

del /q "%ROOT%\avis_shader.obj" "%ROOT%\avis_shader.lib" "%ROOT%\avis_shader.exp" >nul 2>&1
echo [DONE] Built %ROOT%\avis_shader.dll
pause
endlocal
