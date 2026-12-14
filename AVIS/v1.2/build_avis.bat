@echo off
setlocal EnableDelayedExpansion

set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "EXT_DIR=%ROOT%\ext"
set "PHP_INC=%ROOT%\php-dev\include"
set "PHP_LIB=%ROOT%\php-dev\lib\php8ts.lib"
set "PHP_EMBED_LIB=%ROOT%\php-dev\lib\php8embed.lib"

taskkill /f /im rundll32.exe >nul 2>&1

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
    echo [ERROR] MSVC cl.exe not found.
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

del /q "%EXT_DIR%\avis.dll.old" >nul 2>&1
if exist "%EXT_DIR%\avis.dll" (
    del /q "%EXT_DIR%\avis.dll" >nul 2>&1
    if exist "%EXT_DIR%\avis.dll" move /y "%EXT_DIR%\avis.dll" "%EXT_DIR%\avis.dll.old" >nul
)

set "LINK_DEF="
if exist "%ROOT%\avis.def" set "LINK_DEF=/DEF:%ROOT%\avis.def"

set "PHP_WIN32_INC="
if exist "%PHP_INC%\win32\zend_config.h" set "PHP_WIN32_INC=/I%PHP_INC%\win32"

echo [1/3] Compiling 6 C sources into %EXT_DIR%\avis.dll...
cl.exe /nologo /O2 /W3 /UTF-8 /LD ^
  /wd4244 /wd4267 /wd4013 ^
  /D PHP_WIN32 /D ZEND_WIN32 /D ZTS /D _WIN64 ^
  /I"%ROOT%" ^
  /I"%PHP_INC%" ^
  %PHP_WIN32_INC% ^
  /I"%PHP_INC%\main" ^
  /I"%PHP_INC%\Zend" ^
  /I"%PHP_INC%\TSRM" ^
  "%ROOT%\avis_state.c" ^
  "%ROOT%\avis_cache.c" ^
  "%ROOT%\avis_php_ext.c" ^
  "%ROOT%\avis_cli.c" ^
  "%ROOT%\avis_main.c" ^
  "%ROOT%\avis_box_bridge.c" ^
  "%PHP_EMBED_LIB%" "%PHP_LIB%" kernel32.lib user32.lib shell32.lib ole32.lib ^
  /Fe:"%EXT_DIR%\avis.dll" /Fo:"%ROOT%\\" ^
  /link %LINK_DEF%

if errorlevel 1 (
    echo [ERROR] Failed to compile avis.dll
    pause
    exit /b 1
)

del /q "%ROOT%\avis_state.obj" "%ROOT%\avis_cache.obj" "%ROOT%\avis_php_ext.obj" "%ROOT%\avis_cli.obj" "%ROOT%\avis_main.obj" "%ROOT%\avis_box_bridge.obj" "%EXT_DIR%\avis.exp" "%EXT_DIR%\avis.lib" >nul 2>&1

echo [2/3] Registering .avis to %EXT_DIR%\avis.dll...
reg add "HKCU\Software\Classes\.avis" /ve /d "Mercwar.AvisScript" /f >nul
reg add "HKCU\Software\Classes\Mercwar.AvisScript" /ve /d "AVIS PHP Script" /f >nul
reg add "HKCU\Software\Classes\Mercwar.AvisScript\shell\open\command" /ve /d "rundll32.exe %EXT_DIR%\avis.dll,Avis_Entry \"%%1\"" /f >nul
if exist "%ROOT%\favi-con.ico" (
    reg add "HKCU\Software\Classes\Mercwar.AvisScript\DefaultIcon" /ve /d "%ROOT%\favi-con.ico,0" /f >nul
)

echo [3/3] Launching test_boot.avis via %EXT_DIR%\avis.dll...
if exist "%ROOT%\test_boot.avis" (
    rundll32.exe "%EXT_DIR%\avis.dll",Avis_Entry "%ROOT%\test_boot.avis"
)

echo.
echo [DONE] Built and launched strictly inside %EXT_DIR%
pause
endlocal
