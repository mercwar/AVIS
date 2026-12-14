@echo off
setlocal EnableDelayedExpansion

:: Auto-elevate to Administrator
net session >nul 2>&1
if %errorlevel% neq 0 (
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs -WorkingDirectory '%~dp0'"
    exit /b
)

set "V12_ROOT=%~dp0"
if "%V12_ROOT:~-1%"=="\" set "V12_ROOT=%V12_ROOT:~0,-1%"
set "V12_EXT=%V12_ROOT%\ext"
set "DLL_PATH=%V12_EXT%\avis.dll"
set "SRC_ICON=%V12_ROOT%\favi-con.ico"
set "EXT_ICON=%V12_EXT%\favi-con.ico"
set "UNINST_BAT=%V12_EXT%\uninstall_avis.bat"

:: rundll32 automatically resolves Avis_Entry -> Avis_EntryW (LPWSTR)
set "DLL_ENTRY=Avis_Entry"

if not exist "%DLL_PATH%" (
    echo [ERROR] avis.dll not found at: %DLL_PATH%
    pause
    exit /b 1
)

echo [1/4] Cleaning old AVIS entries...
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
    "$roots = @( " ^
    "  'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall', " ^
    "  'HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall', " ^
    "  'HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall' " ^
    "); " ^
    "foreach ($r in $roots) { " ^
    "  if (Test-Path $r) { " ^
    "    Get-ChildItem $r | ForEach-Object { " ^
    "      $dn = (Get-ItemProperty $_.PsPath -ErrorAction SilentlyContinue).DisplayName; " ^
    "      if ($dn -like '*AVIS*') { " ^
    "        Remove-Item $_.PsPath -Recurse -Force -ErrorAction SilentlyContinue; " ^
    "      } " ^
    "    } " ^
    "  } " ^
    "}"

for %%H in (HKCU HKLM) do (
    reg delete "%%H\Software\Classes\.avis" /f >nul 2>&1
    reg delete "%%H\Software\Classes\AVIS" /f >nul 2>&1
    reg delete "%%H\Software\Classes\Mercwar.Avis" /f >nul 2>&1
    reg delete "%%H\Software\Classes\Mercwar.AvisScript" /f >nul 2>&1
    reg delete "%%H\Software\Classes\avis_auto_file" /f >nul 2>&1
    reg delete "%%H\Software\Classes\Applications\avis.exe" /f >nul 2>&1
    reg delete "%%H\Software\Classes\Applications\rundll32.exe" /f >nul 2>&1
)
reg delete "HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\FileExts\.avis" /f >nul 2>&1
if exist "%V12_EXT%\avis.cmd" del /f /q "%V12_EXT%\avis.cmd" >nul 2>&1
if exist "%SystemRoot%\System32\avis.cmd" del /f /q "%SystemRoot%\System32\avis.cmd" >nul 2>&1

echo [2/4] Copying icon and registering AVIS...
if exist "%SRC_ICON%" (
    copy /y "%SRC_ICON%" "%EXT_ICON%" >nul 2>&1
)

:: Register ProgID "Mercwar.Avis" so Windows 11 Open With shows "AVIS" with your icon
reg add "HKLM\SOFTWARE\Classes\Mercwar.Avis" /f /ve /t REG_SZ /d "AVIS" >nul 2>&1
reg add "HKLM\SOFTWARE\Classes\Mercwar.Avis" /f /v "FriendlyTypeName" /t REG_SZ /d "AVIS" >nul 2>&1
if exist "%EXT_ICON%" (
    reg add "HKLM\SOFTWARE\Classes\Mercwar.Avis\DefaultIcon" /f /ve /t REG_SZ /d "%EXT_ICON%,0" >nul 2>&1
    reg add "HKLM\SOFTWARE\Classes\Mercwar.Avis\shell\open" /f /v "Icon" /t REG_SZ /d "%EXT_ICON%,0" >nul 2>&1
)
reg add "HKLM\SOFTWARE\Classes\Mercwar.Avis\shell\open" /f /v "FriendlyAppName" /t REG_SZ /d "AVIS" >nul 2>&1
reg add "HKLM\SOFTWARE\Classes\Mercwar.Avis\shell\open\command" /f /ve /t REG_SZ /d "\"%SystemRoot%\System32\rundll32.exe\" \"%DLL_PATH%\",%DLL_ENTRY% \"%%1\"" >nul 2>&1

:: Register rundll32.exe under Applications as "AVIS" for .avis Open With
reg add "HKLM\SOFTWARE\Classes\Applications\rundll32.exe" /f /v "FriendlyAppName" /t REG_SZ /d "AVIS" >nul 2>&1
if exist "%EXT_ICON%" (
    reg add "HKLM\SOFTWARE\Classes\Applications\rundll32.exe\DefaultIcon" /f /ve /t REG_SZ /d "%EXT_ICON%,0" >nul 2>&1
    reg add "HKLM\SOFTWARE\Classes\Applications\rundll32.exe\shell\open" /f /v "Icon" /t REG_SZ /d "%EXT_ICON%,0" >nul 2>&1
)
reg add "HKLM\SOFTWARE\Classes\Applications\rundll32.exe\shell\open" /f /v "FriendlyAppName" /t REG_SZ /d "AVIS" >nul 2>&1
reg add "HKLM\SOFTWARE\Classes\Applications\rundll32.exe\shell\open\command" /f /ve /t REG_SZ /d "\"%SystemRoot%\System32\rundll32.exe\" \"%DLL_PATH%\",%DLL_ENTRY% \"%%1\"" >nul 2>&1
reg add "HKLM\SOFTWARE\Classes\Applications\rundll32.exe\SupportedTypes" /f /v ".avis" /t REG_SZ /d "" >nul 2>&1

:: Add ext folder to Machine PATH
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
    "$ext = '%V12_EXT%'; " ^
    "$m = [System.Environment]::GetEnvironmentVariable('PATH', 'Machine'); " ^
    "$parts = $m -split ';' | Where-Object { $_ -ne '' }; " ^
    "if ($parts -notcontains $ext) { " ^
    "  [System.Environment]::SetEnvironmentVariable('PATH', (($parts + $ext) -join ';'), 'Machine'); " ^
    "}" >nul 2>&1

echo [3/4] Generating uninstaller script...
(
    echo @echo off
    echo setlocal
    echo net session ^>nul 2^>^&1
    echo if %%errorlevel%% neq 0 ^(
    echo     powershell -NoProfile -Command "Start-Process -FilePath '%%~f0' -Verb RunAs"
    echo     exit /b
    echo ^)
    echo echo Uninstalling AVIS...
    echo reg delete "HKLM\SOFTWARE\Classes\Mercwar.Avis" /f ^>nul 2^>^&1
    echo reg delete "HKLM\SOFTWARE\Classes\Applications\rundll32.exe" /f ^>nul 2^>^&1
    echo reg delete "HKLM\Software\Microsoft\Windows\CurrentVersion\Uninstall\AVIS" /f ^>nul 2^>^&1
    echo powershell -NoProfile -ExecutionPolicy Bypass -Command "$ext = '%V12_EXT%'; $m = [System.Environment]::GetEnvironmentVariable('PATH', 'Machine'); $new = ($m -split ';' ^| Where-Object { $_ -ne '' -and $_ -ne $ext }) -join ';'; [System.Environment]::SetEnvironmentVariable('PATH', $new, 'Machine')" ^>nul 2^>^&1
    echo echo AVIS unregistered successfully.
    echo pause
) > "%UNINST_BAT%"

echo [4/4] Registering AVIS in Windows Installed Apps...
set "UNINST_KEY=HKLM\Software\Microsoft\Windows\CurrentVersion\Uninstall\AVIS"
reg add "%UNINST_KEY%" /f /v "DisplayName" /t REG_SZ /d "AVIS" >nul 2>&1
reg add "%UNINST_KEY%" /f /v "Publisher" /t REG_SZ /d "Mercwar Systems" >nul 2>&1
reg add "%UNINST_KEY%" /f /v "DisplayVersion" /t REG_SZ /d "1.2" >nul 2>&1
reg add "%UNINST_KEY%" /f /v "InstallLocation" /t REG_SZ /d "%V12_ROOT%" >nul 2>&1
reg add "%UNINST_KEY%" /f /v "UninstallString" /t REG_SZ /d "\"%UNINST_BAT%\"" >nul 2>&1
reg add "%UNINST_KEY%" /f /v "NoModify" /t REG_DWORD /d 1 >nul 2>&1
reg add "%UNINST_KEY%" /f /v "NoRepair" /t REG_DWORD /d 1 >nul 2>&1
if exist "%EXT_ICON%" (
    reg add "%UNINST_KEY%" /f /v "DisplayIcon" /t REG_SZ /d "%EXT_ICON%" >nul 2>&1
)

:: Clear Windows 11 OpenWith cache and refresh Explorer icons
reg delete "HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\FileExts\.avis\OpenWithList" /f >nul 2>&1
reg delete "HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\FileExts\.avis\OpenWithProgids" /f >nul 2>&1
reg add "HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\FileExts\.avis\OpenWithProgids" /f /v "Mercwar.Avis" /t REG_NONE /d "" >nul 2>&1
ie4uinit.exe -show >nul 2>&1

echo.
echo [SUCCESS] AVIS installation complete.
pause
exit /b 0
