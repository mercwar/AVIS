@echo off
setlocal EnableDelayedExpansion
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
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

if not exist "%AVIS_EXT%" mkdir "%AVIS_EXT%"

set "DLL_RES="
if exist "%ROOT%\avis_dll.rc" (
    rc.exe /nologo /fo "%ROOT%\avis_dll.res" "%ROOT%\avis_dll.rc"
    if not errorlevel 1 set "DLL_RES=%ROOT%\avis_dll.res"
)

del /q "%AVIS_ROOT%\avis_dll.dll.old" "%AVIS_EXT%\avis_dll.dll.old" >nul 2>&1
if exist "%AVIS_ROOT%\avis_dll.dll" (
    del /q "%AVIS_ROOT%\avis_dll.dll" >nul 2>&1
    if exist "%AVIS_ROOT%\avis_dll.dll" move /y "%AVIS_ROOT%\avis_dll.dll" "%AVIS_ROOT%\avis_dll.dll.old" >nul
)

echo [1/2] Compiling avis_dll.dll...
cl.exe /nologo /O2 /W3 /LD /I"%ROOT%" /I"%ROOT%\..\root" /I"%ROOT%\..\tracker" /I"%ROOT%\..\fio" "%ROOT%\avis_dll.c" !DLL_RES! "%ROOT%\avis_dll.def" /Fe:"%AVIS_ROOT%\avis_dll.dll" /Fo:"%ROOT%\\" kernel32.lib user32.lib
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_dll.dll
    pause
    exit /b 1
)

del /q "%ROOT%\avis_dll.obj" "%ROOT%\avis_dll.res" "%AVIS_ROOT%\avis_dll.exp" "%AVIS_ROOT%\avis_dll.lib" >nul 2>&1

if exist "%AVIS_EXT%\avis_dll.dll" (
    del /q "%AVIS_EXT%\avis_dll.dll" >nul 2>&1
    if exist "%AVIS_EXT%\avis_dll.dll" move /y "%AVIS_EXT%\avis_dll.dll" "%AVIS_EXT%\avis_dll.dll.old" >nul
)
copy /y "%AVIS_ROOT%\avis_dll.dll" "%AVIS_EXT%\avis_dll.dll" >nul

if exist "%ROOT%\avis_dll.def" (
    copy /y "%ROOT%\avis_dll.def" "%AVIS_ROOT%\avis_dll.def" >nul
    copy /y "%ROOT%\avis_dll.def" "%AVIS_EXT%\avis_dll.def" >nul
)

echo [2/2] Deployed:
echo   - %AVIS_ROOT%\avis_dll.dll
echo   - %AVIS_EXT%\avis_dll.dll
pause
endlocal
