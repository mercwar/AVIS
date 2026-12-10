#define AVIS_FIO_EXPORTS
#include "avis_fio.h"

#define AVIS_INVALID_HANDLE ((AVIS_HANDLE)(intptr_t)-1)

// Direct Win32 Imports (Resolved automatically via kernel32.lib & windows_hdr.dll)
__declspec(dllimport) AVIS_HANDLE AVIS_CALL CreateFileW(const AVIS_WCHAR* lpFileName, AVIS_DWORD dwDesiredAccess, AVIS_DWORD dwShareMode, void* lpSecurityAttributes, AVIS_DWORD dwCreationDisposition, AVIS_DWORD dwFlagsAndAttributes, AVIS_HANDLE hTemplateFile);
__declspec(dllimport) AVIS_BOOL   AVIS_CALL ReadFile(AVIS_HANDLE hFile, void* lpBuffer, AVIS_DWORD nNumberOfBytesToRead, AVIS_DWORD* lpNumberOfBytesRead, void* lpOverlapped);
__declspec(dllimport) AVIS_BOOL   AVIS_CALL WriteFile(AVIS_HANDLE hFile, const void* lpBuffer, AVIS_DWORD nNumberOfBytesToWrite, AVIS_DWORD* lpNumberOfBytesWritten, void* lpOverlapped);
__declspec(dllimport) AVIS_BOOL   AVIS_CALL CloseHandle(AVIS_HANDLE hObject);
__declspec(dllimport) AVIS_BOOL   AVIS_CALL GetFileSizeEx(AVIS_HANDLE hFile, uint64_t* lpFileSize);
__declspec(dllimport) AVIS_BOOL   AVIS_CALL SetFilePointerEx(AVIS_HANDLE hFile, int64_t liDistanceToMove, int64_t* lpNewFilePointer, AVIS_DWORD dwMoveMethod);
__declspec(dllimport) AVIS_DWORD  AVIS_CALL GetFileAttributesW(const AVIS_WCHAR* lpFileName);
__declspec(dllimport) AVIS_BOOL   AVIS_CALL DeleteFileW(const AVIS_WCHAR* lpFileName);
__declspec(dllimport) AVIS_HANDLE AVIS_CALL GetProcessHeap(void);
__declspec(dllimport) void*       AVIS_CALL HeapAlloc(AVIS_HANDLE hHeap, AVIS_DWORD dwFlags, size_t dwBytes);
__declspec(dllimport) AVIS_BOOL   AVIS_CALL HeapFree(AVIS_HANDLE hHeap, AVIS_DWORD dwFlags, void* lpMem);

static void CopyWideSafe(AVIS_WCHAR* dst, const AVIS_WCHAR* src, size_t maxChars) {
    if (!dst || maxChars == 0) return;
    if (!src) { dst[0] = 0; return; }
    size_t i = 0;
    while (i < maxChars - 1 && src[i]) { dst[i] = src[i]; i++; }
    dst[i] = 0;
}

AVIS_BOOL AVIS_CALL DllMain(AVIS_HANDLE hinstDLL, AVIS_DWORD fdwReason, void* lpvReserved) {
    (void)hinstDLL; (void)fdwReason; (void)lpvReserved;
    return 1;
}

// --- Tracked Handle-Based File Operations ---

AVIS_FIO_API AVIS_FILE_HANDLE AVIS_CALL AvisFio_OpenReadW(const AVIS_WCHAR* wFilePath) {
    if (!wFilePath || !wFilePath[0]) return 0;

    // GENERIC_READ (0x80000000), FILE_SHARE_READ (1), OPEN_EXISTING (3), FILE_ATTRIBUTE_NORMAL (0x80)
    AVIS_HANDLE hFile = CreateFileW(wFilePath, 0x80000000U, 1, NULL, 3, 0x80, NULL);
    if (!hFile || hFile == AVIS_INVALID_HANDLE) return 0;

    uint64_t size = 0;
    GetFileSizeEx(hFile, &size);

    uint64_t id = (uint64_t)(uintptr_t)hFile;
    AVIS_FIO_RECORD rec;
    for (size_t i = 0; i < sizeof(rec); i++) ((uint8_t*)&rec)[i] = 0;
    rec.hWin32File = id;
    rec.fileSize   = size;
    rec.accessMode = 1;
    rec.isOpen     = 1;
    CopyWideSafe(rec.filePath, wFilePath, 260);

    _FG_SetEx(FG_NS_KERNEL, id, &rec, sizeof(AVIS_FIO_RECORD));
    return id;
}

AVIS_FIO_API AVIS_FILE_HANDLE AVIS_CALL AvisFio_OpenWriteW(const AVIS_WCHAR* wFilePath, int appendMode) {
    if (!wFilePath || !wFilePath[0]) return 0;

    // GENERIC_WRITE (0x40000000), OPEN_ALWAYS (4) for append, CREATE_ALWAYS (2) for overwrite
    AVIS_DWORD disp = appendMode ? 4 : 2;
    AVIS_HANDLE hFile = CreateFileW(wFilePath, 0x40000000U, 1, NULL, disp, 0x80, NULL);
    if (!hFile || hFile == AVIS_INVALID_HANDLE) return 0;

    if (appendMode) {
        SetFilePointerEx(hFile, 0, NULL, 2); // FILE_END = 2
    }

    uint64_t size = 0;
    GetFileSizeEx(hFile, &size);

    uint64_t id = (uint64_t)(uintptr_t)hFile;
    AVIS_FIO_RECORD rec;
    for (size_t i = 0; i < sizeof(rec); i++) ((uint8_t*)&rec)[i] = 0;
    rec.hWin32File = id;
    rec.fileSize   = size;
    rec.accessMode = 2;
    rec.isOpen     = 1;
    CopyWideSafe(rec.filePath, wFilePath, 260);

    _FG_SetEx(FG_NS_KERNEL, id, &rec, sizeof(AVIS_FIO_RECORD));
    return id;
}

AVIS_FIO_API uint64_t AVIS_CALL AvisFio_GetSize(AVIS_FILE_HANDLE hFile) {
    if (!hFile) return 0;
    uint64_t size = 0;
    GetFileSizeEx((AVIS_HANDLE)(uintptr_t)hFile, &size);
    return size;
}

AVIS_FIO_API uint32_t AVIS_CALL AvisFio_ReadBytes(AVIS_FILE_HANDLE hFile, void* outBuf, uint32_t bytesToRead) {
    if (!hFile || !outBuf || bytesToRead == 0) return 0;
    AVIS_DWORD bytesRead = 0;
    if (!ReadFile((AVIS_HANDLE)(uintptr_t)hFile, outBuf, bytesToRead, &bytesRead, NULL)) return 0;
    return bytesRead;
}

AVIS_FIO_API uint32_t AVIS_CALL AvisFio_WriteBytes(AVIS_FILE_HANDLE hFile, const void* inBuf, uint32_t bytesToWrite) {
    if (!hFile || !inBuf || bytesToWrite == 0) return 0;
    AVIS_DWORD bytesWritten = 0;
    if (!WriteFile((AVIS_HANDLE)(uintptr_t)hFile, inBuf, bytesToWrite, &bytesWritten, NULL)) return 0;

    AVIS_FIO_RECORD* rec = (AVIS_FIO_RECORD*)_FG_GetEx(FG_NS_KERNEL, hFile);
    if (rec) {
        GetFileSizeEx((AVIS_HANDLE)(uintptr_t)hFile, &rec->fileSize);
    }
    return bytesWritten;
}

AVIS_FIO_API int AVIS_CALL AvisFio_Close(AVIS_FILE_HANDLE hFile) {
    if (!hFile) return 0;
    _FG_DelEx(FG_NS_KERNEL, hFile);
    return CloseHandle((AVIS_HANDLE)(uintptr_t)hFile) ? 1 : 0;
}

// --- High-Level Whole-File Helpers ---

AVIS_FIO_API char* AVIS_CALL AvisFio_ReadAllUtf8W(const AVIS_WCHAR* wFilePath, uint32_t* outBytes) {
    if (outBytes) *outBytes = 0;
    AVIS_FILE_HANDLE hFile = AvisFio_OpenReadW(wFilePath);
    if (!hFile) return NULL;

    uint64_t fSize = AvisFio_GetSize(hFile);
    if (fSize > 0x7FFFFFF0ULL) {
        AvisFio_Close(hFile);
        return NULL;
    }

    uint32_t len = (uint32_t)fSize;
    char* buf = (char*)HeapAlloc(GetProcessHeap(), 0x08, (size_t)len + 1);
    if (!buf) {
        AvisFio_Close(hFile);
        return NULL;
    }

    uint32_t actual = 0;
    if (len > 0) {
        actual = AvisFio_ReadBytes(hFile, buf, len);
    }
    buf[actual] = '\0';
    AvisFio_Close(hFile);

    if (outBytes) *outBytes = actual;
    return buf;
}

AVIS_FIO_API void AVIS_CALL AvisFio_FreeBuffer(void* ptr) {
    if (ptr) HeapFree(GetProcessHeap(), 0, ptr);
}

AVIS_FIO_API int AVIS_CALL AvisFio_ReadAllWideW(const AVIS_WCHAR* wFilePath, AVIS_WCHAR* outWideBuf, int maxChars) {
    if (!outWideBuf || maxChars <= 0) return 0;
    outWideBuf[0] = 0;

    uint32_t byteLen = 0;
    char* utf8 = AvisFio_ReadAllUtf8W(wFilePath, &byteLen);
    if (!utf8) return 0;

    int chars = AvisRoot_Utf8ToWide(utf8, outWideBuf, maxChars);
    AvisFio_FreeBuffer(utf8);
    return (chars > 0) ? (chars - 1) : 0;
}

AVIS_FIO_API int AVIS_CALL AvisFio_WriteAllUtf8W(const AVIS_WCHAR* wFilePath, const char* utf8Data, uint32_t byteLen) {
    if (!wFilePath) return 0;
    AVIS_FILE_HANDLE hFile = AvisFio_OpenWriteW(wFilePath, 0);
    if (!hFile) return 0;

    uint32_t len = byteLen;
    if (len == 0 && utf8Data) {
        while (utf8Data[len]) len++;
    }

    int ok = 1;
    if (len > 0 && utf8Data) {
        uint32_t written = AvisFio_WriteBytes(hFile, utf8Data, len);
        ok = (written == len) ? 1 : 0;
    }
    AvisFio_Close(hFile);
    return ok;
}

AVIS_FIO_API int AVIS_CALL AvisFio_WriteAllWideW(const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wText) {
    if (!wFilePath) return 0;
    if (!wText || !wText[0]) return AvisFio_WriteAllUtf8W(wFilePath, "", 0);

    size_t wLen = 0;
    while (wText[wLen]) wLen++;
    int maxUtf8 = (int)((wLen + 1) * 4);

    AVIS_HANDLE heap = GetProcessHeap();
    char* utf8Buf = (char*)HeapAlloc(heap, 0x08, (size_t)maxUtf8);
    if (!utf8Buf) return 0;

    int bytes = AvisRoot_WideToUtf8(wText, utf8Buf, maxUtf8);
    int ok = 0;
    if (bytes > 0) {
        ok = AvisFio_WriteAllUtf8W(wFilePath, utf8Buf, (uint32_t)(bytes - 1));
    }
    HeapFree(heap, 0, utf8Buf);
    return ok;
}

// --- Path & Tracker Query Helpers ---

AVIS_FIO_API int AVIS_CALL AvisFio_FileExistsW(const AVIS_WCHAR* wFilePath) {
    if (!wFilePath || !wFilePath[0]) return 0;
    AVIS_DWORD attr = GetFileAttributesW(wFilePath);
    return (attr != 0xFFFFFFFFU && (attr & 0x10U) == 0) ? 1 : 0;
}

AVIS_FIO_API int AVIS_CALL AvisFio_DeleteFileW(const AVIS_WCHAR* wFilePath) {
    if (!wFilePath || !wFilePath[0]) return 0;
    return DeleteFileW(wFilePath) ? 1 : 0;
}

AVIS_FIO_API int AVIS_CALL AvisFio_GetTrackedRecord(AVIS_FILE_HANDLE hFile, AVIS_FIO_RECORD* outRec) {
    if (!hFile || !outRec) return 0;
    AVIS_FIO_RECORD* rec = (AVIS_FIO_RECORD*)_FG_GetEx(FG_NS_KERNEL, hFile);
    if (!rec) return 0;
    *outRec = *rec;
    return 1;
}
