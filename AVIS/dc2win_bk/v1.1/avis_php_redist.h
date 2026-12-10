#ifndef AVIS_PHP_REDIST_H
#define AVIS_PHP_REDIST_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <objbase.h>
#include <shellapi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#pragma warning(push)
#pragma warning(disable : 4244 4267 4013)

#include "php.h"
#include "TSRM.h"
#include "php_main.h"
#include "php_variables.h"
#include "SAPI.h"
#include "zend_API.h"
#include "zend_compile.h"
#include "zend_execute.h"
#include "zend_exceptions.h"

#pragma warning(pop)

#ifdef ZTS
#include "TSRM.h"
#endif

#ifndef AVIS_EXPORT
#define AVIS_EXPORT __declspec(dllexport)
#endif

#ifndef AVIS_PHP_STREAM_CAP
#define AVIS_PHP_STREAM_CAP (1024 * 1024)
#endif

#ifndef AVIS_PHP_CDATA_CAP
#define AVIS_PHP_CDATA_CAP (4 * 1024 * 1024)
#endif

#pragma pack(push, 1)
typedef struct AVIS_BIN_HEADER {
    char     magic[8];        /* "AVISBIN1" */
    uint32_t origPathUtf8Len;
    uint32_t relCacheUtf8Len;
    uint32_t binDataLen;
} AVIS_BIN_HEADER;
#pragma pack(pop)

typedef struct AVIS_WIN_EVENT {
    uintptr_t hwnd;
    uint32_t  msg;
    uintptr_t wParam;
    intptr_t  lParam;
} AVIS_WIN_EVENT;

/* Shared runtime state & buffer APIs */
void         AvisPhp_StreamClear(void);
void         AvisPhp_StreamAppendUtf8(const char* str, size_t len);
size_t       AvisPhp_StreamGetLength(void);
const char*  AvisPhp_StreamGetBuffer(void);

int          AvisPhp_SetCData(const void* pData, unsigned int byteSize);
unsigned int AvisPhp_GetCData(void* outBuf, unsigned int maxBytes);

int          AvisPhp_CallConsoleExecute(const char* mode, const char* path, const char* name, const char* extension);

/* Engine & entry points */
int          Avis_RunEngine(int mode, const wchar_t* inFileW, const wchar_t* outFileW);
AVIS_EXPORT void CALLBACK Avis_EntryW(HWND hwnd, HINSTANCE hinst, LPWSTR lpszCmdLine, int nCmdShow);
AVIS_EXPORT void CALLBACK Avis_Entry(HWND hwnd, HINSTANCE hinst, LPSTR lpszCmdLine, int nCmdShow);
AVIS_EXPORT const char*   Avis_GetHostVersion(void);
AVIS_EXPORT int  CALLBACK Avis_FilterWndProc(HWND hwnd);
AVIS_EXPORT uintptr_t CALLBACK Avis_GetNativeWndProc(void);
AVIS_EXPORT int  CALLBACK Avis_PopWindowEvent(AVIS_WIN_EVENT* outEvt);
AVIS_EXPORT int CALLBACK Avis_PumpEvents(uint32_t waitMs);

#endif /* AVIS_PHP_REDIST_H */
