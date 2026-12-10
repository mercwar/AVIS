#include "avis_treeview.h"
#include <stdlib.h>

INT_PTR WINAPI Tree_Create(
    HWND    hwnd,
    INT_PTR listHandle,
    INT_PTR comboFilterHandle,
    INT_PTR editTargetHandle,
    INT_PTR editSelectedHandle,
    INT_PTR btnAllDrivesHandle,
    INT_PTR btnOneDriveHandle,
    INT_PTR btnFolderHandle
) {
    TreeController* tv = (TreeController*)calloc(1, sizeof(TreeController));
    if (!tv) return 0;
    tv->nodes = (TreeNode*)calloc(TV_MAX_NODES, sizeof(TreeNode));
    if (!tv->nodes) {
        free(tv);
        return 0;
    }

    tv->hwnd               = hwnd;
    tv->listHandle         = listHandle;
    tv->comboFilterHandle  = comboFilterHandle;
    tv->editTargetHandle   = editTargetHandle;
    tv->editSelectedHandle = editSelectedHandle;
    tv->btnAllDrivesHandle = btnAllDrivesHandle;
    tv->btnOneDriveHandle  = btnOneDriveHandle;
    tv->btnFolderHandle    = btnFolderHandle;
    tv->lastFilterIdx      = -1;
    tv->lastListSel        = -1;

    TV_BindExternalDlls(tv);
    return (INT_PTR)tv;
}

void WINAPI Tree_SetFilter(INT_PTR handle, const wchar_t* extList) {
    TreeController* tv = (TreeController*)handle;
    if (!tv) return;
    if (extList) {
        lstrcpynW(tv->filter, extList, TV_FILTER_LEN);
    } else {
        tv->filter[ZERO_IDX] = 0;
    }
}

void WINAPI Tree_LoadAllDrives(INT_PTR handle) {
    TreeController* tv = (TreeController*)handle;
    if (!tv) return;

    tv->count = 0;
    DWORD mask = GetLogicalDrives();
    for (int i = 0; i < 26; i++) {
        if ((mask & (1u << i)) && tv->count < TV_MAX_NODES - 1) {
            wchar_t root[DRIVE_BUF_LEN] = { (wchar_t)(L'A' + i), L':', L'\\', 0 };
            if (GetDriveTypeW(root) == DRIVE_NO_ROOT_DIR) continue;

            TreeNode* n = &tv->nodes[tv->count];
            ZeroMemory(n, sizeof(TreeNode));
            wsprintfW(n->label, L"%c:\\  [DRIVE]", (wchar_t)(L'A' + i));
            lstrcpynW(n->fullPath, root, MAX_PATH);
            n->depth    = 0;
            n->isDir    = 1;
            n->isDrive  = 1;
            n->expanded = 0;
            n->loaded   = 0;
            tv->count++;
        }
    }

    TV_SyncToListBox(tv, 0);
}

void WINAPI Tree_LoadPath(INT_PTR handle, const wchar_t* rootPath) {
    TreeController* tv = (TreeController*)handle;
    if (!tv || !rootPath || rootPath[ZERO_IDX] == 0) return;

    tv->count = 0;
    DWORD attr = GetFileAttributesW(rootPath);
    if (attr == INVALID_FILE_ATTRIBUTES) {
        TV_SyncToListBox(tv, -1);
        return;
    }

    TreeNode* n = &tv->nodes[ZERO_IDX];
    ZeroMemory(n, sizeof(TreeNode));
    lstrcpynW(n->fullPath, rootPath, MAX_PATH);

    int len = lstrlenW(n->fullPath);
    if (len > 3 && (n->fullPath[len - 1] == L'\\' || n->fullPath[len - 1] == L'/')) {
        n->fullPath[len - 1] = 0;
        len--;
    }

    if (len <= 3 && n->fullPath[1] == L':') {
        wsprintfW(n->label, L"%c:\\  [DRIVE]", n->fullPath[ZERO_IDX]);
        n->isDrive = 1;
    } else {
        const wchar_t* slash = n->fullPath;
        for (const wchar_t* p = n->fullPath; *p; p++) {
            if (*p == L'\\' || *p == L'/') slash = p + 1;
        }
        lstrcpynW(n->label, (*slash ? slash : n->fullPath), TV_LABEL_LEN);
        n->isDrive = 0;
    }

    n->depth    = 0;
    n->isDir    = (attr & FILE_ATTRIBUTE_DIRECTORY) ? 1 : 0;
    n->expanded = 0;
    n->loaded   = 0;
    tv->count   = 1;

    if (n->isDir) {
        TV_InsertChildren(tv, 0);
    }

    TV_SyncToListBox(tv, 0);
}

void WINAPI Tree_Update(INT_PTR handle) {
    TreeController* tv = (TreeController*)handle;
    if (!tv || !IsWindow(tv->hwnd)) return;

    if (tv->btnAllDrivesHandle && tv->pBtn_Update && tv->pBtn_Update(tv->btnAllDrivesHandle)) {
        Tree_LoadAllDrives(handle);
    }

    if (tv->btnOneDriveHandle && tv->pBtn_Update && tv->pBtn_Update(tv->btnOneDriveHandle)) {
        const wchar_t* raw = (tv->editTargetHandle && tv->pEdit_GetText)
            ? tv->pEdit_GetText(tv->editTargetHandle) : L"C:\\";
        wchar_t driveRoot[DRIVE_BUF_LEN] = L"C:\\";
        if (raw && raw[ZERO_IDX] != 0) {
            driveRoot[ZERO_IDX] = raw[ZERO_IDX];
            driveRoot[1]        = L':';
            driveRoot[2]        = L'\\';
            driveRoot[3]        = 0;
        }
        if (tv->editTargetHandle && tv->pEdit_SetText) {
            tv->pEdit_SetText(tv->editTargetHandle, driveRoot);
        }
        Tree_LoadPath(handle, driveRoot);
    }

    if (tv->btnFolderHandle && tv->pBtn_Update && tv->pBtn_Update(tv->btnFolderHandle)) {
        const wchar_t* folderPath = (tv->editTargetHandle && tv->pEdit_GetText)
            ? tv->pEdit_GetText(tv->editTargetHandle) : L"";
        if (folderPath && folderPath[ZERO_IDX] != 0) {
            Tree_LoadPath(handle, folderPath);
        }
    }

    if (tv->editTargetHandle && tv->pEdit_Update)     tv->pEdit_Update(tv->editTargetHandle);
    if (tv->editSelectedHandle && tv->pEdit_Update)   tv->pEdit_Update(tv->editSelectedHandle);

    int comboOpen = 0;
    if (tv->comboFilterHandle && tv->pCombo_Update) {
        int cbChanged = tv->pCombo_Update(tv->comboFilterHandle);
        int curFilterIdx = tv->pCombo_GetSelectedIndex ? tv->pCombo_GetSelectedIndex(tv->comboFilterHandle) : -1;
        if (cbChanged || curFilterIdx != tv->lastFilterIdx) {
            tv->lastFilterIdx = curFilterIdx;
            const wchar_t* ext = tv->pCombo_GetSelectedData
                ? tv->pCombo_GetSelectedData(tv->comboFilterHandle) : L"*";
            Tree_SetFilter(handle, ext);
            TV_ReapplyCurrentFilter(tv);
        }
        comboOpen = tv->pCombo_IsOpen ? tv->pCombo_IsOpen(tv->comboFilterHandle) : 0;
    }

    if (tv->listHandle && tv->pList_Update && !comboOpen) {
        int selChanged = tv->pList_Update(tv->listHandle);
        int curSel = tv->pList_GetSelectedIndex ? tv->pList_GetSelectedIndex(tv->listHandle) : -1;
        int dblClick = tv->pList_WasDoubleClicked ? tv->pList_WasDoubleClicked(tv->listHandle) : 0;

        if ((selChanged || curSel != tv->lastListSel) && curSel >= 0 && curSel < tv->count) {
            tv->lastListSel = curSel;
            if (tv->editSelectedHandle && tv->pEdit_SetText) {
                tv->pEdit_SetText(tv->editSelectedHandle, tv->nodes[curSel].fullPath);
            }
        }

        if (dblClick && curSel >= 0 && curSel < tv->count && tv->nodes[curSel].isDir) {
            TV_ToggleExpand(tv, curSel);
        }

        int enterDown = (GetAsyncKeyState(VK_RETURN) & 0x8000) ? 1 : 0;
        if (enterDown && !tv->wasEnterDown && GetForegroundWindow() == tv->hwnd) {
            if (curSel >= 0 && curSel < tv->count && tv->nodes[curSel].isDir) {
                TV_ToggleExpand(tv, curSel);
            }
        }
        tv->wasEnterDown = enterDown;
    }
}

const wchar_t* WINAPI Tree_GetSelectedPath(INT_PTR handle) {
    TreeController* tv = (TreeController*)handle;
    if (!tv || !tv->listHandle || !tv->pList_GetSelectedData) return L"";
    return tv->pList_GetSelectedData(tv->listHandle);
}

void WINAPI Tree_Destroy(INT_PTR handle) {
    TreeController* tv = (TreeController*)handle;
    if (!tv) return;
    if (tv->nodes) free(tv->nodes);
    free(tv);
}
