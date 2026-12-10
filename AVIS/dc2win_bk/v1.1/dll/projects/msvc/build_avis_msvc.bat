@echo off
setlocal
cd /d "%~dp0"

if not exist "C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\ext" mkdir "C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\ext"

call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul 2>&1
if errorlevel 1 (
    call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul 2>&1
)

rc /nologo /fo avis_msvc.res avis_msvc.rc
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_msvc.rc
    pause
    exit /b 1
)

cl /nologo /O2 /W3 /MD /LD /DAVIS_MSVC_EXPORTS avis_msvc.c avis_msvc.res /Fe:"C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\ext\avis_msvc.dll" /link /DEF:avis_msvc.def kernel32.lib advapi32.lib
if errorlevel 1 (
    echo [ERROR] Failed to compile avis_msvc.dll
    pause
    exit /b 1
)

del /q *.obj *.res *.exp *.lib 2>nul
echo [OK] Built C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\ext\avis_msvc.dll
pause
