@echo off
setlocal EnableDelayedExpansion
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "AVIS_EXT=%ROOT%\..\..\..\ext"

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

if not exist "%AVIS_EXT%" mkdir "%AVIS_EXT%"

set "JSON_RES="
if exist "%ROOT%\avis_json.rc" (
    rc.exe /nologo /fo "%ROOT%\avis_json.res" "%ROOT%\avis_json.rc"
    if not errorlevel 1 set "JSON_RES=%ROOT%\avis_json.res"
)

echo [1/2] Compiling avis_json.dll...
cl.exe /nologo /O2 /W3 /LD /I"%ROOT%" /I"%ROOT%\..\root" /I"%ROOT%\..\tracker" /I"%ROOT%\..\fio" "%ROOT%\avis_json.c" !JSON_RES! "%ROOT%\avis_json.def" /Fe:"%AVIS_EXT%\avis_json.dll" /Fo:"%ROOT%\\" kernel32.lib user32.lib
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_json.dll
    pause
    exit /b 1
)

del /q "%ROOT%\avis_json.obj" "%ROOT%\avis_json.res" "%AVIS_EXT%\avis_json.exp" "%AVIS_EXT%\avis_json.lib" >nul 2>&1
if exist "%ROOT%\avis_json.def" copy /y "%ROOT%\avis_json.def" "%AVIS_EXT%\" >nul

echo [2/2] Deployed: %AVIS_EXT%\avis_json.dll
pause
endlocal
