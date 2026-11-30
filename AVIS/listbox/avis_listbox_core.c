#include "avis_listbox.h"
#include <stdlib.h>

#define ZERO_IDX 0
#define NAV_COUNT 6

static int LB_VisibleRows(CustomListBox* lb) {
    int innerH = lb->h - 16;
    int rows = innerH / LB_ROW_HEIGHT;
    return (rows < 1) ? 1 : rows;
}

static void LB_RedrawNow(CustomListBox* lb) {
    if (!lb || !IsWindow(lb->hwnd)) return;
    HDC hdc = GetDC(lb->hwnd);
    if (hdc) {
        List_Draw((INT_PTR)lb, hdc);
        ReleaseDC(lb->hwnd, hdc);
    }
}

static void LB_ClampScroll(CustomListBox* lb) {
    int vis = LB_VisibleRows(lb);
    int maxScroll = lb->count - vis;
    if (maxScroll < 0) maxScroll = 0;
    if (lb->scrollY > maxScroll) lb->scrollY = maxScroll;
    if (lb->scrollY < 0) lb->scrollY = 0;
}

static void LB_EnsureVisible(CustomListBox* lb, int idx) {
    if (idx < 0 || idx >= lb->count) return;
    int vis = LB_VisibleRows(lb);
    if (idx < lb->scrollY) {
        lb->scrollY = idx;
    } else if (idx >= lb->scrollY + vis) {
        lb->scrollY = idx - vis + 1;
    }
    LB_ClampScroll(lb);
}

INT_PTR WINAPI List_Create(HWND hwnd, int x, int y, int w, int h) {
    CustomListBox* lb = (CustomListBox*)calloc(1, sizeof(CustomListBox));
    if (!lb) return 0;
    lb->items = (ListItem*)calloc(LB_MAX_ITEMS, sizeof(ListItem));
    if (!lb->items) {
        free(lb);
        return 0;
    }
    lb->hwnd = hwnd;
    lb->x = x;
    lb->y = y;
    lb->w = w;
    lb->h = h;
    lb->selected = -1;
    lb->hoveredRow = -1;
    lb->lastClickIdx = -1;
    return (INT_PTR)lb;
}

void WINAPI List_Clear(INT_PTR handle) {
    CustomListBox* lb = (CustomListBox*)handle;
    if (!lb) return;
    lb->count = 0;
    lb->selected = -1;
    lb->hoveredRow = -1;
    lb->scrollY = 0;
    lb->doubleClicked = 0;
    LB_RedrawNow(lb);
}

int WINAPI List_AddItem(INT_PTR handle, const wchar_t* label, const wchar_t* data, int indent, int tag) {
    CustomListBox* lb = (CustomListBox*)handle;
    if (!lb || lb->count >= LB_MAX_ITEMS) return -1;

    int idx = lb->count;
    ListItem* item = &lb->items[idx];
    ZeroMemory(item, sizeof(ListItem));

    if (label) lstrcpynW(item->label, label, LB_LABEL_LEN);
    if (data)  lstrcpynW(item->data, data, LB_DATA_LEN);
    item->indent = indent;
    item->tag = tag;

    lb->count++;
    if (lb->selected < 0) lb->selected = 0;
    return idx;
}

int WINAPI List_Update(INT_PTR handle) {
    CustomListBox* lb = (CustomListBox*)handle;
    if (!lb || !IsWindow(lb->hwnd)) return 0;

    int dirty = 0;
    int changed = 0;
    lb->doubleClicked = 0;

    POINT pt;
    GetCursorPos(&pt);
    ScreenToClient(lb->hwnd, &pt);

    int inside = (pt.x >= lb->x && pt.x <= (lb->x + lb->w) &&
                  pt.y >= lb->y && pt.y <= (lb->y + lb->h)) ? 1 : 0;

    if (inside != lb->hovered) {
        lb->hovered = inside;
        dirty = 1;
    }

    int visRows   = LB_VisibleRows(lb);
    int hasScroll = (lb->count > visRows) ? 1 : 0;
    int maxScroll = hasScroll ? (lb->count - visRows) : 0;

    int sbLeft   = lb->x + lb->w - 14;
    int sbRight  = lb->x + lb->w - 2;
    int trackTop = lb->y + 6;
    int trackBot = lb->y + lb->h - 6;
    int trackH   = trackBot - trackTop;
    int thumbH   = hasScroll ? ((trackH * visRows) / lb->count) : trackH;
    if (thumbH < 22) thumbH = 22;
    int thumbTop = (hasScroll && maxScroll > 0)
        ? (trackTop + ((trackH - thumbH) * lb->scrollY) / maxScroll)
        : trackTop;

    int onScrollbar = (hasScroll && pt.x >= sbLeft && pt.x <= sbRight &&
                       pt.y >= trackTop && pt.y <= trackBot) ? 1 : 0;

    if (onScrollbar != lb->hoverScroll) {
        lb->hoverScroll = onScrollbar;
        dirty = 1;
    }

    int newHoverRow = -1;
    if (inside && !onScrollbar) {
        int relY = pt.y - (lb->y + 8);
        if (relY >= 0) {
            int rowIdx = lb->scrollY + (relY / LB_ROW_HEIGHT);
            if (rowIdx >= 0 && rowIdx < lb->count) {
                newHoverRow = rowIdx;
            }
        }
    }
    if (newHoverRow != lb->hoveredRow) {
        lb->hoveredRow = newHoverRow;
        dirty = 1;
    }

    int isDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) ? 1 : 0;

    if (lb->draggingScroll) {
        if (isDown && hasScroll && (trackH - thumbH) > 0) {
            int dy = pt.y - lb->dragStartY;
            int newScroll = lb->dragStartScroll + (dy * maxScroll) / (trackH - thumbH);
            if (newScroll < 0) newScroll = 0;
            if (newScroll > maxScroll) newScroll = maxScroll;
            if (newScroll != lb->scrollY) {
                lb->scrollY = newScroll;
                dirty = 1;
            }
        } else if (!isDown) {
            lb->draggingScroll = 0;
            dirty = 1;
        }
    } else if (isDown && !lb->wasDown) {
        if (onScrollbar) {
            lb->focused = 1;
            lb->draggingScroll = 1;
            if (pt.y < thumbTop || pt.y > thumbTop + thumbH) {
                int targetTop = pt.y - (thumbH / 2);
                if (targetTop < trackTop) targetTop = trackTop;
                if (targetTop > trackBot - thumbH) targetTop = trackBot - thumbH;
                if ((trackH - thumbH) > 0) {
                    lb->scrollY = ((targetTop - trackTop) * maxScroll) / (trackH - thumbH);
                }
            }
            lb->dragStartY = pt.y;
            lb->dragStartScroll = lb->scrollY;
            dirty = 1;
        } else if (inside) {
            lb->focused = 1;
            dirty = 1;
            if (newHoverRow >= 0 && newHoverRow < lb->count) {
                DWORD now = GetTickCount();
                if (newHoverRow == lb->lastClickIdx && (now - lb->lastClickTick) < 380) {
                    lb->doubleClicked = 1;
                }
                lb->lastClickTick = now;
                lb->lastClickIdx = newHoverRow;
                lb->selected = newHoverRow;
                changed = 1;
            }
        } else if (lb->focused) {
            lb->focused = 0;
            dirty = 1;
        }
    }
    lb->wasDown = isDown;

    if (lb->focused && GetForegroundWindow() == lb->hwnd && lb->count > 0) {
        int navKeys[NAV_COUNT] = { VK_UP, VK_DOWN, VK_PRIOR, VK_NEXT, VK_HOME, VK_END };
        for (int k = 0; k < NAV_COUNT; k++) {
            int vk = navKeys[k];
            int downNow = (GetAsyncKeyState(vk) & 0x8000) ? 1 : 0;
            int downPrev = (lb->prevKeys[vk] & 0x80) ? 1 : 0;
            lb->prevKeys[vk] = downNow ? 0x80 : 0x00;

            if (!downNow || downPrev) continue;

            if (vk == VK_UP && lb->selected > 0) {
                lb->selected--;
                LB_EnsureVisible(lb, lb->selected);
                dirty = 1;
                changed = 1;
            } else if (vk == VK_DOWN && lb->selected < lb->count - 1) {
                lb->selected++;
                LB_EnsureVisible(lb, lb->selected);
                dirty = 1;
                changed = 1;
            } else if (vk == VK_PRIOR) {
                lb->selected -= visRows;
                if (lb->selected < 0) lb->selected = 0;
                LB_EnsureVisible(lb, lb->selected);
                dirty = 1;
                changed = 1;
            } else if (vk == VK_NEXT) {
                lb->selected += visRows;
                if (lb->selected >= lb->count) lb->selected = lb->count - 1;
                LB_EnsureVisible(lb, lb->selected);
                dirty = 1;
                changed = 1;
            } else if (vk == VK_HOME && lb->selected != 0) {
                lb->selected = 0;
                LB_EnsureVisible(lb, 0);
                dirty = 1;
                changed = 1;
            } else if (vk == VK_END && lb->selected != lb->count - 1) {
                lb->selected = lb->count - 1;
                LB_EnsureVisible(lb, lb->selected);
                dirty = 1;
                changed = 1;
            }
        }
    }

    if (dirty) {
        LB_RedrawNow(lb);
    }

    return changed;
}

int WINAPI List_GetSelectedIndex(INT_PTR handle) {
    CustomListBox* lb = (CustomListBox*)handle;
    return lb ? lb->selected : -1;
}

void WINAPI List_SetSelectedIndex(INT_PTR handle, int index) {
    CustomListBox* lb = (CustomListBox*)handle;
    if (!lb || index < 0 || index >= lb->count) return;
    lb->selected = index;
    LB_EnsureVisible(lb, index);
    LB_RedrawNow(lb);
}

const wchar_t* WINAPI List_GetSelectedLabel(INT_PTR handle) {
    CustomListBox* lb = (CustomListBox*)handle;
    if (!lb || lb->selected < 0 || lb->selected >= lb->count) return L"";
    return lb->items[lb->selected].label;
}

const wchar_t* WINAPI List_GetSelectedData(INT_PTR handle) {
    CustomListBox* lb = (CustomListBox*)handle;
    if (!lb || lb->selected < 0 || lb->selected >= lb->count) return L"";
    return lb->items[lb->selected].data;
}

const wchar_t* WINAPI List_GetItemData(INT_PTR handle, int index) {
    CustomListBox* lb = (CustomListBox*)handle;
    if (!lb || index < 0 || index >= lb->count) return L"";
    return lb->items[index].data;
}

int WINAPI List_GetCount(INT_PTR handle) {
    CustomListBox* lb = (CustomListBox*)handle;
    return lb ? lb->count : 0;
}

int WINAPI List_WasDoubleClicked(INT_PTR handle) {
    CustomListBox* lb = (CustomListBox*)handle;
    return lb ? lb->doubleClicked : 0;
}

void WINAPI List_Destroy(INT_PTR handle) {
    CustomListBox* lb = (CustomListBox*)handle;
    if (!lb) return;
    if (lb->items) free(lb->items);
    free(lb);
}
