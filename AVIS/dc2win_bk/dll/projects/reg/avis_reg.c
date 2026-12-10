#define AVIS_REG_EXPORTS
#include <windows.h>
#include "avis_reg.h"

typedef uint64_t (AVIS_CALL *PFN_FG_LetEx)(FG_NAMESPACE ns, uint64_t id, size_t size);
typedef void     (AVIS_CALL *PFN_FG_SetEx)(FG_NAMESPACE ns, uint64_t id, void* src, size_t size);

static HKEY NormalizeRootKey(AVIS_INT_PTR hRoot) {
    uint32_t low = (uint32_t)(uintptr_t)hRoot;
    switch (low) {
        case 0x80000000U: return HKEY_CLASSES_ROOT;
        case 0x80000001U: return HKEY_CURRENT_USER;
        case 0x80000002U: return HKEY_LOCAL_MACHINE;
        case 0x80000003U: return HKEY_USERS;
        case 0x80000005U: return HKEY_CURRENT_CONFIG;
        default:          return (HKEY)(uintptr_t)hRoot;
    }
}

static void TrackRegKey(const AVIS_WCHAR* wSubKey) {
    if (!wSubKey || !wSubKey[0]) return;
    HMODULE hTrk = GetModuleHandleW(L"avis_tracker.dll");
    if (!hTrk) return;

    PFN_FG_LetEx pfnLetEx = (PFN_FG_LetEx)GetProcAddress(hTrk, "_FG_LetEx");
    PFN_FG_SetEx pfnSetEx = (PFN_FG_SetEx)GetProcAddress(hTrk, "_FG_SetEx");
    if (!pfnLetEx || !pfnSetEx) return;

    uint64_t hash = 0x5245470000000000ULL;
    for (const AVIS_WCHAR* p = wSubKey; *p; p++) {
        hash = (hash * 131ULL) ^ (uint64_t)(*p);
    }
    size_t bytes = (wcslen(wSubKey) + 1) * sizeof(AVIS_WCHAR);
    if (pfnLetEx(FG_NS_REG, hash, bytes)) {
        pfnSetEx(FG_NS_REG, hash, (void*)wSubKey, bytes);
    }
}

AVIS_REG_API int AVIS_CALL AvisReg_KeyExistsW(AVIS_INT_PTR hRoot, const AVIS_WCHAR* wSubKey) {
    if (!wSubKey || !wSubKey[0]) return 0;
    HKEY hKey = NULL;
    LONG rc = RegOpenKeyExW(NormalizeRootKey(hRoot), wSubKey, 0, KEY_READ, &hKey);
    if (rc == ERROR_SUCCESS && hKey) {
        RegCloseKey(hKey);
        return 1;
    }
    return 0;
}

AVIS_REG_API int AVIS_CALL AvisReg_WriteStrW(AVIS_INT_PTR hRoot, const AVIS_WCHAR* wSubKey, const AVIS_WCHAR* wValName, const AVIS_WCHAR* wData) {
    if (!wSubKey || !wSubKey[0]) return 0;
    HKEY hKey = NULL;
    LONG rc = RegCreateKeyExW(NormalizeRootKey(hRoot), wSubKey, 0, NULL, REG_OPTION_NON_VOLATILE, KEY_WRITE, NULL, &hKey, NULL);
    if (rc != ERROR_SUCCESS || !hKey) return 0;

    const AVIS_WCHAR* str = wData ? wData : L"";
    DWORD cbBytes = (DWORD)((wcslen(str) + 1) * sizeof(AVIS_WCHAR));
    rc = RegSetValueExW(hKey, (wValName && wValName[0]) ? wValName : NULL, 0, REG_SZ, (const BYTE*)str, cbBytes);
    RegCloseKey(hKey);

    if (rc == ERROR_SUCCESS) {
        TrackRegKey(wSubKey);
        return 1;
    }
    return 0;
}

AVIS_REG_API int AVIS_CALL AvisReg_ReadStrW(AVIS_INT_PTR hRoot, const AVIS_WCHAR* wSubKey, const AVIS_WCHAR* wValName, AVIS_WCHAR* outBuf, int maxChars) {
    if (!outBuf || maxChars <= 0) return 0;
    outBuf[0] = L'\0';
    if (!wSubKey || !wSubKey[0]) return 0;

    HKEY hKey = NULL;
    if (RegOpenKeyExW(NormalizeRootKey(hRoot), wSubKey, 0, KEY_READ, &hKey) != ERROR_SUCCESS || !hKey) return 0;

    DWORD dwType = 0;
    DWORD cbData = (DWORD)(maxChars * sizeof(AVIS_WCHAR));
    LONG rc = RegQueryValueExW(hKey, (wValName && wValName[0]) ? wValName : NULL, NULL, &dwType, (BYTE*)outBuf, &cbData);
    RegCloseKey(hKey);

    if (rc != ERROR_SUCCESS || (dwType != REG_SZ && dwType != REG_EXPAND_SZ)) {
        outBuf[0] = L'\0';
        return 0;
    }
    outBuf[maxChars - 1] = L'\0';
    return (int)wcslen(outBuf);
}

AVIS_REG_API int AVIS_CALL AvisReg_WriteDwordW(AVIS_INT_PTR hRoot, const AVIS_WCHAR* wSubKey, const AVIS_WCHAR* wValName, uint32_t dwVal) {
    if (!wSubKey || !wSubKey[0]) return 0;
    HKEY hKey = NULL;
    LONG rc = RegCreateKeyExW(NormalizeRootKey(hRoot), wSubKey, 0, NULL, REG_OPTION_NON_VOLATILE, KEY_WRITE, NULL, &hKey, NULL);
    if (rc != ERROR_SUCCESS || !hKey) return 0;

    DWORD val = (DWORD)dwVal;
    rc = RegSetValueExW(hKey, (wValName && wValName[0]) ? wValName : NULL, 0, REG_DWORD, (const BYTE*)&val, sizeof(DWORD));
    RegCloseKey(hKey);

    if (rc == ERROR_SUCCESS) {
        TrackRegKey(wSubKey);
        return 1;
    }
    return 0;
}

AVIS_REG_API uint32_t AVIS_CALL AvisReg_ReadDwordW(AVIS_INT_PTR hRoot, const AVIS_WCHAR* wSubKey, const AVIS_WCHAR* wValName, uint32_t defaultVal) {
    if (!wSubKey || !wSubKey[0]) return defaultVal;
    HKEY hKey = NULL;
    if (RegOpenKeyExW(NormalizeRootKey(hRoot), wSubKey, 0, KEY_READ, &hKey) != ERROR_SUCCESS || !hKey) return defaultVal;

    DWORD dwType = 0;
    DWORD dwVal  = defaultVal;
    DWORD cbData = sizeof(DWORD);
    LONG rc = RegQueryValueExW(hKey, (wValName && wValName[0]) ? wValName : NULL, NULL, &dwType, (BYTE*)&dwVal, &cbData);
    RegCloseKey(hKey);

    if (rc != ERROR_SUCCESS || dwType != REG_DWORD) return defaultVal;
    return (uint32_t)dwVal;
}

AVIS_REG_API int AVIS_CALL AvisReg_DeleteValueW(AVIS_INT_PTR hRoot, const AVIS_WCHAR* wSubKey, const AVIS_WCHAR* wValName) {
    if (!wSubKey || !wSubKey[0]) return 0;
    HKEY hKey = NULL;
    if (RegOpenKeyExW(NormalizeRootKey(hRoot), wSubKey, 0, KEY_SET_VALUE, &hKey) != ERROR_SUCCESS || !hKey) return 0;
    LONG rc = RegDeleteValueW(hKey, (wValName && wValName[0]) ? wValName : NULL);
    RegCloseKey(hKey);
    return rc == ERROR_SUCCESS ? 1 : 0;
}

AVIS_REG_API int AVIS_CALL AvisReg_DeleteKeyW(AVIS_INT_PTR hRoot, const AVIS_WCHAR* wSubKey) {
    if (!wSubKey || !wSubKey[0]) return 0;
    LONG rc = RegDeleteTreeW(NormalizeRootKey(hRoot), wSubKey);
    if (rc != ERROR_SUCCESS) {
        rc = RegDeleteKeyW(NormalizeRootKey(hRoot), wSubKey);
    }
    return rc == ERROR_SUCCESS ? 1 : 0;
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)hinstDLL; (void)fdwReason; (void)lpvReserved;
    return TRUE;
}
