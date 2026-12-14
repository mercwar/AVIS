@echo off
setlocal

:: Auto-elevate to Administrator
net session >nul 2>&1
if %errorlevel% neq 0 (
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
    exit /b
)

set "V12_ROOT=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.2"
set "V12_EXT=%V12_ROOT%\ext"
set "DLL_PATH=%V12_EXT%\avis.dll"
set "ICON_PATH=%V12_ROOT%\favi-con.ico"

if not exist "%DLL_PATH%" (
    echo [ERROR] avis.dll not found at: %DLL_PATH%
    pause
    exit /b 1
)

echo [1/3] Removing old 1.0.0 / v1.1 Uninstall and Apps entries...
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
    "      if ($dn -like '*AVIS Native Windows Runtime*' -or $dn -like '*AVIS*') { " ^
    "        Remove-Item $_.PsPath -Recurse -Force -ErrorAction SilentlyContinue; " ^
    "        Write-Host ('  Removed old entry: ' + $dn); " ^
    "      } " ^
    "    } " ^
    "  } " ^
    "}"

echo [2/3] Wiping old .avis associations and registering 'AVIS' -> %DLL_PATH%...
for %%H in (HKCU HKLM) do (
    reg delete "%%H\Software\Classes\.avis" /f >nul 2>&1
    reg delete "%%H\Software\Classes\Mercwar.AvisScript" /f >nul 2>&1
    reg delete "%%H\Software\Classes\AVIS" /f >nul 2>&1
    reg delete "%%H\Software\Classes\avis_auto_file" /f >nul 2>&1

    reg add "%%H\Software\Classes\.avis" /ve /d "AVIS" /f >nul 2>&1
    reg add "%%H\Software\Classes\AVIS" /ve /d "AVIS" /f >nul 2>&1
    reg add "%%H\Software\Classes\AVIS\shell\open\command" /ve /d "rundll32.exe \"%DLL_PATH%\",Avis_Entry \"%%1\"" /f >nul 2>&1
    reg add "%%H\Software\Classes\.avis\OpenWithProgids" /v "AVIS" /t REG_NONE /f >nul 2>&1
    if exist "%ICON_PATH%" (
        reg add "%%H\Software\Classes\AVIS\DefaultIcon" /ve /d "\"%ICON_PATH%\",0" /f >nul 2>&1
    )
)

echo [3/3] Updating System and User PATH to %V12_EXT%...
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
    "$v12 = '%V12_EXT%'; " ^
    "foreach ($scope in @('User','Machine')) { " ^
    "  $p = [Environment]::GetEnvironmentVariable('Path', $scope); " ^
    "  $clean = ($p -split ';') | Where-Object { $_ -ne '' -and $_ -notlike '*\AVIS\v1.1*' -and $_ -notlike '*\AVIS\v1.0*' -and $_ -ne $v12 }; " ^
    "  [Environment]::SetEnvironmentVariable('Path', (($clean + $v12) -join ';'), $scope); " ^
    "}"

echo.
reg query "HKCR\AVIS\shell\open\command" /ve
echo [DONE] Old 1.0.0 entry removed and 'AVIS' registered strictly to %DLL_PATH%.
pause
endlocal
