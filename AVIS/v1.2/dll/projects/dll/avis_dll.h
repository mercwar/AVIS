#ifndef AVIS_DLL_H
#define AVIS_DLL_H

#include "avis_root.h"
#include "avis_tracker.h"
#include "avis_fio.h"

#if defined(AVIS_DLL_EXPORTS)
  #define AVIS_DLL_API __declspec(dllexport)
#elif defined(_USRDLL) || defined(_WINDLL) || defined(AVIS_DLL_IMPORT)
  #define AVIS_DLL_API __declspec(dllimport)
#else
  #define AVIS_DLL_API
#endif

#define AVIS_DLL_DEFAULT_MAX_EXPORTS  512
#define AVIS_DLL_DEFAULT_NAME_LEN     128
#define AVIS_DLL_DEFAULT_SEARCH_FLAGS 0x00001100U // LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS

typedef uint64_t AVIS_DLL_HANDLE;
typedef AVIS_DLL_HANDLE DC2DLL_HANDLE;

typedef struct _DC2DllConfig {
    const char* dllPath;
    const char* defPath;
    int         maxExports;
    AVIS_DWORD  loadFlags;
    int         strictBind;
} DC2DllConfig;

#ifdef __cplusplus
extern "C" {
#endif

// Dependency Check & Configuration
AVIS_DLL_API int             AVIS_CALL AvisDll_IsReady(void);
AVIS_DLL_API void            AVIS_CALL AvisDll_SetDefaults(int maxExports, AVIS_DWORD loadFlags, int strictBind);

// AVIS Wide-String Load, Unload & Symbol Lookup API
AVIS_DLL_API AVIS_DLL_HANDLE AVIS_CALL AvisDll_LoadW(const AVIS_WCHAR* wDllPath, const AVIS_WCHAR* wDefPath, int strictBind);
AVIS_DLL_API void            AVIS_CALL AvisDll_Unload(AVIS_DLL_HANDLE handle);
AVIS_DLL_API void*           AVIS_CALL AvisDll_GetProcW(AVIS_DLL_HANDLE handle, const AVIS_WCHAR* wFuncName);
AVIS_DLL_API void*           AVIS_CALL AvisDll_GetOrdinal(AVIS_DLL_HANDLE handle, uint16_t ordinal);
AVIS_DLL_API int             AVIS_CALL AvisDll_GetCount(AVIS_DLL_HANDLE handle);
AVIS_DLL_API int             AVIS_CALL AvisDll_GetNameAtW(AVIS_DLL_HANDLE handle, int index, AVIS_WCHAR* outWideBuf, int maxChars);
AVIS_DLL_API uint16_t        AVIS_CALL AvisDll_GetOrdinalAt(AVIS_DLL_HANDLE handle, int index);
AVIS_DLL_API void*           AVIS_CALL AvisDll_GetProcAt(AVIS_DLL_HANDLE handle, int index);
AVIS_DLL_API int             AVIS_CALL AvisDll_GetLoadedPathW(AVIS_DLL_HANDLE handle, AVIS_WCHAR* outWideBuf, int maxChars);

// Direct .avis Script Callers (Invoke Any Bound Export Without WinAPI Boilerplate)
AVIS_DLL_API AVIS_INT_PTR    AVIS_CALL AvisDll_Call0W(AVIS_DLL_HANDLE handle, const AVIS_WCHAR* wFuncName);
AVIS_DLL_API AVIS_INT_PTR    AVIS_CALL AvisDll_Call1W(AVIS_DLL_HANDLE handle, const AVIS_WCHAR* wFuncName, AVIS_INT_PTR a1);
AVIS_DLL_API AVIS_INT_PTR    AVIS_CALL AvisDll_Call2W(AVIS_DLL_HANDLE handle, const AVIS_WCHAR* wFuncName, AVIS_INT_PTR a1, AVIS_INT_PTR a2);
AVIS_DLL_API AVIS_INT_PTR    AVIS_CALL AvisDll_Call3W(AVIS_DLL_HANDLE handle, const AVIS_WCHAR* wFuncName, AVIS_INT_PTR a1, AVIS_INT_PTR a2, AVIS_INT_PTR a3);
AVIS_DLL_API AVIS_INT_PTR    AVIS_CALL AvisDll_Call4W(AVIS_DLL_HANDLE handle, const AVIS_WCHAR* wFuncName, AVIS_INT_PTR a1, AVIS_INT_PTR a2, AVIS_INT_PTR a3, AVIS_INT_PTR a4);

// Backward-Compatible DC2DLL C Exports
AVIS_DLL_API void            AVIS_CALL DC2_SetDefaults(int maxExports, AVIS_DWORD loadFlags, int strictBind);
AVIS_DLL_API DC2DLL_HANDLE   AVIS_CALL DC2_LoadEx(const DC2DllConfig* cfg);
AVIS_DLL_API DC2DLL_HANDLE   AVIS_CALL DC2_Load(const char* dllPath, const char* defPath, int strictBind);
AVIS_DLL_API void            AVIS_CALL DC2_Unload(DC2DLL_HANDLE handle);
AVIS_DLL_API void*           AVIS_CALL DC2_GetProc(DC2DLL_HANDLE handle, const char* funcName);
AVIS_DLL_API void*           AVIS_CALL DC2_GetOrdinal(DC2DLL_HANDLE handle, uint16_t ordinal);
AVIS_DLL_API int             AVIS_CALL DC2_GetCount(DC2DLL_HANDLE handle);
AVIS_DLL_API const char*     AVIS_CALL DC2_GetNameAt(DC2DLL_HANDLE handle, int index);
AVIS_DLL_API uint16_t        AVIS_CALL DC2_GetOrdinalAt(DC2DLL_HANDLE handle, int index);
AVIS_DLL_API void*           AVIS_CALL DC2_GetProcAt(DC2DLL_HANDLE handle, int index);
AVIS_DLL_API const char*     AVIS_CALL DC2_GetLoadedPath(DC2DLL_HANDLE handle);

#ifdef __cplusplus
}
#endif

#endif // AVIS_DLL_H
