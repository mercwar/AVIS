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
set "PROJ_BASE=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\dll\projects"

mkdir "%REDIST%" "%AVIS_EXT%" 2>nul

echo [1/3] Compiling avis_ws2.rc...
rc.exe /nologo /fo "%ROOT%\avis_ws2.res" "%ROOT%\avis_ws2.rc"
if errorlevel 1 exit /b 1

echo [2/3] Compiling avis_ws2.dll to %REDIST%\...
cl.exe /nologo /O2 /W3 /LD ^
    /I"%ROOT%" ^
    /I"%PROJ_BASE%\root" ^
    /I"%PROJ_BASE%\tracker" ^
    /I"%PROJ_BASE%\fio" ^
    /I"%PROJ_BASE%\json" ^
    "%ROOT%\avis_ws2.c" ^
    "%ROOT%\avis_ws2.res" ^
    "%ROOT%\avis_ws2.def" ^
    ws2_32.lib winhttp.lib user32.lib ^
    /Fe:"%REDIST%\avis_ws2.dll" /Fo:"%ROOT%\\"
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_ws2.dll
    pause
    exit /b 1
)

del /q "%ROOT%\*.obj" "%ROOT%\*.res" "%REDIST%\avis_ws2.exp" "%REDIST%\avis_ws2.lib" >nul 2>&1

echo [3/3] Deploying avis_ws2.dll + avis_ws2.def to %AVIS_EXT%\...
copy /y "%REDIST%\avis_ws2.dll" "%AVIS_EXT%\" >nul
copy /y "%ROOT%\avis_ws2.def" "%AVIS_EXT%\" >nul

echo.
echo [DONE] Ready in %AVIS_EXT%\:
echo        - avis_ws2.dll
echo        - avis_ws2.def
pause
endlocal
