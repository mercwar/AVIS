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

set "AVIS_ROOT_INC=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\dll\projects\root"
set "AVIS_TRACK_INC=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\dll\projects\tracker"
set "AVIS_FIO_INC=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\dll\projects\avis_fio"
set "AVIS_JSON_INC=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\dll\projects\json"
set "AVIS_CON_INC=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\dll\projects\console"

if not exist "%AVIS_ROOT_INC%\avis_root.h" set "AVIS_ROOT_INC=%ROOT%\..\root"
if not exist "%AVIS_TRACK_INC%\avis_tracker.h" set "AVIS_TRACK_INC=%ROOT%\..\avis_tracker"
if not exist "%AVIS_FIO_INC%\avis_fio.h" set "AVIS_FIO_INC=%ROOT%\..\fio"
if not exist "%AVIS_JSON_INC%\avis_json.h" set "AVIS_JSON_INC=%ROOT%\..\json"
if not exist "%AVIS_CON_INC%\avis_console.h" set "AVIS_CON_INC=%ROOT%\..\console"

rem Auto-discover php.h anywhere under %ROOT% or dc2win_bk
set "PHP_INC="
for /f "delims=" %%F in ('dir /s /b "%ROOT%\php.h" 2^>nul') do (
    set "MAIN_DIR=%%~dpF"
    if "!MAIN_DIR:~-1!"=="\" set "MAIN_DIR=!MAIN_DIR:~0,-1!"
    for %%P in ("!MAIN_DIR!\..") do set "PHP_INC=%%~fP"
)
if not defined PHP_INC (
    for /f "delims=" %%F in ('dir /s /b "C:\Mercwar-AI\dc2win\dc2win_bk\php.h" 2^>nul') do (
        set "MAIN_DIR=%%~dpF"
        if "!MAIN_DIR:~-1!"=="\" set "MAIN_DIR=!MAIN_DIR:~0,-1!"
        for %%P in ("!MAIN_DIR!\..") do set "PHP_INC=%%~fP"
    )
)

if not defined PHP_INC (
    echo [ERROR] php.h not found anywhere under %ROOT% or C:\Mercwar-AI\dc2win\dc2win_bk\
    echo [HINT] Extract your PHP 8.5 Development Pack ^(php-devel-pack-8.5.x-nts-Win32-vs17-x64.zip^) into %ROOT%\php-dev\
    pause
    exit /b 1
)

rem Auto-discover php8.lib or php8ts.lib
set "PHP_LIB="
for /f "delims=" %%L in ('dir /s /b "%ROOT%\php8*.lib" 2^>nul') do set "PHP_LIB=%%L"
if not defined PHP_LIB (
    for /f "delims=" %%L in ('dir /s /b "C:\Mercwar-AI\dc2win\dc2win_bk\php8*.lib" 2^>nul') do set "PHP_LIB=%%L"
)

if not defined PHP_LIB (
    echo [ERROR] php8.lib / php8ts.lib not found. Copy php8.lib from your PHP 8.5 devel pack into %ROOT%\php-dev\lib\
    pause
    exit /b 1
)

echo [INFO] Using PHP_INC = !PHP_INC!
echo [INFO] Using PHP_LIB = !PHP_LIB!

mkdir "%REDIST%" "%AVIS_EXT%" 2>nul

echo [1/3] Compiling avis_php.rc...
rc.exe /nologo /fo "%ROOT%\avis_php.res" "%ROOT%\avis_php.rc"
if errorlevel 1 exit /b 1

echo [2/3] Compiling avis_php.dll (main + stream + sapi)...
cl.exe /nologo /O2 /W3 /LD /DZTS=1 ^
    /I"%ROOT%" ^
    /I"%AVIS_ROOT_INC%" ^
    /I"%AVIS_TRACK_INC%" ^
    /I"%AVIS_FIO_INC%" ^
    /I"%AVIS_JSON_INC%" ^
    /I"%AVIS_CON_INC%" ^
    /external:W0 ^
    /external:I"!PHP_INC!" ^
    /external:I"!PHP_INC!\main" ^
    /external:I"!PHP_INC!\Zend" ^
    /external:I"!PHP_INC!\TSRM" ^
    /external:I"!PHP_INC!\sapi" ^
    "%ROOT%\avis_php_main.c" ^
    "%ROOT%\avis_php_stream.c" ^
    "%ROOT%\avis_php_sapi.c" ^
    "%ROOT%\avis_php.res" ^
    "%ROOT%\avis_php.def" ^
    "!PHP_LIB!" ^
    kernel32.lib ^
    /Fe:"%REDIST%\avis_php.dll" /Fo:"%ROOT%\\"


if errorlevel 1 (
    echo [ERROR] Failed to compile avis_php.dll
    pause
    exit /b 1
)

del /q "%ROOT%\*.obj" "%ROOT%\*.res" "%REDIST%\avis_php.exp" "%REDIST%\avis_php.lib" >nul 2>&1

echo [3/3] Deploying avis_php.dll to %AVIS_EXT%\...
copy /y "%REDIST%\avis_php.dll" "%AVIS_EXT%\" >nul

echo.
echo [DONE] Ready: %AVIS_EXT%\avis_php.dll
pause
endlocal
