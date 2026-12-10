@echo off
setlocal
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"

set "PHP_DLL=%ROOT%\avis_php.dll"

if not exist "%PHP_DLL%" (
    echo [ERROR] avis_php.dll not found at: %PHP_DLL%
    pause
    exit /b 1
)

set "OPEN_CMD=rundll32.exe \"%PHP_DLL%\",AvisPhp_RunDoubleClickW \"%%1\""

reg.exe add "HKCU\Software\Classes\.php" /ve /d "Mercwar.AvisPhpScript" /f >nul
reg.exe add "HKCU\Software\Classes\Mercwar.AvisPhpScript" /ve /d "AVIS PHP 1.0" /f >nul
reg.exe add "HKCU\Software\Classes\Mercwar.AvisPhpScript" /v "FriendlyTypeName" /d "AVIS PHP 1.0" /f >nul
reg.exe add "HKCU\Software\Classes\Mercwar.AvisPhpScript\Application" /v "ApplicationName" /d "AVIS PHP 1.0" /f >nul
reg.exe add "HKCU\Software\Classes\Mercwar.AvisPhpScript\DefaultIcon" /ve /d "%PHP_DLL%,0" /f >nul
reg.exe add "HKCU\Software\Classes\Mercwar.AvisPhpScript\shell\open" /ve /d "Run with AVIS PHP 1.0" /f >nul
reg.exe add "HKCU\Software\Classes\Mercwar.AvisPhpScript\shell\open\command" /ve /d "%OPEN_CMD%" /f >nul

reg.exe add "HKCU\Software\Classes\Applications\rundll32.exe" /v "FriendlyAppName" /d "AVIS PHP 1.0" /f >nul
reg.exe add "HKCU\Software\Classes\Applications\rundll32.exe\DefaultIcon" /ve /d "%PHP_DLL%,0" /f >nul

rundll32.exe shell32.dll,SHChangeNotify 134217728, 0, 0, 0
echo [DONE] Registered: %OPEN_CMD%
pause
endlocal
