#ifndef AVIS_ROOT_H
#define AVIS_ROOT_H

#include <stddef.h>
#include <stdint.h>

#ifdef AVIS_ROOT_EXPORTS
#define AVIS_ROOT_API __declspec(dllexport)
#else
#define AVIS_ROOT_API __declspec(dllimport)
#endif

#define AVIS_CALL __stdcall
#define AVIS_ROOT_MAX_BUF 32768

typedef intptr_t  AVIS_INT_PTR;
typedef uintptr_t AVIS_UINT_PTR;
typedef uint32_t  AVIS_DWORD;
typedef int32_t   AVIS_BOOL;
typedef void*     AVIS_HANDLE;
typedef wchar_t   AVIS_WCHAR;

typedef int    (AVIS_CALL *PFN_AvisGetConst)(const char* name, AVIS_INT_PTR* outVal);
typedef size_t (AVIS_CALL *PFN_AvisGetStructSize)(const char* sname);
typedef int    (AVIS_CALL *PFN_AvisGetFieldInfo)(const char* sname, const char* fname, const char** outType, size_t* outOffset, size_t* outSize);

typedef AVIS_INT_PTR (AVIS_CALL *AVIS_FN0)(void);
typedef AVIS_INT_PTR (AVIS_CALL *AVIS_FN1)(AVIS_INT_PTR);
typedef AVIS_INT_PTR (AVIS_CALL *AVIS_FN2)(AVIS_INT_PTR, AVIS_INT_PTR);
typedef AVIS_INT_PTR (AVIS_CALL *AVIS_FN3)(AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR);
typedef AVIS_INT_PTR (AVIS_CALL *AVIS_FN4)(AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR);
typedef AVIS_INT_PTR (AVIS_CALL *AVIS_FN5)(AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR);
typedef AVIS_INT_PTR (AVIS_CALL *AVIS_FN6)(AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR);
typedef AVIS_INT_PTR (AVIS_CALL *AVIS_FN8)(AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR);
typedef AVIS_INT_PTR (AVIS_CALL *AVIS_FN9)(AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR);
typedef AVIS_INT_PTR (AVIS_CALL *AVIS_FN10)(AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR);
typedef AVIS_INT_PTR (AVIS_CALL *AVIS_FN12)(AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR);

#ifdef __cplusplus
extern "C" {
#endif

typedef struct AvisRootContext {
    AVIS_DWORD            cbSize;
    AVIS_HANDLE           hSelfModule;
    AVIS_HANDLE           hHeaderDll;
    AVIS_HANDLE           hAvisDll;
    AVIS_HANDLE           hKernel32;
    AVIS_HANDLE           hUser32;
    PFN_AvisGetConst      getConst;
    PFN_AvisGetStructSize getStructSize;
    PFN_AvisGetFieldInfo  getFieldInfo;
    AVIS_WCHAR            rootDir[260];
    AVIS_WCHAR            activeWorkDir[260];
    AVIS_DWORD            lastExitCode;
} AvisRootContext;

AVIS_ROOT_API AvisRootContext* AVIS_CALL AvisRoot_GetContext(void);
AVIS_ROOT_API AVIS_BOOL        AVIS_CALL AvisRoot_Init(AVIS_HANDLE hSelf, const AVIS_WCHAR* wHeaderDllName);
AVIS_ROOT_API AVIS_INT_PTR     AVIS_CALL AvisRoot_Const(const char* name);
AVIS_ROOT_API size_t           AVIS_CALL AvisRoot_StructSize(const char* sname);
AVIS_ROOT_API int              AVIS_CALL AvisRoot_FieldInfo(const char* sname, const char* fname, const char** outType, size_t* outOffset, size_t* outSize);
AVIS_ROOT_API void*            AVIS_CALL AvisRoot_ResolveWin32(const char* funcName);
AVIS_ROOT_API uint64_t         AVIS_CALL AvisRoot_LoadAvisDllW(const AVIS_WCHAR* wDllPath, const AVIS_WCHAR* wDefPath, int strictBind);

AVIS_ROOT_API void             AVIS_CALL AvisRoot_SetWorkDir(const AVIS_WCHAR* wDir);
AVIS_ROOT_API int              AVIS_CALL AvisRoot_ExecCaptureW(const AVIS_WCHAR* wCmdLine, AVIS_WCHAR* outBuf, int maxChars);
AVIS_ROOT_API AVIS_DWORD       AVIS_CALL AvisRoot_ExecAsyncW(const AVIS_WCHAR* wCmdLine);
AVIS_ROOT_API AVIS_HANDLE      AVIS_CALL AvisRoot_FindWindowByTitleW(const AVIS_WCHAR* wTitle);
AVIS_ROOT_API AVIS_INT_PTR     AVIS_CALL AvisRoot_SendTextToChildW(const AVIS_WCHAR* wTitle, const AVIS_WCHAR* wChildClass, const AVIS_WCHAR* wText);

AVIS_ROOT_API int              AVIS_CALL AvisRoot_Utf8ToWide(const char* utf8, AVIS_WCHAR* outWide, int maxChars);
AVIS_ROOT_API int              AVIS_CALL AvisRoot_WideToUtf8(const AVIS_WCHAR* wide, char* outUtf8, int maxBytes);

#ifdef __cplusplus
}
#endif

#endif // AVIS_ROOT_H
