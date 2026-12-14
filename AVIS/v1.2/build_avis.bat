@echo off
setlocal EnableDelayedExpansion

set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "EXT_DIR=%ROOT%\ext"
set "PHP_INC=%ROOT%\php-dev\include"
set "PHP_LIB=%ROOT%\php-dev\lib\php8ts.lib"
set "PHP_EMBED_LIB=%ROOT%\php-dev\lib\php8embed.lib"

taskkill /f /im rundll32.exe >nul 2>&1

:: Force x64 MSVC toolchain even if an x86 environment was inherited
if /i not "%VSCMD_ARG_TGT_ARCH%"=="x64" (
    set "VCVARS="
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    if exist "!VSWHERE!" (
        for /f "usebackq tokens=*" %%I in (`"!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
            if exist "%%I\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%%I\VC\Auxiliary\Build\vcvars64.bat"
        )
    )
    if not defined VCVARS (
        for %%D in (
            "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
            "%ProgramFiles%\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat"
            "%ProgramFiles%\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat"
            "%ProgramFiles%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
        ) do (
            if exist %%D set "VCVARS=%%~D"
        )
    )
    if defined VCVARS (
        call "!VCVARS!" >nul 2>&1
    )
)

where cl.exe >nul 2>&1
if errorlevel 1 (
    echo [ERROR] x64 MSVC cl.exe not found.
    pause
    exit /b 1
)

if not exist "%PHP_LIB%" (
    echo [ERROR] php8ts.lib not found at: %PHP_LIB%
    pause
    exit /b 1
)

for %%F in (avis_state.c avis_cache.c avis_php_ext.c avis_cli.c avis_main.c avis_box_bridge.c) do (
    if not exist "%ROOT%\%%F" (
        echo [ERROR] Missing source file: %ROOT%\%%F
        pause
        exit /b 1
    )
)

mkdir "%EXT_DIR%" "%EXT_DIR%\cache" 2>nul
del /f /q "%EXT_DIR%\avis.dll" "%EXT_DIR%\avis.dll.old" >nul 2>&1

set "LINK_DEF="
if exist "%ROOT%\avis.def" set "LINK_DEF=/DEF:%ROOT%\avis.def"

set "PHP_WIN32_INC="
if exist "%PHP_INC%\win32\zend_config.h" set "PHP_WIN32_INC=/I%PHP_INC%\win32"

echo [1/2] Compiling 64-bit (x64) %EXT_DIR%\avis.dll with /MD CRT...
cl.exe /nologo /MD /O2 /W3 /UTF-8 /LD ^
  /wd4244 /wd4267 /wd4013 ^
  /D PHP_WIN32 /D ZEND_WIN32 /D ZTS /D ZEND_DEBUG=0 /D _WIN64 ^
  /I"%ROOT%" ^
  /I"%PHP_INC%" ^
  %PHP_WIN32_INC% ^
  /I"%PHP_INC%\main" ^
  /I"%PHP_INC%\Zend" ^
  /I"%PHP_INC%\TSRM" ^
  /I"%PHP_INC%\sapi\embed" ^
  "%ROOT%\avis_state.c" ^
  "%ROOT%\avis_cache.c" ^
  "%ROOT%\avis_php_ext.c" ^
  "%ROOT%\avis_cli.c" ^
  "%ROOT%\avis_main.c" ^
  "%ROOT%\avis_box_bridge.c" ^
  "%PHP_EMBED_LIB%" "%PHP_LIB%" kernel32.lib user32.lib shell32.lib ole32.lib ^
  /Fe:"%EXT_DIR%\avis.dll" /Fo:"%ROOT%\\" ^
  /link /MACHINE:X64 %LINK_DEF%

if errorlevel 1 (
    echo [ERROR] Failed to compile x64 avis.dll
    pause
    exit /b 1
)

del /q "%ROOT%\avis_state.obj" "%ROOT%\avis_cache.obj" "%ROOT%\avis_php_ext.obj" "%ROOT%\avis_cli.obj" "%ROOT%\avis_main.obj" "%ROOT%\avis_box_bridge.obj" "%EXT_DIR%\avis.exp" "%EXT_DIR%\avis.lib" >nul 2>&1

echo [2/2] Verifying 64-bit PE header of %EXT_DIR%\avis.dll...
dumpbin /headers "%EXT_DIR%\avis.dll" | findstr /i "machine"

echo.
echo [DONE] Built valid x64 %EXT_DIR%\avis.dll
pause
endlocal