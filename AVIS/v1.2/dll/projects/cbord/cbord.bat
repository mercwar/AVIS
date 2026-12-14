@echo off
setlocal EnableDelayedExpansion
title CBORD Pure Win32 DLL Build

set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "BIN=%ROOT%\bin"
set "OBJ=%ROOT%\obj"
set "LIB_DIR=%ROOT%\lib"

:: Resolve AVIS\v1.2\ext folder (3 levels up from dll\projects\cbord)
for %%I in ("%ROOT%\..\..\..") do set "AVIS_ROOT=%%~fI"
set "EXT_DIR=%AVIS_ROOT%\ext"

taskkill /F /IM rundll32.exe >nul 2>&1

where cl.exe >nul 2>&1
if errorlevel 1 (
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    if exist "!VSWHERE!" (
        for /f "usebackq tokens=*" %%I in (`"!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
            set "VS_PATH=%%I"
        )
    )
    if defined VS_PATH (
        if exist "!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat" (
            call "!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
        )
    )
)

where cl.exe >nul 2>&1
if errorlevel 1 (
    echo [ERROR] MSVC x64 toolchain not found.
    pause
    exit /b 1
)

if not exist "%BIN%" mkdir "%BIN%"
if not exist "%OBJ%" mkdir "%OBJ%"
if not exist "%LIB_DIR%" mkdir "%LIB_DIR%"
if not exist "%EXT_DIR%" mkdir "%EXT_DIR%"

set "SDK_LIB="
set "LIB_CLEAN=%LIB%"
if "!LIB_CLEAN:~-1!"==";" set "LIB_CLEAN=!LIB_CLEAN:~0,-1!"
set "LIB_LIST=!LIB_CLEAN:;=" "!"
for %%D in ("!LIB_LIST!") do (
    if not "%%~D"=="" (
        if exist "%%~D\user32.lib" set "SDK_LIB=%%~D"
    )
)

if not defined SDK_LIB (
    for /f "delims=" %%F in ('dir /b /s /o-n "%ProgramFiles(x86)%\Windows Kits\10\Lib\user32.lib" 2^>nul') do (
        echo "%%~dpF" | findstr /i "\\x64\\" >nul && (
            set "SDK_LIB=%%~dpF"
            if "!SDK_LIB:~-1!"=="\" set "SDK_LIB=!SDK_LIB:~0,-1!"
            goto :sdk_found
        )
    )
)
:sdk_found

if not defined SDK_LIB (
    echo [ERROR] Windows SDK x64 user32.lib not found.
    pause
    exit /b 1
)

echo [1/5] Merging Windows SDK import libraries from %SDK_LIB%...
lib /NOLOGO /IGNORE:4006 /OUT:"%LIB_DIR%\win32_all.lib" ^
    "%SDK_LIB%\kernel32.lib" "%SDK_LIB%\user32.lib" "%SDK_LIB%\gdi32.lib" ^
    "%SDK_LIB%\advapi32.lib" "%SDK_LIB%\shell32.lib" "%SDK_LIB%\ole32.lib" ^
    "%SDK_LIB%\oleaut32.lib" "%SDK_LIB%\comdlg32.lib" "%SDK_LIB%\comctl32.lib" ^
    "%SDK_LIB%\ws2_32.lib" "%SDK_LIB%\winmm.lib" "%SDK_LIB%\shlwapi.lib" >nul
if errorlevel 1 (
    echo [ERROR] lib.exe failed to merge SDK libraries.
    pause
    exit /b 1
)

echo [2/5] Extracting windows.h declarations, constants, and exports...
type nul > "%OBJ%\win32_exports.txt"
for %%M in (user32 kernel32 gdi32 advapi32 shell32 ole32 oleaut32 comdlg32 comctl32 ws2_32 winmm shlwapi) do (
    echo DLL_MODULE:%%M>> "%OBJ%\win32_exports.txt"
    dumpbin /NOLOGO /EXPORTS "%SystemRoot%\System32\%%M.dll" >> "%OBJ%\win32_exports.txt"
)

(
    echo #undef WIN32_LEAN_AND_MEAN
    echo #include ^<windows.h^>
) > "%OBJ%\win_inc.c"

cl /nologo /EP "%OBJ%\win_inc.c" > "%OBJ%\win_flat.h" 2>nul
cl /nologo /EP /d1PP "%OBJ%\win_inc.c" > "%OBJ%\win_defs.h" 2>nul

echo [3/5] Generating static Win32 table (cbord_table.h and cbord.def)...
cl /nologo /O2 "%ROOT%\cbord_gen.c" /Fe:"%OBJ%\cbord_gen.exe" /Fo:"%OBJ%\cbord_gen.obj" >nul
if errorlevel 1 (
    echo [ERROR] Failed to compile cbord_gen.c
    pause
    exit /b 1
)

"%OBJ%\cbord_gen.exe" "%OBJ%\win32_exports.txt" "%OBJ%\win_flat.h" "%OBJ%\win_defs.h" "%ROOT%\cbord_table.h" "%ROOT%\cbord.def"
if errorlevel 1 (
    echo [ERROR] cbord_gen failed.
    pause
    exit /b 1
)

echo [4/5] Compiling pure DLL: %BIN%\cbord.dll...
rc.exe /nologo /I"%ROOT%" /fo "%OBJ%\cbord.res" "%ROOT%\cbord.rc"
if errorlevel 1 (
    echo [ERROR] Failed to compile cbord.rc
    pause
    exit /b 1
)

cl /nologo /MD /LD /Od /bigobj /I"%ROOT%" "%ROOT%\cbord_dll.c" "%OBJ%\cbord.res" "%LIB_DIR%\win32_all.lib" ^
    /Fe:"%BIN%\cbord.dll" /Fo:"%OBJ%\cbord_dll.obj" ^
    /link /MACHINE:X64 /DEF:"%ROOT%\cbord.def" /IMPLIB:"%LIB_DIR%\cbord.lib"
if errorlevel 1 (
    echo [ERROR] Failed to compile cbord.dll
    pause
    exit /b 1
)

del /q "%LIB_DIR%\*.exp" >nul 2>&1

echo [5/5] Copying cbord.dll to %EXT_DIR%\cbord.dll...
del /q "%EXT_DIR%\cbord.dll" >nul 2>&1
copy /y "%BIN%\cbord.dll" "%EXT_DIR%\cbord.dll" >nul
if errorlevel 1 (
    echo [ERROR] Failed to copy cbord.dll to %EXT_DIR%\cbord.dll
    pause
    exit /b 1
)

echo.
echo [DONE] Built and deployed: %EXT_DIR%\cbord.dll
echo Testing via rundll32.exe...
"%SystemRoot%\System32\rundll32.exe" "%EXT_DIR%\cbord.dll",API 
pause
exit /b 0
