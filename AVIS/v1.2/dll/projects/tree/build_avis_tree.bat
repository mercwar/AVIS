@echo off
setlocal EnableDelayedExpansion

set "PROJ_DIR=%~dp0"
if "%PROJ_DIR:~-1%"=="\" set "PROJ_DIR=%PROJ_DIR:~0,-1%"
cd /d "%PROJ_DIR%"

set "EXT_DIR=..\..\..\ext"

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

del /q "%EXT_DIR%\avis_tree.dll.old" >nul 2>&1
if exist "%EXT_DIR%\avis_tree.dll" (
    del /q "%EXT_DIR%\avis_tree.dll" >nul 2>&1
    if exist "%EXT_DIR%\avis_tree.dll" (
        move /y "%EXT_DIR%\avis_tree.dll" "%EXT_DIR%\avis_tree.dll.old" >nul 2>&1
    )
)

cl.exe /nologo /O2 /W3 /MD avis_tree.c ^
    /link /DLL /DEF:avis_tree.def /OUT:"%EXT_DIR%\avis_tree.dll" /IMPLIB:"%EXT_DIR%\avis_tree.lib" ^
    user32.lib kernel32.lib comctl32.lib uxtheme.lib

if errorlevel 1 (
    echo [ERROR] Failed building avis_tree.dll
    pause
    exit /b 1
)

del /q avis_tree.obj "%EXT_DIR%\avis_tree.exp" >nul 2>&1
echo [DONE] Built %EXT_DIR%\avis_tree.dll
pause
endlocal
