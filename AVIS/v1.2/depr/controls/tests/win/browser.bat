@echo off
setlocal
set "V11=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.1"
set "AVIS_DLL=%V11%\ext\avis.dll"

taskkill /f /im rundll32.exe >nul 2>&1
del /q "%V11%\controls\ocx\*.bin" >nul 2>&1

call "%V11%\controls\ocx\build_common.bat" nopause
call "%V11%\controls\ocx\build_wv2.bat" nopause
call "%V11%\controls\ocx\build_window.bat" nopause

start "" rundll32.exe "%AVIS_DLL%",Avis_Entry "%V11%\controls\win\browser.avis"
endlocal
