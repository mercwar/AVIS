@echo off
setlocal

set "ROOT=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.2\ext"
"%SystemRoot%\System32\rundll32.exe" "%ROOT%\cbord.dll",API MessageBox(0, "CBORD Icon Test", "CBORD", 64)
pause