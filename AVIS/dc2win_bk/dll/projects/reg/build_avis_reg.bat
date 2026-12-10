@echo off
setlocal EnableDelayedExpansion

set "PROJ_DIR=%~dp0"
if "%PROJ_DIR:~-1%"=="\" set "PROJ_DIR=%PROJ_DIR:~0,-1%"
for %%I in ("%PROJ_DIR%\..\..\..") do set "AVIS_ROOT=%%~fI"
set "EXT_DIR=%AVIS_ROOT%\ext"

where cl.exe >nul 2>&1
if errorlevel 1 (
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    if exist "!VSWHERE!" (
        for /f "usebackq tokens=*" %%I in (`"!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
            set "VS_PATH=%%I"
        )
    )
    if defined VS_PATH if exist "!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat" call "!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
)

if not exist "%EXT_DIR%" mkdir "%EXT_DIR%"

cl.exe /nologo /O2 /W3 /MD /Fo"%PROJ_DIR%\\" ^
    /I"%AVIS_ROOT%\dll\projects\root" /I"%AVIS_ROOT%\dll\projects\tracker" ^
    "%PROJ_DIR%\avis_reg.c" "%PROJ_DIR%\avis_reg_dos.c" "%PROJ_DIR%\avis_reg_win.c" ^
    /link /DLL /DEF:"%PROJ_DIR%\avis_reg.def" /OUT:"%EXT_DIR%\avis_reg.dll" /IMPLIB:"%PROJ_DIR%\avis_reg.lib" ^
    advapi32.lib shell32.lib user32.lib kernel32.lib

if errorlevel 1 (
    echo [ERROR] Failed building avis_reg.dll
    pause
    exit /b 1
)

del /q "%PROJ_DIR%\avis_reg.obj" "%PROJ_DIR%\avis_reg_dos.obj" "%PROJ_DIR%\avis_reg_win.obj" "%PROJ_DIR%\avis_reg.exp" >nul 2>&1
echo [DONE] Built %EXT_DIR%\avis_reg.dll
pause
endlocal
