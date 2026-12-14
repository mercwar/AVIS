@echo off
setlocal

:: Auto-elevate to Administrator
net session >nul 2>&1
if %errorlevel% neq 0 (
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
    exit /b
)

echo Removing all Windows file associations for .avis...
for %%H in (HKCU HKLM) do (
    reg delete "%%H\Software\Classes\.avis" /f >nul 2>&1
    reg delete "%%H\Software\Classes\AVIS" /f >nul 2>&1
    reg delete "%%H\Software\Classes\Mercwar.AvisScript" /f >nul 2>&1
    reg delete "%%H\Software\Classes\avis_auto_file" /f >nul 2>&1
)
reg delete "HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\FileExts\.avis" /f >nul 2>&1

ie4uinit.exe -show >nul 2>&1
echo [DONE] All .avis Windows file registrations removed.
pause
endlocal
