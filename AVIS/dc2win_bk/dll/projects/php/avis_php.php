@echo off
setlocal EnableDelayedExpansion
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "AVIS_ROOT=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS"
set "AVIS_EXT=%AVIS_ROOT%\ext"
set "PHP_EXT=%AVIS_ROOT%\php-ext"
set "PHP_DLL=%AVIS_EXT%\avis_php.dll"

if not exist "%PHP_DLL%" (
    if exist "%ROOT%\redist\avis_php.dll" (
        mkdir "%AVIS_EXT%" 2>nul
        copy /y "%ROOT%\redist\avis_php.dll" "%PHP_DLL%" >nul
    ) else (
        echo [ERROR] avis_php.dll not found. Run build_php.bat first.
        pause
        exit /b 1
    )
)

mkdir "%PHP_EXT%" 2>nul

echo [1/3] Writing %PHP_EXT%\php.ini...
(
echo [PHP]
echo engine = On
echo short_open_tag = On
echo max_execution_time = 60
echo memory_limit = 512M
echo display_errors = On
echo error_reporting = E_ALL
echo extension_dir = "%PHP_EXT%"
echo auto_prepend_file = "%PHP_EXT%\avis_win32.php"
echo.
echo [FFI]
echo extension=ffi
echo ffi.enable=true
) > "%PHP_EXT%\php.ini"

echo [2/3] Writing %PHP_EXT%\avis_win32.php...
(
echo ^<?php
echo function avis_cdata^(^): string {
echo     $f = getenv^('AVIS_CDATA_FILE'^);
echo     return ^($f ^&^& is_file^($f^)^) ? ^(string^)file_get_contents^($f^) : '';
echo }
echo function avis_user32^(^) {
echo     static $u32 = null;
echo     if ^($u32 === null ^&^& class_exists^('FFI'^)^) {
echo         $u32 = FFI::cdef^("int MessageBoxA(void* hWnd, const char* lpText, const char* lpCaption, unsigned int uType);", "user32.dll"^);
echo     }
echo     return $u32;
echo }
echo function avis_kernel32^(^) {
echo     static $k32 = null;
echo     if ^($k32 === null ^&^& class_exists^('FFI'^)^) {
echo         $k32 = FFI::cdef^("unsigned int GetCurrentProcessId(void); void Sleep(unsigned int dwMilliseconds);", "kernel32.dll"^);
echo     }
echo     return $k32;
echo }
) > "%PHP_EXT%\avis_win32.php"

echo [3/3] Registering .php double-click association...
reg add "HKCU\Software\Classes\.php" /ve /d "AvisPhpScript" /f >nul
reg add "HKCU\Software\Classes\AvisPhpScript" /ve /d "AVIS PHP 8.5+ Script" /f >nul
reg add "HKCU\Software\Classes\AvisPhpScript\DefaultIcon" /ve /d "%AVIS_ROOT%\favi-con.ico,0" /f >nul
reg add "HKCU\Software\Classes\AvisPhpScript\shell\open" /ve /d "Run with AVIS PHP" /f >nul
reg add "HKCU\Software\Classes\AvisPhpScript\shell\open\command" /ve /d "rundll32.exe \"%PHP_DLL%\",AvisPhp_RunDoubleClickW \"%%1\"" /f >nul

ie4uinit.exe -show >nul 2>&1

echo.
echo [DONE] Installed: %PHP_DLL%
pause
endlocal
