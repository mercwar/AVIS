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
taskkill /F /IM avis_dao32.exe >nul 2>&1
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

:: 1. Build 64-bit wrapper DLL -> redists\avis_sql.dll
set "VSCMD_ARG_TGT_ARCH="
set "VSCMD_ARG_HOST_ARCH="
call "!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1

set "SQL_RES="
if exist "avis_sql.rc" (
    rc.exe /nologo /I. /fo avis_sql.res avis_sql.rc
    if not errorlevel 1 set "SQL_RES=avis_sql.res"
)

cl.exe /nologo /O2 /W3 /MD avis_sql.c avis_sql_ws.c !SQL_RES! ^
    /link /DLL /DEF:avis_sql.def /OUT:"%REDIST_DIR%\avis_sql.dll" /IMPLIB:"%REDIST_DIR%\avis_sql.lib" ^
    kernel32.lib user32.lib

if errorlevel 1 (
    echo [ERROR] Failed building 64-bit redists\avis_sql.dll
    pause
    exit /b 1
)

:: 2. Build 32-bit DAO360 worker -> redists\avis_dao32.exe
set "VSCMD_ARG_TGT_ARCH="
set "VSCMD_ARG_HOST_ARCH="
call "!VS_PATH!\VC\Auxiliary\Build\vcvars32.bat" >nul 2>&1

cl.exe /nologo /O2 /W3 /MD avis_dao32.c avis_dao32_ws.c ^
    /link /SUBSYSTEM:CONSOLE /OUT:"%REDIST_DIR%\avis_dao32.exe" ^
    kernel32.lib ole32.lib oleaut32.lib

if errorlevel 1 (
    echo [ERROR] Failed building 32-bit redists\avis_dao32.exe
    pause
    exit /b 1
)

:: 3. Copy dao360.dll and Jet 4.0 runtime DLLs into redists\
set "SYS32=%SystemRoot%\SysWOW64"
set "DAO32=%ProgramFiles(x86)%\Common Files\Microsoft Shared\DAO"

if exist "%DAO32%\dao360.dll" copy /Y "%DAO32%\dao360.dll" "%REDIST_DIR%\" >nul
for %%F in (msjet40.dll msjtes40.dll mswstr10.dll vbajet32.dll expsrv.dll msrd2x40.dll msrd3x40.dll) do (
    if exist "%SYS32%\%%F" copy /Y "%SYS32%\%%F" "%REDIST_DIR%\" >nul
)

:: 4. Clean build intermediates
del /q *.obj avis_sql.res "%REDIST_DIR%\avis_sql.exp" "%REDIST_DIR%\avis_sql.lib" >nul 2>&1

:: 5. Copy all built binaries & redistributed DAO DLLs from redists\ -> AVIS\ext\
xcopy /Y /I "%REDIST_DIR%\*.dll" "%EXT_DIR%\" >nul
xcopy /Y /I "%REDIST_DIR%\*.exe" "%EXT_DIR%\" >nul

echo [DONE] Compiled full-featured avis_sql.dll + avis_dao32.exe and copied to %EXT_DIR%\
pause
endlocal
