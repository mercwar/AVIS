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
set "AVIS_EXT=%ROOT%\..\..\..\ext"
set "AVIS_ROOT_INC=%ROOT%\..\root"

mkdir "%REDIST%" "%AVIS_EXT%" 2>nul

echo [1/3] Compiling avis_tracker.rc...
rc.exe /nologo /fo "%ROOT%\avis_tracker.res" "%ROOT%\avis_tracker.rc"
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_tracker.rc
    pause
    exit /b 1
)

echo [2/3] Compiling avis_tracker.dll to %REDIST%\...
cl.exe /nologo /O2 /W3 /LD /I"%ROOT%" /I"%AVIS_ROOT_INC%" "%ROOT%\avis_tracker.c" "%ROOT%\avis_tracker.res" "%ROOT%\avis_tracker.def" /Fe:"%REDIST%\avis_tracker.dll" /Fo:"%ROOT%\\" kernel32.lib
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_tracker.dll
    pause
    exit /b 1
)

del /q "%ROOT%\avis_tracker.obj" "%ROOT%\avis_tracker.res" "%REDIST%\avis_tracker.exp" "%REDIST%\avis_tracker.lib" >nul 2>&1
if exist "%ROOT%\avis_tracker.def" copy /y "%ROOT%\avis_tracker.def" "%REDIST%\" >nul

echo [3/3] Deploying avis_tracker.dll + avis_tracker.def to %AVIS_EXT%\...
del /q "%AVIS_EXT%\avis_tracker.dll.old" >nul 2>&1
if exist "%AVIS_EXT%\avis_tracker.dll" (
    del /q "%AVIS_EXT%\avis_tracker.dll" >nul 2>&1
    if exist "%AVIS_EXT%\avis_tracker.dll" (
        move /y "%AVIS_EXT%\avis_tracker.dll" "%AVIS_EXT%\avis_tracker.dll.old" >nul
    )
)
copy /y "%REDIST%\avis_tracker.dll" "%AVIS_EXT%\" >nul
if exist "%REDIST%\avis_tracker.def" copy /y "%REDIST%\avis_tracker.def" "%AVIS_EXT%\" >nul

echo.
echo [DONE] Ready:
echo   - %AVIS_EXT%\avis_tracker.dll
echo   - %AVIS_EXT%\avis_tracker.def
pause
endlocal
