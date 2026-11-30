#ifndef AVIS_LISTBOX_H
#define AVIS_LISTBOX_H

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>

#define LB_MAX_ITEMS    4096
#define LB_LABEL_LEN    128
#define LB_DATA_LEN     MAX_PATH
#define LB_KEYS_LEN     256
#define LB_ROW_HEIGHT   24

typedef struct {
    wchar_t label[LB_LABEL_LEN];
    wchar_t data[LB_DATA_LEN];
    int     indent;
    int     tag;
} ListItem;

typedef struct {
    HWND      hwnd;
    int       x;
    int       y;
    int       w;
    int       h;
    ListItem* items;
    int       count;
    int       selected;
    int       hoveredRow;
    int       scrollY;
    int       focused;
    int       hovered;
    int       wasDown;
    int       draggingScroll;
    int       dragStartY;
    int       dragStartScroll;
    int       hoverScroll;
    int       doubleClicked;
    DWORD     lastClickTick;
    int       lastClickIdx;
    BYTE      prevKeys[LB_KEYS_LEN];
} CustomListBox;

INT_PTR        WINAPI List_Create(HWND hwnd, int x, int y, int w, int h);
void           WINAPI List_Clear(INT_PTR handle);
int            WINAPI List_AddItem(INT_PTR handle, const wchar_t* label, const wchar_t* data, int indent, int tag);
int            WINAPI List_Update(INT_PTR handle);
void           WINAPI List_Draw(INT_PTR handle, HDC hdc);
int            WINAPI List_GetSelectedIndex(INT_PTR handle);
void           WINAPI List_SetSelectedIndex(INT_PTR handle, int index);
const wchar_t* WINAPI List_GetSelectedLabel(INT_PTR handle);
const wchar_t* WINAPI List_GetSelectedData(INT_PTR handle);
const wchar_t* WINAPI List_GetItemData(INT_PTR handle, int index);
int            WINAPI List_GetCount(INT_PTR handle);
int            WINAPI List_WasDoubleClicked(INT_PTR handle);
void           WINAPI List_Destroy(INT_PTR handle);

#endif
