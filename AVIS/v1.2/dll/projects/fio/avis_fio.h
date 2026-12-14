#ifndef AVIS_FIO_H
#define AVIS_FIO_H

#include "avis_root.h"
#include "avis_tracker.h"

#if defined(AVIS_FIO_EXPORTS)
  #define AVIS_FIO_API __declspec(dllexport)
#else
  #define AVIS_FIO_API __declspec(dllimport)
#endif

typedef uint64_t AVIS_FILE_HANDLE;

typedef struct _AVIS_FIO_RECORD {
    uint64_t   hWin32File;
    uint64_t   fileSize;
    uint32_t   accessMode;     // 1 = Read, 2 = Write, 3 = ReadWrite
    uint32_t   isOpen;
    AVIS_WCHAR filePath[260];
} AVIS_FIO_RECORD;

#ifdef __cplusplus
extern "C" {
#endif

// Tracked Handle-Based File Operations (Registers HANDLE in avis_tracker FG_NS_KERNEL)
AVIS_FIO_API AVIS_FILE_HANDLE AVIS_CALL AvisFio_OpenReadW(const AVIS_WCHAR* wFilePath);
AVIS_FIO_API AVIS_FILE_HANDLE AVIS_CALL AvisFio_OpenWriteW(const AVIS_WCHAR* wFilePath, int appendMode);
AVIS_FIO_API uint64_t         AVIS_CALL AvisFio_GetSize(AVIS_FILE_HANDLE hFile);
AVIS_FIO_API uint32_t         AVIS_CALL AvisFio_ReadBytes(AVIS_FILE_HANDLE hFile, void* outBuf, uint32_t bytesToRead);
AVIS_FIO_API uint32_t         AVIS_CALL AvisFio_WriteBytes(AVIS_FILE_HANDLE hFile, const void* inBuf, uint32_t bytesToWrite);
AVIS_FIO_API int              AVIS_CALL AvisFio_Close(AVIS_FILE_HANDLE hFile);

// High-Level Whole-File Helpers
AVIS_FIO_API char*            AVIS_CALL AvisFio_ReadAllUtf8W(const AVIS_WCHAR* wFilePath, uint32_t* outBytes);
AVIS_FIO_API void             AVIS_CALL AvisFio_FreeBuffer(void* ptr);
AVIS_FIO_API int              AVIS_CALL AvisFio_ReadAllWideW(const AVIS_WCHAR* wFilePath, AVIS_WCHAR* outWideBuf, int maxChars);
AVIS_FIO_API int              AVIS_CALL AvisFio_WriteAllUtf8W(const AVIS_WCHAR* wFilePath, const char* utf8Data, uint32_t byteLen);
AVIS_FIO_API int              AVIS_CALL AvisFio_WriteAllWideW(const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wText);

// Path & Tracker Query Helpers
AVIS_FIO_API int              AVIS_CALL AvisFio_FileExistsW(const AVIS_WCHAR* wFilePath);
AVIS_FIO_API int              AVIS_CALL AvisFio_DeleteFileW(const AVIS_WCHAR* wFilePath);
AVIS_FIO_API int              AVIS_CALL AvisFio_GetTrackedRecord(AVIS_FILE_HANDLE hFile, AVIS_FIO_RECORD* outRec);

#ifdef __cplusplus
}
#endif

#endif // AVIS_FIO_H
