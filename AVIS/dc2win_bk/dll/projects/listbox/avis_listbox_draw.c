#include "avis_listbox.h"

#define LB_GLOW_RINGS 5

void WINAPI List_Draw(INT_PTR handle, HDC hdc) {
    CustomListBox* lb = (CustomListBox*)handle;
    if (!lb || !hdc) return;

    int pad = 14;
    int bw = lb->w + pad * 2;
    int bh = lb->h + pad * 2;

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, bw, bh);
    HGDIOBJ oldBmp = SelectObject(memDC, memBmp);

    RECT fullRc = { 0, 0, bw, bh };
    HBRUSH clearBr = CreateSolidBrush(RGB(12, 16, 26));
    FillRect(memDC, &fullRc, clearBr);
    DeleteObject(clearBr);

    RECT boxRc = { pad, pad, pad + lb->w, pad + lb->h };

    COLORREF borderCol = RGB(0, 155, 195);
    COLORREF bgCol     = RGB(14, 20, 34);

    if (lb->focused) {
        borderCol = RGB(120, 255, 255);
        bgCol     = RGB(16, 25, 42);

        COLORREF glowCols[LB_GLOW_RINGS] = {
            RGB(14, 30, 46),
            RGB(18, 50, 76),
            RGB(22, 82, 120),
            RGB(30, 128, 175),
            RGB(50, 195, 240)
        };

        for (int i = 0; i < LB_GLOW_RINGS; i++) {
            int spread = (LB_GLOW_RINGS - i) * 2;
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
    } else if (lb->hovered) {
        borderCol = RGB(45, 215, 245);
        bgCol     = RGB(16, 24, 40);

        RECT gRc = { boxRc.left - 2, boxRc.top - 2, boxRc.right + 2, boxRc.bottom + 2 };
        HBRUSH gBr = CreateSolidBrush(RGB(22, 85, 120));
        FrameRect(memDC, &gRc, gBr);
        DeleteObject(gBr);
    }

    HBRUSH bgBr = CreateSolidBrush(bgCol);
    FillRect(memDC, &boxRc, bgBr);
    DeleteObject(bgBr);

    HBRUSH frameBr = CreateSolidBrush(borderCol);
    FrameRect(memDC, &boxRc, frameBr);
    RECT innerFrame = { boxRc.left + 1, boxRc.top + 1, boxRc.right - 1, boxRc.bottom - 1 };
    FrameRect(memDC, &innerFrame, frameBr);
    DeleteObject(frameBr);

    HFONT font = CreateFontW(
        -16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas"
    );
    HGDIOBJ oldFont = SelectObject(memDC, font);
    SetBkMode(memDC, TRANSPARENT);

    RECT contentRc = { boxRc.left + 6, boxRc.top + 8, boxRc.right - 18, boxRc.bottom - 8 };
    int savedDC = SaveDC(memDC);
    IntersectClipRect(memDC, contentRc.left, contentRc.top, contentRc.right, contentRc.bottom);

    int visRows = (contentRc.bottom - contentRc.top) / LB_ROW_HEIGHT;
    if (visRows < 1) visRows = 1;

    if (lb->count == 0) {
        SetTextColor(memDC, RGB(95, 125, 150));
        TextOutW(memDC, contentRc.left + 10, contentRc.top + 6, L"[No items loaded]", 17);
    } else {
        for (int r = 0; r <= visRows; r++) {
            int idx = lb->scrollY + r;
            if (idx >= lb->count) break;

            ListItem* item = &lb->items[idx];
            int rowTop = contentRc.top + r * LB_ROW_HEIGHT;
            RECT rowRc = { contentRc.left, rowTop, contentRc.right, rowTop + LB_ROW_HEIGHT };

            if (idx == lb->selected) {
                HBRUSH selBr = CreateSolidBrush(RGB(26, 68, 108));
                FillRect(memDC, &rowRc, selBr);
                DeleteObject(selBr);

                HBRUSH selBorder = CreateSolidBrush(RGB(0, 229, 255));
                FrameRect(memDC, &rowRc, selBorder);
                DeleteObject(selBorder);
            } else if (idx == lb->hoveredRow) {
                HBRUSH hovBr = CreateSolidBrush(RGB(20, 42, 68));
                FillRect(memDC, &rowRc, hovBr);
                DeleteObject(hovBr);
            }

            // Color-code text by tag (0 = normal file, 1 = folder, 2 = drive)
            COLORREF txtCol = RGB(215, 235, 248);
            if (item->tag == 2) {
                txtCol = RGB(255, 210, 90);
            } else if (item->tag == 1) {
                txtCol = RGB(115, 225, 255);
            } else if (idx == lb->selected) {
                txtCol = RGB(255, 255, 255);
            }

            int textX = contentRc.left + 10 + item->indent * 18;
            int textY = rowTop + 4;
            SetTextColor(memDC, txtCol);
            TextOutW(memDC, textX, textY, item->label, lstrlenW(item->label));
        }
    }

    RestoreDC(memDC, savedDC);

    if (lb->count > visRows) {
        int trackTop = boxRc.top + 6;
        int trackBot = boxRc.bottom - 6;
        int trackH   = trackBot - trackTop;

        RECT trackRc = { boxRc.right - 12, trackTop, boxRc.right - 4, trackBot };
        HBRUSH trackBr = CreateSolidBrush(RGB(10, 16, 26));
        FillRect(memDC, &trackRc, trackBr);
        DeleteObject(trackBr);

        int thumbH = (trackH * visRows) / lb->count;
        if (thumbH < 22) thumbH = 22;
        int maxScroll = lb->count - visRows;
        int thumbTop = trackTop + ((trackH - thumbH) * lb->scrollY) / maxScroll;

        COLORREF thumbCol = RGB(45, 130, 170);
        if (lb->draggingScroll) {
            thumbCol = RGB(140, 255, 255);
        } else if (lb->hoverScroll || lb->focused) {
            thumbCol = RGB(0, 229, 255);
        }

        RECT thumbRc = { boxRc.right - 12, thumbTop, boxRc.right - 4, thumbTop + thumbH };
        HBRUSH thumbBr = CreateSolidBrush(thumbCol);
        FillRect(memDC, &thumbRc, thumbBr);
        DeleteObject(thumbBr);
    }

    SelectObject(memDC, oldFont);
    DeleteObject(font);

    BitBlt(hdc, lb->x - pad, lb->y - pad, bw, bh, memDC, 0, 0, SRCCOPY);

    SelectObject(memDC, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDC);
}
