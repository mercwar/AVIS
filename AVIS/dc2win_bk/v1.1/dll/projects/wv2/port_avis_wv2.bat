@echo off
setlocal EnableDelayedExpansion

set "BASE=C:\Mercwar-AI\dc2win\dc2win_bk"
set "SRC_DC2=%BASE%\Dark-Com-2"
set "WV2_PKG=%SRC_DC2%\packages\Microsoft.Web.WebView2\build\native"
set "PROJ=%BASE%\AVIS\dll\projects\wv2"
set "AVIS_EXT=%BASE%\AVIS\ext"

if not exist "%WV2_PKG%\include\WebView2.h" (
    echo [ERROR] WebView2 SDK not found at %WV2_PKG%
    pause
    exit /b 1
)

mkdir "%PROJ%\wv2-sdk\include" "%PROJ%\wv2-sdk\lib" "%PROJ%\include" "%PROJ%\redist" "%AVIS_EXT%" 2>nul

echo [1/4] Copying WebView2 SDK headers and x64 import libs...
copy /y "%WV2_PKG%\include\WebView2.h" "%PROJ%\wv2-sdk\include\" >nul
copy /y "%WV2_PKG%\include\WebView2EnvironmentOptions.h" "%PROJ%\wv2-sdk\include\" >nul

set "X64_DIR=%WV2_PKG%\x64"
if not exist "%X64_DIR%\WebView2Loader.dll.lib" set "X64_DIR=%WV2_PKG%\win-x64"
copy /y "%X64_DIR%\WebView2Loader.dll.lib" "%PROJ%\wv2-sdk\lib\" >nul
if exist "%X64_DIR%\WebView2LoaderStatic.lib" copy /y "%X64_DIR%\WebView2LoaderStatic.lib" "%PROJ%\wv2-sdk\lib\" >nul

echo [2/4] Copying Dark-Com-2 headless source and include files...
if exist "%SRC_DC2%\headless.c" copy /y "%SRC_DC2%\headless.c" "%PROJ%\headless.c" >nul
if exist "%SRC_DC2%\include" xcopy /e /i /y "%SRC_DC2%\include" "%PROJ%\include" >nul
if exist "%SRC_DC2%\favi-con.ico" copy /y "%SRC_DC2%\favi-con.ico" "%PROJ%\" >nul

echo [3/4] Deploying WebView2Loader.dll to redist\ and AVIS\ext\...
copy /y "%X64_DIR%\WebView2Loader.dll" "%PROJ%\redist\" >nul
copy /y "%X64_DIR%\WebView2Loader.dll" "%AVIS_EXT%\" >nul

echo.
echo [DONE] Ported WebView2 SDK and Dark-Com-2 headless files to:
echo        Project : %PROJ%\
echo        SDK Inc : %PROJ%\wv2-sdk\include\
echo        SDK Lib : %PROJ%\wv2-sdk\lib\WebView2Loader.dll.lib
echo        Runtime : %AVIS_EXT%\WebView2Loader.dll
pause
endlocal
