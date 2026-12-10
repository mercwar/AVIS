@echo off
setlocal EnableDelayedExpansion

set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
cd /d "%ROOT%"

set "REDIST_DIR=%ROOT%\redists"
for %%I in ("%ROOT%\..\..\..\ext") do set "EXT_DIR=%%~fI"

if not exist "%REDIST_DIR%" mkdir "%REDIST_DIR%"
if not exist "%EXT_DIR%" mkdir "%EXT_DIR%"

taskkill /F /IM rundll32.exe >nul 2>&1
timeout /t 1 /nobreak >nul

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "!VSWHERE!" (
    for /f "usebackq tokens=*" %%I in (`"!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
        set "VS_PATH=%%I"
    )
)

if not defined VS_PATH (
    echo [ERROR] Visual Studio Build Tools not found.
    pause
    exit /b 1
)

set "VSCMD_ARG_TGT_ARCH="
set "VSCMD_ARG_HOST_ARCH="
call "!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1

set "CON_RES="
if exist "avis_console.rc" (
    rc.exe /nologo /I. /fo avis_console.res avis_console.rc
    if not errorlevel 1 set "CON_RES=avis_console.res"
)

cl.exe /nologo /O2 /W3 /MD avis_console.c !CON_RES! ^
    /link /DLL /DEF:avis_console.def /OUT:"%REDIST_DIR%\avis_console.dll" /IMPLIB:"%REDIST_DIR%\avis_console.lib" ^
    kernel32.lib user32.lib



if errorlevel 1 (
    echo [ERROR] Failed building avis_console.dll
    pause
    exit /b 1
)

del /q *.obj avis_console.res "%REDIST_DIR%\avis_console.exp" >nul 2>&1
xcopy /Y /I "%REDIST_DIR%\*.dll" "%EXT_DIR%\" >nul
xcopy /Y /I "%REDIST_DIR%\*.lib" "%EXT_DIR%\" >nul

echo [DONE] Built avis_console.dll and copied to %EXT_DIR%\
pause
endlocal
