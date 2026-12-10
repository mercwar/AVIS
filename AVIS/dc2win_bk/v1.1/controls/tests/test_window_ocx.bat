@echo off
setlocal

set "V11=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.1"
set "AVIS_DLL=%V11%\ext\avis.dll"
set "OCX_DIR=%V11%\controls\ocx"
set "TEST_SRC=%V11%\controls\tests\test_window_ocx.avis"

if not exist "%V11%\controls\tests" mkdir "%V11%\controls\tests"

call "%OCX_DIR%\build_common.bat" nopause
if errorlevel 1 (
    pause
    exit /b 1
)

call "%OCX_DIR%\build_window.bat" nopause
if errorlevel 1 (
    pause
    exit /b 1
)

echo [TEST] Launching controls\tests\test_window_ocx.avis...
rundll32.exe "%AVIS_DLL%",Avis_Entry "%TEST_SRC%"

pause
endlocal
