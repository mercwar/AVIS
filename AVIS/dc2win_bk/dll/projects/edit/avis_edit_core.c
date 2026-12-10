#include "avis_edit.h"
#include <stdlib.h>

#define ZERO_IDX 0
#define OUT_BUF_LEN 8

static void Edit_InsertChar(CustomEdit* e, wchar_t ch) {
    if (e->len >= EDIT_MAX_LEN - 1) return;
    for (int i = e->len; i >= e->caret; i--) {
        e->text[i + 1] = e->text[i];
    }
    e->text[e->caret] = ch;
    e->len++;
    e->caret++;
    e->text[e->len] = 0;
}

static void Edit_Backspace(CustomEdit* e) {
    if (e->caret <= 0 || e->len <= 0) return;
    for (int i = e->caret - 1; i < e->len; i++) {
        e->text[i] = e->text[i + 1];
    }
    e->len--;
    e->caret--;
    e->text[e->len] = 0;
}

static void Edit_Delete(CustomEdit* e) {
    if (e->caret >= e->len || e->len <= 0) return;
    for (int i = e->caret; i < e->len; i++) {
        e->text[i] = e->text[i + 1];
    }
    e->len--;
    e->text[e->len] = 0;
}

static void Edit_CopyToClipboard(CustomEdit* e) {
    if (e->len <= 0 || !OpenClipboard(e->hwnd)) return;
    EmptyClipboard();
    SIZE_T bytes = (e->len + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (hMem) {
        void* ptr = GlobalLock(hMem);
        if (ptr) {
            memcpy(ptr, e->text, bytes);
            GlobalUnlock(hMem);
            SetClipboardData(CF_UNICODETEXT, hMem);
        }
    }
    CloseClipboard();
}

static void Edit_PasteFromClipboard(CustomEdit* e) {
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT) || !OpenClipboard(e->hwnd)) return;
    HANDLE hData = GetClipboardData(CF_UNICODETEXT);
    if (hData) {
        const wchar_t* clip = (const wchar_t*)GlobalLock(hData);
        if (clip) {
            for (int i = 0; clip[i] != 0; i++) {
                if (clip[i] >= 32 && clip[i] != 127) {
                    Edit_InsertChar(e, clip[i]);
                }
            }
            GlobalUnlock(hData);
        }
    }
    CloseClipboard();
}

INT_PTR WINAPI Edit_Create(HWND hwnd, int x, int y, int w, int h, const wchar_t* placeholder) {
    CustomEdit* e = (CustomEdit*)calloc(1, sizeof(CustomEdit));
    if (!e) return 0;
    e->hwnd = hwnd;
    e->x = x;
    e->y = y;
    e->w = w;
    e->h = h;
    e->caretVisible = 1;
    e->lastBlink = GetTickCount();
    if (placeholder) {
        lstrcpynW(e->placeholder, placeholder, EDIT_PLACEHOLDER_LEN);
    }
    return (INT_PTR)e;
}

int WINAPI Edit_Update(INT_PTR handle) {
    CustomEdit* e = (CustomEdit*)handle;
    if (!e || !IsWindow(e->hwnd)) return 0;

    int dirty = 0;
    int submitted = 0;

    POINT pt;
    GetCursorPos(&pt);
    ScreenToClient(e->hwnd, &pt);

    int inside = (pt.x >= e->x && pt.x <= (e->x + e->w) &&
                  pt.y >= e->y && pt.y <= (e->y + e->h)) ? 1 : 0;

    if (inside != e->hovered) {
        e->hovered = inside;
        dirty = 1;
    }

    int isDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) ? 1 : 0;
    if (isDown && !e->wasDown) {
        int newFocus = inside ? 1 : 0;
        if (newFocus != e->focused) {
            e->focused = newFocus;
            e->caretVisible = 1;
            e->lastBlink = GetTickCount();
            dirty = 1;
        }
        if (newFocus) {
            e->caret = e->len;
            dirty = 1;
        }
    }
    e->wasDown = isDown;

    if (e->focused && GetForegroundWindow() == e->hwnd) {
        DWORD now = GetTickCount();
        if (now - e->lastBlink >= 500) {
            e->caretVisible = !e->caretVisible;
            e->lastBlink = now;
            dirty = 1;
        }

        BYTE kbState[EDIT_KEYS_LEN];
        for (int k = 0; k < EDIT_KEYS_LEN; k++) {
            kbState[k] = (GetAsyncKeyState(k) & 0x8000) ? 0x80 : 0x00;
        }

        int ctrl = (kbState[VK_CONTROL] & 0x80) ? 1 : 0;

        for (int vk = 8; vk < 255; vk++) {
            int downNow = (kbState[vk] & 0x80) ? 1 : 0;
            int downPrev = (e->prevKeys[vk] & 0x80) ? 1 : 0;
            e->prevKeys[vk] = kbState[vk];

            if (!downNow || downPrev) continue;
            if (vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON) continue;
            if (vk == VK_SHIFT || vk == VK_LSHIFT || vk == VK_RSHIFT) continue;
            if (vk == VK_CONTROL || vk == VK_LCONTROL || vk == VK_RCONTROL) continue;
            if (vk == VK_MENU || vk == VK_LMENU || vk == VK_RMENU) continue;

            e->caretVisible = 1;
            e->lastBlink = now;

            if (ctrl && vk == 'C') {
                Edit_CopyToClipboard(e);
            } else if (ctrl && vk == 'V') {
                Edit_PasteFromClipboard(e);
                dirty = 1;
            } else if (ctrl && vk == VK_BACK) {
                e->len = 0;
                e->caret = 0;
                e->text[ZERO_IDX] = 0;
                dirty = 1;
            } else if (vk == VK_BACK) {
                Edit_Backspace(e);
                dirty = 1;
            } else if (vk == VK_DELETE) {
                Edit_Delete(e);
                dirty = 1;
            } else if (vk == VK_LEFT) {
                if (e->caret > 0) { e->caret--; dirty = 1; }
            } else if (vk == VK_RIGHT) {
                if (e->caret < e->len) { e->caret++; dirty = 1; }
            } else if (vk == VK_HOME) {
                if (e->caret != 0) { e->caret = 0; dirty = 1; }
            } else if (vk == VK_END) {
                if (e->caret != e->len) { e->caret = e->len; dirty = 1; }
            } else if (vk == VK_RETURN) {
                submitted = 1;
                MessageBeep(MB_OK);
                dirty = 1;
            } else if (vk == VK_ESCAPE) {
                e->focused = 0;
                dirty = 1;
            } else if (!ctrl) {
                wchar_t outBuf[OUT_BUF_LEN] = { 0 };
                UINT scan = MapVirtualKeyW((UINT)vk, MAPVK_VK_TO_VSC);
                int count = ToUnicode((UINT)vk, scan, kbState, outBuf, OUT_BUF_LEN, 0);
                if (count == 1 && outBuf[ZERO_IDX] >= 32 && outBuf[ZERO_IDX] != 127) {
                    Edit_InsertChar(e, outBuf[ZERO_IDX]);
                    dirty = 1;
                }
            }
        }
    } else {
        ZeroMemory(e->prevKeys, sizeof(e->prevKeys));
    }

    if (dirty) {
        RECT rc = { e->x - 14, e->y - 14, e->x + e->w + 14, e->y + e->h + 14 };
        InvalidateRect(e->hwnd, &rc, FALSE);
        UpdateWindow(e->hwnd);
    }

    return submitted;
}

const wchar_t* WINAPI Edit_GetText(INT_PTR handle) {
    CustomEdit* e = (CustomEdit*)handle;
    if (!e) return L"";
    return e->text;
}

void WINAPI Edit_SetText(INT_PTR handle, const wchar_t* text) {
    CustomEdit* e = (CustomEdit*)handle;
    if (!e) return;
    if (text) {
        lstrcpynW(e->text, text, EDIT_MAX_LEN);
        e->len = lstrlenW(e->text);
    } else {
        e->text[ZERO_IDX] = 0;
        e->len = 0;
    }
    e->caret = e->len;
    RECT rc = { e->x - 14, e->y - 14, e->x + e->w + 14, e->y + e->h + 14 };
    InvalidateRect(e->hwnd, &rc, FALSE);
}

void WINAPI Edit_Destroy(INT_PTR handle) {
    CustomEdit* e = (CustomEdit*)handle;
    if (e) free(e);
}
