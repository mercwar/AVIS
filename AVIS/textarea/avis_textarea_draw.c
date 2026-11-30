#include "avis_textarea.h"

#define TA_GLOW_RINGS 5

void WINAPI TextArea_Draw(INT_PTR handle, HDC hdc) {
    CustomTextArea* ta = (CustomTextArea*)handle;
    if (!ta || !hdc) return;

    int pad = 14;
    int bw = ta->w + pad * 2;
    int bh = ta->h + pad * 2;

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, bw, bh);
    HGDIOBJ oldBmp = SelectObject(memDC, memBmp);

    RECT fullRc = { 0, 0, bw, bh };
    HBRUSH clearBr = CreateSolidBrush(RGB(12, 16, 26));
    FillRect(memDC, &fullRc, clearBr);
    DeleteObject(clearBr);

    RECT boxRc = { pad, pad, pad + ta->w, pad + ta->h };

    COLORREF borderCol = RGB(0, 155, 195);
    COLORREF bgCol     = RGB(15, 22, 36);

    if (ta->focused) {
        borderCol = RGB(120, 255, 255);
        bgCol     = RGB(18, 28, 46);

        COLORREF glowCols[TA_GLOW_RINGS] = {
            RGB(14, 30, 46),
            RGB(18, 50, 76),
            RGB(22, 82, 120),
            RGB(30, 128, 175),
            RGB(50, 195, 240)
        };

        for (int i = 0; i < TA_GLOW_RINGS; i++) {
            int spread = (TA_GLOW_RINGS - i) * 2;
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
    } else if (ta->hovered) {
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
        -17, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas"
    );
    HGDIOBJ oldFont = SelectObject(memDC, font);
    SetBkMode(memDC, TRANSPARENT);

    RECT contentRc = { boxRc.left + 12, boxRc.top + 9, boxRc.right - 18, boxRc.bottom - 9 };

    int savedDC = SaveDC(memDC);
    IntersectClipRect(memDC, contentRc.left, contentRc.top, contentRc.right, contentRc.bottom);

    int totalLines = 1;
    for (int i = 0; i < ta->len; i++) {
        if (ta->text[i] == L'\n') totalLines++;
    }

    if (ta->len == 0 && !ta->focused) {
        SetTextColor(memDC, RGB(95, 125, 150));
        DrawTextW(memDC, ta->placeholder, -1, &contentRc, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX);
    } else {
        SetTextColor(memDC, RGB(235, 248, 255));

        int lineIdx = 0;
        int lineStart = 0;
        int caretDrawn = 0;

        for (int i = 0; i <= ta->len; i++) {
            if (i == ta->len || ta->text[i] == L'\n') {
                int lineLen = i - lineStart;
                int drawY = contentRc.top + (lineIdx - ta->scrollY) * TA_LINE_HEIGHT;

                if (drawY + TA_LINE_HEIGHT >= contentRc.top && drawY <= contentRc.bottom) {
                    if (lineLen > 0) {
                        TextOutW(memDC, contentRc.left, drawY, &ta->text[lineStart], lineLen);
                    }

                    if (ta->focused && ta->caretVisible && !caretDrawn &&
                        ta->caret >= lineStart && ta->caret <= i) {
                        int colLen = ta->caret - lineStart;
                        SIZE colSz = { 0, 0 };
                        if (colLen > 0) {
                            GetTextExtentPoint32W(memDC, &ta->text[lineStart], colLen, &colSz);
                        }
                        int cx = contentRc.left + colSz.cx;
                        HPEN caretPen = CreatePen(PS_SOLID, 2, RGB(0, 245, 255));
                        HGDIOBJ prevPen = SelectObject(memDC, caretPen);
                        MoveToEx(memDC, cx, drawY + 1, NULL);
                        LineTo(memDC, cx, drawY + TA_LINE_HEIGHT - 2);
                        SelectObject(memDC, prevPen);
                        DeleteObject(caretPen);
                        caretDrawn = 1;
                    }
                }

                lineIdx++;
                lineStart = i + 1;
            }
        }
    }

    RestoreDC(memDC, savedDC);

    // Draw interactive scrollbar track & grabbable thumb when content overflows
    int visibleLines = (contentRc.bottom - contentRc.top) / TA_LINE_HEIGHT;
    if (visibleLines < 1) visibleLines = 1;
    if (totalLines > visibleLines) {
        int trackTop = boxRc.top + 6;
        int trackBot = boxRc.bottom - 6;
        int trackH   = trackBot - trackTop;

        // Subtle recessed track groove
        RECT trackRc = { boxRc.right - 12, trackTop, boxRc.right - 4, trackBot };
        HBRUSH trackBr = CreateSolidBrush(RGB(10, 16, 26));
        FillRect(memDC, &trackRc, trackBr);
        DeleteObject(trackBr);

        int thumbH = (trackH * visibleLines) / totalLines;
        if (thumbH < 22) thumbH = 22;
        int maxScroll = totalLines - visibleLines;
        int thumbTop = trackTop + ((trackH - thumbH) * ta->scrollY) / maxScroll;

        COLORREF thumbCol = RGB(45, 130, 170);
        if (ta->draggingScroll) {
            thumbCol = RGB(140, 255, 255);
        } else if (ta->hoverScroll || ta->focused) {
            thumbCol = RGB(0, 229, 255);
        }

        RECT thumbRc = { boxRc.right - 12, thumbTop, boxRc.right - 4, thumbTop + thumbH };
        HBRUSH thumbBr = CreateSolidBrush(thumbCol);
        FillRect(memDC, &thumbRc, thumbBr);
        DeleteObject(thumbBr);
    }

    SelectObject(memDC, oldFont);
    DeleteObject(font);

    BitBlt(hdc, ta->x - pad, ta->y - pad, bw, bh, memDC, 0, 0, SRCCOPY);

    SelectObject(memDC, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDC);
}