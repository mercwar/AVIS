#ifndef AVIS_CSV_H
#define AVIS_CSV_H

#include "avis_root.h"
#include "avis_tracker.h"
#include "avis_fio.h"

#ifndef FG_NAMESPACE_DEFINED
#define FG_NAMESPACE_DEFINED
typedef enum _FG_NAMESPACE {
    FG_NS_USER   = 0,
    FG_NS_KERNEL = 1,
    FG_NS_GDI    = 2,
    FG_NS_REG    = 3,
    FG_NS_MODULE = 4,
    FG_NS_ID64   = 5
} FG_NAMESPACE;

__declspec(dllimport) void AVIS_CALL _FG_SetEx(FG_NAMESPACE ns, uint64_t id, void* src, size_t size);
__declspec(dllimport) int  AVIS_CALL _FG_DelEx(FG_NAMESPACE ns, uint64_t id);
#endif

#if defined(AVIS_CSV_EXPORTS)
  #define AVIS_CSV_API __declspec(dllexport)
#else
  #define AVIS_CSV_API __declspec(dllimport)
#endif

typedef uint64_t AVIS_CSV_HANDLE;

#ifdef __cplusplus
extern "C" {
#endif

// Load, Create, Save & Close
AVIS_CSV_API AVIS_CSV_HANDLE AVIS_CALL AvisCsv_OpenFileW(const AVIS_WCHAR* wFilePath, int hasHeader);
AVIS_CSV_API AVIS_CSV_HANDLE AVIS_CALL AvisCsv_Create(int hasHeader);
AVIS_CSV_API int             AVIS_CALL AvisCsv_SaveFileW(AVIS_CSV_HANDLE hCsv, const AVIS_WCHAR* wOutFilePath);
AVIS_CSV_API void            AVIS_CALL AvisCsv_Close(AVIS_CSV_HANDLE hCsv);

// Dimensions & Header Lookup
AVIS_CSV_API int             AVIS_CALL AvisCsv_GetRowCount(AVIS_CSV_HANDLE hCsv);
AVIS_CSV_API int             AVIS_CALL AvisCsv_GetColCount(AVIS_CSV_HANDLE hCsv, int rowIndex);
AVIS_CSV_API int             AVIS_CALL AvisCsv_FindColByNameW(AVIS_CSV_HANDLE hCsv, const AVIS_WCHAR* wColName);

// Cell Read & Write (By Index or Header Name)
AVIS_CSV_API int             AVIS_CALL AvisCsv_GetCellW(AVIS_CSV_HANDLE hCsv, int rowIndex, int colIndex, AVIS_WCHAR* outBuf, int maxChars);
AVIS_CSV_API int             AVIS_CALL AvisCsv_GetCellByNameW(AVIS_CSV_HANDLE hCsv, int rowIndex, const AVIS_WCHAR* wColName, AVIS_WCHAR* outBuf, int maxChars);
AVIS_CSV_API int             AVIS_CALL AvisCsv_SetCellW(AVIS_CSV_HANDLE hCsv, int rowIndex, int colIndex, const AVIS_WCHAR* wValue);

// Row Operations & Direct Disk Append
AVIS_CSV_API int             AVIS_CALL AvisCsv_AddRowW(AVIS_CSV_HANDLE hCsv, const AVIS_WCHAR* wPipeSeparatedFields);
AVIS_CSV_API int             AVIS_CALL AvisCsv_AppendRowToFileW(const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wPipeSeparatedFields);

#ifdef __cplusplus
}
#endif

#endif // AVIS_CSV_H
