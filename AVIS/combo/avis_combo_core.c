#include "avis_combo.h"
#include <stdlib.h>

#define NAV_COUNT 6

static int CB_VisibleRows(CustomCombo* cb) {
    if (cb->count <= 0) return 1;
    return (cb->count < CB_MAX_VIS_ROWS) ? cb->count : CB_MAX_VIS_ROWS;
}

static int CB_ListHeight(CustomCombo* cb) {
    return CB_VisibleRows(cb) * CB_ROW_HEIGHT + 8;
}

static void CB_ClampScroll(CustomCombo* cb) {
    int vis = CB_VisibleRows(cb);
    int maxScroll = cb->count - vis;
    if (maxScroll < 0) maxScroll = 0;
    if (cb->scrollY > maxScroll) cb->scrollY = maxScroll;
    if (cb->scrollY < 0) cb->scrollY = 0;
}

static void CB_EnsureVisible(CustomCombo* cb, int idx) {
    if (idx < 0 || idx >= cb->count) return;
    int vis = CB_VisibleRows(cb);
    if (idx < cb->scrollY) {
        cb->scrollY = idx;
    } else if (idx >= cb->scrollY + vis) {
        cb->scrollY = idx - vis + 1;
    }
    CB_ClampScroll(cb);
}

static void CB_RedrawNow(CustomCombo* cb) {
    if (!cb || !IsWindow(cb->hwnd)) return;
    HDC hdc = GetDC(cb->hwnd);
    if (hdc) {
        Combo_Draw((INT_PTR)cb, hdc);
        ReleaseDC(cb->hwnd, hdc);
    }
}

static void CB_CloseAndRepaintUnderneath(CustomCombo* cb) {
    if (!cb || !cb->open) return;
    int listH = CB_ListHeight(cb);
    cb->open = 0;
    cb->draggingScroll = 0;
    cb->hoveredRow = -1;

    // Trigger WM_PAINT over the dropped-down area so controls/text underneath restore cleanly
    RECT dropRc = {
        cb->x - 14,
        cb->y + cb->h,
        cb->x + cb->w + 14,
        cb->y + cb->h + listH + 16
    };
    InvalidateRect(cb->hwnd, &dropRc, TRUE);
    UpdateWindow(cb->hwnd);
    CB_RedrawNow(cb);
}

INT_PTR WINAPI Combo_Create(HWND hwnd, int x, int y, int w, int h, const wchar_t* placeholder) {
    CustomCombo* cb = (CustomCombo*)calloc(1, sizeof(CustomCombo));
    if (!cb) return 0;
    cb->items = (ComboItem*)calloc(CB_MAX_ITEMS, sizeof(ComboItem));
    if (!cb->items) {
        free(cb);
        return 0;
    }
    cb->hwnd = hwnd;
    cb->x = x;
    cb->y = y;
    cb->w = w;
    cb->h = h;
    cb->selected = -1;
    cb->hoveredRow = -1;
    if (placeholder) {
        lstrcpynW(cb->placeholder, placeholder, CB_LABEL_LEN);
    }
    return (INT_PTR)cb;
}

void WINAPI Combo_Clear(INT_PTR handle) {
    CustomCombo* cb = (CustomCombo*)handle;
    if (!cb) return;
    if (cb->open) CB_CloseAndRepaintUnderneath(cb);
    cb->count = 0;
    cb->selected = -1;
    cb->hoveredRow = -1;
    cb->scrollY = 0;
    CB_RedrawNow(cb);
}

int WINAPI Combo_AddItem(INT_PTR handle, const wchar_t* label, const wchar_t* data) {
    CustomCombo* cb = (CustomCombo*)handle;
    if (!cb || cb->count >= CB_MAX_ITEMS) return -1;

    int idx = cb->count;
    ComboItem* item = &cb->items[idx];
    ZeroMemory(item, sizeof(ComboItem));

    if (label) lstrcpynW(item->label, label, CB_LABEL_LEN);
    if (data)  lstrcpynW(item->data, data, CB_DATA_LEN);

    cb->count++;
    if (cb->selected < 0) cb->selected = 0;
    return idx;
}

int WINAPI Combo_Update(INT_PTR handle) {
    CustomCombo* cb = (CustomCombo*)handle;
    if (!cb || !IsWindow(cb->hwnd)) return 0;

    int dirty = 0;
    int selectionChanged = 0;

    POINT pt;
    GetCursorPos(&pt);
    ScreenToClient(cb->hwnd, &pt);

    int inHeader = (pt.x >= cb->x && pt.x <= (cb->x + cb->w) &&
                    pt.y >= cb->y && pt.y <= (cb->y + cb->h)) ? 1 : 0;

    if (inHeader != cb->hovered) {
        cb->hovered = inHeader;
        dirty = 1;
    }

    int visRows   = CB_VisibleRows(cb);
    int listTop   = cb->y + cb->h + 4;
    int listH     = CB_ListHeight(cb);
    int listBot   = listTop + listH;
    int hasScroll = (cb->open && cb->count > visRows) ? 1 : 0;
    int maxScroll = hasScroll ? (cb->count - visRows) : 0;

    int sbLeft    = cb->x + cb->w - 14;
    int sbRight   = cb->x + cb->w - 2;
    int trackTop  = listTop + 4;
    int trackBot  = listBot - 4;
    int trackH    = trackBot - trackTop;
    int thumbH    = hasScroll ? ((trackH * visRows) / cb->count) : trackH;
    if (thumbH < 20) thumbH = 20;
    int thumbTop  = (hasScroll && maxScroll > 0)
        ? (trackTop + ((trackH - thumbH) * cb->scrollY) / maxScroll)
        : trackTop;

    int inDropdown = (cb->open && pt.x >= cb->x && pt.x <= (cb->x + cb->w) &&
                      pt.y >= listTop && pt.y <= listBot) ? 1 : 0;

    int onScrollbar = (hasScroll && pt.x >= sbLeft && pt.x <= sbRight &&
                       pt.y >= trackTop && pt.y <= trackBot) ? 1 : 0;

    if (onScrollbar != cb->hoverScroll) {
        cb->hoverScroll = onScrollbar;
        dirty = 1;
    }

    int newHoverRow = -1;
    if (inDropdown && !onScrollbar) {
        int relY = pt.y - (listTop + 4);
        if (relY >= 0) {
            int rowIdx = cb->scrollY + (relY / CB_ROW_HEIGHT);
            if (rowIdx >= 0 && rowIdx < cb->count) {
                newHoverRow = rowIdx;
            }
        }
    }
    if (newHoverRow != cb->hoveredRow) {
        cb->hoveredRow = newHoverRow;
        dirty = 1;
    }

    int isDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) ? 1 : 0;

    if (cb->draggingScroll) {
        if (isDown && hasScroll && (trackH - thumbH) > 0) {
            int dy = pt.y - cb->dragStartY;
            int newScroll = cb->dragStartScroll + (dy * maxScroll) / (trackH - thumbH);
            if (newScroll < 0) newScroll = 0;
            if (newScroll > maxScroll) newScroll = maxScroll;
            if (newScroll != cb->scrollY) {
                cb->scrollY = newScroll;
                dirty = 1;
            }
        } else if (!isDown) {
            cb->draggingScroll = 0;
            dirty = 1;
        }
    } else if (isDown && !cb->wasDown) {
        if (inHeader) {
            cb->focused = 1;
            if (cb->open) {
                CB_CloseAndRepaintUnderneath(cb);
                dirty = 0;
            } else if (cb->count > 0) {
                cb->open = 1;
                CB_EnsureVisible(cb, cb->selected);
                dirty = 1;
            }
        } else if (onScrollbar) {
            cb->focused = 1;
            cb->draggingScroll = 1;
            if (pt.y < thumbTop || pt.y > thumbTop + thumbH) {
                int targetTop = pt.y - (thumbH / 2);
                if (targetTop < trackTop) targetTop = trackTop;
                if (targetTop > trackBot - thumbH) targetTop = trackBot - thumbH;
                if ((trackH - thumbH) > 0) {
                    cb->scrollY = ((targetTop - trackTop) * maxScroll) / (trackH - thumbH);
                }
            }
            cb->dragStartY = pt.y;
            cb->dragStartScroll = cb->scrollY;
            dirty = 1;
        } else if (inDropdown) {
            if (newHoverRow >= 0 && newHoverRow < cb->count) {
                if (cb->selected != newHoverRow) {
                    cb->selected = newHoverRow;
                    selectionChanged = 1;
                }
            }
            CB_CloseAndRepaintUnderneath(cb);
            dirty = 0;
        } else {
            if (cb->open) {
                CB_CloseAndRepaintUnderneath(cb);
            }
            if (cb->focused) {
                cb->focused = 0;
                dirty = 1;
            }
        }
    }
    cb->wasDown = isDown;

    // Read-only keyboard navigation (Up/Down/Home/End/Enter/Escape/Space)
    if (cb->focused && GetForegroundWindow() == cb->hwnd && cb->count > 0) {
        int navKeys[NAV_COUNT] = { VK_UP, VK_DOWN, VK_HOME, VK_END, VK_RETURN, VK_ESCAPE };
        for (int k = 0; k < NAV_COUNT; k++) {
            int vk = navKeys[k];
            int downNow = (GetAsyncKeyState(vk) & 0x8000) ? 1 : 0;
            int downPrev = (cb->prevKeys[vk] & 0x80) ? 1 : 0;
            cb->prevKeys[vk] = downNow ? 0x80 : 0x00;

            if (!downNow || downPrev) continue;

            if (vk == VK_UP && cb->selected > 0) {
                cb->selected--;
                CB_EnsureVisible(cb, cb->selected);
                selectionChanged = 1;
                dirty = 1;
            } else if (vk == VK_DOWN && cb->selected < cb->count - 1) {
                cb->selected++;
                CB_EnsureVisible(cb, cb->selected);
                selectionChanged = 1;
                dirty = 1;
            } else if (vk == VK_HOME && cb->selected != 0) {
                cb->selected = 0;
                CB_EnsureVisible(cb, 0);
                selectionChanged = 1;
                dirty = 1;
            } else if (vk == VK_END && cb->selected != cb->count - 1) {
                cb->selected = cb->count - 1;
                CB_EnsureVisible(cb, cb->selected);
                selectionChanged = 1;
                dirty = 1;
            } else if (vk == VK_RETURN) {
                if (cb->open) {
                    CB_CloseAndRepaintUnderneath(cb);
                    dirty = 0;
                } else {
                    cb->open = 1;
                    CB_EnsureVisible(cb, cb->selected);
                    dirty = 1;
                }
            } else if (vk == VK_ESCAPE && cb->open) {
                CB_CloseAndRepaintUnderneath(cb);
                dirty = 0;
            }
        }
    }

    if (dirty) {
        CB_RedrawNow(cb);
    }

    return selectionChanged;
}

int WINAPI Combo_GetSelectedIndex(INT_PTR handle) {
    CustomCombo* cb = (CustomCombo*)handle;
    return cb ? cb->selected : -1;
}

void WINAPI Combo_SetSelectedIndex(INT_PTR handle, int index) {
    CustomCombo* cb = (CustomCombo*)handle;
    if (!cb || index < 0 || index >= cb->count) return;
    cb->selected = index;
    CB_EnsureVisible(cb, index);
    CB_RedrawNow(cb);
}

const wchar_t* WINAPI Combo_GetSelectedLabel(INT_PTR handle) {
    CustomCombo* cb = (CustomCombo*)handle;
    if (!cb || cb->selected < 0 || cb->selected >= cb->count) return L"";
    return cb->items[cb->selected].label;
}

const wchar_t* WINAPI Combo_GetSelectedData(INT_PTR handle) {
    CustomCombo* cb = (CustomCombo*)handle;
    if (!cb || cb->selected < 0 || cb->selected >= cb->count) return L"";
    return cb->items[cb->selected].data;
}

int WINAPI Combo_GetCount(INT_PTR handle) {
CustomCombo* cb = (CustomCombo*)handle;
return cb ? cb->count : 0;
}
int WINAPI Combo_IsOpen(INT_PTR handle) {
CustomCombo* cb = (CustomCombo*)handle;
return cb ? cb->open : 0;
}
void WINAPI Combo_Destroy(INT_PTR handle) {
CustomCombo* cb = (CustomCombo*)handle;
if (!cb) return;
if (cb->items) free(cb->items);
free(cb);
}