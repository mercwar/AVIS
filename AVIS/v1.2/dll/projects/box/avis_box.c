#ifndef AVIS_BOX_EXPORTS
#define AVIS_BOX_EXPORTS
#endif
#include "avis_box.h"
#include <windows.h>
#include <shellapi.h>
#include <wchar.h>
#include <stdio.h>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")

#define IDC_BOX_EDIT     4101
#define IDC_BOX_COPY     4102
#define IDC_BOX_OPEN     4103
#define IDC_BOX_CONTINUE 4104
#define IDC_BOX_ABORT    4105

typedef struct _BOX_STATE {
    wchar_t filePath[MAX_PATH];
    wchar_t fullReport[32768];
    int     result;
    int     done;
    HFONT   hUiFont;
    HFONT   hMonoFont;
    HBRUSH  hBgBrush;
    HBRUSH  hEditBrush;
} BOX_STATE;

static void CopyTextToClipboardW(HWND hwnd, const wchar_t* text) {
    if (!text) return;
    size_t len = wcslen(text);
    size_t bytes = (len + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!hMem) return;
    void* pDst = GlobalLock(hMem);
    if (pDst) {
        memcpy(pDst, text, bytes);
        GlobalUnlock(hMem);
        if (OpenClipboard(hwnd)) {
            EmptyClipboard();
            SetClipboardData(CF_UNICODETEXT, hMem);
            CloseClipboard();
            return;
        }
    }
    GlobalFree(hMem);
}

static LRESULT CALLBACK AvisBoxWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    BOX_STATE* st = (BOX_STATE*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
        case WM_NCCREATE: {
            CREATESTRUCTW* cs = (CREATESTRUCTW*)lParam;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams);
            return TRUE;
        }
        case WM_CREATE: {
            HINSTANCE hInst = ((CREATESTRUCTW*)lParam)->hInstance;
            st = (BOX_STATE*)((CREATESTRUCTW*)lParam)->lpCreateParams;

            st->hUiFont = CreateFontW(
                -14, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI"
            );
            st->hMonoFont = CreateFontW(
                -14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas"
            );
            st->hBgBrush   = CreateSolidBrush(RGB(28, 28, 32));
            st->hEditBrush = CreateSolidBrush(RGB(18, 18, 22));

            HWND hEdit = CreateWindowExW(
                WS_EX_CLIENTEDGE, L"EDIT", st->fullReport,
                WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_AUTOHSCROLL,
                12, 12, 760, 390, hwnd, (HMENU)IDC_BOX_EDIT, hInst, NULL
            );
            SendMessageW(hEdit, WM_SETFONT, (WPARAM)st->hMonoFont, TRUE);

            HWND hBtnCopy = CreateWindowExW(
                0, L"BUTTON", L"Copy Report",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                12, 414, 120, 32, hwnd, (HMENU)IDC_BOX_COPY, hInst, NULL
            );
            SendMessageW(hBtnCopy, WM_SETFONT, (WPARAM)st->hUiFont, TRUE);

            HWND hBtnOpen = CreateWindowExW(
                0, L"BUTTON", L"Open File",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                142, 414, 110, 32, hwnd, (HMENU)IDC_BOX_OPEN, hInst, NULL
            );
            SendMessageW(hBtnOpen, WM_SETFONT, (WPARAM)st->hUiFont, TRUE);
            if (st->filePath[0] == L'\0' || GetFileAttributesW(st->filePath) == INVALID_FILE_ATTRIBUTES) {
                EnableWindow(hBtnOpen, FALSE);
            }

            HWND hBtnCont = CreateWindowExW(
                0, L"BUTTON", L"Continue / Ignore",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                512, 414, 140, 32, hwnd, (HMENU)IDC_BOX_CONTINUE, hInst, NULL
            );
            SendMessageW(hBtnCont, WM_SETFONT, (WPARAM)st->hUiFont, TRUE);

            HWND hBtnAbort = CreateWindowExW(
                0, L"BUTTON", L"Abort",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                662, 414, 110, 32, hwnd, (HMENU)IDC_BOX_ABORT, hInst, NULL
            );
            SendMessageW(hBtnAbort, WM_SETFONT, (WPARAM)st->hUiFont, TRUE);
            return 0;
        }
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT: {
            if (st) {
                HDC hdc = (HDC)wParam;
                SetTextColor(hdc, RGB(240, 110, 110));
                SetBkColor(hdc, RGB(18, 18, 22));
                return (LRESULT)st->hEditBrush;
            }
            break;
        }
        case WM_SIZE: {
            RECT rc;
            GetClientRect(hwnd, &rc);
            int cw = rc.right - rc.left;
            int ch = rc.bottom - rc.top;
            if (cw > 200 && ch > 120) {
                int btnY = ch - 44;
                SetWindowPos(GetDlgItem(hwnd, IDC_BOX_EDIT), NULL, 12, 12, cw - 24, btnY - 22, SWP_NOZORDER);
                SetWindowPos(GetDlgItem(hwnd, IDC_BOX_COPY), NULL, 12, btnY, 120, 32, SWP_NOZORDER);
                SetWindowPos(GetDlgItem(hwnd, IDC_BOX_OPEN), NULL, 142, btnY, 110, 32, SWP_NOZORDER);
                SetWindowPos(GetDlgItem(hwnd, IDC_BOX_CONTINUE), NULL, cw - 272, btnY, 140, 32, SWP_NOZORDER);
                SetWindowPos(GetDlgItem(hwnd, IDC_BOX_ABORT), NULL, cw - 122, btnY, 110, 32, SWP_NOZORDER);
            }
            return 0;
        }
        case WM_COMMAND: {
            int cid = LOWORD(wParam);
            if (!st) break;
            if (cid == IDC_BOX_COPY) {
                CopyTextToClipboardW(hwnd, st->fullReport);
                SetWindowTextW(GetDlgItem(hwnd, IDC_BOX_COPY), L"Copied!");
                return 0;
            }
            if (cid == IDC_BOX_OPEN) {
                if (st->filePath[0] != L'\0') {
                    ShellExecuteW(hwnd, L"open", st->filePath, NULL, NULL, SW_SHOWNORMAL);
                }
                return 0;
            }
            if (cid == IDC_BOX_CONTINUE) {
                st->result = 1;
                st->done = 1;
                DestroyWindow(hwnd);
                return 0;
            }
            if (cid == IDC_BOX_ABORT) {
                st->result = 0;
                st->done = 1;
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        }
        case WM_CLOSE: {
            if (st) {
                st->result = 0;
                st->done = 1;
            }
            DestroyWindow(hwnd);
            return 0;
        }
        case WM_DESTROY: {
            if (st) {
                if (st->hUiFont)   DeleteObject(st->hUiFont);
                if (st->hMonoFont) DeleteObject(st->hMonoFont);
                if (st->hBgBrush)  DeleteObject(st->hBgBrush);
                if (st->hEditBrush) DeleteObject(st->hEditBrush);
                st->done = 1;
            }
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

AVIS_BOX_API int AVIS_CALL AvisBox_IsReady(void) {
    return 1;
}

AVIS_BOX_API int AVIS_CALL AvisBox_ShowReportW(
    const AVIS_WCHAR* wTitle,
    const AVIS_WCHAR* wFilePath,
    int lineNum,
    const AVIS_WCHAR* wMessage,
    const AVIS_WCHAR* wStackTrace
) {
    BOX_STATE* st = (BOX_STATE*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(BOX_STATE));
    if (!st) return 0;

    const wchar_t* title = (wTitle && wTitle[0]) ? wTitle : L"AVIS Runtime / PHP Error Report";
    const wchar_t* file  = (wFilePath && wFilePath[0]) ? wFilePath : L"[no active file]";
    const wchar_t* msg   = (wMessage && wMessage[0]) ? wMessage : L"(no error message)";
    const wchar_t* trace = (wStackTrace && wStackTrace[0]) ? wStackTrace : L"(no stack trace)";

    if (wFilePath && wFilePath[0]) {
        wcsncpy_s(st->filePath, MAX_PATH, wFilePath, _TRUNCATE);
    }

    _snwprintf_s(
        st->fullReport, _countof(st->fullReport), _TRUNCATE,
        L"====================================================================\r\n"
        L"  %s\r\n"
        L"====================================================================\r\n"
        L"File : %s\r\n"
        L"Line : %d\r\n"
        L"--------------------------------------------------------------------\r\n"
        L"Message:\r\n%s\r\n"
        L"--------------------------------------------------------------------\r\n"
        L"Stack / Context:\r\n%s\r\n",
        title, file, lineNum, msg, trace
    );

    HINSTANCE hInst = GetModuleHandleW(NULL);
    const wchar_t* clsName = L"AvisErrorReportBoxClass";

    WNDCLASSEXW wc = {0};
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = AvisBoxWndProc;
    wc.hInstance     = hInst;
    wc.hCursor       = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(RGB(28, 28, 32));
    wc.lpszClassName = clsName;
    RegisterClassExW(&wc);

    int sw = GetSystemMetrics(SM_CXSCREEN);
    int sh = GetSystemMetrics(SM_CYSCREEN);
    int ww = 800, wh = 500;
    int wx = (sw - ww) / 2;
    int wy = (sh - wh) / 2;

    HWND hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_APPWINDOW,
        clsName, title,
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        wx, wy, ww, wh,
        NULL, NULL, hInst, st
    );

    if (!hwnd) {
        HeapFree(GetProcessHeap(), 0, st);
        return 0;
    }

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    MessageBeep(MB_ICONHAND);

    MSG m;
    while (!st->done && GetMessageW(&m, NULL, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }

    int res = st->result;
    HeapFree(GetProcessHeap(), 0, st);
    return res;
}

AVIS_BOX_API int AVIS_CALL AvisBox_ShowReportA(
    const char* title,
    const char* filePath,
    int lineNum,
    const char* message,
    const char* stackTrace
) {
    wchar_t wTitle[256]   = {0};
wchar_t wFile[MAX_PATH] = {0};
wchar_t wMsg[8192]    = {0};
wchar_t wTrace[16384] = {0};
if (title)      MultiByteToWideChar(CP_UTF8, 0, title, -1, wTitle, _countof(wTitle));
if (filePath)   MultiByteToWideChar(CP_UTF8, 0, filePath, -1, wFile, _countof(wFile));
if (message)    MultiByteToWideChar(CP_UTF8, 0, message, -1, wMsg, _countof(wMsg));
if (stackTrace) MultiByteToWideChar(CP_UTF8, 0, stackTrace, -1, wTrace, _countof(wTrace));
return AvisBox_ShowReportW(wTitle, wFile, lineNum, wMsg, wTrace);
}
BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
(void)hinstDLL;
(void)fdwReason;
(void)lpvReserved;
return TRUE;
}