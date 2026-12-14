@echo off
setlocal enabledelayedexpansion

if "%~1"=="" (
    echo Usage: compile_avisres.bat ^<file.avisres^>
	pause
    exit /b 1
)

for %%V in (2022 2019 2017) do (
    for %%E in (Community Professional Enterprise BuildTools) do (
        if exist "C:\Program Files\Microsoft Visual Studio\%%V\%%E\VC\Auxiliary\Build\vcvars64.bat" (
            call "C:\Program Files\Microsoft Visual Studio\%%V\%%E\VC\Auxiliary\Build\vcvars64.bat" >nul
            goto :msvc_ok
        )
    )
)
:msvc_ok

set "IN_FILE=%~f1"
set "BASE=%~dpn1"
set "RC_TMP=%BASE%.rc"
set "RES_OUT=%BASE%.res"

(
    echo 101 RCDATA "%IN_FILE:\=\\%"
) > "%RC_TMP%"

rc.exe /nologo /fo "%RES_OUT%" "%RC_TMP%"
del /q "%RC_TMP%" >nul 2>&1

echo Compiled: %RES_OUT%
pause