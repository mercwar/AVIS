#include "avis_combo.h"

#define CB_GLOW_RINGS 5

void WINAPI Combo_Draw(INT_PTR handle, HDC hdc) {
    CustomCombo* cb = (CustomCombo*)handle;
    if (!cb || !hdc) return;

    int visRows = (cb->count <= 0) ? 1 : ((cb->count < CB_MAX_VIS_ROWS) ? cb->count : CB_MAX_VIS_ROWS);
    int listH   = cb->open ? (visRows * CB_ROW_HEIGHT + 8) : 0;
    int totalH  = cb->open ? (cb->h + 4 + listH) : cb->h;

    int pad = 14;
    int bw  = cb->w + pad * 2;
    int bh  = totalH + pad * 2;

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, bw, bh);
    HGDIOBJ oldBmp = SelectObject(memDC, memBmp);

    // Clear off-screen buffer with window background
    RECT fullRc = { 0, 0, bw, bh };
    HBRUSH clearBr = CreateSolidBrush(RGB(12, 16, 26));
    FillRect(memDC, &fullRc, clearBr);
    DeleteObject(clearBr);

    RECT headRc = { pad, pad, pad + cb->w, pad + cb->h };

    COLORREF borderCol = RGB(0, 165, 210);
    COLORREF topCol    = RGB(22, 34, 54);
    COLORREF botCol    = RGB(14, 22, 36);

    if (cb->open || cb->focused) {
        borderCol = RGB(120, 255, 255);
        topCol    = RGB(30, 56, 88);
        botCol    = RGB(18, 34, 56);

        COLORREF glowCols[CB_GLOW_RINGS] = {
            RGB(14, 30, 46),
            RGB(18, 50, 76),
            RGB(22, 82, 120),
            RGB(30, 128, 175),
            RGB(50, 195, 240)
        };

        for (int i = 0; i < CB_GLOW_RINGS; i++) {
            int spread = (CB_GLOW_RINGS - i) * 2;
            RECT gRc = {
                headRc.left - spread,
                headRc.top - spread,
                headRc.right + spread,
                headRc.bottom + spread
            };
            HBRUSH gBr = CreateSolidBrush(glowCols[i]);
            FrameRect(memDC, &gRc, gBr);
            DeleteObject(gBr);
        }
    } else if (cb->hovered) {
        borderCol = RGB(45, 225, 250);
        topCol    = RGB(28, 50, 78);
        botCol    = RGB(16, 30, 50);

        RECT gRc = { headRc.left - 2, headRc.top - 2, headRc.right + 2, headRc.bottom + 2 };
        HBRUSH gBr = CreateSolidBrush(RGB(22, 85, 120));
        FrameRect(memDC, &gRc, gBr);
        DeleteObject(gBr);
    }

    // Two-tone vertical shading for read-only header box
    int midY = (headRc.top + headRc.bottom) / 2;
    RECT topRc = { headRc.left, headRc.top, headRc.right, midY };
    RECT botRc = { headRc.left, midY, headRc.right, headRc.bottom };

    HBRUSH topBr = CreateSolidBrush(topCol);
    HBRUSH botBr = CreateSolidBrush(botCol);
    FillRect(memDC, &topRc, topBr);
    FillRect(memDC, &botRc, botBr);
    DeleteObject(topBr);
    DeleteObject(botBr);

    // Top specular edge highlight
    HPEN hiPen = CreatePen(PS_SOLID, 1, (cb->hovered || cb->open) ? RGB(150, 250, 255) : RGB(55, 115, 155));
    HGDIOBJ oldPen = SelectObject(memDC, hiPen);
    MoveToEx(memDC, headRc.left + 1, headRc.top + 1, NULL);
    LineTo(memDC, headRc.right - 1, headRc.top + 1);
    SelectObject(memDC, oldPen);
    DeleteObject(hiPen);

    // 2px border around header box
    HBRUSH frameBr = CreateSolidBrush(borderCol);
    FrameRect(memDC, &headRc, frameBr);
    RECT innerFrame = { headRc.left + 1, headRc.top + 1, headRc.right - 1, headRc.bottom - 1 };
    FrameRect(memDC, &innerFrame, frameBr);
    DeleteObject(frameBr);

    // Vertical divider before arrow button
    int arrowBoxW = 36;
    int divX = headRc.right - arrowBoxW;
    HPEN divPen = CreatePen(PS_SOLID, 1, RGB(28, 78, 108));
    HGDIOBJ prevDivPen = SelectObject(memDC, divPen);
    MoveToEx(memDC, divX, headRc.top + 4, NULL);
    LineTo(memDC, divX, headRc.bottom - 4);
    SelectObject(memDC, prevDivPen);
    DeleteObject(divPen);

    HFONT font = CreateFontW(
        -17, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI"
    );
    HGDIOBJ oldFont = SelectObject(memDC, font);
    SetBkMode(memDC, TRANSPARENT);

    // Selected label or placeholder
    RECT textRc = { headRc.left + 12, headRc.top + 2, divX - 8, headRc.bottom - 2 };
    if (cb->selected >= 0 && cb->selected < cb->count) {
        SetTextColor(memDC, RGB(235, 248, 255));
        DrawTextW(memDC, cb->items[cb->selected].label, -1, &textRc,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    } else {
        SetTextColor(memDC, RGB(110, 145, 175));
        DrawTextW(memDC, cb->placeholder, -1, &textRc,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    }

    // Chevron glyph (▼ when closed, ▲ when open)
    RECT arrowRc = { divX, headRc.top, headRc.right, headRc.bottom };
    SetTextColor(memDC, (cb->open || cb->hovered) ? RGB(120, 255, 255) : RGB(0, 200, 240));
    DrawTextW(memDC, cb->open ? L"\u25B2" : L"\u25BC", -1, &arrowRc,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    // Floating Dropdown List when open
    if (cb->open && cb->count > 0) {
        RECT dropRc = { headRc.left, headRc.bottom + 4, headRc.right, headRc.bottom + 4 + listH };

        HBRUSH dropBg = CreateSolidBrush(RGB(14, 21, 35));
        FillRect(memDC, &dropRc, dropBg);
        DeleteObject(dropBg);

        HBRUSH dropBorder = CreateSolidBrush(RGB(0, 229, 255));
        FrameRect(memDC, &dropRc, dropBorder);
        RECT dropInner = { dropRc.left + 1, dropRc.top + 1, dropRc.right - 1, dropRc.bottom - 1 };
        FrameRect(memDC, &dropInner, dropBorder);
        DeleteObject(dropBorder);

        int hasScroll = (cb->count > visRows) ? 1 : 0;
        int rowRight  = hasScroll ? (dropRc.right - 16) : (dropRc.right - 4);

        for (int r = 0; r < visRows; r++) {
            int idx = cb->scrollY + r;
            if (idx >= cb->count) break;

            int rTop = dropRc.top + 4 + r * CB_ROW_HEIGHT;
            RECT rRc = { dropRc.left + 4, rTop, rowRight, rTop + CB_ROW_HEIGHT };

            if (idx == cb->hoveredRow) {
                HBRUSH hovBr = CreateSolidBrush(RGB(28, 72, 114));
                FillRect(memDC, &rRc, hovBr);
                DeleteObject(hovBr);
            } else if (idx == cb->selected) {
                HBRUSH selBr = CreateSolidBrush(RGB(20, 48, 78));
                FillRect(memDC, &rRc, selBr);
                DeleteObject(selBr);
            }

            RECT itemTextRc = { rRc.left + 10, rRc.top, rRc.right - 8, rRc.bottom };
            SetTextColor(memDC, (idx == cb->hoveredRow || idx == cb->selected)
                         ? RGB(255, 255, 255) : RGB(205, 230, 245));
            DrawTextW(memDC, cb->items[idx].label, -1, &itemTextRc,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        }

        // Scrollbar when items exceed CB_MAX_VIS_ROWS
        if (hasScroll) {
            int trackTop = dropRc.top + 4;
            int trackBot = dropRc.bottom - 4;
            int trackH   = trackBot - trackTop;

            RECT trackRc = { dropRc.right - 12, trackTop, dropRc.right - 4, trackBot };
            HBRUSH trackBr = CreateSolidBrush(RGB(10, 16, 26));
            FillRect(memDC, &trackRc, trackBr);
            DeleteObject(trackBr);

            int thumbH = (trackH * visRows) / cb->count;
            if (thumbH < 20) thumbH = 20;
            int maxScroll = cb->count - visRows;
            int thumbTop = trackTop + ((trackH - thumbH) * cb->scrollY) / maxScroll;

            COLORREF thumbCol = (cb->draggingScroll || cb->hoverScroll)
                ? RGB(120, 255, 255) : RGB(0, 210, 245);

            RECT thumbRc = { dropRc.right - 12, thumbTop, dropRc.right - 4, thumbTop + thumbH };
            HBRUSH thumbBr = CreateSolidBrush(thumbCol);
            FillRect(memDC, &thumbRc, thumbBr);
            DeleteObject(thumbBr);
        }
    }

    SelectObject(memDC, oldFont);
    DeleteObject(font);

    BitBlt(hdc, cb->x - pad, cb->y - pad, bw, bh, memDC, 0, 0, SRCCOPY);

    SelectObject(memDC, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDC);
}
