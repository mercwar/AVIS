#define AVIS_RICH_EXPORTS
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "avis_rich.h"

/* Scintilla Message & Style Constants */
#define SCI_SETTEXT             2181
#define SCI_GETTEXT             2182
#define SCI_GETTEXTLENGTH       2183
#define SCI_APPENDTEXT          2282
#define SCI_CLEARALL            2004
#define SCI_GOTOPOS             2025
#define SCI_SCROLLCARET         2169
#define SCI_SETREADONLY         2171
#define SCI_STYLECLEARALL       2050
#define SCI_STYLESETFORE        2051
#define SCI_STYLESETBACK        2052
#define SCI_STYLESETBOLD        2053
#define SCI_STYLESETSIZE        2055
#define SCI_STYLESETFONT        2056
#define SCI_SETSELBACK          2067
#define SCI_SETCARETFORE        2069
#define SCI_SETCARETWIDTH       2188
#define SCI_SETMARGINWIDTHN     2242
#define SCI_SETMARGINTYPEN      2240
#define SCI_SETMARGINMASKN      2244
#define SCI_SETMARGINSENSITIVEN 2246
#define SCI_SETILEXER           4033
#define SCI_SETWRAPMODE         2268
#define SCI_SETCODEPAGE         2037

#define SC_CP_UTF8              65001
#define SC_WRAP_WORD            1
#define SC_MARGIN_NUMBER        1
#define SC_MARGIN_SYMBOL        0
#define SC_MASK_FOLDERS         0xFE000000

#define STYLE_DEFAULT           32
#define STYLE_LINENUMBER        33



typedef void* (__cdecl *PFN_CreateLexer)(const char* name);

static HMODULE         g_hSelfDll      = NULL;
static HMODULE         g_hScintilla    = NULL;
static HMODULE         g_hLexilla      = NULL;
static PFN_CreateLexer pfnCreateLexer  = NULL;

typedef void* (__cdecl *PFN_CreateLexer)(const char* name);


static HMODULE LoadSiblingDll(const wchar_t* dllName) {
    HMODULE h = GetModuleHandleW(dllName);
    if (h) return h;

    if (g_hSelfDll) {
        wchar_t path[MAX_PATH] = { 0 };
        if (GetModuleFileNameW(g_hSelfDll, path, MAX_PATH)) {
            wchar_t* slash = wcsrchr(path, L'\\');
            if (slash) {
                wcscpy_s(slash + 1, MAX_PATH - (slash + 1 - path), dllName);
                h = GetModuleHandleW(path);
                if (!h) h = LoadLibraryExW(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
                if (h) return h;
            }
        }
    }
    return LoadLibraryW(dllName);
}

static int EnsureRichEngines(void) {
    if (!g_hScintilla) {
        g_hScintilla = LoadSiblingDll(L"Scintilla.dll");
    }
    if (!g_hLexilla) {
        g_hLexilla = LoadSiblingDll(L"Lexilla.dll");
        if (!g_hLexilla) {
            g_hLexilla = LoadSiblingDll(L"lexilla.dll");
        }
    }
    if (g_hLexilla && !pfnCreateLexer) {
        pfnCreateLexer = (PFN_CreateLexer)GetProcAddress(g_hLexilla, "CreateLexer");
    }
    return (g_hScintilla != NULL) ? 1 : 0;
}

AVIS_RICH_API int AVIS_CALL AvisRich_IsReady(void) {
    return EnsureRichEngines();
}

AVIS_RICH_API int AVIS_CALL AvisRich_SetLexerW(AVIS_HANDLE hSci, const AVIS_WCHAR* wLexerName) {
    if (!hSci || !IsWindow((HWND)hSci)) return 0;
    EnsureRichEngines();
    if (!pfnCreateLexer) return 0;

    char lexerName[128] = "avis";
    if (wLexerName && *wLexerName) {
        WideCharToMultiByte(CP_UTF8, 0, wLexerName, -1, lexerName, sizeof(lexerName), NULL, NULL);
    }

    void* pLexer = pfnCreateLexer(lexerName);
    if (!pLexer && _stricmp(lexerName, "avis") != 0) {
        pLexer = pfnCreateLexer("avis");
    }
    if (!pLexer) return 0;

    SendMessageA((HWND)hSci, SCI_SETILEXER, 0, (LPARAM)pLexer);
    return 1;
}

AVIS_RICH_API int AVIS_CALL AvisRich_ApplyDarkTheme(AVIS_HANDLE hSci, int fontSizePt, int showLineNumbers) {
    if (!hSci || !IsWindow((HWND)hSci)) return 0;
    HWND hwnd = (HWND)hSci;
    int pt = (fontSizePt > 0) ? fontSizePt : 11;

    SendMessageA(hwnd, SCI_SETCODEPAGE, SC_CP_UTF8, 0);
    SendMessageA(hwnd, SCI_SETWRAPMODE, SC_WRAP_WORD, 0);

    /* Base Default Style: Bright Ice-White (#E6ECF5) on Deep Obsidian Slate (#12161E) */
    SendMessageA(hwnd, SCI_STYLESETFORE, STYLE_DEFAULT, 0x00F5ECE6);
    SendMessageA(hwnd, SCI_STYLESETBACK, STYLE_DEFAULT, 0x001E1612);
    SendMessageA(hwnd, SCI_STYLESETFONT, STYLE_DEFAULT, (LPARAM)"Consolas");
    SendMessageA(hwnd, SCI_STYLESETSIZE, STYLE_DEFAULT, (LPARAM)pt);
    SendMessageA(hwnd, SCI_STYLECLEARALL, 0, 0);

    /* Neon Cyan Caret & Slate Selection */
    SendMessageA(hwnd, SCI_SETCARETFORE, 0x00FFE500, 0);
    SendMessageA(hwnd, SCI_SETCARETWIDTH, 2, 0);
    SendMessageA(hwnd, SCI_SETSELBACK, 1, 0x0057402E);

    /* LexAVIS Token Colors (BGR format) */
    SendMessageA(hwnd, SCI_STYLESETFORE, 1, 0x009BFA54); /* Keywords / Commands (Neon Mint) */
    SendMessageA(hwnd, SCI_STYLESETBOLD, 1, 1);
    SendMessageA(hwnd, SCI_STYLESETFORE, 2, 0x00FFAA38); /* @avis / @end Directives (Electric Cyan) */
    SendMessageA(hwnd, SCI_STYLESETBOLD, 2, 1);
    SendMessageA(hwnd, SCI_STYLESETFORE, 3, 0x006CE0FF); /* Strings & Paths (Warm Amber) */
    SendMessageA(hwnd, SCI_STYLESETFORE, 4, 0x00F898C0); /* Numbers & Hex (Soft Violet) */
    SendMessageA(hwnd, SCI_STYLESETFORE, 5, 0x008A9A68); /* Comments (Muted Sage) */
    SendMessageA(hwnd, SCI_STYLESETFORE, 6, 0x0078D8FF); /* Prompts / Operators */

    /* Line Number Margin */
    SendMessageA(hwnd, SCI_SETMARGINTYPEN, 0, SC_MARGIN_NUMBER);
    SendMessageA(hwnd, SCI_SETMARGINWIDTHN, 0, showLineNumbers ? 44 : 0);
    SendMessageA(hwnd, SCI_STYLESETFORE, STYLE_LINENUMBER, 0x008899AA);
    SendMessageA(hwnd, SCI_STYLESETBACK, STYLE_LINENUMBER, 0x0016100C);

    /* Hide unused folding margin unless configured */
    SendMessageA(hwnd, SCI_SETMARGINWIDTHN, 1, 0);
    SendMessageA(hwnd, SCI_SETMARGINWIDTHN, 2, 0);

    return 1;
}

AVIS_RICH_API AVIS_HANDLE AVIS_CALL AvisRich_CreateW(
    AVIS_HANDLE parentHwnd, int controlId, int x, int y, int width, int height, const AVIS_WCHAR* wLexerName)
{
    if (!EnsureRichEngines()) return NULL;

    HWND hSci = CreateWindowExW(
        0,
        L"Scintilla",
        L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_TABSTOP,
        x, y,
        (width > 0) ? width : 800,
        (height > 0) ? height : 500,
        (HWND)parentHwnd,
        (HMENU)(INT_PTR)controlId,
        g_hScintilla,
        NULL
    );

    if (!hSci) return NULL;

    AvisRich_SetLexerW((AVIS_HANDLE)hSci, (wLexerName && *wLexerName) ? wLexerName : L"avis");
    AvisRich_ApplyDarkTheme((AVIS_HANDLE)hSci, 11, 1);

    return (AVIS_HANDLE)hSci;
}

AVIS_RICH_API int AVIS_CALL AvisRich_SetTextW(AVIS_HANDLE hSci, const AVIS_WCHAR* wText) {
    if (!hSci || !IsWindow((HWND)hSci)) return 0;
    const wchar_t* src = wText ? wText : L"";
    int utf8Len = WideCharToMultiByte(CP_UTF8, 0, src, -1, NULL, 0, NULL, NULL);
    if (utf8Len <= 0) return 0;

    char* utf8 = (char*)calloc((size_t)utf8Len, 1);
    if (!utf8) return 0;
    WideCharToMultiByte(CP_UTF8, 0, src, -1, utf8, utf8Len, NULL, NULL);

    SendMessageA((HWND)hSci, SCI_SETTEXT, 0, (LPARAM)utf8);
    free(utf8);
    return 1;
}

AVIS_RICH_API int AVIS_CALL AvisRich_AppendTextW(AVIS_HANDLE hSci, const AVIS_WCHAR* wText) {
    if (!hSci || !IsWindow((HWND)hSci) || !wText || !*wText) return 0;
    int utf8Len = WideCharToMultiByte(CP_UTF8, 0, wText, -1, NULL, 0, NULL, NULL);
    if (utf8Len <= 1) return 0;

    char* utf8 = (char*)calloc((size_t)utf8Len, 1);
    if (!utf8) return 0;
    WideCharToMultiByte(CP_UTF8, 0, wText, -1, utf8, utf8Len, NULL, NULL);

    HWND hwnd = (HWND)hSci;
    SendMessageA(hwnd, SCI_APPENDTEXT, (WPARAM)(utf8Len - 1), (LPARAM)utf8);
    int endPos = (int)SendMessageA(hwnd, SCI_GETTEXTLENGTH, 0, 0);
    SendMessageA(hwnd, SCI_GOTOPOS, (WPARAM)endPos, 0);
    SendMessageA(hwnd, SCI_SCROLLCARET, 0, 0);

    free(utf8);
    return 1;
}

AVIS_RICH_API int AVIS_CALL AvisRich_GetTextW(AVIS_HANDLE hSci, AVIS_WCHAR* outBuf, int maxChars) {
    if (!outBuf || maxChars <= 0) return 0;
    outBuf[0] = 0;
    if (!hSci || !IsWindow((HWND)hSci)) return 0;

    HWND hwnd = (HWND)hSci;
    int totalBytes = (int)SendMessageA(hwnd, SCI_GETTEXTLENGTH, 0, 0);
    if (totalBytes <= 0) return 0;

    char* utf8 = (char*)calloc((size_t)totalBytes + 2, 1);
    if (!utf8) return 0;
    SendMessageA(hwnd, SCI_GETTEXT, (WPARAM)(totalBytes + 1), (LPARAM)utf8);

    int wChars = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, outBuf, maxChars);
    free(utf8);
    return (wChars > 0) ? (wChars - 1) : 0;
}

AVIS_RICH_API int AVIS_CALL AvisRich_Clear(AVIS_HANDLE hSci) {
    if (!hSci || !IsWindow((HWND)hSci)) return 0;
    SendMessageA((HWND)hSci, SCI_CLEARALL, 0, 0);
    return 1;
}

AVIS_RICH_API int AVIS_CALL AvisRich_SetReadOnly(AVIS_HANDLE hSci, int readOnly) {
    if (!hSci || !IsWindow((HWND)hSci)) return 0;
    SendMessageA((HWND)hSci, SCI_SETREADONLY, readOnly ? 1 : 0, 0);
    return 1;
}

AVIS_RICH_API int AVIS_CALL AvisRich_Resize(AVIS_HANDLE hSci, int x, int y, int width, int height) {
    if (!hSci || !IsWindow((HWND)hSci)) return 0;
    return MoveWindow((HWND)hSci, x, y, width, height, TRUE) ? 1 : 0;
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)lpvReserved;
    if (fdwReason == DLL_PROCESS_ATTACH) {
        g_hSelfDll = hinstDLL;
        DisableThreadLibraryCalls(hinstDLL);
    }
    return TRUE;
}
