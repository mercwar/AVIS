#ifndef AVIS_COBJ_H
#define AVIS_COBJ_H

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>

#if defined(AVIS_COBJ_EXPORTS)
  #define AVIS_COBJ_API __declspec(dllexport)
#else
  #define AVIS_COBJ_API __declspec(dllimport)
#endif

#ifdef __cplusplus
extern "C" {
#endif

AVIS_COBJ_API int __stdcall AvisCobj_IsReady(void);
AVIS_COBJ_API int __stdcall AvisCobj_ScanFileW(const wchar_t* wFilePath, wchar_t* outBuf, int maxChars);
AVIS_COBJ_API int __stdcall AvisCobj_FillListBoxW(HWND hListBox, const wchar_t* wFilePath);
AVIS_COBJ_API int __stdcall AvisCobj_FillSymbolTreeW(HWND hTreeView, const wchar_t* wFilePath);
AVIS_COBJ_API int __stdcall AvisCobj_GetSelectedSymbolLineW(HWND hTreeView);
AVIS_COBJ_API int __stdcall AvisCobj_LoadFileToScintillaW(HWND hSci, const wchar_t* wFilePath);

#ifdef __cplusplus
}
#endif

#endif /* AVIS_COBJ_H */
