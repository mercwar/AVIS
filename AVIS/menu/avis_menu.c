#define UNICODE
#define _UNICODE
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define MAX_MENU_ITEMS 16

typedef void (WINAPI *PFN_MenuClickCallback)(int itemId, HWND hwnd);

typedef struct {
    int id;
    wchar_t label[64];
    wchar_t sublabel[96];
    RECT rect;
    int hovered;
    int pressed;
    PFN_MenuClickCallback callback;
} MenuItem;

typedef struct {
    HWND hwnd;
    MenuItem items[MAX_MENU_ITEMS];
    int itemCount;
    int hoverIndex;
    int lastClickedId;
    int prevMouseDown;
    HFONT fontTitle;
    HFONT fontSub;
} MenuState;

// ============================================================================
// Built-In Click Stubs (Replace or rebind via Menu_BindCallback to any DLL)
// ============================================================================

void WINAPI Stub_LaunchApp(int itemId, HWND hwnd) {
    (void)itemId;
    MessageBoxW(hwnd, L"[STUB 1] Launch Module triggered!\nBind any external DLL function via Menu_BindCallback.", L"Holographic Menu Stub", MB_OK | MB_ICONINFORMATION);
}

void WINAPI Stub_ToggleFx(int itemId, HWND hwnd) {
    (void)itemId;
    MessageBoxW(hwnd, L"[STUB 2] Hologram Shader FX Mode cycled!", L"Holographic Menu Stub", MB_OK | MB_ICONINFORMATION);
}

void WINAPI Stub_OpenSettings(int itemId, HWND hwnd) {
    (void)itemId;
    MessageBoxW(hwnd, L"[STUB 3] System Diagnostics & Header Registry inspected.", L"Holographic Menu Stub", MB_OK | MB_ICONINFORMATION);
}

void WINAPI Stub_ExitApp(int itemId, HWND hwnd) {
    (void)itemId;
    PostMessageW(hwnd, WM_CLOSE, 0, 0);
}

// ============================================================================
// Core Menu API
// ============================================================================

INT_PTR WINAPI Menu_Create(HWND hwnd) {
    MenuState* ms = (MenuState*)calloc(1, sizeof(MenuState));
    if (!ms) return 0;
    ms->hwnd = hwnd;
    ms->hoverIndex = -1;
    ms->lastClickedId = 0;
    ms->fontTitle = CreateFontW(22, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    ms->fontSub = CreateFontW(14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS, L"Consolas");
    return (INT_PTR)ms;
}

int WINAPI Menu_AddItem(INT_PTR handle, int id, const wchar_t* label, const wchar_t* sublabel, int x, int y, int w, int h) {
    MenuState* ms = (MenuState*)handle;
    if (!ms || ms->itemCount >= MAX_MENU_ITEMS) return 0;
    MenuItem* it = &ms->items[ms->itemCount++];
    memset(it, 0, sizeof(MenuItem));
    it->id = id;
    if (label) wcsncpy_s(it->label, 64, label, _TRUNCATE);
    if (sublabel) wcsncpy_s(it->sublabel, 96, sublabel, _TRUNCATE);
    it->rect.left = x;
    it->rect.top = y;
    it->rect.right = x + w;
    it->rect.bottom = y + h;
    return 1;
}

int WINAPI Menu_BindCallback(INT_PTR handle, int id, const wchar_t* dllName, const wchar_t* funcName) {
    MenuState* ms = (MenuState*)handle;
    if (!ms || !dllName || !funcName) return 0;

    HMODULE hMod = GetModuleHandleW(dllName);
    if (!hMod) hMod = LoadLibraryW(dllName);
    if (!hMod) return 0;

    char ansiFunc[128] = {0};
    WideCharToMultiByte(CP_UTF8, 0, funcName, -1, ansiFunc, sizeof(ansiFunc) - 1, NULL, NULL);
    PFN_MenuClickCallback fn = (PFN_MenuClickCallback)(void*)GetProcAddress(hMod, ansiFunc);
    if (!fn) return 0;

    for (int i = 0; i < ms->itemCount; i++) {
        if (ms->items[i].id == id) {
            ms->items[i].callback = fn;
            return 1;
        }
    }
    return 0;
}

int WINAPI Menu_Poll(INT_PTR handle) {
    MenuState* ms = (MenuState*)handle;
    if (!ms || !ms->hwnd) return 0;

    POINT pt;
    GetCursorPos(&pt);
    ScreenToClient(ms->hwnd, &pt);

    int mouseDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    int activeWindow = (GetForegroundWindow() == ms->hwnd);

    ms->hoverIndex = -1;
    ms->lastClickedId = 0;

    for (int i = 0; i < ms->itemCount; i++) {
        MenuItem* it = &ms->items[i];
        BOOL inside = activeWindow && PtInRect(&it->rect, pt);
        it->hovered = inside ? 1 : 0;
        if (inside) {
            ms->hoverIndex = i;
            if (mouseDown && !ms->prevMouseDown) {
                it->pressed = 1;
            } else if (!mouseDown && it->pressed) {
                it->pressed = 0;
                ms->lastClickedId = it->id;
                if (it->callback) {
                    it->callback(it->id, ms->hwnd);
                }
            }
        } else if (!mouseDown) {
            it->pressed = 0;
        }
    }

    ms->prevMouseDown = mouseDown;
    return ms->lastClickedId;
}

int WINAPI Menu_GetHover(INT_PTR handle) {
    MenuState* ms = (MenuState*)handle;
    return ms ? ms->hoverIndex : -1;
}

int WINAPI Menu_GetClicked(INT_PTR handle) {
    MenuState* ms = (MenuState*)handle;
    return ms ? ms->lastClickedId : 0;
}

void WINAPI Menu_DrawOverlay(INT_PTR handle) {
    MenuState* ms = (MenuState*)handle;
    if (!ms || !ms->hwnd) return;

    HDC hdc = GetDC(ms->hwnd);
    if (!hdc) return;

    SetBkMode(hdc, TRANSPARENT);

    // Header Title
    SelectObject(hdc, ms->fontTitle);
    SetTextColor(hdc, RGB(120, 245, 255));
    TextOutW(hdc, 60, 42, L"AVIS // HOLOGRAPHIC COMMAND INTERFACE", 37);

    SelectObject(hdc, ms->fontSub);
    SetTextColor(hdc, RGB(90, 180, 210));
    TextOutW(hdc, 60, 72, L"GPU D3D11 SHADER BACKDROP  |  DYNAMIC DLL EVENT ROUTER", 54);

    for (int i = 0; i < ms->itemCount; i++) {
        MenuItem* it = &ms->items[i];
        COLORREF borderCol = it->hovered ? RGB(255, 95, 220) : RGB(0, 225, 255);
        COLORREF titleCol  = it->hovered ? RGB(255, 255, 255) : RGB(170, 245, 255);
        COLORREF subCol    = it->hovered ? RGB(255, 190, 240) : RGB(100, 195, 220);

        HPEN pen = CreatePen(PS_SOLID, it->hovered ? 2 : 1, borderCol);
        HGDIOBJ oldPen = SelectObject(hdc, pen);
        HGDIOBJ oldBrush = SelectObject(hdc, GetStockObject(NULL_BRUSH));

        Rectangle(hdc, it->rect.left, it->rect.top, it->rect.right, it->rect.bottom);

        // Corner accent ticks
        int tick = 10;
        MoveToEx(hdc, it->rect.left - 3, it->rect.top + tick, NULL);
        LineTo(hdc, it->rect.left - 3, it->rect.top - 3);
        LineTo(hdc, it->rect.left + tick, it->rect.top - 3);

        MoveToEx(hdc, it->rect.right + 2, it->rect.bottom - tick, NULL);
        LineTo(hdc, it->rect.right + 2, it->rect.bottom + 2);
        LineTo(hdc, it->rect.right - tick, it->rect.bottom + 2);

        SelectObject(hdc, oldPen);
        SelectObject(hdc, oldBrush);
        DeleteObject(pen);

        int offset = it->pressed ? 2 : 0;
        SelectObject(hdc, ms->fontTitle);
        SetTextColor(hdc, titleCol);
        TextOutW(hdc, it->rect.left + 22 + offset, it->rect.top + 12 + offset, it->label, (int)wcslen(it->label));

        SelectObject(hdc, ms->fontSub);
        SetTextColor(hdc, subCol);
        TextOutW(hdc, it->rect.left + 24 + offset, it->rect.top + 40 + offset, it->sublabel, (int)wcslen(it->sublabel));
    }

    ReleaseDC(ms->hwnd, hdc);
}
