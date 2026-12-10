@echo off
setlocal
set "V11=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.1"
set "AVIS_DLL=%V11%\ext\avis.dll"
set "OCX_DIR=%V11%\controls\ocx"

call "%OCX_DIR%\build_common.bat" nopause
if errorlevel 1 ( pause & exit /b 1 )

call "%OCX_DIR%\build_wv2.bat" nopause
if errorlevel 1 ( pause & exit /b 1 )

call "%OCX_DIR%\build_window.bat" nopause
if errorlevel 1 ( pause & exit /b 1 )

rundll32.exe "%AVIS_DLL%",Avis_Entry "%V11%\controls\tests\test_wv2_ocx.avis"
pause
endlocal
