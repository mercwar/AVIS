@echo off
setlocal EnableDelayedExpansion
set "PROJ_DIR=%~dp0"
if "%PROJ_DIR:~-1%"=="\" set "PROJ_DIR=%PROJ_DIR:~0,-1%"
for %%I in ("%PROJ_DIR%\..\..\..") do set "AVIS_ROOT=%%~fI"
set "REDIST_DIR=%AVIS_ROOT%\.redist"
set "EXT_DIR=%AVIS_ROOT%\ext"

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
if exist "%PROJ_DIR%\avis_hc.rc" (
    echo [1/5] Compiling avis_hc.rc...
    rc.exe /nologo /I"%PROJ_DIR%" /fo "%PROJ_DIR%\avis_hc.res" "%PROJ_DIR%\avis_hc.rc"
    if errorlevel 1 (
        echo [ERROR] Failed to compile avis_hc.rc
        pause
        exit /b 1
    )
    set "HC_RES=%PROJ_DIR%\avis_hc.res"
)

echo [2/5] Compiling avis_hc.exe (hc_expr.c + hc_parse.c + hc_emit.c + hc_main.c)...
cl.exe /nologo /O2 "%PROJ_DIR%\hc_expr.c" "%PROJ_DIR%\hc_parse.c" "%PROJ_DIR%\hc_emit.c" "%PROJ_DIR%\hc_main.c" !HC_RES! /Fe:"%PROJ_DIR%\avis_hc.exe" /Fo:"%PROJ_DIR%\\"
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_hc.exe
    pause
    exit /b 1
)
del /q "%PROJ_DIR%\hc_expr.obj" "%PROJ_DIR%\hc_parse.obj" "%PROJ_DIR%\hc_emit.obj" "%PROJ_DIR%\hc_main.obj" "%PROJ_DIR%\avis_hc.res" >nul 2>&1

set "TARGET_HDR=%~1"
if "%TARGET_HDR%"=="" set "TARGET_HDR=windows.h"

for %%F in ("%TARGET_HDR%") do set "BASE_HDR=%%~nF"

if not exist "%REDIST_DIR%" mkdir "%REDIST_DIR%"
del /q "%REDIST_DIR%\%BASE_HDR%_hdr.dll" "%REDIST_DIR%\%BASE_HDR%_hdr.lib" "%REDIST_DIR%\%BASE_HDR%_hdr.exp" "%REDIST_DIR%\%BASE_HDR%_hdr.def" "%REDIST_DIR%\%BASE_HDR%_meta.c" >nul 2>&1

echo [3/5] Precompiling %TARGET_HDR% into %REDIST_DIR%...
"%PROJ_DIR%\avis_hc.exe" "%TARGET_HDR%" "%REDIST_DIR%"
if errorlevel 1 (
    echo [ERROR] Header precompilation failed.
    pause
    exit /b 1
)

if exist "%REDIST_DIR%\%BASE_HDR%_hdr.def" (
    echo [4/5] Generating import library %BASE_HDR%_hdr.lib...
    lib.exe /nologo /MACHINE:X64 /DEF:"%REDIST_DIR%\%BASE_HDR%_hdr.def" /OUT:"%REDIST_DIR%\%BASE_HDR%_hdr.lib" >nul
    if errorlevel 1 (
        echo [ERROR] Failed to generate %BASE_HDR%_hdr.lib
        pause
        exit /b 1
    )
    del /q "%REDIST_DIR%\%BASE_HDR%_hdr.exp" >nul 2>&1
)

echo [5/5] Copying .redist files to %EXT_DIR%...
if not exist "%EXT_DIR%" mkdir "%EXT_DIR%"
del /q "%EXT_DIR%\*.old" >nul 2>&1
if exist "%EXT_DIR%\%BASE_HDR%_hdr.dll" (
    del /q "%EXT_DIR%\%BASE_HDR%_hdr.dll" >nul 2>&1
    if exist "%EXT_DIR%\%BASE_HDR%_hdr.dll" (
        echo [WARN] %BASE_HDR%_hdr.dll is currently loaded by avis.exe; renaming locked DLL to .old...
        move /y "%EXT_DIR%\%BASE_HDR%_hdr.dll" "%EXT_DIR%\%BASE_HDR%_hdr.dll.old" >nul
    )
)

copy /y "%REDIST_DIR%\*.*" "%EXT_DIR%\" >nul
if errorlevel 1 (
    echo [ERROR] Failed to copy .redist files to %EXT_DIR%.
    pause
    exit /b 1
)

echo.
echo [DONE] Ready:
echo   - Compiler : %PROJ_DIR%\avis_hc.exe
echo   - DLL      : %EXT_DIR%\%BASE_HDR%_hdr.dll
echo   - Import   : %EXT_DIR%\%BASE_HDR%_hdr.lib
echo   - Exports  : %EXT_DIR%\%BASE_HDR%_hdr.def
pause
endlocal
