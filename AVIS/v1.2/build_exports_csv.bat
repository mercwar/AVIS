@echo off
setlocal enabledelayedexpansion

echo ========================================================
echo   Yo! Starting AVIS Master RC Builder...
echo ========================================================
echo.

echo [0/3] Setting up MSVC environment...
for %%V in (2022 2019 2017) do (
    for %%E in (Community Professional Enterprise BuildTools) do (
        if exist "C:\Program Files\Microsoft Visual Studio\%%V\%%E\VC\Auxiliary\Build\vcvars64.bat" (
            call "C:\Program Files\Microsoft Visual Studio\%%V\%%E\VC\Auxiliary\Build\vcvars64.bat" >nul
            goto :msvc_ready
        )
        if exist "C:\Program Files (x86)\Microsoft Visual Studio\%%V\%%E\VC\Auxiliary\Build\vcvars64.bat" (
            call "C:\Program Files (x86)\Microsoft Visual Studio\%%V\%%E\VC\Auxiliary\Build\vcvars64.bat" >nul
            goto :msvc_ready
        )
    )
)
:msvc_ready
echo       MSVC environment ready!
echo.

set "ROOT_DIR=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.2\dll\projects"
set "OUT_DIR=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.2\dll\master_out"
if not exist "%OUT_DIR%" mkdir "%OUT_DIR%"

set "MANIFEST=%OUT_DIR%\avis_exports.txt"
set "RC_FILE=%OUT_DIR%\avis_master.rc"
set "RES_FILE=%OUT_DIR%\avis_master.res"

type nul > "%MANIFEST%"

set "PROJECTS=avis_new_mod box btn cbord chm console csv dll dos fio ini json lex msvc msvcex php reg root sql tab test tracker tree win32 ws2 wv2 xml"

echo [1/3] Scanning and parsing .def files...

set /a DEF_COUNT=0
>> "%MANIFEST%" (
    for %%P in (%PROJECTS%) do (
        >&2 echo       Checking %%P...
        if exist "%ROOT_DIR%\%%P\*.def" (
            for %%D in ("%ROOT_DIR%\%%P\*.def") do (
                set /a DEF_COUNT+=1
                >&2 echo         -^> Found %%~nxD
                call :ParseDef "%%~fD" "%%~nD"
            )
        )
    )
)

echo.
echo [2/3] Total .def files parsed: %DEF_COUNT%
echo       Writing %RC_FILE%...

(
    echo 101 RCDATA "%MANIFEST:\=\\%"
) > "%RC_FILE%"

echo [3/3] Compiling %RES_FILE% with rc.exe...
rc.exe /nologo /fo "%RES_FILE%" "%RC_FILE%"

if errorlevel 1 (
    echo.
    echo [ERROR] rc.exe failed! Make sure rc.exe is in PATH or VS is installed.
    pause
    exit /b 1
)

echo.
echo ========================================================
echo   All done! Compiled: %RES_FILE%
echo ========================================================
pause
goto :eof

:ParseDef
set "DEF_PATH=%~1"
set "LIB_NAME=%~2"

for /f "usebackq eol=; tokens=1,2,3,4 delims= 	" %%A in ("%DEF_PATH%") do (
    set "TOK1=%%A"
    set "TOK2=%%B"
    set "TOK3=%%C"
    set "TOK4=%%D"

    if defined TOK1 (
        set "SKIP=0"
        if /i "!TOK1!"=="LIBRARY" (
            if defined TOK2 set "LIB_NAME=!TOK2:"=!"
            set "SKIP=1"
        )
        if /i "!TOK1!"=="EXPORTS" set "SKIP=1"
        if /i "!TOK1!"=="NAME" set "SKIP=1"
        if /i "!TOK1!"=="DESCRIPTION" set "SKIP=1"
        if /i "!TOK1!"=="SECTIONS" set "SKIP=1"
        if /i "!TOK1!"=="SEGMENTS" set "SKIP=1"
        if /i "!TOK1!"=="STUB" set "SKIP=1"
        if /i "!TOK1!"=="VERSION" set "SKIP=1"
        if /i "!TOK1!"=="HEAPSIZE" set "SKIP=1"
        if /i "!TOK1!"=="STACKSIZE" set "SKIP=1"

        if "!SKIP!"=="0" (
            for /f "tokens=1 delims==" %%S in ("!TOK1!") do set "SYM=%%S"
            set "KIND=FUNC"
            if /i "!TOK2!"=="DATA" set "KIND=VAR"
            if /i "!TOK3!"=="DATA" set "KIND=VAR"
            if /i "!TOK4!"=="DATA" set "KIND=VAR"

            echo !LIB_NAME!^|!KIND!^|!SYM!
        )
    )
)
exit /b
