@echo off
set "DLL=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.1\ext\avis.dll"
set "ROOT=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.1"

echo [1/2] Compiling test_ctrl.avis -> test_ctrl.bin...
rundll32.exe "%DLL%",Avis_Entry -c "%ROOT%\test_ctrl.avis" -o "%ROOT%\test_ctrl.bin"

echo [2/2] Launching test_bin_form.avis (mounting test_ctrl.bin)...
rundll32.exe "%DLL%",Avis_Entry "%ROOT%\test_bin_form.avis"
