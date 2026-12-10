@echo off
setlocal EnableDelayedExpansion

set "ROOT=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.1"
set "V11_EXT=%ROOT%\ext"
set "AVIS_DLL=%V11_EXT%\avis.dll"
set "TEST_SCRIPT=%ROOT%\test_boot.avis"
set "C_LOG=%V11_EXT%\dll_boot.log"
set "PHP_LOG=%ROOT%\boot_ok.txt"

if not exist "%AVIS_DLL%" (
    echo [ERROR] avis.dll not found at: %AVIS_DLL%
    pause
    exit /b 1
)

if not exist "%TEST_SCRIPT%" (
    echo [ERROR] test_boot.avis not found at: %TEST_SCRIPT%
    pause
    exit /b 1
)

del /q "%C_LOG%" "%PHP_LOG%" >nul 2>&1

echo [1/3] Launching %TEST_SCRIPT% via %AVIS_DLL%...
rundll32.exe "%AVIS_DLL%",Avis_Entry "%TEST_SCRIPT%"

echo.
echo [2/3] C Runtime Trace (%C_LOG%):
echo ----------------------------------------
if exist "%C_LOG%" (
    type "%C_LOG%"
) else (
    echo [MISSING] dll_boot.log was not created (avis.dll did not enter Avis_EntryW).
)

echo.
echo [3/3] PHP Script Output (%PHP_LOG%):
echo ----------------------------------------
if exist "%PHP_LOG%" (
    type "%PHP_LOG%"
) else (
    echo [MISSING] boot_ok.txt was not created (PHP did not reach line 1).
)

echo.
pause
endlocal
