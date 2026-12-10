#include <windows.h>
extern HWND g_hCtrl_txtInput;
extern HWND g_hCtrl_lstLog;

void OnClick_btnAction(HWND hwndForm) {
    wchar_t buf[256] = {0};
    GetWindowTextW(g_hCtrl_txtInput, buf, 256);
    SendMessageW(g_hCtrl_lstLog, LB_ADDSTRING, 0, (LPARAM)buf);
    MessageBoxW(hwndForm, buf, L"Event Fired", 0x40);
}
