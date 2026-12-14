@echo off
setlocal EnableDelayedExpansion
set "PROJ_DIR=%~dp0"
if "%PROJ_DIR:~-1%"=="\" set "PROJ_DIR=%PROJ_DIR:~0,-1%"

for %%I in ("%PROJ_DIR%\..\..\..\..") do set "AVIS_ROOT=%%~fI"
if not exist "%AVIS_ROOT%\ext" (
    for %%I in ("%PROJ_DIR%\..\..\..") do set "AVIS_ROOT=%%~fI"
)

set "EXT_DIR=%AVIS_ROOT%\ext"
set "USERS_DIR=%AVIS_ROOT%\mdb\workspaces\users"
set "MDB_DIR=%AVIS_ROOT%\mdb\workspaces\mdb"

if not exist "%EXT_DIR%" mkdir "%EXT_DIR%"
if not exist "%USERS_DIR%" mkdir "%USERS_DIR%"
if not exist "%MDB_DIR%" mkdir "%MDB_DIR%"

where cl.exe >nul 2>&1
if errorlevel 1 (
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    if exist "!VSWHERE!" (
        for /f "usebackq delims=" %%I in (`""!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath"`) do (
            set "VS_PATH=%%I"
        )
    )
    if defined VS_PATH if exist "!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat" (
        call "!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
    )
)

REM Auto-generate import .lib files from .def if missing in ext\
for %%M in (avis_root avis_fio avis_ini) do (
    if not exist "%EXT_DIR%\%%M.lib" if exist "%EXT_DIR%\%%M.def" (
        echo [LIB] Generating %%M.lib from %%M.def...
        lib.exe /nologo /MACHINE:X64 /DEF:"%EXT_DIR%\%%M.def" /OUT:"%EXT_DIR%\%%M.lib" >nul
        del /q "%EXT_DIR%\%%M.exp" >nul 2>&1
    )
)

cl.exe /nologo /O2 /LD "%PROJ_DIR%\avis_sql.c" "%PROJ_DIR%\avis_session.c" /I"%PROJ_DIR%" /I"%PROJ_DIR%\.." /I"%PROJ_DIR%\..\root" /I"%PROJ_DIR%\..\tracker" /I"%PROJ_DIR%\..\fio" /I"%PROJ_DIR%\..\ini" /Fe:"%EXT_DIR%\avis_sql.dll" /Fo:"%PROJ_DIR%\\" /link /DEF:"%PROJ_DIR%\avis_sql.def" /IMPLIB:"%EXT_DIR%\avis_sql.lib" odbc32.lib "%EXT_DIR%\avis_fio.lib" "%EXT_DIR%\avis_ini.lib"
if errorlevel 1 (
    echo [ERROR] Failed compiling avis_sql.dll
    pause
    exit /b 1
)

del /q "%PROJ_DIR%\avis_sql.obj" "%PROJ_DIR%\avis_session.obj" "%EXT_DIR%\avis_sql.exp" >nul 2>&1
copy /y "%PROJ_DIR%\avis_sql.def" "%EXT_DIR%\avis_sql.def" >nul

echo [DONE] Built %EXT_DIR%\avis_sql.dll + .lib + .def
echo [DIRS] Users : %USERS_DIR%
echo [DIRS] MDBs  : %MDB_DIR%
endlocal
pause
exit /b 0
