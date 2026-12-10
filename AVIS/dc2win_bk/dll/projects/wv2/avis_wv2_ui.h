
#ifndef AVIS_WV2_UI_H
#define AVIS_WV2_UI_H

#include "..\root\avis_root.h"

#if defined(AVIS_WV2_UI_EXPORTS)
  #define AVIS_WV2_UI_API __declspec(dllexport)
#else
  #define AVIS_WV2_UI_API __declspec(dllimport)
#endif

typedef uint64_t AVIS_BROWSER_HANDLE;

#ifdef __cplusplus
extern "C" {
#endif

AVIS_WV2_UI_API int                 AVIS_CALL AvisBrowser_IsReady(void);
AVIS_WV2_UI_API AVIS_BROWSER_HANDLE AVIS_CALL AvisBrowser_OpenWindowW(const AVIS_WCHAR* wTitle, int x, int y, int width, int height, const AVIS_WCHAR* wInitialUrl);
AVIS_WV2_UI_API AVIS_BROWSER_HANDLE AVIS_CALL AvisBrowser_OpenToolbarWindowW(const AVIS_WCHAR* wTitle, int x, int y, int width, int height, const AVIS_WCHAR* wInitialUrl);
AVIS_WV2_UI_API AVIS_BROWSER_HANDLE AVIS_CALL AvisBrowser_AttachW(AVIS_HANDLE parentHwnd, const AVIS_WCHAR* wInitialUrl, const AVIS_WCHAR* wUserDataDir);
AVIS_WV2_UI_API int                 AVIS_CALL AvisBrowser_NavigateW(AVIS_BROWSER_HANDLE hBrowser, const AVIS_WCHAR* wUrl);
AVIS_WV2_UI_API int                 AVIS_CALL AvisBrowser_SetHtmlW(AVIS_BROWSER_HANDLE hBrowser, const AVIS_WCHAR* wHtml);
AVIS_WV2_UI_API int                 AVIS_CALL AvisBrowser_ExecScriptW(AVIS_BROWSER_HANDLE hBrowser, const AVIS_WCHAR* wJavaScript);
AVIS_WV2_UI_API int                 AVIS_CALL AvisBrowser_Resize(AVIS_BROWSER_HANDLE hBrowser, int x, int y, int width, int height);
AVIS_WV2_UI_API int                 AVIS_CALL AvisBrowser_SetVisible(AVIS_BROWSER_HANDLE hBrowser, int visible);
AVIS_WV2_UI_API int                 AVIS_CALL AvisBrowser_GoBack(AVIS_BROWSER_HANDLE hBrowser);
AVIS_WV2_UI_API int                 AVIS_CALL AvisBrowser_GoForward(AVIS_BROWSER_HANDLE hBrowser);
AVIS_WV2_UI_API int                 AVIS_CALL AvisBrowser_Reload(AVIS_BROWSER_HANDLE hBrowser);
AVIS_WV2_UI_API AVIS_HANDLE         AVIS_CALL AvisBrowser_GetHwnd(AVIS_BROWSER_HANDLE hBrowser);
AVIS_WV2_UI_API void                AVIS_CALL AvisBrowser_WaitClosed(AVIS_BROWSER_HANDLE hBrowser);
AVIS_WV2_UI_API void                AVIS_CALL AvisBrowser_Close(AVIS_BROWSER_HANDLE hBrowser);

#ifdef __cplusplus
}
#endif

#endif /* AVIS_WV2_UI_H */