#define AVIS_INI_EXPORTS
#include "avis_ini.h"

// Native Win32 Profile Imports (kernel32.lib)
__declspec(dllimport) AVIS_DWORD AVIS_CALL GetPrivateProfileStringW(const AVIS_WCHAR* lpAppName, const AVIS_WCHAR* lpKeyName, const AVIS_WCHAR* lpDefault, AVIS_WCHAR* lpReturnedString, AVIS_DWORD nSize, const AVIS_WCHAR* lpFileName);
__declspec(dllimport) uint32_t   AVIS_CALL GetPrivateProfileIntW(const AVIS_WCHAR* lpAppName, const AVIS_WCHAR* lpKeyName, int32_t nDefault, const AVIS_WCHAR* lpFileName);
__declspec(dllimport) AVIS_BOOL  AVIS_CALL WritePrivateProfileStringW(const AVIS_WCHAR* lpAppName, const AVIS_WCHAR* lpKeyName, const AVIS_WCHAR* lpString, const AVIS_WCHAR* lpFileName);
__declspec(dllimport) AVIS_DWORD AVIS_CALL GetPrivateProfileSectionNamesW(AVIS_WCHAR* lpszReturnBuffer, AVIS_DWORD nSize, const AVIS_WCHAR* lpFileName);
__declspec(dllimport) AVIS_DWORD AVIS_CALL GetPrivateProfileSectionW(const AVIS_WCHAR* lpAppName, AVIS_WCHAR* lpReturnedString, AVIS_DWORD nSize, const AVIS_WCHAR* lpFileName);

static void FormatIntW(int32_t val, AVIS_WCHAR* outBuf) {
    AVIS_WCHAR tmp[24];
    int ti = 0, oi = 0;
    uint32_t u = (val < 0) ? (uint32_t)(-(int64_t)val) : (uint32_t)val;
    if (val < 0) outBuf[oi++] = L'-';
    if (u == 0) tmp[ti++] = L'0';
    while (u > 0) { tmp[ti++] = (AVIS_WCHAR)(L'0' + (u % 10)); u /= 10; }
    while (ti > 0) outBuf[oi++] = tmp[--ti];
    outBuf[oi] = 0;
}

AVIS_BOOL AVIS_CALL DllMain(AVIS_HANDLE hinstDLL, AVIS_DWORD fdwReason, void* lpvReserved) {
    (void)hinstDLL; (void)fdwReason; (void)lpvReserved;
    return 1;
}

AVIS_INI_API int AVIS_CALL AvisIni_ReadStrW(const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wSection, const AVIS_WCHAR* wKey, const AVIS_WCHAR* wDefault, AVIS_WCHAR* outBuf, int maxChars) {
    if (!wFilePath || !wSection || !wKey || !outBuf || maxChars <= 0) return 0;
    AVIS_WCHAR fullPath[260] = { 0 };
    AvisRoot_MakePathW(NULL, wFilePath, fullPath, 260);
    return (int)GetPrivateProfileStringW(wSection, wKey, wDefault ? wDefault : L"", outBuf, (AVIS_DWORD)maxChars, fullPath);
}

AVIS_INI_API int32_t AVIS_CALL AvisIni_ReadIntW(const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wSection, const AVIS_WCHAR* wKey, int32_t defaultVal) {
    if (!wFilePath || !wSection || !wKey) return defaultVal;
    AVIS_WCHAR fullPath[260] = { 0 };
    AvisRoot_MakePathW(NULL, wFilePath, fullPath, 260);
    return (int32_t)GetPrivateProfileIntW(wSection, wKey, defaultVal, fullPath);
}

AVIS_INI_API int AVIS_CALL AvisIni_WriteStrW(const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wSection, const AVIS_WCHAR* wKey, const AVIS_WCHAR* wValue) {
    if (!wFilePath || !wSection || !wKey) return 0;
    AVIS_WCHAR fullPath[260] = { 0 };
    AvisRoot_MakePathW(NULL, wFilePath, fullPath, 260);
    return WritePrivateProfileStringW(wSection, wKey, wValue ? wValue : L"", fullPath) ? 1 : 0;
}

AVIS_INI_API int AVIS_CALL AvisIni_WriteIntW(const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wSection, const AVIS_WCHAR* wKey, int32_t value) {
    AVIS_WCHAR numBuf[24] = { 0 };
    FormatIntW(value, numBuf);
    return AvisIni_WriteStrW(wFilePath, wSection, wKey, numBuf);
}

AVIS_INI_API int AVIS_CALL AvisIni_DeleteKeyW(const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wSection, const AVIS_WCHAR* wKey) {
    if (!wFilePath || !wSection || !wKey) return 0;
    AVIS_WCHAR fullPath[260] = { 0 };
    AvisRoot_MakePathW(NULL, wFilePath, fullPath, 260);
    return WritePrivateProfileStringW(wSection, wKey, NULL, fullPath) ? 1 : 0;
}

AVIS_INI_API int AVIS_CALL AvisIni_DeleteSectionW(const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wSection) {
    if (!wFilePath || !wSection) return 0;
    AVIS_WCHAR fullPath[260] = { 0 };
    AvisRoot_MakePathW(NULL, wFilePath, fullPath, 260);
    return WritePrivateProfileStringW(wSection, NULL, NULL, fullPath) ? 1 : 0;
}

AVIS_INI_API int AVIS_CALL AvisIni_ListSectionsW(const AVIS_WCHAR* wFilePath, AVIS_WCHAR* outBuf, int maxChars) {
    if (!wFilePath || !outBuf || maxChars <= 0) return 0;
    outBuf[0] = 0;

    AVIS_WCHAR fullPath[260] = { 0 };
    AvisRoot_MakePathW(NULL, wFilePath, fullPath, 260);

    AVIS_DWORD chars = GetPrivateProfileSectionNamesW(outBuf, (AVIS_DWORD)maxChars, fullPath);
    if (chars == 0) return 0;

    int count = 0;
    for (AVIS_DWORD i = 0; i < chars; i++) {
        if (outBuf[i] == 0) {
            if (i + 1 < chars && outBuf[i + 1] != 0) {
                outBuf[i] = L'\n';
            }
            count++;
        }
    }
    return count;
}

AVIS_INI_API int AVIS_CALL AvisIni_ListSectionKeysW(const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wSection, AVIS_WCHAR* outBuf, int maxChars) {
    if (!wFilePath || !wSection || !outBuf || maxChars <= 0) return 0;
    outBuf[0] = 0;

    AVIS_WCHAR fullPath[260] = { 0 };
    AvisRoot_MakePathW(NULL, wFilePath, fullPath, 260);

    AVIS_DWORD chars = GetPrivateProfileSectionW(wSection, outBuf, (AVIS_DWORD)maxChars, fullPath);
    if (chars == 0) return 0;

    int count = 0;
    for (AVIS_DWORD i = 0; i < chars; i++) {
        if (outBuf[i] == 0) {
            if (i + 1 < chars && outBuf[i + 1] != 0) {
                outBuf[i] = L'\n';
            }
            count++;
        }
    }
    return count;
}
