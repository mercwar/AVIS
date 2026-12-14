@echo off
setlocal
net session >nul 2>&1
if %errorlevel% neq 0 (
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
    exit /b
)
echo Uninstalling AVIS...
reg delete "HKLM\SOFTWARE\Classes\Mercwar.Avis" /f >nul 2>&1
reg delete "HKLM\SOFTWARE\Classes\Applications\rundll32.exe" /f >nul 2>&1
reg delete "HKLM\Software\Microsoft\Windows\CurrentVersion\Uninstall\AVIS" /f >nul 2>&1
powershell -NoProfile -ExecutionPolicy Bypass -Command "$ext = 'C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.2\ext'; $m = [System.Environment]::GetEnvironmentVariable('PATH', 'Machine'); $new = ($m -split ';' ^| Where-Object { $_ -ne '' -and $_ -ne $ext }) -join ';'; [System.Environment]::SetEnvironmentVariable('PATH', $new, 'Machine')" >nul 2>&1
echo AVIS unregistered successfully.
pause
