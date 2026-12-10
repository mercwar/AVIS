#include "avis_internal.h"

void EnsureParentDirectoriesW(const wchar_t* fullFilePathW) {
    if (!fullFilePathW || fullFilePathW[0] == L'\0') return;
    wchar_t dirBuf[MAX_PATH] = {0};
    wcsncpy_s(dirBuf, MAX_PATH, fullFilePathW, _TRUNCATE);

    for (wchar_t* p = dirBuf + 3; *p != L'\0'; p++) {
        if (*p == L'\\' || *p == L'/') {
            wchar_t saved = *p;
            *p = L'\0';
            CreateDirectoryW(dirBuf, NULL);
            *p = saved;
        }
    }
}

void ClearCacheBinsRecursiveW(const wchar_t* dirW) {
    if (!dirW || dirW[0] == L'\0') return;
    wchar_t pattern[MAX_PATH] = {0};
    _snwprintf_s(pattern, MAX_PATH, _TRUNCATE, L"%s\\*", dirW);

    WIN32_FIND_DATAW fd;
    HANDLE hFind = FindFirstFileW(pattern, &fd);
    if (hFind == INVALID_HANDLE_VALUE) return;

    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        wchar_t full[MAX_PATH] = {0};
        _snwprintf_s(full, MAX_PATH, _TRUNCATE, L"%s\\%s", dirW, fd.cFileName);

        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            ClearCacheBinsRecursiveW(full);
        } else {
            size_t len = wcslen(fd.cFileName);
            if (len > 4 && _wcsicmp(fd.cFileName + len - 4, L".bin") == 0) {
                DeleteFileW(full);
            }
        }
    } while (FindNextFileW(hFind, &fd));

    FindClose(hFind);
}

int FindAnyBinRecursiveW(const wchar_t* dirW, wchar_t* outBinW) {
    if (!dirW || !outBinW) return 0;
    wchar_t pattern[MAX_PATH] = {0};
    _snwprintf_s(pattern, MAX_PATH, _TRUNCATE, L"%s\\*", dirW);

    WIN32_FIND_DATAW fd;
    HANDLE hFind = FindFirstFileW(pattern, &fd);
    if (hFind == INVALID_HANDLE_VALUE) return 0;

    int found = 0;
    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        wchar_t full[MAX_PATH] = {0};
        _snwprintf_s(full, MAX_PATH, _TRUNCATE, L"%s\\%s", dirW, fd.cFileName);

        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (FindAnyBinRecursiveW(full, outBinW)) {
                found = 1;
                break;
            }
        } else {
            size_t len = wcslen(fd.cFileName);
            if (len > 4 && _wcsicmp(fd.cFileName + len - 4, L".bin") == 0) {
                wcsncpy_s(outBinW, MAX_PATH, full, _TRUNCATE);
                found = 1;
                break;
            }
        }
    } while (FindNextFileW(hFind, &fd));

    FindClose(hFind);
    return found;
}

int PackageBinFileW(const wchar_t* srcScriptW, const wchar_t* cacheDirW, const wchar_t* rawCacheBinW, const wchar_t* outBinW) {
    HANDLE hIn = CreateFileW(rawCacheBinW, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hIn == INVALID_HANDLE_VALUE) return 0;

    DWORD binSize = GetFileSize(hIn, NULL);
    if (binSize == INVALID_FILE_SIZE || binSize == 0) {
        CloseHandle(hIn);
        return 0;
    }

    uint8_t* binBuf = (uint8_t*)HeapAlloc(GetProcessHeap(), 0, binSize);
    if (!binBuf) {
        CloseHandle(hIn);
        return 0;
    }

    DWORD bytesRead = 0;
    if (!ReadFile(hIn, binBuf, binSize, &bytesRead, NULL) || bytesRead == 0) {
        HeapFree(GetProcessHeap(), 0, binBuf);
        CloseHandle(hIn);
        return 0;
    }
    CloseHandle(hIn);

    const wchar_t* relStartW = rawCacheBinW;
    size_t cachePrefixLen = wcslen(cacheDirW);
    if (_wcsnicmp(rawCacheBinW, cacheDirW, cachePrefixLen) == 0) {
        relStartW = rawCacheBinW + cachePrefixLen;
        while (*relStartW == L'\\' || *relStartW == L'/') relStartW++;
    }

    char origUtf8[MAX_PATH * 3] = {0};
    char relUtf8[MAX_PATH * 3]  = {0};
    int origLen = WideCharToMultiByte(CP_UTF8, 0, srcScriptW, -1, origUtf8, sizeof(origUtf8), NULL, NULL);
    int relLen  = WideCharToMultiByte(CP_UTF8, 0, relStartW,  -1, relUtf8,  sizeof(relUtf8),  NULL, NULL);
    if (origLen > 0) origLen -= 1;
    if (relLen  > 0) relLen  -= 1;

    AVIS_BIN_HEADER hdr;
    memcpy(hdr.magic, "AVISBIN1", 8);
    hdr.origPathUtf8Len = (uint32_t)origLen;
    hdr.relCacheUtf8Len = (uint32_t)relLen;
    hdr.binDataLen      = (uint32_t)bytesRead;

    EnsureParentDirectoriesW(outBinW);
    HANDLE hOut = CreateFileW(outBinW, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hOut == INVALID_HANDLE_VALUE) {
        HeapFree(GetProcessHeap(), 0, binBuf);
        return 0;
    }

    DWORD wr = 0;
    WriteFile(hOut, &hdr, sizeof(hdr), &wr, NULL);
    WriteFile(hOut, origUtf8, (DWORD)origLen, &wr, NULL);
    WriteFile(hOut, relUtf8,  (DWORD)relLen,  &wr, NULL);
    WriteFile(hOut, binBuf,   bytesRead,      &wr, NULL);
    CloseHandle(hOut);

    HeapFree(GetProcessHeap(), 0, binBuf);
    return 1;
}

int UnpackBinToCacheW(const wchar_t* inBinW, wchar_t* outOrigScriptW) {
    HANDLE hIn = CreateFileW(inBinW, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hIn == INVALID_HANDLE_VALUE) return 0;

    AVIS_BIN_HEADER hdr;
    DWORD rd = 0;
    if (!ReadFile(hIn, &hdr, sizeof(hdr), &rd, NULL) || rd != sizeof(hdr) || memcmp(hdr.magic, "AVISBIN1", 8) != 0) {
        CloseHandle(hIn);
        return 0;
    }

    char origUtf8[MAX_PATH * 3] = {0};
    char relUtf8[MAX_PATH * 3]  = {0};
    if (hdr.origPathUtf8Len >= sizeof(origUtf8) || hdr.relCacheUtf8Len >= sizeof(relUtf8) || hdr.binDataLen == 0) {
        CloseHandle(hIn);
        return 0;
    }

    if (!ReadFile(hIn, origUtf8, hdr.origPathUtf8Len, &rd, NULL) || rd != hdr.origPathUtf8Len) {
        CloseHandle(hIn);
        return 0;
    }
    origUtf8[hdr.origPathUtf8Len] = '\0';

    if (!ReadFile(hIn, relUtf8, hdr.relCacheUtf8Len, &rd, NULL) || rd != hdr.relCacheUtf8Len) {
        CloseHandle(hIn);
        return 0;
    }
    relUtf8[hdr.relCacheUtf8Len] = '\0';

    wchar_t relCacheW[MAX_PATH] = {0};
    MultiByteToWideChar(CP_UTF8, 0, origUtf8, -1, outOrigScriptW, MAX_PATH);
    MultiByteToWideChar(CP_UTF8, 0, relUtf8,  -1, relCacheW,      MAX_PATH);

    uint8_t* binBuf = (uint8_t*)HeapAlloc(GetProcessHeap(), 0, hdr.binDataLen);
    if (!binBuf) {
        CloseHandle(hIn);
        return 0;
    }

    if (!ReadFile(hIn, binBuf, hdr.binDataLen, &rd, NULL) || rd != hdr.binDataLen) {
        HeapFree(GetProcessHeap(), 0, binBuf);
        CloseHandle(hIn);
        return 0;
    }
    CloseHandle(hIn);

    wchar_t targetCacheBinW[MAX_PATH] = {0};
    _snwprintf_s(targetCacheBinW, MAX_PATH, _TRUNCATE, L"%s\\cache\\%s", Avis_GetExtDir(), relCacheW);
    EnsureParentDirectoriesW(targetCacheBinW);

    HANDLE hOut = CreateFileW(targetCacheBinW, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hOut == INVALID_HANDLE_VALUE) {
        HeapFree(GetProcessHeap(), 0, binBuf);
        return 0;
    }

    DWORD wr = 0;
    WriteFile(hOut, binBuf, rd, &wr, NULL);
    CloseHandle(hOut);

    HeapFree(GetProcessHeap(), 0, binBuf);
    return 1;
}