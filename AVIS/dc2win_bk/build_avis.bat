@echo off
setlocal EnableDelayedExpansion

set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
cd /d "%ROOT%"

taskkill /F /IM rundll32.exe >nul 2>&1
timeout /t 1 /nobreak >nul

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
    echo [ERROR] MSVC x64 toolchain not found.
    pause
    exit /b 1
)

del /q "%ROOT%\avis.dll.old" >nul 2>&1
if exist "%ROOT%\avis.dll" (
    del /q "%ROOT%\avis.dll" >nul 2>&1
    if exist "%ROOT%\avis.dll" (
        move /y "%ROOT%\avis.dll" "%ROOT%\avis.dll.old" >nul 2>&1
    )
)

set "AVIS_RES="
if exist "avis.rc" (
    rc.exe /nologo /I. /fo avis.res avis.rc
    if not errorlevel 1 set "AVIS_RES=avis.res"
)

set "INC_FLAGS=/I"%ROOT%" /I"%ROOT%\dll\projects\root" /I"%ROOT%\dll\projects\tracker" /I"%ROOT%\dll\projects\dll" /I"%ROOT%\dll\projects\fio" /I"%ROOT%\dll\projects\macro""
cl.exe /nologo /O2 /W3 /MD /DAVIS_ENGINE_EXPORTS !INC_FLAGS! ^
    avis_loader.c avis_vars.c avis_proc.c avis_core.c avis_include.c avis_main.c !AVIS_RES! ^
    /link /DLL /DEF:avis.def /OUT:avis.dll /IMPLIB:avis.lib ^
    user32.lib kernel32.lib gdi32.lib shell32.lib advapi32.lib

if errorlevel 1 (
    echo [ERROR] Failed building avis.dll
    pause
    exit /b 1
)

del /q avis_loader.obj avis_vars.obj avis_proc.obj avis_core.obj avis_include.obj avis_main.obj avis.res avis.exp >nul 2>&1
echo [DONE] Built avis.dll and avis.lib
pause
endlocal
