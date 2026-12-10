#define UNICODE
#define _UNICODE
#include <windows.h>
#include <stdlib.h>

typedef struct {
    HWND    hwnd;
    int     x;
    int     y;
    int     w;
    int     h;
    wchar_t label[128];
    int     hovered;
    int     pressed;
    int     wasDown;
    int     clicks;
} CustomButton;

INT_PTR WINAPI Btn_Create(HWND hwnd, int x, int y, int w, int h, const wchar_t* label) {
    CustomButton* b = (CustomButton*)calloc(1, sizeof(CustomButton));
    if (!b) return 0;
    b->hwnd = hwnd;
    b->x = x;
    b->y = y;
    b->w = w;
    b->h = h;
    if (label) {
        lstrcpynW(b->label, label, 128);
    }
    return (INT_PTR)b;
}

int WINAPI Btn_Update(INT_PTR handle) {
    CustomButton* b = (CustomButton*)handle;
    if (!b || !IsWindow(b->hwnd)) return 0;

    POINT pt;
    GetCursorPos(&pt);
    ScreenToClient(b->hwnd, &pt);

    int inside = (pt.x >= b->x && pt.x <= (b->x + b->w) &&
                  pt.y >= b->y && pt.y <= (b->y + b->h)) ? 1 : 0;

    int isDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) ? 1 : 0;
    int newPressed = (inside && isDown) ? 1 : 0;
    int clicked = 0;

    if (inside && b->wasDown && !isDown && b->pressed) {
        b->clicks++;
        clicked = 1;
        MessageBeep(MB_OK);
    }

    int dirty = (inside != b->hovered) || (newPressed != b->pressed) || clicked;
    b->hovered = inside;
    b->pressed = newPressed;
    b->wasDown = isDown;

    if (dirty) {
        RECT rc = { b->x - 14, b->y - 14, b->x + b->w + 14, b->y + b->h + 14 };
        InvalidateRect(b->hwnd, &rc, FALSE);
        UpdateWindow(b->hwnd);
    }

    return clicked;
}

void WINAPI Btn_Draw(INT_PTR handle, HDC hdc) {
    CustomButton* b = (CustomButton*)handle;
    if (!b || !hdc) return;

    int pad = 14;
    int bw = b->w + pad * 2;
    int bh = b->h + pad * 2;

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, bw, bh);
    HGDIOBJ oldBmp = SelectObject(memDC, memBmp);

    RECT fullRc = { 0, 0, bw, bh };
    HBRUSH clearBr = CreateSolidBrush(RGB(12, 16, 26));
    FillRect(memDC, &fullRc, clearBr);
    DeleteObject(clearBr);

    int offset = b->pressed ? 2 : 0;
    RECT btnRc = { pad + offset, pad + offset, pad + b->w + offset, pad + b->h + offset };

    COLORREF borderCol = RGB(0, 185, 230);
    COLORREF topCol    = RGB(24, 38, 60);
    COLORREF botCol    = RGB(14, 24, 38);
    COLORREF textCol   = RGB(210, 240, 255);

    if (b->pressed) {
        borderCol = RGB(255, 200, 70);
        topCol    = RGB(18, 32, 48);
        botCol    = RGB(36, 60, 90);
        textCol   = RGB(255, 235, 150);
    } else if (b->hovered) {
        borderCol = RGB(140, 255, 255);
        topCol    = RGB(38, 86, 132);
        botCol    = RGB(20, 48, 80);
        textCol   = RGB(255, 255, 255);

        COLORREF glowCols[5];
        glowCols[0] = RGB(14, 32, 48);
        glowCols[1] = RGB(18, 54, 80);
        glowCols[2] = RGB(22, 88, 128);
        glowCols[3] = RGB(30, 135, 185);
        glowCols[4] = RGB(55, 205, 250);

        for (int i = 0; i < 5; i++) {
            int spread = (5 - i) * 2;
            RECT gRc = {
                btnRc.left - spread,
                btnRc.top - spread,
                btnRc.right + spread,
                btnRc.bottom + spread
            };
            HBRUSH gBr = CreateSolidBrush(glowCols[i]);
            FrameRect(memDC, &gRc, gBr);
            DeleteObject(gBr);
        }
    }

    int midY = (btnRc.top + btnRc.bottom) / 2;
    RECT topRc = { btnRc.left, btnRc.top, btnRc.right, midY };
    RECT botRc = { btnRc.left, midY, btnRc.right, btnRc.bottom };

    HBRUSH topBr = CreateSolidBrush(topCol);
    HBRUSH botBr = CreateSolidBrush(botCol);
    FillRect(memDC, &topRc, topBr);
    FillRect(memDC, &botRc, botBr);
    DeleteObject(topBr);
    DeleteObject(botBr);

    HPEN hiPen = CreatePen(PS_SOLID, 1, b->hovered ? RGB(190, 255, 255) : RGB(65, 135, 175));
    HGDIOBJ oldPen = SelectObject(memDC, hiPen);
    MoveToEx(memDC, btnRc.left + 1, btnRc.top + 1, NULL);
    LineTo(memDC, btnRc.right - 1, btnRc.top + 1);
    SelectObject(memDC, oldPen);
    DeleteObject(hiPen);

    HBRUSH frameBr = CreateSolidBrush(borderCol);
    FrameRect(memDC, &btnRc, frameBr);
    RECT innerFrame = { btnRc.left + 1, btnRc.top + 1, btnRc.right - 1, btnRc.bottom - 1 };
    FrameRect(memDC, &innerFrame, frameBr);
    DeleteObject(frameBr);

    wchar_t display[256];
    wsprintfW(display, L"%s  [%d]", b->label, b->clicks);

    HFONT font = CreateFontW(
        -18, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI"
    );
    HGDIOBJ oldFont = SelectObject(memDC, font);
    SetBkMode(memDC, TRANSPARENT);
    SetTextColor(memDC, textCol);
    DrawTextW(memDC, display, -1, &btnRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    SelectObject(memDC, oldFont);
    DeleteObject(font);

    BitBlt(hdc, b->x - pad, b->y - pad, bw, bh, memDC, 0, 0, SRCCOPY);

    SelectObject(memDC, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDC);
}

void WINAPI Btn_Destroy(INT_PTR handle) {
    CustomButton* b = (CustomButton*)handle;
    if (b) free(b);
}
