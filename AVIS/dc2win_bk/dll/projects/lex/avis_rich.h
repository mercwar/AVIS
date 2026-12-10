#ifndef AVIS_RICH_H
#define AVIS_RICH_H

#include "..\root\avis_root.h"

#if defined(AVIS_RICH_EXPORTS)
  #define AVIS_RICH_API __declspec(dllexport)
#else
  #define AVIS_RICH_API __declspec(dllimport)
#endif

#ifdef __cplusplus
extern "C" {
#endif

AVIS_RICH_API int         AVIS_CALL AvisRich_IsReady(void);
AVIS_RICH_API AVIS_HANDLE AVIS_CALL AvisRich_CreateW(AVIS_HANDLE parentHwnd, int controlId, int x, int y, int width, int height, const AVIS_WCHAR* wLexerName);
AVIS_RICH_API int         AVIS_CALL AvisRich_SetLexerW(AVIS_HANDLE hSci, const AVIS_WCHAR* wLexerName);
AVIS_RICH_API int         AVIS_CALL AvisRich_ApplyDarkTheme(AVIS_HANDLE hSci, int fontSizePt, int showLineNumbers);
AVIS_RICH_API int         AVIS_CALL AvisRich_SetTextW(AVIS_HANDLE hSci, const AVIS_WCHAR* wText);
AVIS_RICH_API int         AVIS_CALL AvisRich_AppendTextW(AVIS_HANDLE hSci, const AVIS_WCHAR* wText);
AVIS_RICH_API int         AVIS_CALL AvisRich_GetTextW(AVIS_HANDLE hSci, AVIS_WCHAR* outBuf, int maxChars);
AVIS_RICH_API int         AVIS_CALL AvisRich_Clear(AVIS_HANDLE hSci);
AVIS_RICH_API int         AVIS_CALL AvisRich_SetReadOnly(AVIS_HANDLE hSci, int readOnly);
AVIS_RICH_API int         AVIS_CALL AvisRich_Resize(AVIS_HANDLE hSci, int x, int y, int width, int height);

#ifdef __cplusplus
}
#endif

#endif /* AVIS_RICH_H */
