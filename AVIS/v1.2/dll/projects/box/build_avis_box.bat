@echo off
setlocal enabledelayedexpansion

set "BOX_DIR=%~dp0"
if "%BOX_DIR:~-1%"=="\" set "BOX_DIR=%BOX_DIR:~0,-1%"
for %%I in ("%BOX_DIR%\..\..\..") do set "V11_ROOT=%%~fI"
set "EXT_DIR=%V11_ROOT%\ext"
if not exist "%EXT_DIR%" mkdir "%EXT_DIR%"

if not defined VSCMD_VER (
    set "VCVARS="
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    if exist "!VSWHERE!" (
        for /f "usebackq tokens=*" %%P in (`"!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
            if exist "%%P\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%%P\VC\Auxiliary\Build\vcvars64.bat"
        )
    )
    if not defined VCVARS (
        for %%D in (
            "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
            "%ProgramFiles%\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat"
            "%ProgramFiles%\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat"
            "%ProgramFiles%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
        ) do (
            if exist %%D set "VCVARS=%%~D"
        )
    )
    if not defined VCVARS (
        echo [ERR] Could not find vcvars64.bat for x64 MSVC.
        exit /b 1
    )
    call "!VCVARS!" >nul
)

echo [BUILD] Compiling avis_box.dll -> "%EXT_DIR%\avis_box.dll"
cl.exe /nologo /LD /O2 /W3 /UTF-8 /DAVIS_BOX_EXPORTS ^
    /I"%BOX_DIR%" /I"%V11_ROOT%\dll\projects\root" ^
    "%BOX_DIR%\avis_box_api.c" ^
    "%BOX_DIR%\avis_box_ui.c" ^
    "%BOX_DIR%\avis_box_format.c" ^
    /Fe:"%EXT_DIR%\avis_box.dll" ^
    /Fo:"%BOX_DIR%\\" ^
    /link /DEF:"%BOX_DIR%\avis_box.def" /IMPLIB:"%EXT_DIR%\avis_box.lib" ^
    kernel32.lib user32.lib gdi32.lib shell32.lib

if errorlevel 1 (
    echo [ERR] Build failed for avis_box.dll
	pause
    exit /b 1
)

del /q "%BOX_DIR%\avis_box_*.obj" 2>nul
if exist "%EXT_DIR%\avis_box.exp" del /q "%EXT_DIR%\avis_box.exp"
echo [OK] Built "%EXT_DIR%\avis_box.dll" and "%EXT_DIR%\avis_box.lib"
endlocal
pause
