#ifndef AVIS_BTN_H
#define AVIS_BTN_H

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>

typedef struct {
    HWND    hwnd;
    int     x;
    int     y;
    int     w;
    int     h;
    wchar_t label[128];
    int     hovered;
    int     pressed;
    int     wasDown;
    int     clicks;
} CustomButton;

INT_PTR WINAPI Btn_Create(HWND hwnd, int x, int y, int w, int h, const wchar_t* label);
int     WINAPI Btn_Update(INT_PTR handle);
void    WINAPI Btn_Draw(INT_PTR handle, HDC hdc);
void    WINAPI Btn_Destroy(INT_PTR handle);

#endif
