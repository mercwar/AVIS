#include "avis_treeview.h"

static int TV_MatchesFilter(TreeController* tv, const wchar_t* fileName) {
    if (tv->filter[ZERO_IDX] == 0) return 1;
    if (tv->filter[ZERO_IDX] == L'*' && tv->filter[1] == 0) return 1;

    const wchar_t* dot = NULL;
    for (const wchar_t* p = fileName; *p; p++) {
        if (*p == L'.') dot = p;
    }
    if (!dot) return 0;

    wchar_t token[EXT_BUF_LEN];
    int tIdx = 0;
    for (int i = 0; ; i++) {
        wchar_t ch = tv->filter[i];
        if (ch == L';' || ch == 0) {
            token[tIdx] = 0;
            if (tIdx > 0) {
                const wchar_t* cmp = token;
                if (cmp[ZERO_IDX] == L'*') cmp++;
                if (lstrcmpiW(dot, cmp) == 0) return 1;
            }
            tIdx = 0;
            if (ch == 0) break;
        } else if (ch != L' ' && tIdx < EXT_BUF_LEN - 1) {
            token[tIdx++] = ch;
        }
    }
    return 0;
}

static void TV_BuildFullPath(const wchar_t* baseDir, const wchar_t* name, wchar_t* outPath) {
    int len = lstrlenW(baseDir);
    lstrcpynW(outPath, baseDir, MAX_PATH);
    if (len > 0 && outPath[len - 1] != L'\\' && outPath[len - 1] != L'/') {
        if (len < MAX_PATH - 2) {
            outPath[len] = L'\\';
            outPath[len + 1] = 0;
        }
    }
    int cur = lstrlenW(outPath);
    if (cur < MAX_PATH - 1) {
        lstrcpynW(outPath + cur, name, MAX_PATH - cur);
    }
}

void TV_SyncToListBox(TreeController* tv, int keepIndex) {
    if (!tv || !tv->listHandle || !tv->pList_Clear || !tv->pList_AddItem) return;

    tv->pList_Clear(tv->listHandle);
    for (int i = 0; i < tv->count; i++) {
        TreeNode* n = &tv->nodes[i];
        wchar_t disp[TV_LABEL_LEN + 8];
        if (n->isDir) {
            wsprintfW(disp, L"%s %s", n->expanded ? L"[-]" : L"[+]", n->label);
        } else {
            wsprintfW(disp, L"- %s", n->label);
        }
        int tag = n->isDrive ? 2 : (n->isDir ? 1 : 0);
        tv->pList_AddItem(tv->listHandle, disp, n->fullPath, n->depth, tag);
    }

    if (tv->count > 0) {
        int sel = (keepIndex >= 0 && keepIndex < tv->count) ? keepIndex : 0;
        if (tv->pList_SetSelectedIndex) tv->pList_SetSelectedIndex(tv->listHandle, sel);
        tv->lastListSel = sel;
        if (tv->editSelectedHandle && tv->pEdit_SetText) {
            tv->pEdit_SetText(tv->editSelectedHandle, tv->nodes[sel].fullPath);
        }
    } else {
        tv->lastListSel = -1;
        if (tv->editSelectedHandle && tv->pEdit_SetText) {
            tv->pEdit_SetText(tv->editSelectedHandle, L"");
        }
    }

    if (IsWindow(tv->hwnd) && tv->pList_Draw) {
        HDC hdc = GetDC(tv->hwnd);
        if (hdc) {
            tv->pList_Draw(tv->listHandle, hdc);
            ReleaseDC(tv->hwnd, hdc);
        }
    }
}

void TV_InsertChildren(TreeController* tv, int parentIdx) {
    if (parentIdx < 0 || parentIdx >= tv->count) return;
    TreeNode parent = tv->nodes[parentIdx];
    if (!parent.isDir || parent.loaded) return;

    wchar_t searchPattern[MAX_PATH];
    TV_BuildFullPath(parent.fullPath, L"*", searchPattern);

    WIN32_FIND_DATAW fd;
    HANDLE hFind = FindFirstFileW(searchPattern, &fd);
    if (hFind == INVALID_HANDLE_VALUE) {
        tv->nodes[parentIdx].loaded = 1;
        tv->nodes[parentIdx].expanded = 1;
        return;
    }

    for (int pass = 0; pass < 2; pass++) {
        if (pass == 1) {
            FindClose(hFind);
            hFind = FindFirstFileW(searchPattern, &fd);
            if (hFind == INVALID_HANDLE_VALUE) break;
        }

        int insertPos = parentIdx + 1;
        while (insertPos < tv->count && tv->nodes[insertPos].depth > parent.depth) {
            insertPos++;
        }

        do {
            if (fd.cFileName[ZERO_IDX] == L'.') {
                if (fd.cFileName[1] == 0) continue;
                if (fd.cFileName[1] == L'.' && fd.cFileName[2] == 0) continue;
            }

            int isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? 1 : 0;
            if (pass == 0 && !isDir) continue;
            if (pass == 1 && isDir) continue;
            if (!isDir && !TV_MatchesFilter(tv, fd.cFileName)) continue;

            if (tv->count >= TV_MAX_NODES - 1) break;

            for (int k = tv->count; k > insertPos; k--) {
                tv->nodes[k] = tv->nodes[k - 1];
            }

            TreeNode* child = &tv->nodes[insertPos];
            ZeroMemory(child, sizeof(TreeNode));
            lstrcpynW(child->label, fd.cFileName, TV_LABEL_LEN);
            TV_BuildFullPath(parent.fullPath, fd.cFileName, child->fullPath);
            child->depth = parent.depth + 1;
            child->isDir = isDir;
            child->isDrive = 0;
            child->expanded = 0;
            child->loaded = 0;

            tv->count++;
            insertPos++;
        } while (FindNextFileW(hFind, &fd));
    }

    if (hFind != INVALID_HANDLE_VALUE) {
        FindClose(hFind);
    }

    tv->nodes[parentIdx].loaded = 1;
    tv->nodes[parentIdx].expanded = 1;
}

void TV_CollapseNode(TreeController* tv, int idx) {
    if (idx < 0 || idx >= tv->count) return;
    int baseDepth = tv->nodes[idx].depth;
    int endIdx = idx + 1;
    while (endIdx < tv->count && tv->nodes[endIdx].depth > baseDepth) {
        endIdx++;
    }
    int removeCount = endIdx - (idx + 1);
    if (removeCount > 0) {
        for (int i = idx + 1; i + removeCount < tv->count; i++) {
            tv->nodes[i] = tv->nodes[i + removeCount];
        }
        tv->count -= removeCount;
    }
    tv->nodes[idx].expanded = 0;
    tv->nodes[idx].loaded = 0;
}

void TV_ToggleExpand(TreeController* tv, int idx) {
    if (idx < 0 || idx >= tv->count || !tv->nodes[idx].isDir) return;
    if (tv->nodes[idx].expanded) {
        TV_CollapseNode(tv, idx);
    } else {
        TV_InsertChildren(tv, idx);
    }
    TV_SyncToListBox(tv, idx);
}

void TV_ReapplyCurrentFilter(TreeController* tv) {
    if (!tv || tv->count <= 0) return;

    wchar_t rootPath[MAX_PATH];
    lstrcpynW(rootPath, tv->nodes[ZERO_IDX].fullPath, MAX_PATH);
    int wasAllDrives = (tv->count > 1 && tv->nodes[ZERO_IDX].isDrive && tv->nodes[1].isDrive) ? 1 : 0;

    if (wasAllDrives) {
        Tree_LoadAllDrives((INT_PTR)tv);
    } else {
        Tree_LoadPath((INT_PTR)tv, rootPath);
    }
}
