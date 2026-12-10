@echo off
setlocal EnableDelayedExpansion

set "PROJ_DIR=%~dp0"
if "%PROJ_DIR:~-1%"=="\" set "PROJ_DIR=%PROJ_DIR:~0,-1%"
cd /d "%PROJ_DIR%"

set "PCRE2_SRC=%PROJ_DIR%\pcre2\src"
set "EXT_DIR=..\..\..\ext"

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

del /q "%EXT_DIR%\avis_cobj.dll.old" >nul 2>&1
if exist "%EXT_DIR%\avis_cobj.dll" (
    del /q "%EXT_DIR%\avis_cobj.dll" >nul 2>&1
    if exist "%EXT_DIR%\avis_cobj.dll" (
        move /y "%EXT_DIR%\avis_cobj.dll" "%EXT_DIR%\avis_cobj.dll.old" >nul 2>&1
    )
)

set "PCRE2_FILES="
for %%F in ("%PCRE2_SRC%\pcre2_*.c") do (
    set "FNAME=%%~nxF"
    if /I not "!FNAME!"=="pcre2_dftables.c" (
        if /I not "!FNAME!"=="pcre2_fuzzsupport.c" (
            if /I not "!FNAME!"=="pcre2_jit_test.c" (
                if /I not "!FNAME!"=="pcre2_printint.c" (
                    if /I not "!FNAME!"=="pcre2_ucptables.c" (
                        set "PCRE2_FILES=!PCRE2_FILES! "%%F""
                    )
                )
            )
        )
    )
)

cl.exe /nologo /O2 /W3 /wd4267 /MD /DHAVE_CONFIG_H /DSUPPORT_PCRE2_8 /DPCRE2_CODE_UNIT_WIDTH=8 /DAVIS_COBJ_EXPORTS ^
    /I"%PROJ_DIR%" /I"%PCRE2_SRC%" ^
    avis_cobj.c avis_cobj_avis.c !PCRE2_FILES! ^
    /link /DLL /DEF:avis_cobj.def /OUT:"%EXT_DIR%\avis_cobj.dll" /IMPLIB:"%EXT_DIR%\avis_cobj.lib" ^
    user32.lib kernel32.lib comctl32.lib

if errorlevel 1 (
    echo [ERROR] Failed building avis_cobj.dll
    pause
    exit /b 1
)

del /q *.obj "%EXT_DIR%\avis_cobj.exp" >nul 2>&1
echo [DONE] Built %EXT_DIR%\avis_cobj.dll
pause
endlocal
