#define AVIS_DOS_EXPORTS
#include "avis_dos.h"

// Direct Win32 Imports (Resolved automatically via kernel32.lib / advapi32.lib & windows_hdr.dll)
__declspec(dllimport) long         AVIS_CALL RegCreateKeyExW(uint64_t hKey, const AVIS_WCHAR* lpSubKey, AVIS_DWORD Reserved, AVIS_WCHAR* lpClass, AVIS_DWORD dwOptions, AVIS_DWORD samDesired, void* lpSecurityAttributes, uint64_t* phkResult, AVIS_DWORD* lpdwDisposition);
__declspec(dllimport) long         AVIS_CALL RegSetValueExW(uint64_t hKey, const AVIS_WCHAR* lpValueName, AVIS_DWORD Reserved, AVIS_DWORD dwType, const void* lpData, AVIS_DWORD cbData);
__declspec(dllimport) long         AVIS_CALL RegOpenKeyExW(uint64_t hKey, const AVIS_WCHAR* lpSubKey, AVIS_DWORD ulOptions, AVIS_DWORD samDesired, uint64_t* phkResult);
__declspec(dllimport) long         AVIS_CALL RegQueryValueExW(uint64_t hKey, const AVIS_WCHAR* lpValueName, AVIS_DWORD* lpReserved, AVIS_DWORD* lpType, void* lpData, AVIS_DWORD* lpcbData);
__declspec(dllimport) long         AVIS_CALL RegDeleteTreeW(uint64_t hKey, const AVIS_WCHAR* lpSubKey);
__declspec(dllimport) long         AVIS_CALL RegDeleteValueW(uint64_t hKey, const AVIS_WCHAR* lpValueName);
__declspec(dllimport) long         AVIS_CALL RegCloseKey(uint64_t hKey);
__declspec(dllimport) AVIS_BOOL    AVIS_CALL SetEnvironmentVariableW(const AVIS_WCHAR* lpName, const AVIS_WCHAR* lpValue);
__declspec(dllimport) AVIS_DWORD   AVIS_CALL GetEnvironmentVariableW(const AVIS_WCHAR* lpName, AVIS_WCHAR* lpBuffer, AVIS_DWORD nSize);
__declspec(dllimport) AVIS_HANDLE  AVIS_CALL GetProcessHeap(void);
__declspec(dllimport) void*        AVIS_CALL HeapAlloc(AVIS_HANDLE hHeap, AVIS_DWORD dwFlags, size_t dwBytes);
__declspec(dllimport) AVIS_BOOL    AVIS_CALL HeapFree(AVIS_HANDLE hHeap, AVIS_DWORD dwFlags, void* lpMem);

static size_t WideLen(const AVIS_WCHAR* s) {
    size_t n = 0;
    if (!s) return 0;
    while (s[n]) n++;
    return n;
}

static void CopyWideSafe(AVIS_WCHAR* dst, const AVIS_WCHAR* src, size_t maxChars) {
    if (!dst || maxChars == 0) return;
    if (!src) { dst[0] = 0; return; }
    size_t i = 0;
    while (i < maxChars - 1 && src[i]) { dst[i] = src[i]; i++; }
    dst[i] = 0;
}

static void AppendWideSafe(AVIS_WCHAR* dst, const AVIS_WCHAR* src, size_t maxChars) {
    if (!dst || !src || maxChars == 0) return;
    size_t i = WideLen(dst);
    size_t j = 0;
    while (i < maxChars - 1 && src[j]) dst[i++] = src[j++];
    if (i < maxChars) dst[i] = 0;
}

AVIS_BOOL AVIS_CALL DllMain(AVIS_HANDLE hinstDLL, AVIS_DWORD fdwReason, void* lpvReserved) {
    (void)hinstDLL; (void)fdwReason; (void)lpvReserved;
    return 1;
}

// --- Registry Functions ---

AVIS_DOS_API int AVIS_CALL AvisDos_RegWriteStrW(uint64_t hRootKey, const AVIS_WCHAR* wSubKey, const AVIS_WCHAR* wValueName, const AVIS_WCHAR* wData) {
    if (!wSubKey) return 0;
    uint64_t hKey = 0;
    AVIS_DWORD disp = 0;
    if (RegCreateKeyExW(hRootKey, wSubKey, 0, NULL, 0, 0x20006, NULL, &hKey, &disp) != 0 || !hKey) return 0;

    _FG_SetEx(FG_NS_REG, hKey, &hKey, sizeof(hKey));
    const AVIS_WCHAR* safeData = wData ? wData : L"";
    AVIS_DWORD byteLen = (AVIS_DWORD)((WideLen(safeData) + 1) * sizeof(AVIS_WCHAR));
    long st = RegSetValueExW(hKey, wValueName ? wValueName : L"", 0, 1, safeData, byteLen);
    _FG_DelEx(FG_NS_REG, hKey);

    RegCloseKey(hKey);
    return (st == 0) ? 1 : 0;
}

AVIS_DOS_API int AVIS_CALL AvisDos_RegWriteDwordW(uint64_t hRootKey, const AVIS_WCHAR* wSubKey, const AVIS_WCHAR* wValueName, uint32_t dwData) {
    if (!wSubKey) return 0;
    uint64_t hKey = 0;
    AVIS_DWORD disp = 0;
    if (RegCreateKeyExW(hRootKey, wSubKey, 0, NULL, 0, 0x20006, NULL, &hKey, &disp) != 0 || !hKey) return 0;

    long st = RegSetValueExW(hKey, wValueName ? wValueName : L"", 0, 4, &dwData, sizeof(uint32_t));
    RegCloseKey(hKey);
    return (st == 0) ? 1 : 0;
}

AVIS_DOS_API int AVIS_CALL AvisDos_RegReadStrW(uint64_t hRootKey, const AVIS_WCHAR* wSubKey, const AVIS_WCHAR* wValueName, AVIS_WCHAR* outBuf, int maxChars) {
    if (!wSubKey || !outBuf || maxChars <= 0) return 0;
    outBuf[0] = 0;

    uint64_t hKey = 0;
    if (RegOpenKeyExW(hRootKey, wSubKey, 0, 0x20019, &hKey) != 0 || !hKey) return 0;

    AVIS_DWORD regType = 0;
    AVIS_DWORD byteLen = (AVIS_DWORD)(maxChars * sizeof(AVIS_WCHAR));
    long st = RegQueryValueExW(hKey, wValueName ? wValueName : L"", NULL, &regType, outBuf, &byteLen);
    RegCloseKey(hKey);

    if (st != 0) { outBuf[0] = 0; return 0; }
    return (int)WideLen(outBuf);
}

AVIS_DOS_API int AVIS_CALL AvisDos_RegDeleteKeyW(uint64_t hRootKey, const AVIS_WCHAR* wSubKey) {
    if (!wSubKey) return 0;
    return (RegDeleteTreeW(hRootKey, wSubKey) == 0) ? 1 : 0;
}

// --- Windows File / URI / Startup Registration ---

AVIS_DOS_API int AVIS_CALL AvisDos_RegisterFileAssocW(const AVIS_WCHAR* wExt, const AVIS_WCHAR* wProgId, const AVIS_WCHAR* wDescription, const AVIS_WCHAR* wExePath, const AVIS_WCHAR* wIconPath) {
    if (!wExt || !wProgId || !wExePath) return 0;

    AVIS_WCHAR extKey[260] = L"Software\\Classes\\";
    if (wExt[0] != L'.') AppendWideSafe(extKey, L".", 260);
    AppendWideSafe(extKey, wExt, 260);
    if (!AvisDos_RegWriteStrW(AVIS_HKEY_CURRENT_USER, extKey, L"", wProgId)) return 0;

    AVIS_WCHAR progKey[260] = L"Software\\Classes\\";
    AppendWideSafe(progKey, wProgId, 260);
    AvisDos_RegWriteStrW(AVIS_HKEY_CURRENT_USER, progKey, L"", wDescription ? wDescription : wProgId);

    if (wIconPath && wIconPath[0]) {
        AVIS_WCHAR iconKey[300] = { 0 };
        CopyWideSafe(iconKey, progKey, 300);
        AppendWideSafe(iconKey, L"\\DefaultIcon", 300);
        AvisDos_RegWriteStrW(AVIS_HKEY_CURRENT_USER, iconKey, L"", wIconPath);
    }

    AVIS_WCHAR cmdKey[300] = { 0 };
    CopyWideSafe(cmdKey, progKey, 300);
    AppendWideSafe(cmdKey, L"\\shell\\open\\command", 300);

    AVIS_WCHAR cmdVal[512] = L"\"";
    AppendWideSafe(cmdVal, wExePath, 512);
    AppendWideSafe(cmdVal, L"\" \"%1\"", 512);

    return AvisDos_RegWriteStrW(AVIS_HKEY_CURRENT_USER, cmdKey, L"", cmdVal);
}

AVIS_DOS_API int AVIS_CALL AvisDos_RegisterUriProtocolW(const AVIS_WCHAR* wScheme, const AVIS_WCHAR* wDescription, const AVIS_WCHAR* wExePath) {
    if (!wScheme || !wExePath) return 0;

    AVIS_WCHAR baseKey[260] = L"Software\\Classes\\";
    AppendWideSafe(baseKey, wScheme, 260);

    AVIS_WCHAR descBuf[260] = L"URL:";
    AppendWideSafe(descBuf, wDescription ? wDescription : wScheme, 260);

    if (!AvisDos_RegWriteStrW(AVIS_HKEY_CURRENT_USER, baseKey, L"", descBuf)) return 0;
    AvisDos_RegWriteStrW(AVIS_HKEY_CURRENT_USER, baseKey, L"URL Protocol", L"");

    AVIS_WCHAR cmdKey[300] = { 0 };
    CopyWideSafe(cmdKey, baseKey, 300);
    AppendWideSafe(cmdKey, L"\\shell\\open\\command", 300);

    AVIS_WCHAR cmdVal[512] = L"\"";
    AppendWideSafe(cmdVal, wExePath, 512);
    AppendWideSafe(cmdVal, L"\" \"%1\"", 512);

    return AvisDos_RegWriteStrW(AVIS_HKEY_CURRENT_USER, cmdKey, L"", cmdVal);
}

AVIS_DOS_API int AVIS_CALL AvisDos_RegisterStartupAppW(const AVIS_WCHAR* wAppName, const AVIS_WCHAR* wCmdLine, int enable) {
    if (!wAppName || !wAppName[0]) return 0;
    const AVIS_WCHAR* runKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";

    if (enable) return AvisDos_RegWriteStrW(AVIS_HKEY_CURRENT_USER, runKey, wAppName, wCmdLine);

    uint64_t hKey = 0;
    if (RegOpenKeyExW(AVIS_HKEY_CURRENT_USER, runKey, 0, 0x20006, &hKey) != 0 || !hKey) return 0;
    long st = RegDeleteValueW(hKey, wAppName);
    RegCloseKey(hKey);
    return (st == 0) ? 1 : 0;
}

// --- DOS Execution & Environment (Uses avis_root.h & avis_fio.h Directly) ---

AVIS_DOS_API int AVIS_CALL AvisDos_ExecCmdW(const AVIS_WCHAR* wDosCmd, AVIS_WCHAR* outCaptureBuf, int maxChars) {
    if (!wDosCmd || !wDosCmd[0]) return -1;
    AVIS_WCHAR fullCmd[AVIS_ROOT_MAX_BUF] = L"cmd.exe /c ";
    AppendWideSafe(fullCmd, wDosCmd, AVIS_ROOT_MAX_BUF);

    AVIS_WCHAR dummy[64] = { 0 };
    return (outCaptureBuf && maxChars > 0)
        ? AvisRoot_ExecCaptureW(fullCmd, outCaptureBuf, maxChars)
        : AvisRoot_ExecCaptureW(fullCmd, dummy, 64);
}

AVIS_DOS_API int AVIS_CALL AvisDos_ExecBatchFileW(const AVIS_WCHAR* wBatPath, const AVIS_WCHAR* wArgs, AVIS_WCHAR* outCaptureBuf, int maxChars) {
    if (!wBatPath || !wBatPath[0]) return -1;
    AVIS_WCHAR fullCmd[AVIS_ROOT_MAX_BUF] = L"cmd.exe /c \"\"";
    AppendWideSafe(fullCmd, wBatPath, AVIS_ROOT_MAX_BUF);
    AppendWideSafe(fullCmd, L"\"", AVIS_ROOT_MAX_BUF);
    if (wArgs && wArgs[0]) {
        AppendWideSafe(fullCmd, L" ", AVIS_ROOT_MAX_BUF);
        AppendWideSafe(fullCmd, wArgs, AVIS_ROOT_MAX_BUF);
    }
    AppendWideSafe(fullCmd, L"\"", AVIS_ROOT_MAX_BUF);

    AVIS_WCHAR dummy[64] = { 0 };
    return (outCaptureBuf && maxChars > 0)
        ? AvisRoot_ExecCaptureW(fullCmd, outCaptureBuf, maxChars)
        : AvisRoot_ExecCaptureW(fullCmd, dummy, 64);
}

AVIS_DOS_API int AVIS_CALL AvisDos_SetEnvW(const AVIS_WCHAR* wVarName, const AVIS_WCHAR* wValue, int persistUser) {
    if (!wVarName || !wVarName[0]) return 0;
    int ok = SetEnvironmentVariableW(wVarName, wValue ? wValue : L"");
    if (persistUser && wValue) {
        AvisDos_RegWriteStrW(AVIS_HKEY_CURRENT_USER, L"Environment", wVarName, wValue);
    }
    return ok;
}

AVIS_DOS_API int AVIS_CALL AvisDos_GetEnvW(const AVIS_WCHAR* wVarName, AVIS_WCHAR* outBuf, int maxChars) {
    if (!wVarName || !outBuf || maxChars <= 0) return 0;
    outBuf[0] = 0;
    return (int)GetEnvironmentVariableW(wVarName, outBuf, (AVIS_DWORD)maxChars);
}

// --- Standalone C Executable Generator ---

AVIS_DOS_API int AVIS_CALL AvisDos_CompileScriptToExeW(const AVIS_WCHAR* wScriptPath, const AVIS_WCHAR* wOutExePath, const AVIS_WCHAR* wIconPath) {
    (void)wIconPath;
    if (!wScriptPath || !wOutExePath) return 0;

    uint32_t scriptBytes = 0;
    char* scriptUtf8 = AvisFio_ReadAllUtf8W(wScriptPath, &scriptBytes);
    if (!scriptUtf8) return 0;

    AVIS_HANDLE heap = GetProcessHeap();
    char* cSrc = (char*)HeapAlloc(heap, 0x08, (size_t)scriptBytes * 2 + 4096);
    if (!cSrc) {
        AvisFio_FreeBuffer(scriptUtf8);
        return 0;
    }

    const char* headerStub =
        "#define WIN32_LEAN_AND_MEAN\n"
        "#include <windows.h>\n"
        "static void RunDosLine(const char* cmd) {\n"
        "    STARTUPINFOA si = { sizeof(si) };\n"
        "    PROCESS_INFORMATION pi = { 0 };\n"
        "    char full[2048] = \"cmd.exe /c \";\n"
        "    int i = 11, j = 0;\n"
        "    while (cmd[j] && i < 2046) full[i++] = cmd[j++];\n"
        "    full[i] = 0;\n"
        "    si.dwFlags = STARTF_USESHOWWINDOW;\n"
        "    si.wShowWindow = SW_HIDE;\n"
        "    if (CreateProcessA(NULL, full, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {\n"
        "        WaitForSingleObject(pi.hProcess, INFINITE);\n"
        "        CloseHandle(pi.hProcess);\n"
        "        CloseHandle(pi.hThread);\n"
        "    }\n"
        "}\n"
        "int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmd, int nShow) {\n"
        "    (void)hInst; (void)hPrev; (void)lpCmd; (void)nShow;\n";

    size_t pos = 0;
    for (size_t i = 0; headerStub[i]; i++) cSrc[pos++] = headerStub[i];

    uint32_t sIdx = 0;
    while (sIdx < scriptBytes) {
        char line[1024];
        uint32_t li = 0;
        while (sIdx < scriptBytes && scriptUtf8[sIdx] != '\n' && li < 1000) {
            char ch = scriptUtf8[sIdx++];
            if (ch != '\r') line[li++] = ch;
        }
        if (sIdx < scriptBytes && scriptUtf8[sIdx] == '\n') sIdx++;
        line[li] = '\0';

        char* p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '\0' || *p == '#' || *p == ';' || (p[0] == '/' && p[1] == '/')) continue;

        const char* callPrefix = "    RunDosLine(\"";
        for (size_t k = 0; callPrefix[k]; k++) cSrc[pos++] = callPrefix[k];
        for (size_t k = 0; p[k]; k++) {
            if (p[k] == '\\' || p[k] == '"') cSrc[pos++] = '\\';
            cSrc[pos++] = p[k];
        }
        const char* callSuffix = "\");\n";
        for (size_t k = 0; callSuffix[k]; k++) cSrc[pos++] = callSuffix[k];
    }

    const char* footerStub = "    return 0;\n}\n";
    for (size_t i = 0; footerStub[i]; i++) cSrc[pos++] = footerStub[i];
    cSrc[pos] = '\0';

    AvisFio_FreeBuffer(scriptUtf8);

    if (!AvisFio_WriteAllUtf8W(L"avis_dos_gen_tmp.c", cSrc, (uint32_t)pos)) {
        HeapFree(heap, 0, cSrc);
        return 0;
    }
    HeapFree(heap, 0, cSrc);

    AVIS_WCHAR buildCmd[AVIS_ROOT_MAX_BUF] =
        L"cmd.exe /c \"for /f \"usebackq tokens=*\" %I in (`\"%ProgramFiles(x86)%\\Microsoft Visual Studio\\Installer\\vswhere.exe\" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do "
        L"(call \"%I\\VC\\Auxiliary\\Build\\vcvars64.bat\" >nul && cl.exe /nologo /O2 avis_dos_gen_tmp.c /Fe:\"";
    AppendWideSafe(buildCmd, wOutExePath, AVIS_ROOT_MAX_BUF);
    AppendWideSafe(buildCmd, L"\" /link /SUBSYSTEM:WINDOWS user32.lib advapi32.lib && del /q avis_dos_gen_tmp.c avis_dos_gen_tmp.obj)\"", AVIS_ROOT_MAX_BUF);

    AVIS_WCHAR buildOut[2048] = { 0 };
    AvisRoot_ExecCaptureW(buildCmd, buildOut, 2048);

    return AvisFio_FileExistsW(wOutExePath);
}
