@echo off
setlocal EnableDelayedExpansion

set "ROOT=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.1"
set "V11_EXT=%ROOT%\ext"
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

for %%F in (avis_state.c avis_cache.c avis_php_ext.c avis_cli.c avis_main.c) do (
    if not exist "%ROOT%\%%F" (
        echo [ERROR] Missing source file: %ROOT%\%%F
        pause
        exit /b 1
    )
)

mkdir "%V11_EXT%" "%V11_EXT%\cache" 2>nul

del /q "%V11_EXT%\avis.dll.old" >nul 2>&1
if exist "%V11_EXT%\avis.dll" (
    del /q "%V11_EXT%\avis.dll" >nul 2>&1
    if exist "%V11_EXT%\avis.dll" move /y "%V11_EXT%\avis.dll" "%V11_EXT%\avis.dll.old" >nul
)

set "LINK_DEF="
if exist "%ROOT%\avis.def" set "LINK_DEF=/DEF:%ROOT%\avis.def"

set "PHP_WIN32_INC="
if exist "%PHP_INC%\win32\zend_config.h" set "PHP_WIN32_INC=/I%PHP_INC%\win32"

echo [1/3] Compiling 5 C sources into %V11_EXT%\avis.dll...
cl.exe /nologo /O2 /W3 /LD ^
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
  "%PHP_EMBED_LIB%" "%PHP_LIB%" kernel32.lib user32.lib shell32.lib ole32.lib ^
  /Fe:"%V11_EXT%\avis.dll" /Fo:"%ROOT%\\" ^
  /link %LINK_DEF%

if errorlevel 1 (
    echo [ERROR] Failed to compile avis.dll
    pause
    exit /b 1
)

del /q "%ROOT%\avis_state.obj" "%ROOT%\avis_cache.obj" "%ROOT%\avis_php_ext.obj" "%ROOT%\avis_cli.obj" "%ROOT%\avis_main.obj" "%V11_EXT%\avis.exp" "%V11_EXT%\avis.lib" >nul 2>&1

echo [2/3] Registering .avis to %V11_EXT%\avis.dll...
reg add "HKCU\Software\Classes\.avis" /ve /d "Mercwar.AvisScript" /f >nul
reg add "HKCU\Software\Classes\Mercwar.AvisScript" /ve /d "AVIS PHP Script" /f >nul
reg add "HKCU\Software\Classes\Mercwar.AvisScript\shell\open\command" /ve /d "rundll32.exe %V11_EXT%\avis.dll,Avis_Entry \"%%1\"" /f >nul
if exist "%ROOT%\favi-con.ico" (
    reg add "HKCU\Software\Classes\Mercwar.AvisScript\DefaultIcon" /ve /d "%ROOT%\favi-con.ico,0" /f >nul
)

echo [3/3] Launching test_boot.avis via %V11_EXT%\avis.dll...
if exist "%ROOT%\test_boot.avis" (
    rundll32.exe "%V11_EXT%\avis.dll",Avis_Entry "%ROOT%\test_boot.avis"
)

echo.
echo [DONE] Built and launched strictly inside %V11_EXT%
pause
endlocal