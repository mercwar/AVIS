@echo off
setlocal EnableDelayedExpansion
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "REDIST=%ROOT%\redist"
set "AVIS_EXT=%ROOT%\..\..\..\ext"

cd /d "%ROOT%"

:: 1. Auto-initialize MSVC x64 environment
where cl >nul 2>&1
if errorlevel 1 (
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    if not exist "!VSWHERE!" (
        echo [ERROR] Visual Studio Installer not found.
        pause
        exit /b 1
    )
    set "VSINSTALL="
    for /f "usebackq tokens=*" %%i in (`"!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
        set "VSINSTALL=%%i"
    )
    if not defined VSINSTALL (
        echo [ERROR] Visual Studio with VC++ x86/x64 tools not found.
        pause
        exit /b 1
    )
    call "!VSINSTALL!\VC\Auxiliary\Build\vcvars64.bat" >nul
    if errorlevel 1 (
        echo [ERROR] Failed to initialize vcvars64.bat.
        pause
        exit /b 1
    )
)

mkdir "%REDIST%" "%AVIS_EXT%" 2>nul

:: 2. Register custom LexAVIS.cxx into lexilla\lexers if present
if exist "%ROOT%\LexAVIS.cxx" (
    copy /y "%ROOT%\LexAVIS.cxx" "%ROOT%\lexilla\lexers\LexAVIS.cxx" >nul
    if exist "%ROOT%\lexilla\scripts\LexillaGen.py" (
        echo [1/4] Updating Lexilla lexer registry for AVIS...
        pushd "%ROOT%\lexilla\scripts"
        python LexillaGen.py >nul 2>&1 || pyw LexillaGen.py
        popd
    )
)

:: 3. Build Scintilla.dll
if not exist "%ROOT%\scintilla\bin\Scintilla.dll" (
    echo [2/4] Building Scintilla.dll...
    pushd "%ROOT%\scintilla\win32"
    nmake -f scintilla.mak
    if errorlevel 1 (
        popd
        echo [ERROR] Scintilla build failed!
        pause
        exit /b 1
    )
    popd
)

:: 4. Build Lexilla.dll
echo [3/4] Building Lexilla.dll...
pushd "%ROOT%\lexilla\src"
nmake -f lexilla.mak
if errorlevel 1 (
    popd
    echo [ERROR] Lexilla build failed!
    pause
    exit /b 1
)
popd

:: 5. Copy to redist\ and deploy to AVIS\ext\
echo [4/4] Deploying Scintilla.dll + Lexilla.dll to redist\ and ext\...
del /q "%AVIS_EXT%\Scintilla.dll.old" "%AVIS_EXT%\Lexilla.dll.old" >nul 2>&1

if exist "%ROOT%\scintilla\bin\Scintilla.dll" (
    copy /y "%ROOT%\scintilla\bin\Scintilla.dll" "%REDIST%\Scintilla.dll" >nul
    del /q "%AVIS_EXT%\Scintilla.dll" >nul 2>&1
    if exist "%AVIS_EXT%\Scintilla.dll" move /y "%AVIS_EXT%\Scintilla.dll" "%AVIS_EXT%\Scintilla.dll.old" >nul
    copy /y "%REDIST%\Scintilla.dll" "%AVIS_EXT%\Scintilla.dll" >nul
)

if exist "%ROOT%\lexilla\bin\Lexilla.dll" (
    copy /y "%ROOT%\lexilla\bin\Lexilla.dll" "%REDIST%\Lexilla.dll" >nul
    del /q "%AVIS_EXT%\Lexilla.dll" >nul 2>&1
    if exist "%AVIS_EXT%\Lexilla.dll" move /y "%AVIS_EXT%\Lexilla.dll" "%AVIS_EXT%\Lexilla.dll.old" >nul
    copy /y "%REDIST%\Lexilla.dll" "%AVIS_EXT%\Lexilla.dll" >nul
)

echo.
echo [DONE] Ready:
echo   - %AVIS_EXT%\Scintilla.dll
echo   - %AVIS_EXT%\Lexilla.dll
pause
endlocal
