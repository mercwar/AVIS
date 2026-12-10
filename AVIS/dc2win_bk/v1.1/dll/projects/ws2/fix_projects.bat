@echo off
setlocal EnableDelayedExpansion
set "BASE=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\dll\projects"

if exist "%BASE%\ws2\avis_ws2.res" del /q "%BASE%\ws2\avis_ws2.res" >nul 2>&1

set "SCRIPTS[1]=%BASE%\root\build_avis_root.bat"
set "SCRIPTS[2]=%BASE%\tracker\build_avis_tracker.bat"
set "SCRIPTS[3]=%BASE%\fio\build_avis_fio.bat"
set "SCRIPTS[4]=%BASE%\json\build_avis_json.bat"
set "SCRIPTS[5]=%BASE%\console\build_avis_console.bat"
set "SCRIPTS[6]=%BASE%\php\build_avis_php.bat"
set "SCRIPTS[7]=%BASE%\wv2\build_avis_wv2.bat"
set "SCRIPTS[8]=%BASE%\ws2\build_avis_ws2.bat"

for /L %%I in (1,1,8) do (
    set "BAT=!SCRIPTS[%%I]!"
    echo ============================================================================
    echo [%%I/8] Running !BAT!
    echo ============================================================================
    if exist "!BAT!" (
        cmd /c "echo. | call "!BAT!""
        if errorlevel 1 (
            echo [ERROR] Build failed at step %%I: !BAT!
            pause
            exit /b 1
        )
    ) else (
        echo [ERROR] Missing script: !BAT!
        pause
        exit /b 1
    )
)

echo.
echo ============================================================================
echo [SUCCESS] All 8 AVIS DLLs compiled and deployed to C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\ext\
echo ============================================================================
pause
endlocal
