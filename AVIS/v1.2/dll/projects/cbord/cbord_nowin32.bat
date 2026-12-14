@echo off
setlocal EnableDelayedExpansion
title "CBORD DLL Build"

set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "BIN=%ROOT%\bin"
set "OBJ=%ROOT%\obj"
set "LIB_DIR=%ROOT%\lib"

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

if not exist "%BIN%" mkdir "%BIN%"
if not exist "%OBJ%" mkdir "%OBJ%"
if not exist "%LIB_DIR%" mkdir "%LIB_DIR%"
if not exist "%EXT_DIR%" mkdir "%EXT_DIR%"

set "RES_OBJ="
if exist "%ROOT%\cbord.rc" (
    echo [1/4] Compiling cbord.rc...
    rc.exe /nologo /I"%ROOT%" /fo "%OBJ%\cbord.res" "%ROOT%\cbord.rc"
    if errorlevel 1 (
        echo [ERROR] Failed to compile cbord.rc
        pause
        exit /b 1
    )
    set "RES_OBJ=%OBJ%\cbord.res"
) else (
    echo [1/4] Skipping cbord.rc ^(not found^)...
)

echo [2/4] Compiling cbord_dll.c...
cl.exe /nologo /c /MD /Od /bigobj /D_CRT_SECURE_NO_WARNINGS /I"%ROOT%" "%ROOT%\cbord_dll.c" /Fo:"%OBJ%\cbord_dll.obj"
if errorlevel 1 (
    echo [ERROR] Failed to compile cbord_dll.c
    pause
    exit /b 1
)

echo [3/4] Compiling cbord.def into import library and export table...
lib.exe /nologo /IGNORE:4104 /MACHINE:X64 /DEF:"%ROOT%\cbord.def" /OUT:"%LIB_DIR%\cbord.lib"

if errorlevel 1 (
    echo [ERROR] Failed to compile cbord.def
    pause
    exit /b 1
)

echo [4/4] Linking %BIN%\cbord.dll...
link.exe /nologo /DLL /MACHINE:X64 /FORCE:UNRESOLVED /OUT:"%BIN%\cbord.dll" "%OBJ%\cbord_dll.obj" "%LIB_DIR%\cbord.exp" !RES_OBJ!
if errorlevel 1 (
    echo [ERROR] Failed to link cbord.dll
    pause
    exit /b 1
)

del /q "%LIB_DIR%\*.exp" >nul 2>&1

echo.
echo [DONE] Deploying cbord.dll to %EXT_DIR%\cbord.dll...
del /q "%EXT_DIR%\cbord.dll" >nul 2>&1
copy /y "%BIN%\cbord.dll" "%EXT_DIR%\cbord.dll" >nul
if errorlevel 1 (
    echo [ERROR] Failed to copy cbord.dll to %EXT_DIR%\cbord.dll
    pause
    exit /b 1
)

echo Built and deployed: %EXT_DIR%\cbord.dll
pause
exit /b 0
