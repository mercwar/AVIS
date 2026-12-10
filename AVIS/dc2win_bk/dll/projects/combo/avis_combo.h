#ifndef AVIS_COMBO_H
#define AVIS_COMBO_H

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>

#define CB_MAX_ITEMS    256
#define CB_LABEL_LEN    128
#define CB_DATA_LEN     MAX_PATH
#define CB_KEYS_LEN     256
#define CB_ROW_HEIGHT   26
#define CB_MAX_VIS_ROWS 7

typedef struct {
    wchar_t label[CB_LABEL_LEN];
    wchar_t data[CB_DATA_LEN];
} ComboItem;

typedef struct {
    HWND       hwnd;
    int        x;
    int        y;
    int        w;
    int        h;
    ComboItem* items;
    int        count;
    int        selected;
    int        hoveredRow;
    int        scrollY;
    int        open;
    int        focused;
    int        hovered;
    int        wasDown;
    int        draggingScroll;
    int        dragStartY;
    int        dragStartScroll;
    int        hoverScroll;
    wchar_t    placeholder[CB_LABEL_LEN];
    BYTE       prevKeys[CB_KEYS_LEN];
} CustomCombo;

INT_PTR        WINAPI Combo_Create(HWND hwnd, int x, int y, int w, int h, const wchar_t* placeholder);
void           WINAPI Combo_Clear(INT_PTR handle);
int            WINAPI Combo_AddItem(INT_PTR handle, const wchar_t* label, const wchar_t* data);
int            WINAPI Combo_Update(INT_PTR handle);
void           WINAPI Combo_Draw(INT_PTR handle, HDC hdc);
int            WINAPI Combo_GetSelectedIndex(INT_PTR handle);
void           WINAPI Combo_SetSelectedIndex(INT_PTR handle, int index);
const wchar_t* WINAPI Combo_GetSelectedLabel(INT_PTR handle);
const wchar_t* WINAPI Combo_GetSelectedData(INT_PTR handle);
int            WINAPI Combo_GetCount(INT_PTR handle);
int            WINAPI Combo_IsOpen(INT_PTR handle);
void           WINAPI Combo_Destroy(INT_PTR handle);

#endif
