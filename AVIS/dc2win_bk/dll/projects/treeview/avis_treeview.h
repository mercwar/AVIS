#ifndef AVIS_TREEVIEW_H
#define AVIS_TREEVIEW_H

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>

#define TV_MAX_NODES  8192
#define TV_LABEL_LEN  128
#define TV_FILTER_LEN 256
#define ZERO_IDX      0
#define DRIVE_BUF_LEN 8
#define EXT_BUF_LEN   32

// Exposed .def function pointer signatures resolved from ext\*.dll at runtime
typedef int            (WINAPI *PFN_Btn_Update)(INT_PTR);
typedef const wchar_t* (WINAPI *PFN_Edit_GetText)(INT_PTR);
typedef void           (WINAPI *PFN_Edit_SetText)(INT_PTR, const wchar_t*);
typedef int            (WINAPI *PFN_Edit_Update)(INT_PTR);
typedef void           (WINAPI *PFN_List_Clear)(INT_PTR);
typedef int            (WINAPI *PFN_List_AddItem)(INT_PTR, const wchar_t*, const wchar_t*, int, int);
typedef int            (WINAPI *PFN_List_Update)(INT_PTR);
typedef void           (WINAPI *PFN_List_Draw)(INT_PTR, HDC);
typedef int            (WINAPI *PFN_List_GetSelectedIndex)(INT_PTR);
typedef void           (WINAPI *PFN_List_SetSelectedIndex)(INT_PTR, int);
typedef const wchar_t* (WINAPI *PFN_List_GetSelectedData)(INT_PTR);
typedef int            (WINAPI *PFN_List_WasDoubleClicked)(INT_PTR);
typedef int            (WINAPI *PFN_Combo_Update)(INT_PTR);
typedef int            (WINAPI *PFN_Combo_GetSelectedIndex)(INT_PTR);
typedef const wchar_t* (WINAPI *PFN_Combo_GetSelectedData)(INT_PTR);
typedef int            (WINAPI *PFN_Combo_IsOpen)(INT_PTR);

typedef struct {
    wchar_t label[TV_LABEL_LEN];
    wchar_t fullPath[MAX_PATH];
    int     depth;
    int     isDir;
    int     isDrive;
    int     expanded;
    int     loaded;
} TreeNode;

typedef struct {
    HWND      hwnd;
    INT_PTR   listHandle;
    INT_PTR   comboFilterHandle;
    INT_PTR   editTargetHandle;
    INT_PTR   editSelectedHandle;
    INT_PTR   btnAllDrivesHandle;
    INT_PTR   btnOneDriveHandle;
    INT_PTR   btnFolderHandle;
    TreeNode* nodes;
    int       count;
    int       lastFilterIdx;
    int       lastListSel;
    int       wasEnterDown;
    wchar_t   filter[TV_FILTER_LEN];

    HMODULE                    hBtnDll;
    HMODULE                    hEditDll;
    HMODULE                    hListDll;
    HMODULE                    hComboDll;
    PFN_Btn_Update             pBtn_Update;
    PFN_Edit_GetText           pEdit_GetText;
    PFN_Edit_SetText           pEdit_SetText;
    PFN_Edit_Update            pEdit_Update;
    PFN_List_Clear             pList_Clear;
    PFN_List_AddItem           pList_AddItem;
    PFN_List_Update            pList_Update;
    PFN_List_Draw              pList_Draw;
    PFN_List_GetSelectedIndex  pList_GetSelectedIndex;
    PFN_List_SetSelectedIndex  pList_SetSelectedIndex;
    PFN_List_GetSelectedData   pList_GetSelectedData;
    PFN_List_WasDoubleClicked  pList_WasDoubleClicked;
    PFN_Combo_Update           pCombo_Update;
    PFN_Combo_GetSelectedIndex pCombo_GetSelectedIndex;
    PFN_Combo_GetSelectedData  pCombo_GetSelectedData;
    PFN_Combo_IsOpen           pCombo_IsOpen;
} TreeController;

// Internal module functions shared across the 3 .c files
void TV_BindExternalDlls(TreeController* tv);
void TV_SyncToListBox(TreeController* tv, int keepIndex);
void TV_InsertChildren(TreeController* tv, int parentIdx);
void TV_CollapseNode(TreeController* tv, int idx);
void TV_ToggleExpand(TreeController* tv, int idx);
void TV_ReapplyCurrentFilter(TreeController* tv);

// Exported avis_treeview.dll API
INT_PTR        WINAPI Tree_Create(
    HWND    hwnd,
    INT_PTR listHandle,
    INT_PTR comboFilterHandle,
    INT_PTR editTargetHandle,
    INT_PTR editSelectedHandle,
    INT_PTR btnAllDrivesHandle,
    INT_PTR btnOneDriveHandle,
    INT_PTR btnFolderHandle
);
void           WINAPI Tree_SetFilter(INT_PTR handle, const wchar_t* extList);
void           WINAPI Tree_LoadAllDrives(INT_PTR handle);
void           WINAPI Tree_LoadPath(INT_PTR handle, const wchar_t* rootPath);
void           WINAPI Tree_Update(INT_PTR handle);
const wchar_t* WINAPI Tree_GetSelectedPath(INT_PTR handle);
void           WINAPI Tree_Destroy(INT_PTR handle);

#endif
