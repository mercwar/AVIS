#include "avis_textarea.h"
#include <stdlib.h>

#define ZERO_IDX    0
#define OUT_BUF_LEN 8

static int TA_CountLines(CustomTextArea* ta) {
    int lines = 1;
    for (int i = 0; i < ta->len; i++) {
        if (ta->text[i] == L'\n') lines++;
    }
    return lines;
}

static int TA_VisibleLines(CustomTextArea* ta) {
    int innerH = ta->h - 18;
    int vis = innerH / TA_LINE_HEIGHT;
    return (vis < 1) ? 1 : vis;
}

static void TA_RedrawNow(CustomTextArea* ta) {
    if (!ta || !IsWindow(ta->hwnd)) return;
    HDC hdc = GetDC(ta->hwnd);
    if (hdc) {
        TextArea_Draw((INT_PTR)ta, hdc);
        ReleaseDC(ta->hwnd, hdc);
    }
}

static void TA_InsertChar(CustomTextArea* ta, wchar_t ch) {
    if (ta->len >= TA_MAX_LEN - 1) return;
    for (int i = ta->len; i >= ta->caret; i--) {
        ta->text[i + 1] = ta->text[i];
    }
    ta->text[ta->caret] = ch;
    ta->len++;
    ta->caret++;
    ta->text[ta->len] = 0;
}

static void TA_Backspace(CustomTextArea* ta) {
    if (ta->caret <= 0 || ta->len <= 0) return;
    for (int i = ta->caret - 1; i < ta->len; i++) {
        ta->text[i] = ta->text[i + 1];
    }
    ta->len--;
    ta->caret--;
    ta->text[ta->len] = 0;
}

static void TA_Delete(CustomTextArea* ta) {
    if (ta->caret >= ta->len || ta->len <= 0) return;
    for (int i = ta->caret; i < ta->len; i++) {
        ta->text[i] = ta->text[i + 1];
    }
    ta->len--;
    ta->text[ta->len] = 0;
}

static int TA_GetLineStart(CustomTextArea* ta, int pos) {
    int p = pos;
    while (p > 0 && ta->text[p - 1] != L'\n') {
        p--;
    }
    return p;
}

static int TA_GetLineEnd(CustomTextArea* ta, int pos) {
    int p = pos;
    while (p < ta->len && ta->text[p] != L'\n') {
        p++;
    }
    return p;
}

static void TA_MoveVertical(CustomTextArea* ta, int dir) {
    int curStart = TA_GetLineStart(ta, ta->caret);
    int col = ta->caret - curStart;

    if (dir < 0) {
        if (curStart == 0) {
            ta->caret = 0;
            return;
        }
        int prevEnd = curStart - 1;
        int prevStart = TA_GetLineStart(ta, prevEnd);
        int prevLen = prevEnd - prevStart;
        ta->caret = prevStart + (col < prevLen ? col : prevLen);
    } else {
        int curEnd = TA_GetLineEnd(ta, ta->caret);
        if (curEnd >= ta->len) {
            ta->caret = ta->len;
            return;
        }
        int nextStart = curEnd + 1;
        int nextEnd = TA_GetLineEnd(ta, nextStart);
        int nextLen = nextEnd - nextStart;
        ta->caret = nextStart + (col < nextLen ? col : nextLen);
    }
}

static void TA_EnsureCaretVisible(CustomTextArea* ta) {
    int caretLine = 0;
    for (int i = 0; i < ta->caret; i++) {
        if (ta->text[i] == L'\n') caretLine++;
    }

    int visibleLines = TA_VisibleLines(ta);

    if (caretLine < ta->scrollY) {
        ta->scrollY = caretLine;
    } else if (caretLine >= ta->scrollY + visibleLines) {
        ta->scrollY = caretLine - visibleLines + 1;
    }
    if (ta->scrollY < 0) ta->scrollY = 0;
}

static void TA_CopyToClipboard(CustomTextArea* ta) {
    if (ta->len <= 0 || !OpenClipboard(ta->hwnd)) return;
    EmptyClipboard();

    int extra = 0;
    for (int i = 0; i < ta->len; i++) {
        if (ta->text[i] == L'\n') extra++;
    }

    SIZE_T bytes = (ta->len + extra + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (hMem) {
        wchar_t* dst = (wchar_t*)GlobalLock(hMem);
        if (dst) {
            int j = 0;
            for (int i = 0; i < ta->len; i++) {
                if (ta->text[i] == L'\n') {
                    dst[j++] = L'\r';
                }
                dst[j++] = ta->text[i];
            }
            dst[j] = 0;
            GlobalUnlock(hMem);
            SetClipboardData(CF_UNICODETEXT, hMem);
        }
    }
    CloseClipboard();
}

static void TA_PasteFromClipboard(CustomTextArea* ta) {
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT) || !OpenClipboard(ta->hwnd)) return;
    HANDLE hData = GetClipboardData(CF_UNICODETEXT);
    if (hData) {
        const wchar_t* clip = (const wchar_t*)GlobalLock(hData);
        if (clip) {
            for (int i = 0; clip[i] != 0; i++) {
                if (clip[i] == L'\r') continue;
                if (clip[i] == L'\n' || clip[i] == L'\t' || (clip[i] >= 32 && clip[i] != 127)) {
                    TA_InsertChar(ta, clip[i] == L'\t' ? L' ' : clip[i]);
                }
            }
            GlobalUnlock(hData);
        }
    }
    CloseClipboard();
}

INT_PTR WINAPI TextArea_Create(HWND hwnd, int x, int y, int w, int h, const wchar_t* placeholder) {
    CustomTextArea* ta = (CustomTextArea*)calloc(1, sizeof(CustomTextArea));
    if (!ta) return 0;
    ta->hwnd = hwnd;
    ta->x = x;
    ta->y = y;
    ta->w = w;
    ta->h = h;
    ta->caretVisible = 1;
    ta->lastBlink = GetTickCount();
    if (placeholder) {
        lstrcpynW(ta->placeholder, placeholder, TA_PLACEHOLDER_LEN);
    }
    return (INT_PTR)ta;
}

int WINAPI TextArea_Update(INT_PTR handle) {
    CustomTextArea* ta = (CustomTextArea*)handle;
    if (!ta || !IsWindow(ta->hwnd)) return 0;

    int dirty = 0;
    int changed = 0;

    POINT pt;
    GetCursorPos(&pt);
    ScreenToClient(ta->hwnd, &pt);

    int inside = (pt.x >= ta->x && pt.x <= (ta->x + ta->w) &&
                  pt.y >= ta->y && pt.y <= (ta->y + ta->h)) ? 1 : 0;

    if (inside != ta->hovered) {
        ta->hovered = inside;
        dirty = 1;
    }

    int totalLines   = TA_CountLines(ta);
    int visibleLines = TA_VisibleLines(ta);
    int hasScroll    = (totalLines > visibleLines) ? 1 : 0;
    int maxScroll    = hasScroll ? (totalLines - visibleLines) : 0;

    // Scrollbar geometry in client coordinates (14px wide hit zone on right edge)
    int sbLeft  = ta->x + ta->w - 14;
    int sbRight = ta->x + ta->w - 2;
    int trackTop = ta->y + 6;
    int trackBot = ta->y + ta->h - 6;
    int trackH   = trackBot - trackTop;
    int thumbH   = hasScroll ? ((trackH * visibleLines) / totalLines) : trackH;
    if (thumbH < 22) thumbH = 22;
    int thumbTop = (hasScroll && maxScroll > 0)
        ? (trackTop + ((trackH - thumbH) * ta->scrollY) / maxScroll)
        : trackTop;

    int onScrollbar = (hasScroll && pt.x >= sbLeft && pt.x <= sbRight &&
                       pt.y >= trackTop && pt.y <= trackBot) ? 1 : 0;

    if (onScrollbar != ta->hoverScroll) {
        ta->hoverScroll = onScrollbar;
        dirty = 1;
    }

    int isDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) ? 1 : 0;

    // Handle active scrollbar thumb dragging
    if (ta->draggingScroll) {
        if (isDown && hasScroll && (trackH - thumbH) > 0) {
            int dy = pt.y - ta->dragStartY;
            int newScroll = ta->dragStartScroll + (dy * maxScroll) / (trackH - thumbH);
            if (newScroll < 0) newScroll = 0;
            if (newScroll > maxScroll) newScroll = maxScroll;
            if (newScroll != ta->scrollY) {
                ta->scrollY = newScroll;
                dirty = 1;
            }
        } else if (!isDown) {
            ta->draggingScroll = 0;
            dirty = 1;
        }
    } else if (isDown && !ta->wasDown) {
        if (onScrollbar) {
            ta->focused = 1;
            ta->draggingScroll = 1;
            // If user clicked on the track outside the thumb, jump thumb center to cursor first
            if (pt.y < thumbTop || pt.y > thumbTop + thumbH) {
                int targetThumbTop = pt.y - (thumbH / 2);
                if (targetThumbTop < trackTop) targetThumbTop = trackTop;
                if (targetThumbTop > trackBot - thumbH) targetThumbTop = trackBot - thumbH;
                if ((trackH - thumbH) > 0) {
                    ta->scrollY = ((targetThumbTop - trackTop) * maxScroll) / (trackH - thumbH);
                }
            }
            ta->dragStartY = pt.y;
            ta->dragStartScroll = ta->scrollY;
            dirty = 1;
        } else {
            int newFocus = inside ? 1 : 0;
            if (newFocus != ta->focused) {
                ta->focused = newFocus;
                ta->caretVisible = 1;
                ta->lastBlink = GetTickCount();
                dirty = 1;
            }
            if (newFocus) {
                ta->caret = ta->len;
                TA_EnsureCaretVisible(ta);
                dirty = 1;
            }
        }
    }
    ta->wasDown = isDown;

    if (ta->focused && GetForegroundWindow() == ta->hwnd) {
        DWORD now = GetTickCount();
        if (now - ta->lastBlink >= 500) {
            ta->caretVisible = !ta->caretVisible;
            ta->lastBlink = now;
            dirty = 1;
        }

        BYTE kbState[TA_KEYS_LEN];
        for (int k = 0; k < TA_KEYS_LEN; k++) {
            kbState[k] = (GetAsyncKeyState(k) & 0x8000) ? 0x80 : 0x00;
        }

        int ctrl = (kbState[VK_CONTROL] & 0x80) ? 1 : 0;

        for (int vk = 8; vk < 255; vk++) {
            int downNow = (kbState[vk] & 0x80) ? 1 : 0;
            int downPrev = (ta->prevKeys[vk] & 0x80) ? 1 : 0;
            ta->prevKeys[vk] = kbState[vk];

            if (!downNow || downPrev) continue;
            if (vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON) continue;
            if (vk == VK_SHIFT || vk == VK_LSHIFT || vk == VK_RSHIFT) continue;
            if (vk == VK_CONTROL || vk == VK_LCONTROL || vk == VK_RCONTROL) continue;
            if (vk == VK_MENU || vk == VK_LMENU || vk == VK_RMENU) continue;

            ta->caretVisible = 1;
            ta->lastBlink = now;

            if (ctrl && vk == 'C') {
                TA_CopyToClipboard(ta);
            } else if (ctrl && vk == 'V') {
                TA_PasteFromClipboard(ta);
                TA_EnsureCaretVisible(ta);
                dirty = 1;
                changed = 1;
            } else if (ctrl && vk == VK_BACK) {
                ta->len = 0;
                ta->caret = 0;
                ta->scrollY = 0;
                ta->text[ZERO_IDX] = 0;
                dirty = 1;
                changed = 1;
} else if (vk == VK_RETURN) {
TA_InsertChar(ta, L'\n');
TA_EnsureCaretVisible(ta);
dirty = 1;
changed = 1;
} else if (vk == VK_TAB) {
TA_InsertChar(ta, L' ');
TA_InsertChar(ta, L' ');
TA_InsertChar(ta, L' ');
TA_InsertChar(ta, L' ');
TA_EnsureCaretVisible(ta);
dirty = 1;
changed = 1;
} else if (vk == VK_BACK) {
TA_Backspace(ta);
TA_EnsureCaretVisible(ta);
dirty = 1;
changed = 1;
} else if (vk == VK_DELETE) {
TA_Delete(ta);
TA_EnsureCaretVisible(ta);
dirty = 1;
changed = 1;
} else if (vk == VK_LEFT) {
if (ta->caret > 0) {
ta->caret--;
TA_EnsureCaretVisible(ta);
dirty = 1;
}
} else if (vk == VK_RIGHT) {
if (ta->caret < ta->len) {
ta->caret++;
TA_EnsureCaretVisible(ta);
dirty = 1;
}
} else if (vk == VK_UP) {
TA_MoveVertical(ta, -1);
TA_EnsureCaretVisible(ta);
dirty = 1;
} else if (vk == VK_DOWN) {
TA_MoveVertical(ta, 1);
TA_EnsureCaretVisible(ta);
dirty = 1;
} else if (vk == VK_HOME) {
ta->caret = TA_GetLineStart(ta, ta->caret);
TA_EnsureCaretVisible(ta);
dirty = 1;
} else if (vk == VK_END) {
ta->caret = TA_GetLineEnd(ta, ta->caret);
TA_EnsureCaretVisible(ta);
dirty = 1;
} else if (vk == VK_ESCAPE) {
ta->focused = 0;
dirty = 1;
} else if (!ctrl) {
wchar_t outBuf[OUT_BUF_LEN] = { 0 };
UINT scan = MapVirtualKeyW((UINT)vk, MAPVK_VK_TO_VSC);
int count = ToUnicode((UINT)vk, scan, kbState, outBuf, OUT_BUF_LEN, 0);
if (count == 1 && outBuf[ZERO_IDX] >= 32 && outBuf[ZERO_IDX] != 127) {
TA_InsertChar(ta, outBuf[ZERO_IDX]);
TA_EnsureCaretVisible(ta);
dirty = 1;
changed = 1;
}
}
}
} else {
ZeroMemory(ta->prevKeys, sizeof(ta->prevKeys));
}
if (dirty) {
TA_RedrawNow(ta);
}
return changed;
}
const wchar_t* WINAPI TextArea_GetText(INT_PTR handle) {
CustomTextArea* ta = (CustomTextArea*)handle;
if (!ta) return L"";
return ta->text;
}
void WINAPI TextArea_SetText(INT_PTR handle, const wchar_t* text) {
CustomTextArea* ta = (CustomTextArea*)handle;
if (!ta) return;
if (text) {
int j = 0;
for (int i = 0; text[i] != 0 && j < TA_MAX_LEN - 1; i++) {
if (text[i] == L'\r') continue;
ta->text[j++] = text[i];
}
ta->text[j] = 0;
ta->len = j;
} else {
ta->text[ZERO_IDX] = 0;
ta->len = 0;
}
ta->caret = ta->len;
ta->scrollY = 0;
TA_EnsureCaretVisible(ta);
TA_RedrawNow(ta);
}
void WINAPI TextArea_Destroy(INT_PTR handle) {
CustomTextArea* ta = (CustomTextArea*)handle;
if (ta) free(ta);
}