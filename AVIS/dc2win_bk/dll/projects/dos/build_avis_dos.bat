@echo off
setlocal EnableDelayedExpansion
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "REDIST=%ROOT%\redist"
set "AVIS_EXT=%ROOT%\..\..\..\ext"


taskkill /F /IM rundll32.exe /T
powershell -NoProfile -Command "Get-Process | Where-Object { $_.Modules.ModuleName -match 'avis' } | Stop-Process -Force"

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

echo [1/3] Compiling avis_dos.rc...
rc.exe /nologo /fo "%ROOT%\avis_dos.res" "%ROOT%\avis_dos.rc"
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_dos.rc
    pause
    exit /b 1
)

echo [2/3] Compiling avis_dos.dll...
cl.exe /nologo /O2 /W3 /LD /I"%ROOT%" /I"%ROOT%\..\root" /I"%ROOT%\..\tracker" /I"%ROOT%\..\console" "%ROOT%\avis_dos.c" "%ROOT%\avis_dos.res" "%ROOT%\avis_dos.def" /Fe:"%REDIST%\avis_dos.dll" /Fo:"%ROOT%\\" kernel32.lib
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_dos.dll
    pause
    exit /b 1
)

del /q "%ROOT%\avis_dos.obj" "%ROOT%\avis_dos.res" "%REDIST%\avis_dos.exp" "%REDIST%\avis_dos.lib" >nul 2>&1
if exist "%ROOT%\avis_dos.def" copy /y "%ROOT%\avis_dos.def" "%REDIST%\" >nul

echo [3/3] Deploying avis_dos.dll + avis_dos.def to %AVIS_EXT%\...
del /q "%AVIS_EXT%\avis_dos.dll.old" >nul 2>&1
if exist "%AVIS_EXT%\avis_dos.dll" (
    del /q "%AVIS_EXT%\avis_dos.dll" >nul 2>&1
    if exist "%AVIS_EXT%\avis_dos.dll" (
        move /y "%AVIS_EXT%\avis_dos.dll" "%AVIS_EXT%\avis_dos.dll.old" >nul
    )
)
copy /y "%REDIST%\avis_dos.dll" "%AVIS_EXT%\" >nul
if exist "%REDIST%\avis_dos.def" copy /y "%REDIST%\avis_dos.def" "%AVIS_EXT%\" >nul

echo.
echo [DONE] Ready: %AVIS_EXT%\avis_dos.dll
pause
endlocal
