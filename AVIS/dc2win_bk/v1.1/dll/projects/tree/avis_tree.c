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
#include <commctrl.h>
#include <uxtheme.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define AVIS_TREE_EXPORTS
#include "avis_tree.h"

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "uxtheme.lib")

typedef struct {
    wchar_t* tagPath;
    wchar_t* fullDirPath;
    int      isFolder;
    int      hydrated;
} AvisTreeNodeData;

static AvisTreeNodeData* GetNodeData(HWND hwndTv, HTREEITEM hItem) {
    TVITEMW tvi;
    if (!hwndTv || !hItem) return NULL;
    ZeroMemory(&tvi, sizeof(tvi));
    tvi.mask  = TVIF_HANDLE | TVIF_PARAM;
    tvi.hItem = hItem;
    if (SendMessageW(hwndTv, TVM_GETITEMW, 0, (LPARAM)&tvi) && tvi.lParam) {
        return (AvisTreeNodeData*)tvi.lParam;
    }
    return NULL;
}

static void FreeNodeDataRecursive(HWND hwndTv, HTREEITEM hItem) {
    while (hItem) {
        HTREEITEM hChild = (HTREEITEM)SendMessageW(hwndTv, TVM_GETNEXTITEM, TVGN_CHILD, (LPARAM)hItem);
        if (hChild) {
            FreeNodeDataRecursive(hwndTv, hChild);
        }

        AvisTreeNodeData* nd = GetNodeData(hwndTv, hItem);
        if (nd) {
            TVITEMW tvi;
            if (nd->tagPath) free(nd->tagPath);
            if (nd->fullDirPath) free(nd->fullDirPath);
            free(nd);

            ZeroMemory(&tvi, sizeof(tvi));
            tvi.mask   = TVIF_HANDLE | TVIF_PARAM;
            tvi.hItem  = hItem;
            tvi.lParam = 0;
            SendMessageW(hwndTv, TVM_SETITEMW, 0, (LPARAM)&tvi);
        }

        hItem = (HTREEITEM)SendMessageW(hwndTv, TVM_GETNEXTITEM, TVGN_NEXT, (LPARAM)hItem);
    }
}

static AVIS_HANDLE AddNodeInternalW(HWND hwndTv, HTREEITEM hParent, const wchar_t* wLabel, const wchar_t* wTagPath, const wchar_t* wFullDirPath, int isFolder, int hydrated) {
    TVINSERTSTRUCTW tvis;
    AvisTreeNodeData* nd = (AvisTreeNodeData*)calloc(1, sizeof(AvisTreeNodeData));
    if (nd) {
        nd->isFolder = isFolder ? 1 : 0;
        nd->hydrated = hydrated ? 1 : 0;
        if (wTagPath && wTagPath[0]) {
            nd->tagPath = _wcsdup(wTagPath);
        } else if (wLabel && wLabel[0]) {
            nd->tagPath = _wcsdup(wLabel);
        }
        if (wFullDirPath && wFullDirPath[0]) {
            nd->fullDirPath = _wcsdup(wFullDirPath);
        }
    }

    ZeroMemory(&tvis, sizeof(tvis));
    tvis.hParent      = hParent ? hParent : TVI_ROOT;
    tvis.hInsertAfter = TVI_LAST;
    tvis.item.mask    = TVIF_TEXT | TVIF_PARAM;
    tvis.item.pszText = (LPWSTR)(wLabel ? wLabel : L"");
    tvis.item.lParam  = (LPARAM)nd;

    return (AVIS_HANDLE)SendMessageW(hwndTv, TVM_INSERTITEMW, 0, (LPARAM)&tvis);
}

static int HydrateNodeIfNeeded(HWND hwndTv, HTREEITEM hFolder) {
    AvisTreeNodeData* nd = GetNodeData(hwndTv, hFolder);
    HTREEITEM hChild;

    if (!nd || !nd->isFolder || nd->hydrated || !nd->fullDirPath || !nd->fullDirPath[0]) {
        return 0;
    }

    nd->hydrated = 1;

    /* Delete placeholder child ("Loading...") if present */
    hChild = (HTREEITEM)SendMessageW(hwndTv, TVM_GETNEXTITEM, TVGN_CHILD, (LPARAM)hFolder);
    while (hChild) {
        HTREEITEM hNext = (HTREEITEM)SendMessageW(hwndTv, TVM_GETNEXTITEM, TVGN_NEXT, (LPARAM)hChild);
        AvisTreeNodeData* cnd = GetNodeData(hwndTv, hChild);
        if (cnd) {
            if (cnd->tagPath) free(cnd->tagPath);
            if (cnd->fullDirPath) free(cnd->fullDirPath);
            free(cnd);
        }
        SendMessageW(hwndTv, TVM_DELETEITEM, 0, (LPARAM)hChild);
        hChild = hNext;
    }

    return AvisTree_PopulateDirW((AVIS_HANDLE)hwndTv, (AVIS_HANDLE)hFolder, nd->fullDirPath, nd->tagPath ? nd->tagPath : L"");
}

static LRESULT CALLBACK AvisTreeSubclassProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData) {
    (void)uIdSubclass;
    (void)dwRefData;

    /* Intercept '+' button click directly on the TreeView control */
    if (uMsg == WM_LBUTTONDOWN) {
        TVHITTESTINFO ht;
        ZeroMemory(&ht, sizeof(ht));
        ht.pt.x = (int)(short)LOWORD(lParam);
        ht.pt.y = (int)(short)HIWORD(lParam);
        if (SendMessageW(hwnd, TVM_HITTEST, 0, (LPARAM)&ht) && ht.hItem) {
            if (ht.flags & (TVHT_ONITEMBUTTON | TVHT_ONITEM | TVHT_ONITEMLABEL | TVHT_ONITEMICON)) {
                HydrateNodeIfNeeded(hwnd, ht.hItem);
            }
        }
    }

    if (uMsg == WM_LBUTTONDBLCLK) {
        TVHITTESTINFO ht;
        ZeroMemory(&ht, sizeof(ht));
        ht.pt.x = (int)(short)LOWORD(lParam);
        ht.pt.y = (int)(short)HIWORD(lParam);
        if (SendMessageW(hwnd, TVM_HITTEST, 0, (LPARAM)&ht) && ht.hItem) {
            SendMessageW(hwnd, TVM_SELECTITEM, TVGN_CARET, (LPARAM)ht.hItem);
            if (AvisTree_IsItemFolder((AVIS_HANDLE)hwnd, (AVIS_HANDLE)ht.hItem)) {
                HydrateNodeIfNeeded(hwnd, ht.hItem);
                SendMessageW(hwnd, TVM_EXPAND, TVE_TOGGLE, (LPARAM)ht.hItem);
                return 0;
            } else {
                HWND hParent = GetParent(hwnd);
                if (hParent) {
                    PostMessageW(hParent, WM_COMMAND, MAKEWPARAM(AVIS_TREE_CMD_OPEN, 0), (LPARAM)hwnd);
                }
                return 0;
            }
        }
    }

    if (uMsg == WM_RBUTTONUP) {
        TVHITTESTINFO ht;
        POINT ptScreen;
        HMENU hMenu;
        HWND hParent = GetParent(hwnd);

        ZeroMemory(&ht, sizeof(ht));
        ht.pt.x = (int)(short)LOWORD(lParam);
        ht.pt.y = (int)(short)HIWORD(lParam);
        if (SendMessageW(hwnd, TVM_HITTEST, 0, (LPARAM)&ht) && ht.hItem) {
            SendMessageW(hwnd, TVM_SELECTITEM, TVGN_CARET, (LPARAM)ht.hItem);
        }

        ptScreen = ht.pt;
        ClientToScreen(hwnd, &ptScreen);

        hMenu = CreatePopupMenu();
        AppendMenuW(hMenu, MF_STRING, AVIS_TREE_CMD_OPEN,       L"Open");
        AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hMenu, MF_STRING, AVIS_TREE_CMD_NEW_FILE,   L"New File");
        AppendMenuW(hMenu, MF_STRING, AVIS_TREE_CMD_NEW_FOLDER, L"New Folder");
        AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hMenu, MF_STRING, AVIS_TREE_CMD_RENAME,     L"Rename");
        AppendMenuW(hMenu, MF_STRING, AVIS_TREE_CMD_DELETE,     L"Delete");
        AppendMenuW(hMenu, MF_STRING, AVIS_TREE_CMD_COPY_PATH,  L"Copy Path");
        AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hMenu, MF_STRING, AVIS_TREE_CMD_REFRESH,    L"Refresh");

        TrackPopupMenu(hMenu, TPM_RIGHTBUTTON, ptScreen.x, ptScreen.y, 0, hParent ? hParent : hwnd, NULL);
        DestroyMenu(hMenu);
        return 0;
    }

    if (uMsg == WM_NCDESTROY) {
        HTREEITEM hRoot = (HTREEITEM)SendMessageW(hwnd, TVM_GETNEXTITEM, TVGN_ROOT, 0);
        if (hRoot) {
            FreeNodeDataRecursive(hwnd, hRoot);
        }
        RemoveWindowSubclass(hwnd, AvisTreeSubclassProc, uIdSubclass);
    }

    return DefSubclassProc(hwnd, uMsg, wParam, lParam);
}

AVIS_TREE_API AVIS_HANDLE AVIS_CALL AvisTree_CreateW(AVIS_HANDLE hParent, int ctrlId, int x, int y, int w, int h, int darkTheme) {
    INITCOMMONCONTROLSEX icc;
    HWND hwndParent = (HWND)hParent;
    HWND hwndTv;
    DWORD style = WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_TABSTOP |
                  TVS_HASBUTTONS | TVS_HASLINES | TVS_LINESATROOT | TVS_SHOWSELALWAYS;

    ZeroMemory(&icc, sizeof(icc));
    icc.dwSize = sizeof(icc);
    icc.dwICC  = ICC_TREEVIEW_CLASSES;
    InitCommonControlsEx(&icc);

    hwndTv = CreateWindowExW(
        WS_EX_CLIENTEDGE,
        WC_TREEVIEWW,
        L"",
        style,
        x, y, w, h,
        hwndParent,
        (HMENU)(INT_PTR)ctrlId,
        GetModuleHandleW(NULL),
        NULL
    );

    if (!hwndTv) return NULL;

    if (darkTheme) {
        SetWindowTheme(hwndTv, L"DarkMode_Explorer", NULL);
        SendMessageW(hwndTv, TVM_SETBKCOLOR, 0, (LPARAM)RGB(30, 30, 30));
        SendMessageW(hwndTv, TVM_SETTEXTCOLOR, 0, (LPARAM)RGB(220, 220, 220));
        SendMessageW(hwndTv, TVM_SETLINECOLOR, 0, (LPARAM)RGB(90, 90, 90));
    }

    SetWindowSubclass(hwndTv, AvisTreeSubclassProc, 1, 0);
    return (AVIS_HANDLE)hwndTv;
}

AVIS_TREE_API void AVIS_CALL AvisTree_Clear(AVIS_HANDLE hTree) {
    HWND hwndTv = (HWND)hTree;
    HTREEITEM hRoot;
    if (!hwndTv || !IsWindow(hwndTv)) return;

    hRoot = (HTREEITEM)SendMessageW(hwndTv, TVM_GETNEXTITEM, TVGN_ROOT, 0);
    if (hRoot) {
        FreeNodeDataRecursive(hwndTv, hRoot);
    }
    SendMessageW(hwndTv, TVM_DELETEITEM, 0, (LPARAM)TVI_ROOT);
}

AVIS_TREE_API AVIS_HANDLE AVIS_CALL AvisTree_AddNodeW(AVIS_HANDLE hTree, AVIS_HANDLE hParentItem, const AVIS_WCHAR* wLabel, const AVIS_WCHAR* wTagPath, int isFolder) {
    HWND hwndTv = (HWND)hTree;
    if (!hwndTv || !IsWindow(hwndTv)) return NULL;
    return AddNodeInternalW(hwndTv, (HTREEITEM)hParentItem, wLabel, wTagPath, NULL, isFolder, 1);
}

AVIS_TREE_API void AVIS_CALL AvisTree_Expand(AVIS_HANDLE hTree, AVIS_HANDLE hItem, int expand) {
    HWND hwndTv = (HWND)hTree;
    if (!hwndTv || !IsWindow(hwndTv) || !hItem) return;
    if (expand) {
        HydrateNodeIfNeeded(hwndTv, (HTREEITEM)hItem);
    }
    SendMessageW(hwndTv, TVM_EXPAND, expand ? TVE_EXPAND : TVE_COLLAPSE, (LPARAM)hItem);
}

AVIS_TREE_API AVIS_HANDLE AVIS_CALL AvisTree_GetSelectedItem(AVIS_HANDLE hTree) {
    HWND hwndTv = (HWND)hTree;
    if (!hwndTv || !IsWindow(hwndTv)) return NULL;
    return (AVIS_HANDLE)SendMessageW(hwndTv, TVM_GETNEXTITEM, TVGN_CARET, 0);
}

AVIS_TREE_API int AVIS_CALL AvisTree_IsItemFolder(AVIS_HANDLE hTree, AVIS_HANDLE hItem) {
    HWND hwndTv = (HWND)hTree;
    AvisTreeNodeData* nd;
    if (!hwndTv || !IsWindow(hwndTv) || !hItem) return 0;
    nd = GetNodeData(hwndTv, (HTREEITEM)hItem);
    return nd ? nd->isFolder : 0;
}

AVIS_TREE_API int AVIS_CALL AvisTree_GetItemTextW(AVIS_HANDLE hTree, AVIS_HANDLE hItem, AVIS_WCHAR* outTextBuf, int maxChars) {
    HWND hwndTv = (HWND)hTree;
    TVITEMW tvi;
    if (!outTextBuf || maxChars <= 0) return 0;
    outTextBuf[0] = L'\0';
    if (!hwndTv || !IsWindow(hwndTv) || !hItem) return 0;

    ZeroMemory(&tvi, sizeof(tvi));
    tvi.mask       = TVIF_HANDLE | TVIF_TEXT;
    tvi.hItem      = (HTREEITEM)hItem;
    tvi.pszText    = outTextBuf;
    tvi.cchTextMax = maxChars;
    if (SendMessageW(hwndTv, TVM_GETITEMW, 0, (LPARAM)&tvi)) {
        return (int)wcslen(outTextBuf);
    }
    return 0;
}

AVIS_TREE_API int AVIS_CALL AvisTree_GetItemTagW(AVIS_HANDLE hTree, AVIS_HANDLE hItem, AVIS_WCHAR* outTagBuf, int maxChars) {
    HWND hwndTv = (HWND)hTree;
    AvisTreeNodeData* nd;
    if (!outTagBuf || maxChars <= 0) return 0;
    outTagBuf[0] = L'\0';
    if (!hwndTv || !IsWindow(hwndTv) || !hItem) return 0;

    nd = GetNodeData(hwndTv, (HTREEITEM)hItem);
    if (nd && nd->tagPath) {
        wcsncpy_s(outTagBuf, (size_t)maxChars, nd->tagPath, _TRUNCATE);
        return (int)wcslen(outTagBuf);
    }
    return AvisTree_GetItemTextW(hTree, hItem, outTagBuf, maxChars);
}

AVIS_TREE_API int AVIS_CALL AvisTree_LoadSpecW(AVIS_HANDLE hTree, const AVIS_WCHAR* wPipeSpec) {
    HWND hwndTv = (HWND)hTree;
    HTREEITEM levelParents[16];
    wchar_t* copyBuf;
    wchar_t* ctx = NULL;
    wchar_t* line;
    int count = 0;

    if (!hwndTv || !IsWindow(hwndTv) || !wPipeSpec || !wPipeSpec[0]) return 0;

    ZeroMemory(levelParents, sizeof(levelParents));
    levelParents[0] = TVI_ROOT;

    copyBuf = _wcsdup(wPipeSpec);
    if (!copyBuf) return 0;

    line = wcstok_s(copyBuf, L"\r\n", &ctx);
    while (line) {
        if (line[0]) {
            wchar_t* p1 = wcschr(line, L'|');
            if (p1) {
                *p1 = L'\0';
                wchar_t* p2 = wcschr(p1 + 1, L'|');
                wchar_t* p3 = p2 ? wcschr(p2 + 1, L'|') : NULL;

                int depth = _wtoi(line);
                const wchar_t* label = p1 + 1;
                const wchar_t* tag   = L"";
                int isFolder = 0;

                if (p2) {
                    *p2 = L'\0';
                    tag = p2 + 1;
                }
                if (p3) {
                    *p3 = L'\0';
                    isFolder = _wtoi(p3 + 1);
                }

                if (depth < 0) depth = 0;
                if (depth > 14) depth = 14;

                HTREEITEM hParent = levelParents[depth] ? levelParents[depth] : TVI_ROOT;
                AVIS_HANDLE hNew  = AddNodeInternalW(hwndTv, hParent, label, tag, NULL, isFolder, 1);
                if (hNew) {
                    levelParents[depth + 1] = (HTREEITEM)hNew;
                    if (isFolder) {
                        SendMessageW(hwndTv, TVM_EXPAND, TVE_EXPAND, (LPARAM)hNew);
                    }
                    count++;
                }
            }
        }
        line = wcstok_s(NULL, L"\r\n", &ctx);
    }

    free(copyBuf);
    return count;
}

AVIS_TREE_API int AVIS_CALL AvisTree_PopulateDirW(AVIS_HANDLE hTree, AVIS_HANDLE hParentItem, const AVIS_WCHAR* wFullDirPath, const AVIS_WCHAR* wRelPrefix) {
    HWND hwndTv = (HWND)hTree;
    wchar_t pattern[MAX_PATH];
    WIN32_FIND_DATAW fd;
    HANDLE hFind;
    int count = 0;

    if (!hwndTv || !IsWindow(hwndTv) || !wFullDirPath || !wFullDirPath[0]) return 0;

    if (hParentItem) {
        AvisTreeNodeData* pnd = GetNodeData(hwndTv, (HTREEITEM)hParentItem);
        if (pnd) {
            pnd->hydrated = 1;
        }
    }

    _snwprintf_s(pattern, MAX_PATH, _TRUNCATE, L"%s\\*.*", wFullDirPath);

    /* Pass 1: Subdirectories (with lazy placeholder so '+' button appears immediately) */
    hFind = FindFirstFileW(pattern, &fd);
    if (hFind == INVALID_HANDLE_VALUE) return 0;
    do {
        if (fd.cFileName[0] == L'.') continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            wchar_t subTag[MAX_PATH];
            wchar_t subFull[MAX_PATH];
            AVIS_HANDLE hSub;

            if (wRelPrefix && wRelPrefix[0]) {
                _snwprintf_s(subTag, MAX_PATH, _TRUNCATE, L"%s\\%s", wRelPrefix, fd.cFileName);
            } else {
                _snwprintf_s(subTag, MAX_PATH, _TRUNCATE, L"%s", fd.cFileName);
            }
            _snwprintf_s(subFull, MAX_PATH, _TRUNCATE, L"%s\\%s", wFullDirPath, fd.cFileName);

            hSub = AddNodeInternalW(hwndTv, (HTREEITEM)hParentItem, fd.cFileName, subTag, subFull, 1, 0);
            if (hSub) {
                AddNodeInternalW(hwndTv, (HTREEITEM)hSub, L"Loading...", L"__placeholder__", NULL, 0, 1);
            }
            count++;
        }
    } while (FindNextFileW(hFind, &fd));
    FindClose(hFind);

    /* Pass 2: Files */
    hFind = FindFirstFileW(pattern, &fd);
    if (hFind == INVALID_HANDLE_VALUE) return count;
    do {
        if (fd.cFileName[0] == L'.') continue;
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            wchar_t fileTag[MAX_PATH];
            if (wRelPrefix && wRelPrefix[0]) {
                _snwprintf_s(fileTag, MAX_PATH, _TRUNCATE, L"%s\\%s", wRelPrefix, fd.cFileName);
            } else {
                _snwprintf_s(fileTag, MAX_PATH, _TRUNCATE, L"%s", fd.cFileName);
            }
            AddNodeInternalW(hwndTv, (HTREEITEM)hParentItem, fd.cFileName, fileTag, NULL, 0, 1);
            count++;
        }
    } while (FindNextFileW(hFind, &fd));
    FindClose(hFind);

    if (hParentItem) {
        SendMessageW(hwndTv, TVM_EXPAND, TVE_EXPAND, (LPARAM)hParentItem);
    }
    return count;
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)hinstDLL;
    (void)fdwReason;
    (void)lpvReserved;
    return TRUE;
}
