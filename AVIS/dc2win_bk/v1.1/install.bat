@echo off
setlocal EnableDelayedExpansion

set "PROJ_DIR=%~dp0"
if "%PROJ_DIR:~-1%"=="\" set "PROJ_DIR=%PROJ_DIR:~0,-1%"
for %%I in ("%PROJ_DIR%\..") do set "AVIS_ROOT=%%~fI"

set "DLL_PATH=%AVIS_ROOT%\ext\avis.dll"
set "ICON_PATH=%PROJ_DIR%\favi-con.ico"
set "TEST_AVIS=%PROJ_DIR%\test_boot.avis"
set "BOOT_LOG=%AVIS_ROOT%\ext\dll_boot.log"

if not exist "%DLL_PATH%" (
    echo [ERROR] avis.dll not found at: %DLL_PATH%
    echo         Run build_avis.bat first.
    pause
    exit /b 1
)

echo [1/3] Registering .avis file association under HKCU...
reg add "HKCU\Software\Classes\.avis" /ve /d "Mercwar.AvisScript" /f >nul
if errorlevel 1 (
    echo [ERROR] Failed to write .avis registry key.
    pause
    exit /b 1
)

reg add "HKCU\Software\Classes\Mercwar.AvisScript" /ve /d "AVIS PHP Script" /f >nul
reg add "HKCU\Software\Classes\Mercwar.AvisScript\shell\open\command" /ve /d "rundll32.exe \"%DLL_PATH%\",Avis_Entry \"%%1\"" /f >nul

echo [2/3] Configuring icon and refreshing Explorer cache...
if exist "%ICON_PATH%" (
    reg add "HKCU\Software\Classes\Mercwar.AvisScript\DefaultIcon" /ve /d "\"%ICON_PATH%\",0" /f >nul
)
ie4uinit.exe -show >nul 2>&1

echo [3/3] Launching test_boot.avis via avis.dll...
if exist "%TEST_AVIS%" (
    rundll32.exe "%DLL_PATH%",Avis_Entry "%TEST_AVIS%"
) else (
    echo [WARN] test_boot.avis not found at: %TEST_AVIS%
    rundll32.exe "%DLL_PATH%",Avis_Entry
)

if exist "%PROJ_DIR%\boot_ok.txt" (
    echo.
    echo [RESULT] Output from PHP runtime:
    type "%PROJ_DIR%\boot_ok.txt"
    echo.
)

if exist "%BOOT_LOG%" (
    echo.
    echo [LOG] %BOOT_LOG%:
    type "%BOOT_LOG%"
    echo.
)

echo.
echo [DONE] avis.dll registered and tested. Double-clicking any .avis file in Explorer will now run it via avis.dll.
pause
endlocal