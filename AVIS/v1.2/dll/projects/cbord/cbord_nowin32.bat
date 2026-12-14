@echo off
setlocal EnableDelayedExpansion
title CBORD Fast Compile (Existing Win32 Tables)

set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "BIN=%ROOT%\bin"
set "OBJ=%ROOT%\obj"
set "LIB_DIR=%ROOT%\lib"

:: Resolve AVIS\v1.2\ext folder (3 levels up from dll\projects\cbord)
for %%I in ("%ROOT%\..\..\..") do set "AVIS_ROOT=%%~fI"
set "EXT_DIR=%AVIS_ROOT%\ext"

taskkill /F /IM rundll32.exe >nul 2>&1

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

:: Verify existing Win32 generated artifacts are present
for %%F in ("%LIB_DIR%\win32_all.lib" "%ROOT%\cbord_table.h" "%ROOT%\cbord.def") do (
    if not exist "%%~F" (
        echo [ERROR] Missing existing Win32 file: %%~F
        echo Run the full build script once to generate it.
        pause
        exit /b 1
    )
)

if not exist "%BIN%" mkdir "%BIN%"
if not exist "%OBJ%" mkdir "%OBJ%"
if not exist "%EXT_DIR%" mkdir "%EXT_DIR%"

set "RES_OBJ="
if exist "%ROOT%\cbord.rc" (
    echo [1/3] Compiling cbord.rc...
    rc.exe /nologo /I"%ROOT%" /fo "%OBJ%\cbord.res" "%ROOT%\cbord.rc"
    if errorlevel 1 (
        echo [ERROR] Failed to compile cbord.rc
        pause
        exit /b 1
    )
    set "RES_OBJ=%OBJ%\cbord.res"
) else (
    echo [1/3] Skipping cbord.rc ^(not found^)...
)

echo [2/3] Compiling %BIN%\cbord.dll using existing Win32 tables...
cl.exe /nologo /MD /LD /Od /bigobj /I"%ROOT%" "%ROOT%\cbord_dll.c" !RES_OBJ! "%LIB_DIR%\win32_all.lib" ^
    /Fe:"%BIN%\cbord.dll" /Fo:"%OBJ%\cbord_dll.obj" ^
    /link /MACHINE:X64 /DEF:"%ROOT%\cbord.def" /IMPLIB:"%LIB_DIR%\cbord.lib"
if errorlevel 1 (
    echo [ERROR] Failed to compile cbord.dll
    pause
    exit /b 1
)

del /q "%LIB_DIR%\*.exp" >nul 2>&1

echo [3/3] Deploying cbord.dll to %EXT_DIR%\cbord.dll...
del /q "%EXT_DIR%\cbord.dll" >nul 2>&1
copy /y "%BIN%\cbord.dll" "%EXT_DIR%\cbord.dll" >nul
if errorlevel 1 (
    echo [ERROR] Failed to copy cbord.dll to %EXT_DIR%\cbord.dll
    pause
    exit /b 1
)

echo.
echo [DONE] Built and deployed: %EXT_DIR%\cbord.dll
echo Testing via rundll32.exe...
"%SystemRoot%\System32\rundll32.exe" "%EXT_DIR%\cbord.dll",API MessageBox(0, "CBORD Icon Test", "CBORD", 64)
pause
exit /b 0
