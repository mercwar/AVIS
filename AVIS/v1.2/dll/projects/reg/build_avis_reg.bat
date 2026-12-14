@echo off
setlocal EnableDelayedExpansion
set "PROJ_DIR=%~dp0"
if "%PROJ_DIR:~-1%"=="\" set "PROJ_DIR=%PROJ_DIR:~0,-1%"

for %%I in ("%PROJ_DIR%\..\..\..\..") do set "AVIS_ROOT=%%~fI"
if not exist "%AVIS_ROOT%\ext" (
    for %%I in ("%PROJ_DIR%\..\..\..") do set "AVIS_ROOT=%%~fI"
)
set "EXT_DIR=%AVIS_ROOT%\ext"

where cl.exe >nul 2>&1
if errorlevel 1 (
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    if exist "!VSWHERE!" (
        for /f "usebackq delims=" %%I in (`""!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath"`) do set "VS_PATH=%%I"
    )
    if defined VS_PATH if exist "!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat" call "!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
)

for %%M in (avis_root avis_tracker avis_fio) do (
    if not exist "%EXT_DIR%\%%M.lib" if exist "%EXT_DIR%\%%M.def" (
        lib.exe /nologo /MACHINE:X64 /DEF:"%EXT_DIR%\%%M.def" /OUT:"%EXT_DIR%\%%M.lib" >nul
        del /q "%EXT_DIR%\%%M.exp" >nul 2>&1
    )
)

cl.exe /nologo /O2 /LD "%PROJ_DIR%\avis_reg.c" /I"%PROJ_DIR%" /I"%PROJ_DIR%\..\root" /I"%PROJ_DIR%\..\tracker" /I"%PROJ_DIR%\..\fio" /Fe:"%EXT_DIR%\avis_reg.dll" /Fo:"%PROJ_DIR%\\" /link /DEF:"%PROJ_DIR%\avis_reg.def" /IMPLIB:"%EXT_DIR%\avis_reg.lib" kernel32.lib advapi32.lib "%EXT_DIR%\avis_tracker.lib"
if errorlevel 1 exit /b 1

del /q "%PROJ_DIR%\avis_reg.obj" "%EXT_DIR%\avis_reg.exp" >nul 2>&1
copy /y "%PROJ_DIR%\avis_reg.def" "%EXT_DIR%\avis_reg.def" >nul
echo [DONE] Built %EXT_DIR%\avis_reg.dll + .lib + .def
endlocal
pause
exit /b 0
