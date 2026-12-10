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
set "AVIS_EXT=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.1\ext"
set "PROJ_BASE=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\dll\projects"

set "WV2_INC=%ROOT%\wv2-sdk\include"
set "WV2_LIB=%ROOT%\wv2-sdk\lib\WebView2Loader.dll.lib"
set "WV2_DLL=%ROOT%\redist\WebView2Loader.dll"

if not exist "%WV2_INC%\WebView2.h" set "WV2_INC=C:\Mercwar-AI\dc2win\dc2win_bk\Dark-Com-2\packages\Microsoft.Web.WebView2\build\native\include"
if not exist "%WV2_LIB%" set "WV2_LIB=C:\Mercwar-AI\dc2win\dc2win_bk\Dark-Com-2\packages\Microsoft.Web.WebView2\build\native\x64\WebView2Loader.dll.lib"
if not exist "%WV2_DLL%" set "WV2_DLL=C:\Mercwar-AI\dc2win\dc2win_bk\Dark-Com-2\packages\Microsoft.Web.WebView2\build\native\x64\WebView2Loader.dll"

mkdir "%REDIST%" "%AVIS_EXT%" 2>nul

echo [1/3] Compiling avis_wv2.rc...
rc.exe /nologo /fo "%ROOT%\avis_wv2.res" "%ROOT%\avis_wv2.rc"
if errorlevel 1 exit /b 1

echo [2/3] Compiling 5 C files into avis_wv2.dll...
cl.exe /nologo /O2 /W3 /LD /DCINTERFACE ^
    /I"%ROOT%" ^
    /I"%PROJ_BASE%\root" ^
    /I"%PROJ_BASE%\tracker" ^
    /I"%PROJ_BASE%\fio" ^
    /I"%PROJ_BASE%\json" ^
    /I"%WV2_INC%" ^
    "%ROOT%\wv2_core.c" ^
    "%ROOT%\wv2_com.c" ^
    "%ROOT%\wv2_lifecycle.c" ^
    "%ROOT%\wv2_nav.c" ^
    "%ROOT%\wv2_headless.c" ^
    "%ROOT%\avis_wv2.res" ^
    "%ROOT%\avis_wv2.def" ^
    "%WV2_LIB%" ^
    user32.lib ole32.lib shell32.lib crypt32.lib ^
    /Fe:"%REDIST%\avis_wv2.dll" /Fo:"%ROOT%\\"
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_wv2.dll
    pause
    exit /b 1
)

del /q "%ROOT%\*.obj" "%ROOT%\*.res" "%REDIST%\avis_wv2.exp" "%REDIST%\avis_wv2.lib" >nul 2>&1

echo [3/3] Deploying avis_wv2.dll + avis_wv2.def + WebView2Loader.dll to %AVIS_EXT%\...
taskkill /f /im rundll32.exe >nul 2>&1
taskkill /f /im avis.exe >nul 2>&1
copy /y "%REDIST%\avis_wv2.dll" "%AVIS_EXT%\" || (echo [ERROR] avis_wv2.dll is locked! & pause & exit /b 1)
copy /y "%ROOT%\avis_wv2.def" "%AVIS_EXT%\" >nul
if exist "%WV2_DLL%" copy /y "%WV2_DLL%" "%AVIS_EXT%\" >nul

echo.
echo [DONE] Ready in %AVIS_EXT%\:
echo        - avis_wv2.dll
echo        - avis_wv2.def
echo        - WebView2Loader.dll
pause
endlocal
