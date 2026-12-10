@echo off
setlocal EnableDelayedExpansion
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "REDIST=%ROOT%\redist"
set "AVIS_EXT=%ROOT%\..\..\..\ext"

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

echo [1/3] Compiling avis_macro.rc...
rc.exe /nologo /fo "%ROOT%\avis_macro.res" "%ROOT%\avis_macro.rc"
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_macro.rc
    pause
    exit /b 1
)

echo [2/3] Compiling avis_macro.dll...
cl.exe /nologo /O2 /W3 /LD /I"%ROOT%" /I"%ROOT%\..\root" /I"%ROOT%\..\tracker" "%ROOT%\avis_macro.c" "%ROOT%\avis_macro.res" "%ROOT%\avis_macro.def" /Fe:"%REDIST%\avis_macro.dll" /Fo:"%ROOT%\\" kernel32.lib user32.lib
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_macro.dll
    pause
    exit /b 1
)

del /q "%ROOT%\avis_macro.obj" "%ROOT%\avis_macro.res" "%REDIST%\avis_macro.exp" "%REDIST%\avis_macro.lib" >nul 2>&1
if exist "%ROOT%\avis_macro.def" copy /y "%ROOT%\avis_macro.def" "%REDIST%\" >nul

echo [3/3] Deploying avis_macro.dll + avis_macro.def to %AVIS_EXT%\...
del /q "%AVIS_EXT%\avis_macro.dll.old" >nul 2>&1
if exist "%AVIS_EXT%\avis_macro.dll" (
    del /q "%AVIS_EXT%\avis_macro.dll" >nul 2>&1
    if exist "%AVIS_EXT%\avis_macro.dll" (
        move /y "%AVIS_EXT%\avis_macro.dll" "%AVIS_EXT%\avis_macro.dll.old" >nul
    )
)
copy /y "%REDIST%\avis_macro.dll" "%AVIS_EXT%\" >nul
if exist "%REDIST%\avis_macro.def" copy /y "%REDIST%\avis_macro.def" "%AVIS_EXT%\" >nul

echo.
echo [DONE] Ready: %AVIS_EXT%\avis_macro.dll
pause
endlocal
