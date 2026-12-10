#define AVIS_ROOT_EXPORTS
#include "avis_root.h"

#define AVIS_INVALID_HANDLE ((AVIS_HANDLE)(intptr_t)-1)

// Direct Win32 Disk & String Imports (kernel32.lib)
__declspec(dllimport) AVIS_DWORD  AVIS_CALL GetModuleFileNameW(AVIS_HANDLE hModule, AVIS_WCHAR* lpFilename, AVIS_DWORD nSize);
__declspec(dllimport) AVIS_DWORD  AVIS_CALL GetCurrentDirectoryW(AVIS_DWORD nBufferLength, AVIS_WCHAR* lpBuffer);
__declspec(dllimport) AVIS_BOOL   AVIS_CALL SetCurrentDirectoryW(const AVIS_WCHAR* lpPathName);
__declspec(dllimport) AVIS_DWORD  AVIS_CALL GetFullPathNameW(const AVIS_WCHAR* lpFileName, AVIS_DWORD nBufferLength, AVIS_WCHAR* lpBuffer, AVIS_WCHAR** lpFilePart);
__declspec(dllimport) AVIS_BOOL   AVIS_CALL CreateDirectoryW(const AVIS_WCHAR* lpPathName, void* lpSecurityAttributes);
__declspec(dllimport) AVIS_DWORD  AVIS_CALL GetFileAttributesW(const AVIS_WCHAR* lpFileName);
__declspec(dllimport) AVIS_HANDLE AVIS_CALL FindFirstFileW(const AVIS_WCHAR* lpFileName, void* lpFindFileData);
__declspec(dllimport) AVIS_BOOL   AVIS_CALL FindNextFileW(AVIS_HANDLE hFindFile, void* lpFindFileData);
__declspec(dllimport) AVIS_BOOL   AVIS_CALL FindClose(AVIS_HANDLE hFindFile);
__declspec(dllimport) int         AVIS_CALL MultiByteToWideChar(uint32_t CodePage, AVIS_DWORD dwFlags, const char* lpMultiByteStr, int cbMultiByte, AVIS_WCHAR* lpWideCharStr, int cchWideChar);
__declspec(dllimport) int         AVIS_CALL WideCharToMultiByte(uint32_t CodePage, AVIS_DWORD dwFlags, const AVIS_WCHAR* lpWideCharStr, int cchWideChar, char* lpMultiByteStr, int cbMultiByte, const char* lpDefaultChar, AVIS_BOOL* lpUsedDefaultChar);

static AVIS_HANDLE g_hSelfDll = NULL;
static AVIS_WCHAR  g_RootDir[260] = { 0 };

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

static void ResolveRootFromModule(void) {
    GetModuleFileNameW(g_hSelfDll, g_RootDir, 260);
    size_t len = WideLen(g_RootDir);
    while (len > 0) {
        len--;
        if (g_RootDir[len] == L'\\' || g_RootDir[len] == L'/') {
            g_RootDir[len] = 0;
            break;
        }
    }

    /* Strip trailing "\ext" if avis_root.dll resides inside <AVIS_ROOT>\ext\ */
    if (len >= 4) {
        const AVIS_WCHAR* tail = g_RootDir + (len - 4);
        if ((tail[0] == L'\\' || tail[0] == L'/') &&
            (tail[1] == L'e' || tail[1] == L'E') &&
            (tail[2] == L'x' || tail[2] == L'X') &&
            (tail[3] == L't' || tail[3] == L'T')) {
            g_RootDir[len - 4] = 0;
        }
    }
}

AVIS_BOOL AVIS_CALL DllMain(AVIS_HANDLE hinstDLL, AVIS_DWORD fdwReason, void* lpvReserved) {
    (void)lpvReserved;
    if (fdwReason == 1) { // DLL_PROCESS_ATTACH
        g_hSelfDll = hinstDLL;
        ResolveRootFromModule();
    }
    return 1;
}

AVIS_ROOT_API int AVIS_CALL AvisRoot_GetRootDirW(AVIS_WCHAR* outBuf, int maxChars) {
    if (!outBuf || maxChars <= 0) return 0;
    if (g_RootDir[0] == 0) {
        ResolveRootFromModule();
    }
    CopyWideSafe(outBuf, g_RootDir, (size_t)maxChars);
    return (int)WideLen(outBuf);
}

AVIS_ROOT_API int AVIS_CALL AvisRoot_GetWorkDirW(AVIS_WCHAR* outBuf, int maxChars) {
    if (!outBuf || maxChars <= 0) return 0;
    outBuf[0] = 0;
    return (int)GetCurrentDirectoryW((AVIS_DWORD)maxChars, outBuf);
}

AVIS_ROOT_API int AVIS_CALL AvisRoot_SetWorkDirW(const AVIS_WCHAR* wDir) {
    if (!wDir || !wDir[0]) return 0;
    return SetCurrentDirectoryW(wDir) ? 1 : 0;
}

AVIS_ROOT_API int AVIS_CALL AvisRoot_MakePathW(const AVIS_WCHAR* wBase, const AVIS_WCHAR* wSub, AVIS_WCHAR* outBuf, int maxChars) {
    if (!outBuf || maxChars <= 0) return 0;
    outBuf[0] = 0;

    AVIS_WCHAR combined[260] = { 0 };
    if (wBase && wBase[0]) {
        CopyWideSafe(combined, wBase, 260);
    } else {
        AvisRoot_GetWorkDirW(combined, 260);
    }

    if (wSub && wSub[0]) {
        size_t len = WideLen(combined);
        if (len > 0 && combined[len - 1] != L'\\' && combined[len - 1] != L'/') {
            AppendWideSafe(combined, L"\\", 260);
        }
        const AVIS_WCHAR* sub = (wSub[0] == L'\\' || wSub[0] == L'/') ? (wSub + 1) : wSub;
        AppendWideSafe(combined, sub, 260);
    }

    if (GetFullPathNameW(combined, (AVIS_DWORD)maxChars, outBuf, NULL) == 0) {
        CopyWideSafe(outBuf, combined, (size_t)maxChars);
    }
    return (int)WideLen(outBuf);
}

AVIS_ROOT_API int AVIS_CALL AvisRoot_DirExistsW(const AVIS_WCHAR* wDirPath) {
    if (!wDirPath || !wDirPath[0]) return 0;
    AVIS_DWORD attr = GetFileAttributesW(wDirPath);
    return (attr != 0xFFFFFFFFU && (attr & 0x10U) != 0) ? 1 : 0;
}

AVIS_ROOT_API int AVIS_CALL AvisRoot_EnsureDirW(const AVIS_WCHAR* wDirPath) {
    if (!wDirPath || !wDirPath[0]) return 0;
    if (AvisRoot_DirExistsW(wDirPath)) return 1;

    AVIS_WCHAR buf[260] = { 0 };
    CopyWideSafe(buf, wDirPath, 260);

    for (size_t i = 0; buf[i]; i++) {
        if ((buf[i] == L'\\' || buf[i] == L'/') && i > 2) {
            AVIS_WCHAR saved = buf[i];
            buf[i] = 0;
            if (!AvisRoot_DirExistsW(buf)) {
                CreateDirectoryW(buf, NULL);
            }
            buf[i] = saved;
        }
    }
    if (!AvisRoot_DirExistsW(buf)) {
        CreateDirectoryW(buf, NULL);
    }
    return AvisRoot_DirExistsW(buf);
}

// Lists folder contents separated by newlines ("\n"), appending "\" to subdirectories
AVIS_ROOT_API int AVIS_CALL AvisRoot_ListFolderW(const AVIS_WCHAR* wDirPath, const AVIS_WCHAR* wPattern, AVIS_WCHAR* outBuf, int maxChars) {
    if (!outBuf || maxChars <= 0) return 0;
    outBuf[0] = 0;

    AVIS_WCHAR searchPath[260] = { 0 };
    const AVIS_WCHAR* pat = (wPattern && wPattern[0]) ? wPattern : L"*";
    AvisRoot_MakePathW(wDirPath, pat, searchPath, 260);

    // WIN32_FIND_DATAW is 592 bytes on Windows; cFileName starts at byte offset 44, dwFileAttributes at offset 0
    uint8_t findData[600] = { 0 };
    AVIS_HANDLE hFind = FindFirstFileW(searchPath, findData);
    if (!hFind || hFind == AVIS_INVALID_HANDLE) return 0;

    int count = 0;
    do {
        AVIS_DWORD attr = *(AVIS_DWORD*)(findData + 0);
        const AVIS_WCHAR* name = (const AVIS_WCHAR*)(findData + 44);

        if (name[0] == L'.' && (name[1] == 0 || (name[1] == L'.' && name[2] == 0))) {
            continue;
        }

        if (count > 0) AppendWideSafe(outBuf, L"\n", (size_t)maxChars);
        AppendWideSafe(outBuf, name, (size_t)maxChars);
        if (attr & 0x10U) { // FILE_ATTRIBUTE_DIRECTORY
            AppendWideSafe(outBuf, L"\\", (size_t)maxChars);
        }
        count++;
    } while (FindNextFileW(hFind, findData));

    FindClose(hFind);
    return count;
}

AVIS_ROOT_API int AVIS_CALL AvisRoot_Utf8ToWide(const char* utf8, AVIS_WCHAR* outWide, int maxChars) {
    if (!outWide || maxChars <= 0) return 0;
    outWide[0] = 0;
    if (!utf8 || !utf8[0]) return 1;
    return MultiByteToWideChar(65001, 0, utf8, -1, outWide, maxChars);
}

AVIS_ROOT_API int AVIS_CALL AvisRoot_WideToUtf8(const AVIS_WCHAR* wide, char* outUtf8, int maxBytes) {
    if (!outUtf8 || maxBytes <= 0) return 0;
    outUtf8[0] = 0;
    if (!wide || !wide[0]) return 1;
    return WideCharToMultiByte(65001, 0, wide, -1, outUtf8, maxBytes, NULL, NULL);
}
