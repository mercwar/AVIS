@echo off
setlocal EnableDelayedExpansion
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "REDIST=%ROOT%\redist"
set "AVIS_ROOT=%ROOT%\..\..\.."
set "AVIS_EXT=%AVIS_ROOT%\ext"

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

mkdir "%REDIST%" "%AVIS_EXT%" 2>nul

echo [1/3] Compiling avis_php.rc...
rc.exe /nologo /fo "%ROOT%\avis_php.res" "%ROOT%\avis_php.rc"
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_php.rc
    pause
    exit /b 1
)

echo [2/3] Compiling unified avis_php.dll...
cl.exe /nologo /O2 /W3 /LD /I"%ROOT%" /I"%ROOT%\..\root" /I"%ROOT%\..\tracker" "%ROOT%\avis_php.c" "%ROOT%\avis_php_bridge.c" "%ROOT%\avis_php.res" "%ROOT%\avis_php.def" /Fe:"%REDIST%\avis_php.dll" /Fo:"%ROOT%\\" kernel32.lib user32.lib
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_php.dll
    pause
    exit /b 1
)

del /q "%ROOT%\avis_php.obj" "%ROOT%\avis_php_bridge.obj" "%ROOT%\avis_php.res" "%REDIST%\avis_php.exp" "%REDIST%\avis_php.lib" >nul 2>&1
if exist "%ROOT%\avis_php.def" copy /y "%ROOT%\avis_php.def" "%REDIST%\" >nul

echo [3/3] Deploying avis_php.dll + avis_php.def to %AVIS_ROOT%\ and %AVIS_EXT%\...
del /q "%AVIS_ROOT%\avis_php.dll.old" "%AVIS_EXT%\avis_php.dll.old" >nul 2>&1

if exist "%AVIS_ROOT%\avis_php.dll" (
    del /q "%AVIS_ROOT%\avis_php.dll" >nul 2>&1
    if exist "%AVIS_ROOT%\avis_php.dll" move /y "%AVIS_ROOT%\avis_php.dll" "%AVIS_ROOT%\avis_php.dll.old" >nul
)
copy /y "%REDIST%\avis_php.dll" "%AVIS_ROOT%\" >nul
if exist "%REDIST%\avis_php.def" copy /y "%REDIST%\avis_php.def" "%AVIS_ROOT%\" >nul

if exist "%AVIS_EXT%\avis_php.dll" (
    del /q "%AVIS_EXT%\avis_php.dll" >nul 2>&1
    if exist "%AVIS_EXT%\avis_php.dll" move /y "%AVIS_EXT%\avis_php.dll" "%AVIS_EXT%\avis_php.dll.old" >nul
)
copy /y "%REDIST%\avis_php.dll" "%AVIS_EXT%\" >nul
if exist "%REDIST%\avis_php.def" copy /y "%REDIST%\avis_php.def" "%AVIS_EXT%\" >nul

echo.
echo [DONE] Ready:
echo   - %AVIS_ROOT%\avis_php.dll
echo   - %AVIS_EXT%\avis_php.dll
pause
endlocal
