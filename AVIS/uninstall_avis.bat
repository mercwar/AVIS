@echo off
setlocal EnableDelayedExpansion
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "QUIET=0"
if /i "%~1"=="/quiet" set "QUIET=1"
set "REG_EXE=%SystemRoot%\System32\reg.exe"

echo [1/4] Removing AVIS from Add or Remove Programs...
"%REG_EXE%" delete "HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall\AVIS" /f >nul 2>&1
"%REG_EXE%" delete "HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\AVIS" /f >nul 2>&1

echo [2/4] Removing global executable ^& DLL App Paths registrations...
for %%E in (avis.exe avis_hc.exe) do (
    "%REG_EXE%" delete "HKCU\Software\Microsoft\Windows\CurrentVersion\App Paths\%%E" /f >nul 2>&1
    "%REG_EXE%" delete "HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\App Paths\%%E" /f >nul 2>&1
)

echo [3/4] Removing .avis file association...
"%REG_EXE%" delete "HKCU\Software\Classes\.avis" /f >nul 2>&1
"%REG_EXE%" delete "HKCU\Software\Classes\AvisScriptFile" /f >nul 2>&1
"%REG_EXE%" delete "HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\FileExts\.avis" /f >nul 2>&1

net session >nul 2>&1
if %errorlevel%==0 (
    assoc .avis= >nul 2>&1
    ftype AvisScriptFile= >nul 2>&1
    "%REG_EXE%" delete "HKLM\SOFTWARE\Classes\.avis" /f >nul 2>&1
    "%REG_EXE%" delete "HKLM\SOFTWARE\Classes\AvisScriptFile" /f >nul 2>&1
)

echo [4/4] Removing %ROOT% from PATH ^& refreshing Explorer...
for %%K in ("HKCU\Environment" "HKLM\SYSTEM\CurrentControlSet\Control\Session Manager\Environment") do (
    for /f "tokens=1,2*" %%A in ('"%REG_EXE%" query %%K /v Path 2^>nul') do (
        if /i "%%A"=="Path" (
            set "CUR_PATH=%%C"
            if defined CUR_PATH (
                set "NEW_PATH=;!CUR_PATH!;"
                set "NEW_PATH=!NEW_PATH:;%ROOT%;=;!"
                if "!NEW_PATH:~0,1!"==";" set "NEW_PATH=!NEW_PATH:~1!"
                if "!NEW_PATH:~-1!"==";" set "NEW_PATH=!NEW_PATH:~0,-1!"
                if not "!NEW_PATH!"=="!CUR_PATH!" (
                    "%REG_EXE%" add %%K /v Path /t REG_EXPAND_SZ /d "!NEW_PATH!" /f >nul 2>&1
                )
            )
        )
    )
)

powershell -NoProfile -Command "Add-Type -Namespace Win32 -Name Native -MemberDefinition '[DllImport(\"user32.dll\",SetLastError=true,CharSet=CharSet.Auto)]public static extern IntPtr SendMessageTimeout(IntPtr hWnd,uint Msg,UIntPtr wParam,string lParam,uint fuFlags,uint uTimeout,out UIntPtr lpdwResult);'; $r=[UIntPtr]::Zero; [Win32.Native]::SendMessageTimeout([IntPtr]0xffff,0x001A,[UIntPtr]::Zero,'Environment',2,1000,[ref]$r)|Out-Null" >nul 2>&1
ie4uinit.exe -show >nul 2>&1

echo.
echo [DONE] AVIS uninstalled from Windows (files in %ROOT% were preserved).
if "%QUIET%"=="0" pause
endlocal