@echo off
setlocal
cd /d "%~dp0"

set "EXT_DIR=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\ext"

where cl.exe >nul 2>&1
if errorlevel 1 (
    for /f "delims=" %%V in ('dir /b /ad "%ProgramFiles%\Microsoft Visual Studio\*" 2^>nul') do (
        if exist "%ProgramFiles%\Microsoft Visual Studio\%%V\Community\VC\Auxiliary\Build\vcvars64.bat" (
            call "%ProgramFiles%\Microsoft Visual Studio\%%V\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
        )
        if exist "%ProgramFiles%\Microsoft Visual Studio\%%V\BuildTools\VC\Auxiliary\Build\vcvars64.bat" (
            call "%ProgramFiles%\Microsoft Visual Studio\%%V\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
        )
        if exist "%ProgramFiles%\Microsoft Visual Studio\%%V\Professional\VC\Auxiliary\Build\vcvars64.bat" (
            call "%ProgramFiles%\Microsoft Visual Studio\%%V\Professional\VC\Auxiliary\Build\vcvars64.bat" >nul
        )
        if exist "%ProgramFiles%\Microsoft Visual Studio\%%V\Enterprise\VC\Auxiliary\Build\vcvars64.bat" (
            call "%ProgramFiles%\Microsoft Visual Studio\%%V\Enterprise\VC\Auxiliary\Build\vcvars64.bat" >nul
        )
    )
)

where cl.exe >nul 2>&1
if errorlevel 1 (
    echo [ERROR] cl.exe not found. Ensure Visual Studio C++ Build Tools are installed.
    pause
    exit /b 1
)

if not exist "%~dp0redist" mkdir "%~dp0redist"

echo Compiling resource script avis_chm.rc...
rc.exe /nologo /fo avis_chm.res avis_chm.rc
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_chm.rc
    pause
    exit /b 1
)

echo Compiling and linking redist\avis_chm.dll...
cl.exe /nologo /O2 /LD /I. avis_chm.c avis_chm.res avis_chm.def ole32.lib /Fe:redist\avis_chm.dll /link /MACHINE:X64
if errorlevel 1 (
    echo [ERROR] Failed to compile redist\avis_chm.dll
    pause
    exit /b 1
)

del /f /q avis_chm.obj avis_chm.res redist\avis_chm.exp redist\avis_chm.lib >nul 2>&1

if not exist "%EXT_DIR%" mkdir "%EXT_DIR%"
copy /y "%~dp0redist\avis_chm.dll" "%EXT_DIR%\avis_chm.dll" >nul
if errorlevel 1 (
    echo [ERROR] Failed to copy avis_chm.dll to %EXT_DIR%
    pause
    exit /b 1
)

echo Built redist\avis_chm.dll and copied to %EXT_DIR%\avis_chm.dll successfully.
pause
endlocal
