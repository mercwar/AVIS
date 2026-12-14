@echo off
setlocal EnableDelayedExpansion

set "ROOT=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.2"
if exist "%~dp0ext\" set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"

set "EXT=%ROOT%\ext"
set "BOX_DIR=%ROOT%\dll\projects\box"
set "SCRIPT=%ROOT%\build_exports_csv.php"

echo [1/3] Checking avis_box.dll...
if exist "%EXT%\avis_box.dll" goto :RUN_PHP

echo [2/3] avis_box.dll missing - locating MSVC x64 compiler...
where cl >nul 2>&1
if not errorlevel 1 goto :COMPILE_BOX

for %%V in (2022 2019 2017) do (
    for %%E in (Community Professional Enterprise BuildTools) do (
        if exist "C:\Program Files\Microsoft Visual Studio\%%V\%%E\VC\Auxiliary\Build\vcvars64.bat" (
            set "VCVARS=C:\Program Files\Microsoft Visual Studio\%%V\%%E\VC\Auxiliary\Build\vcvars64.bat"
        )
    )
)

if not defined VCVARS (
    echo [ERROR] Could not find vcvars64.bat!
    pause
    exit /b 1
)

echo       Calling "!VCVARS!"...
call "!VCVARS!" >nul 2>&1

:COMPILE_BOX
echo       Compiling avis_box.dll...
if not exist "%EXT%\obj_box" mkdir "%EXT%\obj_box"
cl /nologo /LD /MD /O2 /W3 /DAVIS_BOX_EXPORTS /I"%ROOT%\dll\projects\root" "%BOX_DIR%\*.c" /Fo"%EXT%\obj_box\\" /Fe"%EXT%\avis_box.dll" user32.lib gdi32.lib comctl32.lib
if errorlevel 1 (
    echo [ERROR] cl.exe failed to compile avis_box.dll
    pause
    exit /b 1
)

:RUN_PHP
echo [3/3] Running "%SCRIPT%"...
if not exist "%SCRIPT%" (
    echo [ERROR] Missing PHP script: "%SCRIPT%"
    pause
    exit /b 1
)

pushd "%EXT%"
if exist "%EXT%\php.exe" (
    "%EXT%\php.exe" -d extension=php_ffi.dll "%SCRIPT%"
    set "RC=!ERRORLEVEL!"
) else (
    where php.exe >nul 2>&1
    if not errorlevel 1 (
        php.exe -d extension=php_ffi.dll "%SCRIPT%"
        set "RC=!ERRORLEVEL!"
    ) else (
        echo [INFO] No php.exe found, invoking avis.dll via rundll32.exe...
        rundll32.exe "%EXT%\avis.dll",Run "%SCRIPT%"
        set "RC=!ERRORLEVEL!"
    )
)
popd

if not "!RC!"=="0" (
    echo [ERROR] Script exited with code !RC!
    pause
)