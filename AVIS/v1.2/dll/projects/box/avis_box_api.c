#include "avis_box_internal.h"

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

    AvisBox_FormatPrettyReport(st, title, file, lineNum, msg, trace);

    HINSTANCE hInst = GetModuleHandleW(NULL);
    const wchar_t* clsName = L"AvisErrorReportBoxClass";

    WNDCLASSEXW wc = {0};
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = AvisBox_WndProc;
    wc.hInstance     = hInst;
    wc.hCursor       = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    wc.hIcon         = LoadIconW(NULL, (LPCWSTR)IDI_ERROR);
    wc.lpszClassName = clsName;
    RegisterClassExW(&wc);

    int sw = GetSystemMetrics(SM_CXSCREEN);
    int sh = GetSystemMetrics(SM_CYSCREEN);
    int ww = 840, wh = 520;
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
    SetFocus(GetDlgItem(hwnd, IDC_BOX_ABORT));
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
