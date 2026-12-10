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

// Disk Navigation, Path Creation & Folder Listing
AVIS_ROOT_API int AVIS_CALL AvisRoot_GetRootDirW(AVIS_WCHAR* outBuf, int maxChars);
AVIS_ROOT_API int AVIS_CALL AvisRoot_GetWorkDirW(AVIS_WCHAR* outBuf, int maxChars);
AVIS_ROOT_API int AVIS_CALL AvisRoot_SetWorkDirW(const AVIS_WCHAR* wDir);
AVIS_ROOT_API int AVIS_CALL AvisRoot_MakePathW(const AVIS_WCHAR* wBase, const AVIS_WCHAR* wSub, AVIS_WCHAR* outBuf, int maxChars);
AVIS_ROOT_API int AVIS_CALL AvisRoot_EnsureDirW(const AVIS_WCHAR* wDirPath);
AVIS_ROOT_API int AVIS_CALL AvisRoot_DirExistsW(const AVIS_WCHAR* wDirPath);
AVIS_ROOT_API int AVIS_CALL AvisRoot_ListFolderW(const AVIS_WCHAR* wDirPath, const AVIS_WCHAR* wPattern, AVIS_WCHAR* outBuf, int maxChars);

// UTF-8 / UTF-16 String Helpers (Used by other AVIS DLLs)
AVIS_ROOT_API int AVIS_CALL AvisRoot_Utf8ToWide(const char* utf8, AVIS_WCHAR* outWide, int maxChars);
AVIS_ROOT_API int AVIS_CALL AvisRoot_WideToUtf8(const AVIS_WCHAR* wide, char* outUtf8, int maxBytes);

#ifdef __cplusplus
}
#endif

#endif // AVIS_ROOT_H
