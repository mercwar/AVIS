#include "cbord_table.h"
#include <shobjidl.h>
#include <propkey.h>
#include <propvarutil.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#pragma comment(lib, "uuid.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")

static HINSTANCE g_hCbordInst = NULL;
static HHOOK     g_hCbtHook   = NULL;

static int CmpFuncLookup(const void* key, const void* elem) {
    return strcmp((const char*)key, ((const CbordFuncEntry*)elem)->name);
}

static int CmpConstLookup(const void* key, const void* elem) {
    return strcmp((const char*)key, ((const CbordConstEntry*)elem)->name);
}

__declspec(dllexport) int __stdcall CbordGetConst(const char* name, INT_PTR* outVal) {
    if (!name || !outVal || g_cbordConstCount == 0) return 0;
    const CbordConstEntry* c = (const CbordConstEntry*)bsearch(
        name, g_cbordConsts, (size_t)g_cbordConstCount, sizeof(CbordConstEntry), CmpConstLookup);
    if (!c) return 0;
    *outVal = c->value;
    return 1;
}

static const CbordFuncEntry* FindCompiledWin32Func(const char* name) {
    if (!name || g_cbordFuncCount == 0) return NULL;

    const CbordFuncEntry* f = (const CbordFuncEntry*)bsearch(
        name, g_cbordFuncs, (size_t)g_cbordFuncCount, sizeof(CbordFuncEntry), CmpFuncLookup);
    if (f) return f;

    char alt[256] = {0};
    snprintf(alt, sizeof(alt), "%sA", name);
    f = (const CbordFuncEntry*)bsearch(
        alt, g_cbordFuncs, (size_t)g_cbordFuncCount, sizeof(CbordFuncEntry), CmpFuncLookup);
    if (f) return f;

    snprintf(alt, sizeof(alt), "%sW", name);
    return (const CbordFuncEntry*)bsearch(
        alt, g_cbordFuncs, (size_t)g_cbordFuncCount, sizeof(CbordFuncEntry), CmpFuncLookup);
}

static void TrimStr(char* s) {
    if (!s) return;
    char* p = s;
    while (*p && isspace((unsigned char)*p)) p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) s[--len] = '\0';
}

static INT_PTR ParseScalarOrConst(const char* tok) {
    if (_stricmp(tok, "null") == 0 || _stricmp(tok, "nullptr") == 0 || _stricmp(tok, "false") == 0) return 0;
    if (_stricmp(tok, "true") == 0) return 1;

    if (strchr(tok, '|') || strchr(tok, '+')) {
        char copy[512] = {0};
        strncpy_s(copy, sizeof(copy), tok, _TRUNCATE);
        INT_PTR acc = 0;
        char* ctx = NULL;
        char* part = strtok_s(copy, "|+", &ctx);
        while (part) {
            TrimStr(part);
            acc |= ParseScalarOrConst(part);
            part = strtok_s(NULL, "|+", &ctx);
        }
        return acc;
    }

    INT_PTR cVal = 0;
    if (CbordGetConst(tok, &cVal)) {
        return cVal;
    }
    return (INT_PTR)_strtoi64(tok, NULL, 0);
}

static void ApplyTaskbarIcon(HWND hwnd) {
    if (!hwnd || !g_hCbordInst) return;

    /* 1. Classic Win32 window & class icons */
    HICON hBig   = (HICON)LoadImageW(g_hCbordInst, MAKEINTRESOURCEW(101), IMAGE_ICON, GetSystemMetrics(SM_CXICON),   GetSystemMetrics(SM_CYICON),   LR_DEFAULTCOLOR);
    HICON hSmall = (HICON)LoadImageW(g_hCbordInst, MAKEINTRESOURCEW(101), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
    if (hBig) {
        SendMessageW(hwnd, WM_SETICON, ICON_BIG, (LPARAM)hBig);
        SetClassLongPtrW(hwnd, GCLP_HICON, (LONG_PTR)hBig);
    }
    if (hSmall) {
        SendMessageW(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)hSmall);
        SetClassLongPtrW(hwnd, GCLP_HICONSM, (LONG_PTR)hSmall);
    }

    /* 2. Windows 10/11 Shell AppUserModel override so rundll32.exe uses cbord.dll's icon on the taskbar */
    wchar_t dllPath[MAX_PATH] = {0};
    wchar_t iconRes[MAX_PATH + 16] = {0};
    GetModuleFileNameW(g_hCbordInst, dllPath, MAX_PATH);
    _snwprintf_s(iconRes, _countof(iconRes), _TRUNCATE, L"%s,-101", dllPath);

    IPropertyStore* pps = NULL;
    if (SUCCEEDED(SHGetPropertyStoreForWindow(hwnd, &IID_IPropertyStore, (void**)&pps)) && pps) {
        PROPVARIANT pv;

        PropVariantInit(&pv);
        pv.vt = VT_LPWSTR;
        pv.pwszVal = L"Mercwar.CBORD.Win32";
        pps->lpVtbl->SetValue(pps, &PKEY_AppUserModel_ID, &pv);

        PropVariantInit(&pv);
        pv.vt = VT_LPWSTR;
        pv.pwszVal = iconRes;
        pps->lpVtbl->SetValue(pps, &PKEY_AppUserModel_RelaunchIconResource, &pv);

        PropVariantInit(&pv);
        pv.vt = VT_LPWSTR;
        pv.pwszVal = L"CBORD";
        pps->lpVtbl->SetValue(pps, &PKEY_AppUserModel_RelaunchDisplayNameResource, &pv);

        pps->lpVtbl->Commit(pps);
        pps->lpVtbl->Release(pps);
    }
}

static LRESULT CALLBACK CbordCbtProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HCBT_ACTIVATE && wParam != 0) {
        ApplyTaskbarIcon((HWND)wParam);
    }
    return CallNextHookEx(g_hCbtHook, nCode, wParam, lParam);
}

static int ExecuteWin32Call(const char* expr, INT_PTR* outResult) {
    if (!expr || expr[0] == '\0') return 0;

    char buf[2048] = {0};
    strncpy_s(buf, sizeof(buf), expr, _TRUNCATE);
    TrimStr(buf);

    size_t blen = strlen(buf);
    if (blen >= 2 && ((buf[0] == '"' && buf[blen - 1] == '"') || (buf[0] == '\'' && buf[blen - 1] == '\''))) {
        buf[blen - 1] = '\0';
        memmove(buf, buf + 1, blen - 1);
        TrimStr(buf);
    }

    char funcName[256]     = {0};
    INT_PTR args[8]        = {0};
    char strPool[8][512]   = {{0}};
    wchar_t wPool[8][512]  = {{0}};
    int argCount           = 0;

    char* openP  = strchr(buf, '(');
    char* closeP = strrchr(buf, ')');
    char* p      = NULL;
    int hasParens = 0;

    if (!openP) {
        char* sp = buf;
        while (*sp && !isspace((unsigned char)*sp)) sp++;
        if (*sp) {
            *sp = '\0';
            p = sp + 1;
        }
        strncpy_s(funcName, sizeof(funcName), buf, _TRUNCATE);
        TrimStr(funcName);
    } else {
        if (!closeP || closeP < openP) return 0;
        hasParens = 1;
        *openP  = '\0';
        *closeP = '\0';
        strncpy_s(funcName, sizeof(funcName), buf, _TRUNCATE);
        TrimStr(funcName);
        p = openP + 1;
    }

    const CbordFuncEntry* entry = FindCompiledWin32Func(funcName);
    if (!entry || !entry->fn) return 0;

    if (p) {
        TrimStr(p);
        while (*p && argCount < 8) {
            while (*p && (isspace((unsigned char)*p) || (hasParens && *p == ','))) p++;
            if (!*p) break;

            if (*p == '"' || *p == '\'') {
                char q = *p++;
                size_t idx = 0;
                while (*p && *p != q) {
                    if (*p == '\\' && *(p + 1) != '\0') {
                        p++;
                        if (*p == 'n') strPool[argCount][idx++] = '\n';
                        else if (*p == 'r') strPool[argCount][idx++] = '\r';
                        else if (*p == 't') strPool[argCount][idx++] = '\t';
                        else strPool[argCount][idx++] = *p;
                    } else if (idx + 1 < sizeof(strPool[argCount])) {
                        strPool[argCount][idx++] = *p;
                    }
                    p++;
                }
                strPool[argCount][idx] = '\0';
                if (*p == q) p++;

                if (entry->isWide) {
                    MultiByteToWideChar(CP_UTF8, 0, strPool[argCount], -1, wPool[argCount], 512);
                    args[argCount] = (INT_PTR)wPool[argCount];
                } else {
                    args[argCount] = (INT_PTR)strPool[argCount];
                }
                argCount++;

                if (hasParens) {
                    while (*p && *p != ',') p++;
                    if (*p == ',') p++;
                }
            } else {
                char* start = p;
                if (hasParens) {
                    while (*p && *p != ',') p++;
                } else {
                    while (*p && !isspace((unsigned char)*p)) p++;
                }
                char saved = *p;
                *p = '\0';
                TrimStr(start);
                args[argCount++] = ParseScalarOrConst(start);
                if (saved != '\0') p++;
            }
        }
    }

    g_hCbtHook = SetWindowsHookExW(WH_CBT, CbordCbtProc, NULL, GetCurrentThreadId());

    INT_PTR ret = 0;
    __try {
        ret = entry->fn(args[0], args[1], args[2], args[3], args[4], args[5], args[6], args[7]);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (g_hCbtHook) {
            UnhookWindowsHookEx(g_hCbtHook);
            g_hCbtHook = NULL;
        }
        return 0;
    }

    if (g_hCbtHook) {
        UnhookWindowsHookEx(g_hCbtHook);
        g_hCbtHook = NULL;
    }

    if (outResult) *outResult = ret;
    return 1;
}

__declspec(dllexport) void CALLBACK API(HWND hwnd, HINSTANCE hinst, LPSTR lpszCmdLine, int nCmdShow) {
    (void)hinst;
    (void)nCmdShow;

    HRESULT hrCom = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    ApplyTaskbarIcon(hwnd);

    if (lpszCmdLine && lpszCmdLine[0] != '\0') {
        INT_PTR res = 0;
        ExecuteWin32Call(lpszCmdLine, &res);
    }

    if (SUCCEEDED(hrCom)) {
        CoUninitialize();
    }
}

__declspec(dllexport) void CALLBACK APIW(HWND hwnd, HINSTANCE hinst, LPWSTR lpszCmdLine, int nCmdShow) {
    char utf8[2048] = {0};
    if (lpszCmdLine && lpszCmdLine[0] != L'\0') {
        WideCharToMultiByte(CP_UTF8, 0, lpszCmdLine, -1, utf8, sizeof(utf8), NULL, NULL);
    }
    API(hwnd, hinst, utf8, nCmdShow);
}

__declspec(dllexport) INT_PTR __stdcall CbordExec(const char* expr) {
    INT_PTR res = 0;
    return ExecuteWin32Call(expr, &res) ? res : -1;
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)lpvReserved;
    if (fdwReason == DLL_PROCESS_ATTACH) {
        g_hCbordInst = hinstDLL;
    }
    return TRUE;
}
