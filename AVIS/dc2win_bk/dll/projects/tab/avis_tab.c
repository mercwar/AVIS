#ifndef AVIS_TAB_EXPORTS
#define AVIS_TAB_EXPORTS
#endif

#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <wchar.h>
#include <stdlib.h>
#include "avis_tab.h"

#define MAX_AVIS_TABS  64
#define TAB_ITEM_WIDTH 172

typedef struct _AVIS_TAB_ENTRY {
    wchar_t title[128];
    wchar_t filePath[MAX_PATH];
    HWND    hEditor;
} AVIS_TAB_ENTRY;

typedef struct _AVIS_TAB_STRIP {
    AVIS_TAB_ENTRY items[MAX_AVIS_TABS];
    int            count;
    int            curSel;
    int            hoverCloseIdx;
    int            darkTheme;
    HFONT          hFont;
} AVIS_TAB_STRIP;

static int g_tabClassReg = 0;

static void SyncEditorsVisibility(AVIS_TAB_STRIP* st) {
    if (!st) return;
    for (int i = 0; i < st->count; i++) {
        HWND hEd = st->items[i].hEditor;
        if (hEd && IsWindow(hEd)) {
            ShowWindow(hEd, (i == st->curSel) ? SW_SHOW : SW_HIDE);
            if (i == st->curSel) {
                SetFocus(hEd);
            }
        }
    }
}

static void NotifyParentTabChanged(HWND hwnd) {
    HWND hPar = GetParent(hwnd);
    if (hPar) {
        SendMessageW(hPar, WM_COMMAND, MAKEWPARAM((WORD)GetDlgCtrlID(hwnd), 0), (LPARAM)hwnd);
    }
}

static void ShowTabContextMenu(HWND hwnd, AVIS_TAB_STRIP* st, int tabIdx, int screenX, int screenY) {
    if (!st || tabIdx < 0 || tabIdx >= st->count) return;
    AvisTab_SetCurSel((AVIS_HANDLE)hwnd, tabIdx);
    NotifyParentTabChanged(hwnd);

    HMENU hPopup = CreatePopupMenu();
    if (!hPopup) return;

    AppendMenuW(hPopup, MF_STRING, AVIS_TAB_CMD_CLOSE,        L"Close Tab");
    AppendMenuW(hPopup, MF_STRING, AVIS_TAB_CMD_CLOSE_OTHERS, L"Close All But This");
    AppendMenuW(hPopup, MF_STRING, AVIS_TAB_CMD_CLOSE_ALL,    L"Close All Tabs");
    AppendMenuW(hPopup, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hPopup, MF_STRING, AVIS_TAB_CMD_COPY_PATH,    L"Copy Full File Path");

    SetForegroundWindow(hwnd);
    int chosen = TrackPopupMenu(hPopup, TPM_RETURNCMD | TPM_RIGHTBUTTON, screenX, screenY, 0, hwnd, NULL);
    DestroyMenu(hPopup);

    if (chosen == AVIS_TAB_CMD_CLOSE) {
        AvisTab_RemoveTab((AVIS_HANDLE)hwnd, tabIdx);
        NotifyParentTabChanged(hwnd);
    } else if (chosen == AVIS_TAB_CMD_CLOSE_OTHERS) {
        AvisTab_CloseOthers((AVIS_HANDLE)hwnd, tabIdx);
        NotifyParentTabChanged(hwnd);
    } else if (chosen == AVIS_TAB_CMD_CLOSE_ALL) {
        AvisTab_ClearAll((AVIS_HANDLE)hwnd);
        NotifyParentTabChanged(hwnd);
    } else if (chosen > 0) {
        HWND hPar = GetParent(hwnd);
        if (hPar) {
            SendMessageW(hPar, WM_COMMAND, MAKEWPARAM((WORD)chosen, 0), (LPARAM)hwnd);
        }
    }
}

static LRESULT CALLBACK AvisTabStripProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    AVIS_TAB_STRIP* st = (AVIS_TAB_STRIP*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
        case WM_NCCREATE: {
            AVIS_TAB_STRIP* alloc = (AVIS_TAB_STRIP*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(AVIS_TAB_STRIP));
            if (!alloc) return FALSE;
            alloc->curSel = -1;
            alloc->hoverCloseIdx = -1;
            alloc->darkTheme = 1;
            alloc->hFont = CreateFontW(15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                       CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)alloc);
            break;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_MOUSEMOVE: {
            if (!st || st->count <= 0) return 0;
            int mx = (int)(short)LOWORD(lParam);
            int idx = (mx - 2) / (TAB_ITEM_WIDTH + 2);
            int nextHover = -1;
            if (idx >= 0 && idx < st->count) {
                int tabLeft = 2 + idx * (TAB_ITEM_WIDTH + 2);
                int closeLeft = tabLeft + TAB_ITEM_WIDTH - 22;
                if (mx >= closeLeft && mx <= tabLeft + TAB_ITEM_WIDTH) {
                    nextHover = idx;
                }
            }
            if (nextHover != st->hoverCloseIdx) {
                st->hoverCloseIdx = nextHover;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_LBUTTONDOWN: {
            if (!st || st->count <= 0) return 0;
            int mx = (int)(short)LOWORD(lParam);
            int idx = (mx - 2) / (TAB_ITEM_WIDTH + 2);
            if (idx >= 0 && idx < st->count) {
                int tabLeft = 2 + idx * (TAB_ITEM_WIDTH + 2);
                int closeLeft = tabLeft + TAB_ITEM_WIDTH - 22;
                if (mx >= closeLeft) {
                    AvisTab_RemoveTab((AVIS_HANDLE)hwnd, idx);
                } else {
                    AvisTab_SetCurSel((AVIS_HANDLE)hwnd, idx);
                }
                NotifyParentTabChanged(hwnd);
            }
            return 0;
        }

        case WM_MBUTTONDOWN: {
            if (!st || st->count <= 0) return 0;
            int mx = (int)(short)LOWORD(lParam);
            int idx = (mx - 2) / (TAB_ITEM_WIDTH + 2);
            if (idx >= 0 && idx < st->count) {
                AvisTab_RemoveTab((AVIS_HANDLE)hwnd, idx);
                NotifyParentTabChanged(hwnd);
            }
            return 0;
        }

        case WM_RBUTTONDOWN: {
            if (!st || st->count <= 0) return 0;
            int mx = (int)(short)LOWORD(lParam);
            int idx = (mx - 2) / (TAB_ITEM_WIDTH + 2);
            if (idx >= 0 && idx < st->count) {
                POINT pt = { mx, (int)(short)HIWORD(lParam) };
                ClientToScreen(hwnd, &pt);
                ShowTabContextMenu(hwnd, st, idx, pt.x, pt.y);
            }
            return 0;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);

            RECT rc;
            GetClientRect(hwnd, &rc);
            int w = rc.right - rc.left;
            int h = rc.bottom - rc.top;
            if (h < 24) h = 30;

            HBRUSH brStrip = CreateSolidBrush(RGB(37, 37, 38));
            FillRect(hdc, &rc, brStrip);
            DeleteObject(brStrip);

            RECT rcBot = { 0, h - 2, w, h };
            HBRUSH brAccent = CreateSolidBrush(RGB(0, 122, 204));
            FillRect(hdc, &rcBot, brAccent);

            if (st && st->count > 0) {
                HFONT hOld = st->hFont ? (HFONT)SelectObject(hdc, st->hFont) : NULL;
                SetBkMode(hdc, TRANSPARENT);

                for (int i = 0; i < st->count; i++) {
                    int x0 = 2 + i * (TAB_ITEM_WIDTH + 2);
                    RECT rcTab = { x0, 2, x0 + TAB_ITEM_WIDTH, h - 2 };
                    BOOL active = (i == st->curSel);

                    HBRUSH brTab = CreateSolidBrush(active ? RGB(30, 30, 30) : RGB(48, 48, 52));
                    FillRect(hdc, &rcTab, brTab);
                    DeleteObject(brTab);

                    if (active) {
                        RECT rcTop = { rcTab.left, rcTab.top, rcTab.right, rcTab.top + 3 };
                        FillRect(hdc, &rcTop, brAccent);
                    }

                    RECT rcText = { rcTab.left + 8, rcTab.top, rcTab.right - 22, rcTab.bottom };
                    SetTextColor(hdc, active ? RGB(255, 255, 255) : RGB(190, 190, 195));
                    DrawTextW(hdc, st->items[i].title, -1, &rcText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

                    RECT rcClose = { rcTab.right - 20, rcTab.top + 4, rcTab.right - 4, rcTab.bottom - 4 };
                    if (i == st->hoverCloseIdx) {
                        HBRUSH brHot = CreateSolidBrush(RGB(196, 43, 28));
                        FillRect(hdc, &rcClose, brHot);
                        DeleteObject(brHot);
                        SetTextColor(hdc, RGB(255, 255, 255));
                    } else {
                        SetTextColor(hdc, active ? RGB(220, 220, 220) : RGB(145, 145, 150));
                    }
                    DrawTextW(hdc, L"x", -1, &rcClose, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                }

                if (hOld) SelectObject(hdc, hOld);
            }

            DeleteObject(brAccent);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_NCDESTROY: {
            if (st) {
                if (st->hFont) DeleteObject(st->hFont);
                HeapFree(GetProcessHeap(), 0, st);
                SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            }
            break;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

AVIS_TAB_API AVIS_HANDLE AVIS_CALL AvisTab_CreateW(AVIS_HANDLE hParent, int ctrlId, int x, int y, int w, int h, int darkTheme) {
    HINSTANCE hInst = GetModuleHandleW(NULL);
    if (!g_tabClassReg) {
        WNDCLASSEXW wc;
        SecureZeroMemory(&wc, sizeof(wc));
        wc.cbSize        = sizeof(wc);
        wc.style         = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc   = AvisTabStripProc;
        wc.hInstance     = hInst;
        wc.hCursor       = LoadCursorW(NULL, IDC_ARROW);
        wc.lpszClassName = L"AvisDarkTabStripClass";
        RegisterClassExW(&wc);
        g_tabClassReg = 1;
    }

    HWND hTab = CreateWindowExW(0, L"AvisDarkTabStripClass", L"",
                                WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
                                x, y, w, h,
                                (HWND)hParent, (HMENU)(INT_PTR)ctrlId, hInst, NULL);
    if (hTab) {
        AVIS_TAB_STRIP* st = (AVIS_TAB_STRIP*)GetWindowLongPtrW(hTab, GWLP_USERDATA);
        if (st) st->darkTheme = darkTheme ? 1 : 0;
    }
    return (AVIS_HANDLE)hTab;
}

AVIS_TAB_API int AVIS_CALL AvisTab_AddTabW(AVIS_HANDLE hTab, const AVIS_WCHAR* wTitle, const AVIS_WCHAR* wFilePath, AVIS_HANDLE hEditor) {
    HWND hw = (HWND)hTab;
    if (!hw || !IsWindow(hw)) return -1;
    AVIS_TAB_STRIP* st = (AVIS_TAB_STRIP*)GetWindowLongPtrW(hw, GWLP_USERDATA);
    if (!st || st->count >= MAX_AVIS_TABS) return -1;

    const wchar_t* resolvedTitle = wTitle;
    if (!resolvedTitle || !*resolvedTitle) {
        if (wFilePath && *wFilePath) {
            const wchar_t* lastSlash = wcsrchr(wFilePath, L'\\');
            const wchar_t* lastFwd   = wcsrchr(wFilePath, L'/');
            const wchar_t* sep = (lastSlash > lastFwd) ? lastSlash : lastFwd;
            resolvedTitle = sep ? (sep + 1) : wFilePath;
        } else {
            resolvedTitle = L"Untitled";
        }
    }

    int idx = st->count++;
    wcsncpy_s(st->items[idx].title, 128, resolvedTitle, _TRUNCATE);
    wcsncpy_s(st->items[idx].filePath, MAX_PATH, wFilePath ? wFilePath : L"", _TRUNCATE);
    st->items[idx].hEditor = (HWND)hEditor;
    st->curSel = idx;

    SyncEditorsVisibility(st);
    InvalidateRect(hw, NULL, FALSE);
    UpdateWindow(hw);
    return idx;
}


AVIS_TAB_API int AVIS_CALL AvisTab_FindByPathW(AVIS_HANDLE hTab, const AVIS_WCHAR* wFilePath) {
    HWND hw = (HWND)hTab;
    if (!hw || !IsWindow(hw) || !wFilePath || !*wFilePath) return -1;
    AVIS_TAB_STRIP* st = (AVIS_TAB_STRIP*)GetWindowLongPtrW(hw, GWLP_USERDATA);
    if (!st) return -1;

    for (int i = 0; i < st->count; i++) {
        if (_wcsicmp(st->items[i].filePath, wFilePath) == 0) return i;
    }
    return -1;
}

AVIS_TAB_API int AVIS_CALL AvisTab_GetCount(AVIS_HANDLE hTab) {
    HWND hw = (HWND)hTab;
    AVIS_TAB_STRIP* st = (hw && IsWindow(hw)) ? (AVIS_TAB_STRIP*)GetWindowLongPtrW(hw, GWLP_USERDATA) : NULL;
    return st ? st->count : 0;
}

AVIS_TAB_API int AVIS_CALL AvisTab_GetCurSel(AVIS_HANDLE hTab) {
    HWND hw = (HWND)hTab;
    AVIS_TAB_STRIP* st = (hw && IsWindow(hw)) ? (AVIS_TAB_STRIP*)GetWindowLongPtrW(hw, GWLP_USERDATA) : NULL;
    return st ? st->curSel : -1;
}

AVIS_TAB_API void AVIS_CALL AvisTab_SetCurSel(AVIS_HANDLE hTab, int index) {
    HWND hw = (HWND)hTab;
    if (!hw || !IsWindow(hw)) return;
    AVIS_TAB_STRIP* st = (AVIS_TAB_STRIP*)GetWindowLongPtrW(hw, GWLP_USERDATA);
    if (!st || index < 0 || index >= st->count) return;
    st->curSel = index;
    SyncEditorsVisibility(st);
    InvalidateRect(hw, NULL, FALSE);
    UpdateWindow(hw);
}

AVIS_TAB_API int AVIS_CALL AvisTab_GetTabPathW(AVIS_HANDLE hTab, int index, AVIS_WCHAR* outPathBuf, int maxChars) {
    HWND hw = (HWND)hTab;
    if (!hw || !IsWindow(hw) || !outPathBuf || maxChars <= 0) return 0;
    outPathBuf[0] = 0;
    AVIS_TAB_STRIP* st = (AVIS_TAB_STRIP*)GetWindowLongPtrW(hw, GWLP_USERDATA);
    if (!st || index < 0 || index >= st->count) return 0;
    wcsncpy_s(outPathBuf, (size_t)maxChars, st->items[index].filePath, _TRUNCATE);
    return (int)wcslen(outPathBuf);
}

AVIS_TAB_API AVIS_HANDLE AVIS_CALL AvisTab_GetTabEditor(AVIS_HANDLE hTab, int index) {
    HWND hw = (HWND)hTab;
    AVIS_TAB_STRIP* st = (hw && IsWindow(hw)) ? (AVIS_TAB_STRIP*)GetWindowLongPtrW(hw, GWLP_USERDATA) : NULL;
    if (!st || index < 0 || index >= st->count) return NULL;
    return (AVIS_HANDLE)st->items[index].hEditor;
}

AVIS_TAB_API void AVIS_CALL AvisTab_SetTabTitleW(AVIS_HANDLE hTab, int index, const AVIS_WCHAR* wTitle) {
    HWND hw = (HWND)hTab;
    AVIS_TAB_STRIP* st = (hw && IsWindow(hw)) ? (AVIS_TAB_STRIP*)GetWindowLongPtrW(hw, GWLP_USERDATA) : NULL;
    if (!st || index < 0 || index >= st->count) return;
    wcsncpy_s(st->items[index].title, 128, wTitle ? wTitle : L"", _TRUNCATE);
    InvalidateRect(hw, NULL, FALSE);
    UpdateWindow(hw);
}

AVIS_TAB_API int AVIS_CALL AvisTab_RemoveTab(AVIS_HANDLE hTab, int index) {
    HWND hw = (HWND)hTab;
    AVIS_TAB_STRIP* st = (hw && IsWindow(hw)) ? (AVIS_TAB_STRIP*)GetWindowLongPtrW(hw, GWLP_USERDATA) : NULL;
    if (!st || index < 0 || index >= st->count) return 0;

    HWND hDeadEd = st->items[index].hEditor;
    if (hDeadEd && IsWindow(hDeadEd)) {
        DestroyWindow(hDeadEd);
    }

    for (int i = index; i < st->count - 1; i++) {
        st->items[i] = st->items[i + 1];
    }
    st->count--;
    if (st->count == 0) {
        st->curSel = -1;
    } else if (st->curSel >= st->count) {
        st->curSel = st->count - 1;
    }
    SyncEditorsVisibility(st);
    InvalidateRect(hw, NULL, FALSE);
    UpdateWindow(hw);
    return 1;
}

AVIS_TAB_API void AVIS_CALL AvisTab_ClearAll(AVIS_HANDLE hTab) {
    HWND hw = (HWND)hTab;
    AVIS_TAB_STRIP* st = (hw && IsWindow(hw)) ? (AVIS_TAB_STRIP*)GetWindowLongPtrW(hw, GWLP_USERDATA) : NULL;
    if (!st) return;
    for (int i = 0; i < st->count; i++) {
        if (st->items[i].hEditor && IsWindow(st->items[i].hEditor)) {
            DestroyWindow(st->items[i].hEditor);
        }
    }
    st->count  = 0;
    st->curSel = -1;
    InvalidateRect(hw, NULL, FALSE);
    UpdateWindow(hw);
}

AVIS_TAB_API void AVIS_CALL AvisTab_CloseOthers(AVIS_HANDLE hTab, int keepIndex) {
    HWND hw = (HWND)hTab;
    AVIS_TAB_STRIP* st = (hw && IsWindow(hw)) ? (AVIS_TAB_STRIP*)GetWindowLongPtrW(hw, GWLP_USERDATA) : NULL;
    if (!st || keepIndex < 0 || keepIndex >= st->count) return;
    for (int i = 0; i < st->count; i++) {
        if (i != keepIndex && st->items[i].hEditor && IsWindow(st->items[i].hEditor)) {
            DestroyWindow(st->items[i].hEditor);
        }
    }
    AVIS_TAB_ENTRY kept = st->items[keepIndex];
    st->items[0] = kept;
    st->count    = 1;
    st->curSel   = 0;
    SyncEditorsVisibility(st);
    InvalidateRect(hw, NULL, FALSE);
    UpdateWindow(hw);
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)lpvReserved;
    if (fdwReason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinstDLL);
    }
    return TRUE;
}
