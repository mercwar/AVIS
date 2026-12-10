#include "avis_edit.h"

#define GLOW_RINGS 5

void WINAPI Edit_Draw(INT_PTR handle, HDC hdc) {
    CustomEdit* e = (CustomEdit*)handle;
    if (!e || !hdc) return;

    int pad = 14;
    int bw = e->w + pad * 2;
    int bh = e->h + pad * 2;

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, bw, bh);
    HGDIOBJ oldBmp = SelectObject(memDC, memBmp);

    RECT fullRc = { 0, 0, bw, bh };
    HBRUSH clearBr = CreateSolidBrush(RGB(12, 16, 26));
    FillRect(memDC, &fullRc, clearBr);
    DeleteObject(clearBr);

    RECT boxRc = { pad, pad, pad + e->w, pad + e->h };

    COLORREF borderCol = RGB(0, 155, 195);
    COLORREF bgCol     = RGB(15, 22, 36);

    if (e->focused) {
        borderCol = RGB(120, 255, 255);
        bgCol     = RGB(18, 28, 46);

        COLORREF glowCols[GLOW_RINGS] = {
            RGB(14, 30, 46),
            RGB(18, 50, 76),
            RGB(22, 82, 120),
            RGB(30, 128, 175),
            RGB(50, 195, 240)
        };

        for (int i = 0; i < GLOW_RINGS; i++) {
            int spread = (GLOW_RINGS - i) * 2;
            RECT gRc = {
                boxRc.left - spread,
                boxRc.top - spread,
                boxRc.right + spread,
                boxRc.bottom + spread
            };
            HBRUSH gBr = CreateSolidBrush(glowCols[i]);
            FrameRect(memDC, &gRc, gBr);
            DeleteObject(gBr);
        }
    } else if (e->hovered) {
        borderCol = RGB(45, 215, 245);
        bgCol     = RGB(17, 26, 42);

        RECT gRc = { boxRc.left - 2, boxRc.top - 2, boxRc.right + 2, boxRc.bottom + 2 };
        HBRUSH gBr = CreateSolidBrush(RGB(22, 85, 120));
        FrameRect(memDC, &gRc, gBr);
        DeleteObject(gBr);
    }

    HBRUSH bgBr = CreateSolidBrush(bgCol);
    FillRect(memDC, &boxRc, bgBr);
    DeleteObject(bgBr);

    HPEN shPen = CreatePen(PS_SOLID, 1, RGB(8, 12, 20));
    HGDIOBJ oldPen = SelectObject(memDC, shPen);
    MoveToEx(memDC, boxRc.left + 1, boxRc.top + 1, NULL);
    LineTo(memDC, boxRc.right - 1, boxRc.top + 1);
    SelectObject(memDC, oldPen);
    DeleteObject(shPen);

    HBRUSH frameBr = CreateSolidBrush(borderCol);
    FrameRect(memDC, &boxRc, frameBr);
    RECT innerFrame = { boxRc.left + 1, boxRc.top + 1, boxRc.right - 1, boxRc.bottom - 1 };
    FrameRect(memDC, &innerFrame, frameBr);
    DeleteObject(frameBr);

    HFONT font = CreateFontW(
        -18, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI"
    );
    HGDIOBJ oldFont = SelectObject(memDC, font);
    SetBkMode(memDC, TRANSPARENT);

    RECT textRc = { boxRc.left + 12, boxRc.top + 2, boxRc.right - 12, boxRc.bottom - 2 };

    int savedDC = SaveDC(memDC);
    IntersectClipRect(memDC, textRc.left, textRc.top, textRc.right, textRc.bottom);

    SIZE caretSz = { 0, 0 };
    if (e->caret > 0) {
        GetTextExtentPoint32W(memDC, e->text, e->caret, &caretSz);
    }

    int innerW = textRc.right - textRc.left;
    int scrollX = 0;
    if (caretSz.cx > innerW - 4) {
        scrollX = caretSz.cx - (innerW - 4);
    }

    if (e->len == 0 && !e->focused) {
        SetTextColor(memDC, RGB(95, 125, 150));
        DrawTextW(memDC, e->placeholder, -1, &textRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    } else {
        SetTextColor(memDC, RGB(235, 248, 255));
        RECT scrolledRc = textRc;
        scrolledRc.left -= scrollX;
        DrawTextW(memDC, e->text, e->len, &scrolledRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    if (e->focused && e->caretVisible) {
        int cx = textRc.left + caretSz.cx - scrollX;
        int cyTop = boxRc.top + 9;
        int cyBot = boxRc.bottom - 9;
        HPEN caretPen = CreatePen(PS_SOLID, 2, RGB(0, 245, 255));
        HGDIOBJ prevPen = SelectObject(memDC, caretPen);
        MoveToEx(memDC, cx, cyTop, NULL);
        LineTo(memDC, cx, cyBot);
        SelectObject(memDC, prevPen);
        DeleteObject(caretPen);
    }

    RestoreDC(memDC, savedDC);
    SelectObject(memDC, oldFont);
    DeleteObject(font);

    BitBlt(hdc, e->x - pad, e->y - pad, bw, bh, memDC, 0, 0, SRCCOPY);

    SelectObject(memDC, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDC);
}
