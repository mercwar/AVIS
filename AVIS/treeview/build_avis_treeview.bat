@echo off
setlocal EnableDelayedExpansion
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "EXT=%ROOT%\..\ext"
if not exist "%EXT%" mkdir "%EXT%"

title MERCWAR // AVIS x64 DLL Build Pipeline (avis_treeview.dll)
color 0B

:: Enable ANSI escape sequences via ESC character
for /f %%A in ('echo prompt $E ^| cmd') do set "ESC=%%A"
set "C_RESET=%ESC%[0m"
set "C_CYAN=%ESC%[96m"
set "C_BLUE=%ESC%[94m"
set "C_YELLOW=%ESC%[93m"
set "C_GREEN=%ESC%[92m"
set "C_RED=%ESC%[91m"
set "C_GRAY=%ESC%[90m"
set "C_WHITE=%ESC%[97m"

echo.
echo %C_CYAN%============================================================================%C_RESET%
echo   %C_WHITE%MERCWAR CONSTELLATION // AVIS X64 DLL BUILD PIPELINE%C_RESET%
echo   %C_GRAY%Target:%C_RESET% %C_CYAN%%EXT%\avis_treeview.dll%C_RESET%  %C_GRAY%^|  Runtime DLL Binding (ext\*.dll)%C_RESET%
echo %C_CYAN%============================================================================%C_RESET%
echo.

:: Locate MSVC x64 Environment if cl.exe is not in PATH
where cl.exe >nul 2>&1
if errorlevel 1 (
    echo %C_YELLOW%[INIT]%C_RESET% Locating MSVC x64 toolchain via vswhere...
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
    echo %C_RED%[ERROR] MSVC cl.exe not found.%C_RESET%
    echo.
    pause
    exit /b 1
)

:: [1/3] Clean Previous Artifacts & Check File Lock
echo %C_YELLOW%[1/3]%C_RESET% Cleaning previous artifacts...
del /f /q "%ROOT%\avis_treeview_dll.obj" "%ROOT%\avis_treeview_core.obj" "%ROOT%\avis_treeview_ui.obj" "%ROOT%\avis_treeview.dll" "%ROOT%\avis_treeview.lib" "%ROOT%\avis_treeview.exp" "%ROOT%\..\avis_treeview.dll" "%EXT%\avis_treeview.dll" "%EXT%\avis_treeview.lib" "%EXT%\avis_treeview.exp" >nul 2>&1

if exist "%EXT%\avis_treeview.dll" (
    echo.
    echo %C_RED%[ERROR] %EXT%\avis_treeview.dll is currently locked by a running process.%C_RESET%
    echo         %C_GRAY%Close any open AVIS window and try again.%C_RESET%
    echo.
    pause
    exit /b 1
)

:: [2/3] Compile x64 DLL from 3 .c files
echo %C_YELLOW%[2/3]%C_RESET% Compiling %C_WHITE%avis_treeview_dll.c + avis_treeview_core.c + avis_treeview_ui.c%C_RESET% -^> %C_CYAN%%EXT%\avis_treeview.dll%C_RESET%...
echo %C_BLUE%----------------------------------------------------------------------------%C_RESET%
cl.exe /nologo /LD /O2 /W3 "%ROOT%\avis_treeview_dll.c" "%ROOT%\avis_treeview_core.c" "%ROOT%\avis_treeview_ui.c" /Fe:"%EXT%\avis_treeview.dll" /Fo:"%ROOT%\\" user32.lib gdi32.lib /link /DEF:"%ROOT%\avis_treeview.def"
set "BUILD_ERR=%ERRORLEVEL%"
echo %C_BLUE%----------------------------------------------------------------------------%C_RESET%

if not "%BUILD_ERR%"=="0" (
    echo.
    echo %C_RED%[FAIL] Failed to compile avis_treeview.dll ^(exit code %BUILD_ERR%^).%C_RESET%
    echo.
    pause
    exit /b %BUILD_ERR%
)

:: [3/3] Remove Intermediate Files
echo %C_YELLOW%[3/3]%C_RESET% Removing intermediate files...
del /f /q "%ROOT%\avis_treeview_dll.obj" "%ROOT%\avis_treeview_core.obj" "%ROOT%\avis_treeview_ui.obj" "%EXT%\avis_treeview.lib" "%EXT%\avis_treeview.exp" >nul 2>&1

echo.
echo %C_GREEN%============================================================================%C_RESET%
echo   %C_GREEN%[DONE]%C_RESET% %C_WHITE%Built %EXT%\avis_treeview.dll cleanly!%C_RESET%
echo %C_GREEN%============================================================================%C_RESET%
echo.
pause
endlocal
