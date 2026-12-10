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

:: Locate WebView2.h in local project, parent folders, or NuGet cache
set "WV2_INC="
for %%P in (
    "%ROOT%"
    "%ROOT%\include"
    "%ROOT%\..\include"
    "%ROOT%\..\..\..\include"
    "C:\Mercwar-AI\dc2win\dc2win_bk"
) do (
    if exist "%%~P\WebView2.h" set "WV2_INC=%%~P"
)
if not defined WV2_INC (
    for /f "delims=" %%H in ('dir /s /b "%USERPROFILE%\.nuget\packages\microsoft.web.webview2\WebView2.h" 2^>nul') do (
        set "WV2_INC=%%~dpH"
    )
)

set "INC_FLAG="
if defined WV2_INC (
    if "!WV2_INC:~-1!"=="\" set "WV2_INC=!WV2_INC:~0,-1!"
    set "INC_FLAG=/I"!WV2_INC!""
)

mkdir "%REDIST%" "%AVIS_EXT%" 2>nul

echo [1/2] Compiling avis_wv2.dll (Pure C + WebView2.h)...
cl.exe /nologo /O2 /W3 /LD /I"%ROOT%" /I"%ROOT%\..\root" /I"%ROOT%\..\tracker" /I"%ROOT%\..\fio" /I"%ROOT%\..\json" !INC_FLAG! "%ROOT%\avis_wv2.c" "%ROOT%\avis_wv2.def" /Fe:"%REDIST%\avis_wv2.dll" /Fo:"%ROOT%\\" kernel32.lib user32.lib ole32.lib uuid.lib crypt32.lib
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_wv2.dll
    pause
    exit /b 1
)

del /q "%ROOT%\avis_wv2.obj" "%REDIST%\avis_wv2.exp" "%REDIST%\avis_wv2.lib" >nul 2>&1
if exist "%ROOT%\avis_wv2.def" copy /y "%ROOT%\avis_wv2.def" "%REDIST%\" >nul

echo [2/2] Deploying avis_wv2.dll + avis_wv2.def to %AVIS_EXT%\...
del /q "%AVIS_EXT%\avis_wv2.dll.old" >nul 2>&1
if exist "%AVIS_EXT%\avis_wv2.dll" (
    del /q "%AVIS_EXT%\avis_wv2.dll" >nul 2>&1
    if exist "%AVIS_EXT%\avis_wv2.dll" (
        move /y "%AVIS_EXT%\avis_wv2.dll" "%AVIS_EXT%\avis_wv2.dll.old" >nul
    )
)
copy /y "%REDIST%\avis_wv2.dll" "%AVIS_EXT%\" >nul
if exist "%REDIST%\avis_wv2.def" copy /y "%REDIST%\avis_wv2.def" "%AVIS_EXT%\" >nul

echo.
echo [DONE] Ready: %AVIS_EXT%\avis_wv2.dll
pause
endlocal
