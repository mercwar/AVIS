#ifndef AVIS_TAB_H
#define AVIS_TAB_H

#include "..\root\avis_root.h"

#if defined(AVIS_TAB_EXPORTS)
  #define AVIS_TAB_API __declspec(dllexport)
#else
  #define AVIS_TAB_API __declspec(dllimport)
#endif

/* Tab context menu command IDs sent via WM_COMMAND to parent window */
#define AVIS_TAB_CMD_CLOSE        3201
#define AVIS_TAB_CMD_CLOSE_ALL    3202
#define AVIS_TAB_CMD_CLOSE_OTHERS 3203
#define AVIS_TAB_CMD_COPY_PATH    3204

#ifdef __cplusplus
extern "C" {
#endif

AVIS_TAB_API AVIS_HANDLE AVIS_CALL AvisTab_CreateW(AVIS_HANDLE hParent, int ctrlId, int x, int y, int w, int h, int darkTheme);
AVIS_TAB_API int         AVIS_CALL AvisTab_AddTabW(AVIS_HANDLE hTab, const AVIS_WCHAR* wTitle, const AVIS_WCHAR* wFilePath, AVIS_HANDLE hEditor);
AVIS_TAB_API int         AVIS_CALL AvisTab_FindByPathW(AVIS_HANDLE hTab, const AVIS_WCHAR* wFilePath);
AVIS_TAB_API int         AVIS_CALL AvisTab_GetCount(AVIS_HANDLE hTab);
AVIS_TAB_API int         AVIS_CALL AvisTab_GetCurSel(AVIS_HANDLE hTab);
AVIS_TAB_API void        AVIS_CALL AvisTab_SetCurSel(AVIS_HANDLE hTab, int index);
AVIS_TAB_API int         AVIS_CALL AvisTab_GetTabPathW(AVIS_HANDLE hTab, int index, AVIS_WCHAR* outPathBuf, int maxChars);
AVIS_TAB_API AVIS_HANDLE AVIS_CALL AvisTab_GetTabEditor(AVIS_HANDLE hTab, int index);
AVIS_TAB_API void        AVIS_CALL AvisTab_SetTabTitleW(AVIS_HANDLE hTab, int index, const AVIS_WCHAR* wTitle);
AVIS_TAB_API int         AVIS_CALL AvisTab_RemoveTab(AVIS_HANDLE hTab, int index);
AVIS_TAB_API void        AVIS_CALL AvisTab_ClearAll(AVIS_HANDLE hTab);
AVIS_TAB_API void        AVIS_CALL AvisTab_CloseOthers(AVIS_HANDLE hTab, int keepIndex);

#ifdef __cplusplus
}
#endif

#endif /* AVIS_TAB_H */
