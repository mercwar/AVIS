@echo off
setlocal
cd /d "%~dp0"

if not exist "C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\ext" mkdir "C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\ext"

call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul 2>&1
if errorlevel 1 (
    call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul 2>&1
)

rc /nologo /fo avis_msvcex.res avis_msvcex.rc
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_msvcex.rc
    pause
    exit /b 1
)

cl /nologo /O2 /W3 /MD /LD /DAVIS_MSVCEX_EXPORTS avis_msvcex.c avis_msvcex.res /Fe:"C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\ext\avis_msvcex.dll" /link /DEF:avis_msvcex.def kernel32.lib
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_msvcex.dll
    pause
    exit /b 1
)

del /q *.obj *.res *.exp *.lib 2>nul
echo [OK] Built C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\ext\avis_msvcex.dll
pause
