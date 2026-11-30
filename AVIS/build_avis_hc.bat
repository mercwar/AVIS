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

set "HC_RES="
if exist "%ROOT%\avis_hc.rc" (
    echo [1/3] Compiling avis_hc.rc...
    rc.exe /nologo /I"%ROOT%" /fo "%ROOT%\avis_hc.res" "%ROOT%\avis_hc.rc"
    if errorlevel 1 (
        echo [ERROR] Failed to compile avis_hc.rc
        pause
        exit /b 1
    )
    set "HC_RES=%ROOT%\avis_hc.res"
)

echo [2/3] Compiling avis_hc.exe (hc_expr.c + hc_parse.c + hc_emit.c + hc_main.c)...
cl.exe /nologo /O2 "%ROOT%\hc_expr.c" "%ROOT%\hc_parse.c" "%ROOT%\hc_emit.c" "%ROOT%\hc_main.c" !HC_RES! /Fe:"%ROOT%\avis_hc.exe" /Fo:"%ROOT%\\"
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_hc.exe
    pause
    exit /b 1
)
del /q "%ROOT%\hc_expr.obj" "%ROOT%\hc_parse.obj" "%ROOT%\hc_emit.obj" "%ROOT%\hc_main.obj" "%ROOT%\avis_hc.res" >nul 2>&1

set "TARGET_HDR=%~1"
if "%TARGET_HDR%"=="" set "TARGET_HDR=windows.h"

for %%F in ("%TARGET_HDR%") do set "BASE_HDR=%%~nF"
del /q "%ROOT%\%BASE_HDR%_hdr.dll" "%ROOT%\%BASE_HDR%_hdr.def" "%ROOT%\%BASE_HDR%_meta.c" >nul 2>&1

echo [3/3] Precompiling %TARGET_HDR% into %BASE_HDR%_hdr.def + %BASE_HDR%_hdr.dll...
"%ROOT%\avis_hc.exe" "%TARGET_HDR%" "%ROOT%"
if errorlevel 1 (
    echo [ERROR] Header precompilation failed.
    pause
    exit /b 1
)

echo.
echo [DONE] Ready:
echo   - %ROOT%\avis_hc.exe
echo   - %ROOT%\%BASE_HDR%_hdr.def
echo   - %ROOT%\%BASE_HDR%_hdr.dll
pause
endlocal
