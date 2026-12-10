#ifndef AVIS_JSON_H
#define AVIS_JSON_H

#include "avis_root.h"
#include "avis_tracker.h"
#include "avis_fio.h"

#if defined(AVIS_JSON_EXPORTS)
  #define AVIS_JSON_API __declspec(dllexport)
#elif defined(_USRDLL) || defined(_WINDLL) || defined(AVIS_JSON_IMPORT)
  #define AVIS_JSON_API __declspec(dllimport)
#else
  #define AVIS_JSON_API
#endif

typedef uint64_t AVIS_JSON_HANDLE;

#ifdef __cplusplus
extern "C" {
#endif

// Dependency Verification
AVIS_JSON_API int              AVIS_CALL AvisJson_IsReady(void);

// Parse, Save & Free JSON Documents (Uses avis_fio.dll + tracks in avis_tracker.dll)
AVIS_JSON_API AVIS_JSON_HANDLE AVIS_CALL AvisJson_ParseFileW(const AVIS_WCHAR* wFilePath);
AVIS_JSON_API AVIS_JSON_HANDLE AVIS_CALL AvisJson_ParseStringW(const AVIS_WCHAR* wJsonText);
AVIS_JSON_API int              AVIS_CALL AvisJson_SaveFileW(AVIS_JSON_HANDLE hJson, const AVIS_WCHAR* wFilePath, int formatted);
AVIS_JSON_API void             AVIS_CALL AvisJson_Free(AVIS_JSON_HANDLE hJson);

// Query & Mutate Object Keys / Array Elements Directly from .avis Scripts
AVIS_JSON_API int              AVIS_CALL AvisJson_GetStringW(AVIS_JSON_HANDLE hJson, const AVIS_WCHAR* wKey, AVIS_WCHAR* outBuf, int maxChars);
AVIS_JSON_API int              AVIS_CALL AvisJson_SetStringW(AVIS_JSON_HANDLE hJson, const AVIS_WCHAR* wKey, const AVIS_WCHAR* wValue);
AVIS_JSON_API AVIS_INT_PTR     AVIS_CALL AvisJson_GetIntW(AVIS_JSON_HANDLE hJson, const AVIS_WCHAR* wKey, AVIS_INT_PTR defaultVal);
AVIS_JSON_API int              AVIS_CALL AvisJson_SetIntW(AVIS_JSON_HANDLE hJson, const AVIS_WCHAR* wKey, AVIS_INT_PTR val);
AVIS_JSON_API int              AVIS_CALL AvisJson_ArrayCount(AVIS_JSON_HANDLE hArray);
AVIS_JSON_API AVIS_JSON_HANDLE AVIS_CALL AvisJson_GetArrayItem(AVIS_JSON_HANDLE hArray, int index);
AVIS_JSON_API AVIS_JSON_HANDLE AVIS_CALL AvisJson_GetObjectItemW(AVIS_JSON_HANDLE hObj, const AVIS_WCHAR* wKey);

// Direct UI Helper: Push a JSON string value straight into an AVIS EDIT/STATIC HWND
AVIS_JSON_API int              AVIS_CALL AvisJson_PushKeyToHwndW(AVIS_JSON_HANDLE hJson, const AVIS_WCHAR* wKey, AVIS_HANDLE targetHwnd);

#ifdef __cplusplus
}
#endif

#endif // AVIS_JSON_H
