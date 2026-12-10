@echo off
setlocal EnableExtensions

if "%_AVIS_INSTALL_RUNNING%"=="1" goto :eof
set "_AVIS_INSTALL_RUNNING=1"

set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"

set "REG_EXE=%SystemRoot%\System32\reg.exe"
set "AVIS_EXE=%ROOT%\avis.exe"
set "HC_EXE=%ROOT%\avis_hc.exe"
set "UNINSTALL_BAT=%ROOT%\uninstall_avis.bat"
set "ICON_FILE=%ROOT%\favi-con.ico"
if not exist "%ICON_FILE%" set "ICON_FILE=%AVIS_EXE%,0"

if not exist "%AVIS_EXE%" (
    echo [ERROR] avis.exe not found in "%ROOT%"
    set "_AVIS_INSTALL_RUNNING="
    pause
    endlocal
    exit /b 1
)

net session >nul 2>&1
if %errorlevel%==0 (
    set "HIVE=HKLM"
    set "CLASSES_ROOT=HKLM\SOFTWARE\Classes"
    set "UNINSTALL_KEY=HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\AVIS"
    set "APPPATHS_KEY=HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\App Paths"
    set "PS_SCOPE=Machine"
    set "SCOPE_LABEL=All Users (Machine-Wide HKLM)"
) else (
    set "HIVE=HKCU"
    set "CLASSES_ROOT=HKCU\Software\Classes"
    set "UNINSTALL_KEY=HKCU\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\AVIS"
    set "APPPATHS_KEY=HKCU\SOFTWARE\Microsoft\Windows\CurrentVersion\App Paths"
    set "PS_SCOPE=User"
    set "SCOPE_LABEL=Current User (HKCU)"
)

echo ====================================================================
echo   AVIS Native Windows Runtime Installer [%SCOPE_LABEL%]
echo ====================================================================

echo [1/4] Registering .avis file association...
"%REG_EXE%" add "%CLASSES_ROOT%\.avis" /ve /d "AvisScriptFile" /f >nul
"%REG_EXE%" add "%CLASSES_ROOT%\.avis" /v "Content Type" /d "text/plain" /f >nul
"%REG_EXE%" add "%CLASSES_ROOT%\.avis" /v "PerceivedType" /d "text" /f >nul

"%REG_EXE%" add "%CLASSES_ROOT%\AvisScriptFile" /ve /d "AVIS Native Windows Script" /f >nul
"%REG_EXE%" add "%CLASSES_ROOT%\AvisScriptFile\DefaultIcon" /ve /d "%ICON_FILE%" /f >nul
"%REG_EXE%" add "%CLASSES_ROOT%\AvisScriptFile\shell" /ve /d "open" /f >nul
"%REG_EXE%" add "%CLASSES_ROOT%\AvisScriptFile\shell\open" /ve /d "Run AVIS Script" /f >nul
"%REG_EXE%" add "%CLASSES_ROOT%\AvisScriptFile\shell\open\command" /ve /d "\"%AVIS_EXE%\" \"%%1\"" /f >nul
"%REG_EXE%" add "%CLASSES_ROOT%\AvisScriptFile\shell\edit" /ve /d "Edit AVIS Script" /f >nul
"%REG_EXE%" add "%CLASSES_ROOT%\AvisScriptFile\shell\edit\command" /ve /d "notepad.exe \"%%1\"" /f >nul

echo [2/4] Registering avis.exe and avis_hc.exe globally (App Paths)...
"%REG_EXE%" add "%APPPATHS_KEY%\avis.exe" /ve /d "%AVIS_EXE%" /f >nul
"%REG_EXE%" add "%APPPATHS_KEY%\avis.exe" /v "Path" /d "%ROOT%" /f >nul

if exist "%HC_EXE%" (
    "%REG_EXE%" add "%APPPATHS_KEY%\avis_hc.exe" /ve /d "%HC_EXE%" /f >nul
    "%REG_EXE%" add "%APPPATHS_KEY%\avis_hc.exe" /v "Path" /d "%ROOT%" /f >nul
)

echo [3/4] Adding "%ROOT%" to %HIVE% PATH...
set "AVIS_TARGET_ROOT=%ROOT%"
set "AVIS_TARGET_SCOPE=%PS_SCOPE%"
powershell -NoProfile -ExecutionPolicy Bypass -Command "$scope = $env:AVIS_TARGET_SCOPE; $target = $env:AVIS_TARGET_ROOT; $p = [Environment]::GetEnvironmentVariable('Path', $scope); $parts = if ($p) { $p -split ';' | Where-Object { $_ -ne '' } } else { @() }; if ($parts -notcontains $target) { $newP = ($parts + $target) -join ';'; [Environment]::SetEnvironmentVariable('Path', $newP, $scope) }"
set "AVIS_TARGET_ROOT="
set "AVIS_TARGET_SCOPE="

echo [4/4] Registering AVIS in Windows Add or Remove Programs...
"%REG_EXE%" add "%UNINSTALL_KEY%" /v "DisplayName" /d "AVIS Native Windows Runtime & Header Compiler" /f >nul
"%REG_EXE%" add "%UNINSTALL_KEY%" /v "DisplayVersion" /d "1.0.0" /f >nul
"%REG_EXE%" add "%UNINSTALL_KEY%" /v "Publisher" /d "Mercwar AI (Joseph M. Catalano)" /f >nul
"%REG_EXE%" add "%UNINSTALL_KEY%" /v "DisplayIcon" /d "%ICON_FILE%" /f >nul
"%REG_EXE%" add "%UNINSTALL_KEY%" /v "InstallLocation" /d "%ROOT%" /f >nul
"%REG_EXE%" add "%UNINSTALL_KEY%" /v "UninstallString" /d "cmd.exe /c \"\"%UNINSTALL_BAT%\"\"" /f >nul
"%REG_EXE%" add "%UNINSTALL_KEY%" /v "QuietUninstallString" /d "cmd.exe /c \"\"%UNINSTALL_BAT%\" /quiet\"" /f >nul
"%REG_EXE%" add "%UNINSTALL_KEY%" /v "EstimatedSize" /t REG_DWORD /d 3072 /f >nul
"%REG_EXE%" add "%UNINSTALL_KEY%" /v "NoModify" /t REG_DWORD /d 1 /f >nul
"%REG_EXE%" add "%UNINSTALL_KEY%" /v "NoRepair" /t REG_DWORD /d 1 /f >nul

ie4uinit.exe -show >nul 2>&1

echo.
echo [DONE] AVIS installed cleanly!
echo   - Shows in: Settings ^> Apps ^> Installed apps ("AVIS Native Windows Runtime & Header Compiler")
echo   - Run anywhere without .exe: avis demo.avis   or   avis_hc windows.h
set "_AVIS_INSTALL_RUNNING="
endlocal
pause