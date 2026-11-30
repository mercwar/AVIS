#ifndef AVIS_TEXTAREA_H
#define AVIS_TEXTAREA_H

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>

#define TA_MAX_LEN         4096
#define TA_PLACEHOLDER_LEN 128
#define TA_KEYS_LEN        256
#define TA_LINE_HEIGHT     22

typedef struct {
    HWND    hwnd;
    int     x;
    int     y;
    int     w;
    int     h;
    wchar_t text[TA_MAX_LEN];
    wchar_t placeholder[TA_PLACEHOLDER_LEN];
    int     len;
    int     caret;
    int     scrollY;
    int     focused;
    int     hovered;
    int     wasDown;
    int     draggingScroll;
    int     dragStartY;
    int     dragStartScroll;
    int     hoverScroll;
    BYTE    prevKeys[TA_KEYS_LEN];
    DWORD   lastBlink;
    int     caretVisible;
} CustomTextArea;

INT_PTR        WINAPI TextArea_Create(HWND hwnd, int x, int y, int w, int h, const wchar_t* placeholder);
int            WINAPI TextArea_Update(INT_PTR handle);
void           WINAPI TextArea_Draw(INT_PTR handle, HDC hdc);
const wchar_t* WINAPI TextArea_GetText(INT_PTR handle);
void           WINAPI TextArea_SetText(INT_PTR handle, const wchar_t* text);
void           WINAPI TextArea_Destroy(INT_PTR handle);

#endif // AVIS_TEXTAREA_H
