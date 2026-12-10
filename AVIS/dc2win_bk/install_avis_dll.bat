@echo off
setlocal EnableExtensions

set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"

set "AVIS_DLL=%ROOT%\avis.dll"
set "AVIS_ICON=%ROOT%\favi-con.ico"

if not exist "%AVIS_DLL%" (
    echo [ERROR] avis.dll not found at: %AVIS_DLL%
    pause
    exit /b 1
)

if not exist "%AVIS_ICON%" (
    set "AVIS_ICON=%AVIS_DLL%,0"
)

rem Clear unlocked Explorer subkeys (UserChoice is protected by Windows and cannot be deleted via reg.exe)
reg.exe delete "HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\FileExts\.avis\OpenWithList" /f >nul 2>&1
reg.exe delete "HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\FileExts\.avis\OpenWithProgids" /f >nul 2>&1

rem Register .avis file extension and ProgID under HKCU (no admin required)
reg.exe add "HKCU\Software\Classes\.avis" /ve /t REG_SZ /d "Mercwar.AvisScript" /f >nul
if errorlevel 1 goto :reg_error

reg.exe add "HKCU\Software\Classes\.avis\OpenWithProgids" /v "Mercwar.AvisScript" /t REG_NONE /f >nul
reg.exe add "HKCU\Software\Classes\Mercwar.AvisScript" /ve /t REG_SZ /d "AVIS Script" /f >nul
reg.exe add "HKCU\Software\Classes\Mercwar.AvisScript\DefaultIcon" /ve /t REG_SZ /d "%AVIS_ICON%" /f >nul
reg.exe add "HKCU\Software\Classes\Mercwar.AvisScript\shell" /ve /t REG_SZ /d "open" /f >nul
reg.exe add "HKCU\Software\Classes\Mercwar.AvisScript\shell\open" /ve /t REG_SZ /d "Run with AVIS" /f >nul
reg.exe add "HKCU\Software\Classes\Mercwar.AvisScript\shell\open\command" /ve /t REG_SZ /d "rundll32.exe \"%AVIS_DLL%\",AvisRunDllW \"%%1\"" /f >nul
if errorlevel 1 goto :reg_error

rem Notify Explorer to refresh file associations
rundll32.exe shell32.dll,SHChangeNotify 134217728, 0, 0, 0

echo [DONE] Registered .avis -^> rundll32.exe "%AVIS_DLL%",AvisRunDllW "%%1"
pause
exit /b 0

:reg_error
echo [ERROR] Registry write failed. Check if antivirus or policy is blocking reg.exe.
pause
exit /b 1
