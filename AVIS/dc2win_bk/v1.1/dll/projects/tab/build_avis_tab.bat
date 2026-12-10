@echo off
setlocal
cd /d "%~dp0"

if not exist "C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\ext" mkdir "C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\ext"

call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul 2>&1
if errorlevel 1 (
    call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul 2>&1
)

rc /nologo /fo avis_tab.res avis_tab.rc
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_tab.rc
    pause
    exit /b 1
)

cl /nologo /O2 /W3 /MD /LD /DAVIS_TAB_EXPORTS avis_tab.c avis_tab.res /Fe:"C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\ext\avis_tab.dll" /link /DEF:avis_tab.def kernel32.lib user32.lib gdi32.lib
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_tab.dll
    pause
    exit /b 1
)

del /q *.obj *.res *.exp *.lib 2>nul
del /q "C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\ext\avis_tab.lib" "C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\ext\avis_tab.exp" 2>nul
echo [OK] Built C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\ext\avis_tab.dll
pause