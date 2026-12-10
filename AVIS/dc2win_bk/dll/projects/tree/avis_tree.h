#ifndef AVIS_TREE_H
#define AVIS_TREE_H

#include "..\root\avis_root.h"

#if defined(AVIS_TREE_EXPORTS)
  #define AVIS_TREE_API __declspec(dllexport)
#else
  #define AVIS_TREE_API __declspec(dllimport)
#endif

/* Context menu command IDs sent via WM_COMMAND to parent window */
#define AVIS_TREE_CMD_OPEN       3101
#define AVIS_TREE_CMD_NEW_FILE   3102
#define AVIS_TREE_CMD_NEW_FOLDER 3103
#define AVIS_TREE_CMD_RENAME     3104
#define AVIS_TREE_CMD_DELETE     3105
#define AVIS_TREE_CMD_COPY_PATH  3106
#define AVIS_TREE_CMD_REFRESH    3107

#ifdef __cplusplus
extern "C" {
#endif

AVIS_TREE_API AVIS_HANDLE AVIS_CALL AvisTree_CreateW(AVIS_HANDLE hParent, int ctrlId, int x, int y, int w, int h, int darkTheme);
AVIS_TREE_API void        AVIS_CALL AvisTree_Clear(AVIS_HANDLE hTree);
AVIS_TREE_API AVIS_HANDLE AVIS_CALL AvisTree_AddNodeW(AVIS_HANDLE hTree, AVIS_HANDLE hParentItem, const AVIS_WCHAR* wLabel, const AVIS_WCHAR* wTagPath, int isFolder);
AVIS_TREE_API void        AVIS_CALL AvisTree_Expand(AVIS_HANDLE hTree, AVIS_HANDLE hItem, int expand);
AVIS_TREE_API AVIS_HANDLE AVIS_CALL AvisTree_GetSelectedItem(AVIS_HANDLE hTree);
AVIS_TREE_API int         AVIS_CALL AvisTree_IsItemFolder(AVIS_HANDLE hTree, AVIS_HANDLE hItem);
AVIS_TREE_API int         AVIS_CALL AvisTree_GetItemTextW(AVIS_HANDLE hTree, AVIS_HANDLE hItem, AVIS_WCHAR* outTextBuf, int maxChars);
AVIS_TREE_API int         AVIS_CALL AvisTree_GetItemTagW(AVIS_HANDLE hTree, AVIS_HANDLE hItem, AVIS_WCHAR* outTagBuf, int maxChars);
AVIS_TREE_API int         AVIS_CALL AvisTree_LoadSpecW(AVIS_HANDLE hTree, const AVIS_WCHAR* wPipeSpec);
AVIS_TREE_API int         AVIS_CALL AvisTree_PopulateDirW(AVIS_HANDLE hTree, AVIS_HANDLE hParentItem, const AVIS_WCHAR* wFullDirPath, const AVIS_WCHAR* wRelPrefix);

#ifdef __cplusplus
}
#endif

#endif /* AVIS_TREE_H */
