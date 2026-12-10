@echo off
setlocal EnableDelayedExpansion
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"

set "AVIS_EXE=%ROOT%\avis.exe"
set "ICON_FILE=%ROOT%\favi-con.ico"
if not exist "%ICON_FILE%" set "ICON_FILE=%AVIS_EXE%,0"

if not exist "%AVIS_EXE%" (
    echo [ERROR] avis.exe not found in %ROOT%
    echo Run build_avis.bat first.
    pause
    exit /b 1
)

echo [1/3] Registering .avis file association (AvisScriptFile)...
reg add "HKCU\Software\Classes\.avis" /ve /d "AvisScriptFile" /f >nul
reg add "HKCU\Software\Classes\.avis" /v "Content Type" /d "text/plain" /f >nul
reg add "HKCU\Software\Classes\.avis" /v "PerceivedType" /d "text" /f >nul

reg add "HKCU\Software\Classes\AvisScriptFile" /ve /d "AVIS Native Windows Script" /f >nul
reg add "HKCU\Software\Classes\AvisScriptFile\DefaultIcon" /ve /d "\"%ICON_FILE%\"" /f >nul
reg add "HKCU\Software\Classes\AvisScriptFile\shell" /ve /d "open" /f >nul
reg add "HKCU\Software\Classes\AvisScriptFile\shell\open" /ve /d "Run AVIS Script" /f >nul
reg add "HKCU\Software\Classes\AvisScriptFile\shell\open\command" /ve /d "\"%AVIS_EXE%\" \"%%1\"" /f >nul
reg add "HKCU\Software\Classes\AvisScriptFile\shell\edit" /ve /d "Edit AVIS Script" /f >nul
reg add "HKCU\Software\Classes\AvisScriptFile\shell\edit\command" /ve /d "notepad.exe \"%%1\"" /f >nul

:: Also register system-wide assoc/ftype if running as Administrator
net session >nul 2>&1
if %errorlevel%==0 (
    assoc .avis=AvisScriptFile >nul 2>&1
    ftype AvisScriptFile="%AVIS_EXE%" "%%1" >nul 2>&1
)

echo [2/3] Adding %ROOT% to User PATH...
for /f "tokens=2*" %%A in ('reg query "HKCU\Environment" /v PATH 2^>nul ^| find /i "PATH"') do set "USER_PATH=%%B"
echo ";!USER_PATH!;" | find /i ";%ROOT%;" >nul
if errorlevel 1 (
    if defined USER_PATH (
        setx PATH "!USER_PATH!;%ROOT%" >nul
    ) else (
        setx PATH "%ROOT%" >nul
    )
    echo       Added %ROOT% to User PATH.
) else (
    echo       %ROOT% is already in User PATH.
)

echo [3/3] Refreshing Windows Explorer icon cache...
ie4uinit.exe -show >nul 2>&1

echo.
echo [DONE] AVIS installed successfully!
echo   - Double-clicking any .avis file now runs: "%AVIS_EXE%"
echo   - Command line available anywhere: avis ^<script.avis^> / avis_hc ^<header.h^>
pause
endlocal
