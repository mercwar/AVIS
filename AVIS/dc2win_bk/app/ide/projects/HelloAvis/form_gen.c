#define UNICODE
#define _UNICODE
#include <windows.h>
#include <commctrl.h>

HWND g_hCtrl_lblHeader = NULL;
HWND g_hCtrl_txtInput = NULL;
HWND g_hCtrl_btnAction = NULL;
HWND g_hCtrl_lstLog = NULL;
HWND g_hCtrl_ctrl_105 = NULL;

extern void OnClick_btnAction(HWND hwndForm);

LRESULT CALLBACK FormWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    HINSTANCE hInst = (HINSTANCE)GetWindowLongPtrW(hwnd, GWLP_HINSTANCE);
    switch (msg) {
    case WM_CREATE:
        g_hCtrl_lblHeader = CreateWindowExW(0, L"BUTTON", L"Welcome to HelloAvis (AVIS Visual Studio RAD)", 0x50000000, 24, 20, 380, 24, hwnd, (HMENU)101, hInst, NULL);
        g_hCtrl_txtInput = CreateWindowExW(0, L"BUTTON", L"Type pilot callsign...", 0x50000000, 24, 54, 320, 28, hwnd, (HMENU)102, hInst, NULL);
        g_hCtrl_btnAction = CreateWindowExW(0, L"BUTTON", L"Execute", 0x50000000, 356, 54, 130, 28, hwnd, (HMENU)103, hInst, NULL);
        g_hCtrl_lstLog = CreateWindowExW(0, L"BUTTON", L"", 0x50000000, 24, 96, 462, 220, hwnd, (HMENU)104, hInst, NULL);
        g_hCtrl_ctrl_105 = CreateWindowExW(0, L"BUTTON", L"ctrl_105", 0x50000000, 24, 168, 0, 0, hwnd, (HMENU)105, hInst, NULL);
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
            case 103: OnClick_btnAction(hwnd); break;
        }
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmd, int nShow) {
    InitCommonControls();
    WNDCLASSEXW wc = { sizeof(wc), CS_HREDRAW | CS_VREDRAW, FormWndProc, 0, 0, hInst, NULL, LoadCursorW(NULL, IDC_ARROW), (HBRUSH)(COLOR_WINDOW + 1), NULL, L"AvisRadFormClass", NULL };
    RegisterClassExW(&wc);
    HWND hwnd = CreateWindowExW(0, L"AvisRadFormClass", L"HelloAvis - Built with AVIS RAD Studio", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 640, 420, NULL, NULL, hInst, NULL);
    ShowWindow(hwnd, nShow);
    UpdateWindow(hwnd);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    return (int)msg.wParam;
}
