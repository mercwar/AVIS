@echo off
setlocal

set "BASE=C:\Mercwar-AI\dc2win\dc2win_bk"
set "AVIS_ROOT=%BASE%\AVIS"
set "PROJ=%AVIS_ROOT%\v1.1"
set "SRC_PHP_DEV=%BASE%\dc2php\php-dev\php-8.5.13-devel-vs17-x64"
set "SRC_PHP_BIN=%BASE%\dc2php\php"
set "DST_PHP_DIR=%AVIS_ROOT%\php"

if not exist "%SRC_PHP_DEV%\include" (
    echo [ERROR] Source PHP SDK include folder not found: %SRC_PHP_DEV%\include
    pause
    exit /b 1
)

if not exist "%PROJ%\php-dev\include" mkdir "%PROJ%\php-dev\include"
if not exist "%PROJ%\php-dev\lib" mkdir "%PROJ%\php-dev\lib"
if not exist "%DST_PHP_DIR%\ext" mkdir "%DST_PHP_DIR%\ext"
if not exist "%AVIS_ROOT%\ext" mkdir "%AVIS_ROOT%\ext"

echo [1/4] Copying PHP 8.5.13 Dev headers to %PROJ%\php-dev\include...
xcopy /e /i /y /q "%SRC_PHP_DEV%\include" "%PROJ%\php-dev\include\" >nul
if errorlevel 1 (
    echo [ERROR] Failed to copy PHP Dev headers.
    pause
    exit /b 1
)

echo [2/4] Copying PHP 8.5.13 Dev .lib files to %PROJ%\php-dev\lib...
copy /y "%SRC_PHP_DEV%\lib\*.lib" "%PROJ%\php-dev\lib\" >nul
if errorlevel 1 (
    echo [ERROR] Failed to copy .lib files from %SRC_PHP_DEV%\lib.
    pause
    exit /b 1
)

echo [3/4] Copying all PHP runtime DLLs and php.ini to %DST_PHP_DIR%...
copy /y "%SRC_PHP_BIN%\*.dll" "%DST_PHP_DIR%\" >nul
if errorlevel 1 (
    echo [ERROR] Failed to copy DLLs from %SRC_PHP_BIN%.
    pause
    exit /b 1
)
if exist "%SRC_PHP_BIN%\php.ini" copy /y "%SRC_PHP_BIN%\php.ini" "%DST_PHP_DIR%\" >nul

echo [4/4] Copying standard PHP extensions to %DST_PHP_DIR%\ext...
if exist "%SRC_PHP_BIN%\ext" (
    xcopy /e /i /y /q "%SRC_PHP_BIN%\ext" "%DST_PHP_DIR%\ext\" >nul
)

echo.
echo [DONE] PHP 8.5.13 SDK in %PROJ%\php-dev and runtime DLLs in %DST_PHP_DIR%!
pause
endlocal
