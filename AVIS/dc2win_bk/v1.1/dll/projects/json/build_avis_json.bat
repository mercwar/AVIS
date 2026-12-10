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

set "REDIST=%ROOT%\redist"
set "AVIS_EXT=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\ext"
set "AVIS_ROOT_INC=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\dll\projects\root"
set "AVIS_TRACK_INC=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\dll\projects\tracker"
set "AVIS_FIO_INC=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\dll\projects\avis_fio"

if not exist "%AVIS_ROOT_INC%\avis_root.h" set "AVIS_ROOT_INC=%ROOT%\..\root"
if not exist "%AVIS_TRACK_INC%\avis_tracker.h" set "AVIS_TRACK_INC=%ROOT%\..\avis_tracker"
if not exist "%AVIS_FIO_INC%\avis_fio.h" set "AVIS_FIO_INC=%ROOT%\..\fio"

mkdir "%REDIST%" "%AVIS_EXT%" 2>nul

echo [1/3] Compiling avis_json.rc...
rc.exe /nologo /fo "%ROOT%\avis_json.res" "%ROOT%\avis_json.rc"
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_json.rc
    pause
    exit /b 1
)

echo [2/3] Compiling avis_json.dll to %REDIST%\...
cl.exe /nologo /O2 /W3 /LD /I"%ROOT%" /I"%AVIS_ROOT_INC%" /I"%AVIS_TRACK_INC%" /I"%AVIS_FIO_INC%" "%ROOT%\avis_json.c" "%ROOT%\cJSON.c" "%ROOT%\avis_json.res" "%ROOT%\avis_json.def" /Fe:"%REDIST%\avis_json.dll" /Fo:"%ROOT%\\" kernel32.lib
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_json.dll
    pause
    exit /b 1
)

del /q "%ROOT%\*.obj" "%ROOT%\*.res" "%REDIST%\avis_json.exp" "%REDIST%\avis_json.lib" >nul 2>&1

echo [3/3] Deploying avis_json.dll to %AVIS_EXT%\...
copy /y "%REDIST%\avis_json.dll" "%AVIS_EXT%\" >nul

echo.
echo [DONE] Ready: %AVIS_EXT%\avis_json.dll
pause
endlocal
