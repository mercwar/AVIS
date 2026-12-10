#ifndef AVIS_EDIT_H
#define AVIS_EDIT_H

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>

#define EDIT_MAX_LEN         256
#define EDIT_PLACEHOLDER_LEN 128
#define EDIT_KEYS_LEN        256

typedef struct {
    HWND    hwnd;
    int     x;
    int     y;
    int     w;
    int     h;
    wchar_t text[EDIT_MAX_LEN];
    wchar_t placeholder[EDIT_PLACEHOLDER_LEN];
    int     len;
    int     caret;
    int     focused;
    int     hovered;
    int     wasDown;
    BYTE    prevKeys[EDIT_KEYS_LEN];
    DWORD   lastBlink;
    int     caretVisible;
} CustomEdit;

INT_PTR        WINAPI Edit_Create(HWND hwnd, int x, int y, int w, int h, const wchar_t* placeholder);
int            WINAPI Edit_Update(INT_PTR handle);
void           WINAPI Edit_Draw(INT_PTR handle, HDC hdc);
const wchar_t* WINAPI Edit_GetText(INT_PTR handle);
void           WINAPI Edit_SetText(INT_PTR handle, const wchar_t* text);
void           WINAPI Edit_Destroy(INT_PTR handle);

#endif // AVIS_EDIT_H
