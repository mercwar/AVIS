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

rem Generate import .libs directly from the resident .def files so zero manual linking is needed
lib.exe /nologo /machine:x64 /def:"%PROJ_BASE%\root\avis_root.def" /out:"%REDIST%\avis_root.lib" >nul
lib.exe /nologo /machine:x64 /def:"%PROJ_BASE%\tracker\avis_tracker.def" /out:"%REDIST%\avis_tracker.lib" >nul
lib.exe /nologo /machine:x64 /def:"%PROJ_BASE%\fio\avis_fio.def" /out:"%REDIST%\avis_fio.lib" >nul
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

rem Generate import .libs directly from the resident .def files so zero manual linking is needed
lib.exe /nologo /machine:x64 /def:"%PROJ_BASE%\root\avis_root.def" /out:"%REDIST%\avis_root.lib" >nul
lib.exe /nologo /machine:x64 /def:"%PROJ_BASE%\tracker\avis_tracker.def" /out:"%REDIST%\avis_tracker.lib" >nul
lib.exe /nologo /machine:x64 /def:"%PROJ_BASE%\fio\avis_fio.def" /out:"%REDIST%\avis_fio.lib" >nul

echo [1/3] Compiling avis_dos.rc...
rc.exe /nologo /fo "%ROOT%\avis_dos.res" "%ROOT%\avis_dos.rc"
if errorlevel 1 exit /b 1

echo [2/3] Compiling avis_dos.dll to %REDIST%\...
cl.exe /nologo /O2 /W3 /LD ^
    /I"%ROOT%" ^
    /I"%PROJ_BASE%\root" ^
    /I"%PROJ_BASE%\tracker" ^
    /I"%PROJ_BASE%\fio" ^
    "%ROOT%\avis_dos.c" ^
    "%ROOT%\avis_dos.res" ^
    "%ROOT%\avis_dos.def" ^
    "%REDIST%\avis_root.lib" ^
    "%REDIST%\avis_tracker.lib" ^
    "%REDIST%\avis_fio.lib" ^
    kernel32.lib advapi32.lib ^
    /Fe:"%REDIST%\avis_dos.dll" /Fo:"%ROOT%\\"
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_dos.dll
    pause
    exit /b 1
)

del /q "%ROOT%\*.obj" "%ROOT%\*.res" "%REDIST%\*.exp" "%REDIST%\*.lib" >nul 2>&1

echo [3/3] Deploying avis_dos.dll + avis_dos.def to %AVIS_EXT%\...
copy /y "%REDIST%\avis_dos.dll" "%AVIS_EXT%\" >nul
copy /y "%ROOT%\avis_dos.def" "%AVIS_EXT%\" >nul

echo.
echo [DONE] Ready in %AVIS_EXT%\:
echo        - avis_dos.dll
echo        - avis_dos.def
pause
endlocal

echo [1/3] Compiling avis_dos.rc...
rc.exe /nologo /fo "%ROOT%\avis_dos.res" "%ROOT%\avis_dos.rc"
if errorlevel 1 exit /b 1

echo [2/3] Compiling avis_dos.dll to %REDIST%\...
cl.exe /nologo /O2 /W3 /LD ^
    /I"%ROOT%" ^
    /I"%PROJ_BASE%\root" ^
    /I"%PROJ_BASE%\tracker" ^
    /I"%PROJ_BASE%\fio" ^
    "%ROOT%\avis_dos.c" ^
    "%ROOT%\avis_dos.res" ^
    "%ROOT%\avis_dos.def" ^
    "%REDIST%\avis_root.lib" ^
    "%REDIST%\avis_tracker.lib" ^
    "%REDIST%\avis_fio.lib" ^
    kernel32.lib advapi32.lib ^
    /Fe:"%REDIST%\avis_dos.dll" /Fo:"%ROOT%\\"
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_dos.dll
    pause
    exit /b 1
)

del /q "%ROOT%\*.obj" "%ROOT%\*.res" "%REDIST%\*.exp" "%REDIST%\*.lib" >nul 2>&1

echo [3/3] Deploying avis_dos.dll + avis_dos.def to %AVIS_EXT%\...
copy /y "%REDIST%\avis_dos.dll" "%AVIS_EXT%\" >nul
copy /y "%ROOT%\avis_dos.def" "%AVIS_EXT%\" >nul

echo.
echo [DONE] Ready in %AVIS_EXT%\:
echo        - avis_dos.dll
echo        - avis_dos.def
pause
endlocal
