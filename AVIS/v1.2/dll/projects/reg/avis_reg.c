#define AVIS_REG_EXPORTS
#include "avis_reg.h"

__declspec(dllimport) long         AVIS_CALL RegCreateKeyExW(uint64_t hKey, const AVIS_WCHAR* lpSubKey, AVIS_DWORD Reserved, AVIS_WCHAR* lpClass, AVIS_DWORD dwOptions, AVIS_DWORD samDesired, void* lpSecurityAttributes, uint64_t* phkResult, AVIS_DWORD* lpdwDisposition);
__declspec(dllimport) long         AVIS_CALL RegSetValueExW(uint64_t hKey, const AVIS_WCHAR* lpValueName, AVIS_DWORD Reserved, AVIS_DWORD dwType, const void* lpData, AVIS_DWORD cbData);
__declspec(dllimport) long         AVIS_CALL RegOpenKeyExW(uint64_t hKey, const AVIS_WCHAR* lpSubKey, AVIS_DWORD ulOptions, AVIS_DWORD samDesired, uint64_t* phkResult);
__declspec(dllimport) long         AVIS_CALL RegQueryValueExW(uint64_t hKey, const AVIS_WCHAR* lpValueName, AVIS_DWORD* lpReserved, AVIS_DWORD* lpType, void* lpData, AVIS_DWORD* lpcbData);
__declspec(dllimport) long         AVIS_CALL RegDeleteTreeW(uint64_t hKey, const AVIS_WCHAR* lpSubKey);
__declspec(dllimport) long         AVIS_CALL RegDeleteValueW(uint64_t hKey, const AVIS_WCHAR* lpValueName);
__declspec(dllimport) long         AVIS_CALL RegCloseKey(uint64_t hKey);
__declspec(dllimport) AVIS_BOOL    AVIS_CALL SetEnvironmentVariableW(const AVIS_WCHAR* lpName, const AVIS_WCHAR* lpValue);
__declspec(dllimport) AVIS_DWORD   AVIS_CALL GetEnvironmentVariableW(const AVIS_WCHAR* lpName, AVIS_WCHAR* lpBuffer, AVIS_DWORD nSize);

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

AVIS_REG_API int AVIS_CALL AvisReg_WriteStrW(uint64_t hRootKey, const AVIS_WCHAR* wSubKey, const AVIS_WCHAR* wValueName, const AVIS_WCHAR* wData) {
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

AVIS_REG_API int AVIS_CALL AvisReg_WriteDwordW(uint64_t hRootKey, const AVIS_WCHAR* wSubKey, const AVIS_WCHAR* wValueName, uint32_t dwData) {
    if (!wSubKey) return 0;
    uint64_t hKey = 0;
    AVIS_DWORD disp = 0;
    if (RegCreateKeyExW(hRootKey, wSubKey, 0, NULL, 0, 0x20006, NULL, &hKey, &disp) != 0 || !hKey) return 0;

    long st = RegSetValueExW(hKey, wValueName ? wValueName : L"", 0, 4, &dwData, sizeof(uint32_t));
    RegCloseKey(hKey);
    return (st == 0) ? 1 : 0;
}

AVIS_REG_API int AVIS_CALL AvisReg_ReadStrW(uint64_t hRootKey, const AVIS_WCHAR* wSubKey, const AVIS_WCHAR* wValueName, AVIS_WCHAR* outBuf, int maxChars) {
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

AVIS_REG_API int AVIS_CALL AvisReg_DeleteKeyW(uint64_t hRootKey, const AVIS_WCHAR* wSubKey) {
    if (!wSubKey) return 0;
    return (RegDeleteTreeW(hRootKey, wSubKey) == 0) ? 1 : 0;
}

// --- Windows File / URI / Startup Registration ---

AVIS_REG_API int AVIS_CALL AvisReg_RegisterFileAssocW(const AVIS_WCHAR* wExt, const AVIS_WCHAR* wProgId, const AVIS_WCHAR* wDescription, const AVIS_WCHAR* wExePath, const AVIS_WCHAR* wIconPath) {
    if (!wExt || !wProgId || !wExePath) return 0;

    AVIS_WCHAR extKey[260] = L"Software\\Classes\\";
    if (wExt[0] != L'.') AppendWideSafe(extKey, L".", 260);
    AppendWideSafe(extKey, wExt, 260);
    if (!AvisReg_WriteStrW(AVIS_HKEY_CURRENT_USER, extKey, L"", wProgId)) return 0;

    AVIS_WCHAR progKey[260] = L"Software\\Classes\\";
    AppendWideSafe(progKey, wProgId, 260);
    AvisReg_WriteStrW(AVIS_HKEY_CURRENT_USER, progKey, L"", wDescription ? wDescription : wProgId);

    if (wIconPath && wIconPath[0]) {
        AVIS_WCHAR iconKey[300] = { 0 };
        CopyWideSafe(iconKey, progKey, 300);
        AppendWideSafe(iconKey, L"\\DefaultIcon", 300);
        AvisReg_WriteStrW(AVIS_HKEY_CURRENT_USER, iconKey, L"", wIconPath);
    }

    AVIS_WCHAR cmdKey[300] = { 0 };
    CopyWideSafe(cmdKey, progKey, 300);
    AppendWideSafe(cmdKey, L"\\shell\\open\\command", 300);

    AVIS_WCHAR cmdVal[512] = L"\"";
    AppendWideSafe(cmdVal, wExePath, 512);
    AppendWideSafe(cmdVal, L"\" \"%1\"", 512);

    return AvisReg_WriteStrW(AVIS_HKEY_CURRENT_USER, cmdKey, L"", cmdVal);
}

AVIS_REG_API int AVIS_CALL AvisReg_RegisterUriProtocolW(const AVIS_WCHAR* wScheme, const AVIS_WCHAR* wDescription, const AVIS_WCHAR* wExePath) {
    if (!wScheme || !wExePath) return 0;

    AVIS_WCHAR baseKey[260] = L"Software\\Classes\\";
    AppendWideSafe(baseKey, wScheme, 260);

    AVIS_WCHAR descBuf[260] = L"URL:";
    AppendWideSafe(descBuf, wDescription ? wDescription : wScheme, 260);

    if (!AvisReg_WriteStrW(AVIS_HKEY_CURRENT_USER, baseKey, L"", descBuf)) return 0;
    AvisReg_WriteStrW(AVIS_HKEY_CURRENT_USER, baseKey, L"URL Protocol", L"");

    AVIS_WCHAR cmdKey[300] = { 0 };
    CopyWideSafe(cmdKey, baseKey, 300);
    AppendWideSafe(cmdKey, L"\\shell\\open\\command", 300);

    AVIS_WCHAR cmdVal[512] = L"\"";
    AppendWideSafe(cmdVal, wExePath, 512);
    AppendWideSafe(cmdVal, L"\" \"%1\"", 512);

    return AvisReg_WriteStrW(AVIS_HKEY_CURRENT_USER, cmdKey, L"", cmdVal);
}

AVIS_REG_API int AVIS_CALL AvisReg_RegisterStartupAppW(const AVIS_WCHAR* wAppName, const AVIS_WCHAR* wCmdLine, int enable) {
    if (!wAppName || !wAppName[0]) return 0;
    const AVIS_WCHAR* runKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";

    if (enable) return AvisReg_WriteStrW(AVIS_HKEY_CURRENT_USER, runKey, wAppName, wCmdLine);

    uint64_t hKey = 0;
    if (RegOpenKeyExW(AVIS_HKEY_CURRENT_USER, runKey, 0, 0x20006, &hKey) != 0 || !hKey) return 0;
    long st = RegDeleteValueW(hKey, wAppName);
    RegCloseKey(hKey);
    return (st == 0) ? 1 : 0;
}

// --- Environment Variables ---

AVIS_REG_API int AVIS_CALL AvisReg_SetEnvW(const AVIS_WCHAR* wVarName, const AVIS_WCHAR* wValue, int persistUser) {
    if (!wVarName || !wVarName[0]) return 0;
    int ok = SetEnvironmentVariableW(wVarName, wValue) ? 1 : 0;
    if (persistUser) {
        if (wValue) {
            AvisReg_WriteStrW(AVIS_HKEY_CURRENT_USER, L"Environment", wVarName, wValue);
        } else {
            uint64_t hKey = 0;
            if (RegOpenKeyExW(AVIS_HKEY_CURRENT_USER, L"Environment", 0, 0x20006, &hKey) == 0 && hKey) {
                RegDeleteValueW(hKey, wVarName);
                RegCloseKey(hKey);
            }
        }
    }
    return ok;
}

AVIS_REG_API int AVIS_CALL AvisReg_GetEnvW(const AVIS_WCHAR* wVarName, AVIS_WCHAR* outBuf, int maxChars) {
    if (!wVarName || !outBuf || maxChars <= 0) return 0;
    outBuf[0] = 0;
    return (int)GetEnvironmentVariableW(wVarName, outBuf, (AVIS_DWORD)maxChars);
}
