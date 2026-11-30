#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_VARS      512
#define MAX_LINES     4096
#define MAX_LINE_LEN  1024
#define MAX_PAINTS    64
#define MAX_ARGS      16
#define MAX_MODULES   32
#define MAX_STR_LEN   512
#define MAX_NAME_LEN  128

typedef int         (*PFN_AvisGetConst)(const char* name, INT_PTR* outVal);
typedef const char* (*PFN_AvisGetType)(const char* alias);
typedef size_t      (*PFN_AvisGetStructSize)(const char* sname);
typedef int         (*PFN_AvisGetFieldInfo)(const char* sname, const char* fname, const char** outType, size_t* outOffset, size_t* outSize);
typedef int         (*PFN_AvisGetFunc)(const char* name, const char** outRetType, int* outParamCount, const char* const** outParamTypes);

typedef struct {
    HMODULE hMod;
    PFN_AvisGetConst      getConst;
    PFN_AvisGetType       getType;
    PFN_AvisGetStructSize getStructSize;
    PFN_AvisGetFieldInfo  getFieldInfo;
    PFN_AvisGetFunc       getFunc;
} HeaderModule;

typedef enum {
    VAR_INT,
    VAR_STR,
    VAR_STRUCT
} VarKind;

typedef struct {
    char name[MAX_NAME_LEN];
    VarKind kind;
    INT_PTR iVal;
    wchar_t sVal[MAX_STR_LEN];
    char structType[MAX_NAME_LEN];
    BYTE* structMem;
    size_t structSize;
} Var;

typedef struct {
    HWND hwnd;
    int startLine;
    int endLine;
} PaintHandler;

static HeaderModule g_headers[MAX_MODULES];
static int g_headerCount = 0;

static HMODULE g_dlls[MAX_MODULES];
static int g_dllCount = 0;

static Var g_vars[MAX_VARS];
static int g_varCount = 0;

static char g_lines[MAX_LINES][MAX_LINE_LEN];
static int g_lineCount = 0;
static int g_curLineNum = 0;

static PaintHandler g_paints[MAX_PAINTS];
static int g_paintCount = 0;
static int g_windowCount = 0;

static wchar_t g_exeDir[MAX_PATH] = {0};

static void ExecuteBlock(int startLine, int endLine);

static LONG WINAPI AvisCrashHandler(EXCEPTION_POINTERS* ep) {
    if (ep && ep->ExceptionRecord) {
        DWORD code = ep->ExceptionRecord->ExceptionCode;
        if (code == 0x406D1388 || code == 0xE06D7363 || code == EXCEPTION_BREAKPOINT) {
            return EXCEPTION_CONTINUE_SEARCH;
        }
        wchar_t wline[256] = {0};
        if (g_curLineNum > 0 && g_curLineNum <= g_lineCount) {
            MultiByteToWideChar(CP_UTF8, 0, g_lines[g_curLineNum - 1], -1, wline, 255);
        }
        wchar_t msg[640];
        swprintf_s(msg, 640,
            L"AVIS Runtime Exception 0x%08lX at 0x%p\nLine %d: %s",
            code, ep->ExceptionRecord->ExceptionAddress, g_curLineNum, wline);
        MessageBoxW(NULL, msg, L"AVIS Fault", MB_OK | MB_ICONERROR);
        ExitProcess(1);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static void Trim(char* s) {
    char* p = s;
    while (*p && isspace((unsigned char)*p)) p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    size_t l = strlen(s);
    while (l > 0 && isspace((unsigned char)s[l - 1])) s[--l] = '\0';
}

static void ToWide(const char* src, wchar_t* dst, size_t maxChars) {
    MultiByteToWideChar(CP_UTF8, 0, src, -1, dst, (int)maxChars);
}

static HMODULE LoadModuleSmart(const wchar_t* name) {
    HMODULE h = LoadLibraryW(name);
    if (h) return h;
    wchar_t full[MAX_PATH];
    swprintf_s(full, MAX_PATH, L"%s\\%s", g_exeDir, name);
    return LoadLibraryW(full);
}

static int LoadHeaderDll(const wchar_t* dllName) {
    if (g_headerCount >= MAX_MODULES) return 0;
    HMODULE h = LoadModuleSmart(dllName);
    if (!h) return 0;

    HeaderModule* hm = &g_headers[g_headerCount];
    hm->hMod          = h;
    hm->getConst      = (PFN_AvisGetConst)GetProcAddress(h, "AvisGetConst");
    hm->getType       = (PFN_AvisGetType)GetProcAddress(h, "AvisGetType");
    hm->getStructSize = (PFN_AvisGetStructSize)GetProcAddress(h, "AvisGetStructSize");
    hm->getFieldInfo  = (PFN_AvisGetFieldInfo)GetProcAddress(h, "AvisGetFieldInfo");
    hm->getFunc       = (PFN_AvisGetFunc)GetProcAddress(h, "AvisGetFunc");

    if (!hm->getConst || !hm->getStructSize || !hm->getFieldInfo) {
        FreeLibrary(h);
        return 0;
    }
    g_headerCount++;
    return 1;
}

static void LoadCodeDll(const wchar_t* dllName) {
    if (g_dllCount >= MAX_MODULES) return;
    HMODULE h = LoadModuleSmart(dllName);
    if (h) g_dlls[g_dllCount++] = h;
}

static int QueryConst(const char* name, INT_PTR* outVal) {
    for (int i = g_headerCount - 1; i >= 0; i--) {
        if (g_headers[i].getConst && g_headers[i].getConst(name, outVal)) return 1;
    }
    return 0;
}

static size_t QueryStructSize(const char* sname) {
    for (int i = g_headerCount - 1; i >= 0; i--) {
        if (g_headers[i].getStructSize) {
            size_t sz = g_headers[i].getStructSize(sname);
            if (sz > 0) return sz;
        }
    }
    return 0;
}

static int QueryFieldInfo(const char* sname, const char* fname, const char** outType, size_t* outOffset, size_t* outSize) {
    for (int i = g_headerCount - 1; i >= 0; i--) {
        HeaderModule* hm = &g_headers[i];
        if (hm->getFieldInfo && hm->getFieldInfo(sname, fname, outType, outOffset, outSize)) {
            return 1;
        }
        if (strncmp(sname, "tag", 3) != 0 && hm->getFieldInfo) {
            char tagName[MAX_NAME_LEN];
            snprintf(tagName, sizeof(tagName), "tag%s", sname);
            if (hm->getFieldInfo(tagName, fname, outType, outOffset, outSize)) {
                return 1;
            }
        }
    }
    return 0;
}

static FARPROC ResolveExport(const char* funcName) {
    for (int i = g_dllCount - 1; i >= 0; i--) {
        FARPROC p = GetProcAddress(g_dlls[i], funcName);
        if (p) return p;
    }
    return NULL;
}

static Var* FindVar(const char* name) {
    for (int i = 0; i < g_varCount; i++) {
        if (strcmp(g_vars[i].name, name) == 0) return &g_vars[i];
    }
    return NULL;
}

static Var* GetOrCreateVar(const char* name, VarKind kind) {
    Var* v = FindVar(name);
    if (v) return v;
    if (g_varCount >= MAX_VARS) return NULL;
    v = &g_vars[g_varCount++];
    memset(v, 0, sizeof(Var));
    strncpy_s(v->name, sizeof(v->name), name, _TRUNCATE);
    v->kind = kind;
    return v;
}

static LRESULT CALLBACK AvisWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    if (uMsg == WM_PAINT) {
        for (int i = 0; i < g_paintCount; i++) {
            if (g_paints[i].hwnd == hwnd) {
                ExecuteBlock(g_paints[i].startLine, g_paints[i].endLine);
                return 0;
            }
        }
    } else if (uMsg == WM_DESTROY) {
        g_windowCount--;
        if (g_windowCount <= 0) {
            PostQuitMessage(0);
        }
        return 0;
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

static INT_PTR ReadStructField(Var* v, const char* fieldPath, int addrOf) {
    if (!v || v->kind != VAR_STRUCT || !v->structMem) return 0;

    char path[MAX_NAME_LEN];
    strncpy_s(path, sizeof(path), fieldPath, _TRUNCATE);

    BYTE* basePtr = v->structMem;
    const char* curStruct = v->structType;

    char* ctx = NULL;
    char* part = strtok_s(path, ".", &ctx);
    while (part) {
        const char* fType = NULL;
        size_t fOffset = 0, fSize = 0;
        if (!QueryFieldInfo(curStruct, part, &fType, &fOffset, &fSize)) {
            wchar_t wmsg[256];
            swprintf_s(wmsg, 256, L"Struct field '%hs.%hs' not found in header DLL (line %d).",
                curStruct, part, g_curLineNum);
            MessageBoxW(NULL, wmsg, L"AVIS Struct Lookup Error", MB_OK | MB_ICONERROR);
            ExitProcess(1);
        }

        char* nextPart = strtok_s(NULL, ".", &ctx);
        if (!nextPart) {
            if (addrOf) return (INT_PTR)(basePtr + fOffset);
            INT_PTR val = 0;
            if (fSize <= sizeof(INT_PTR)) {
                memcpy(&val, basePtr + fOffset, fSize);
            }
            return val;
        }
        basePtr += fOffset;
        curStruct = fType;
        part = nextPart;
    }
    return 0;
}

static void WriteStructField(Var* v, const char* fieldPath, INT_PTR val, int isStr, const wchar_t* strVal) {
    if (!v || v->kind != VAR_STRUCT || !v->structMem) return;

    char path[MAX_NAME_LEN];
    strncpy_s(path, sizeof(path), fieldPath, _TRUNCATE);

    BYTE* basePtr = v->structMem;
    const char* curStruct = v->structType;

    char* ctx = NULL;
    char* part = strtok_s(path, ".", &ctx);
    while (part) {
        const char* fType = NULL;
        size_t fOffset = 0, fSize = 0;
        if (!QueryFieldInfo(curStruct, part, &fType, &fOffset, &fSize)) {
            wchar_t wmsg[256];
            swprintf_s(wmsg, 256, L"Struct field '%hs.%hs' not found in header DLL (line %d).",
                curStruct, part, g_curLineNum);
            MessageBoxW(NULL, wmsg, L"AVIS Struct Lookup Error", MB_OK | MB_ICONERROR);
            ExitProcess(1);
        }

        char* nextPart = strtok_s(NULL, ".", &ctx);
        if (!nextPart) {
            if (isStr) {
                wcscpy_s(v->sVal, MAX_STR_LEN, strVal);
                INT_PTR ptr = (INT_PTR)v->sVal;
                memcpy(basePtr + fOffset, &ptr, sizeof(INT_PTR));
            } else if (fSize <= sizeof(INT_PTR)) {
                memcpy(basePtr + fOffset, &val, fSize);
            }
            return;
        }
        basePtr += fOffset;
        curStruct = fType;
        part = nextPart;
    }
}

static INT_PTR EvalSingleToken(const char* raw, wchar_t* outStr, int* isStr) {
    char tok[MAX_STR_LEN];
    strncpy_s(tok, sizeof(tok), raw, _TRUNCATE);
    Trim(tok);
    if (isStr) *isStr = 0;

    size_t len = strlen(tok);
    if (len == 0) return 0;

    if (len >= 2 && tok[0] == '"' && tok[len - 1] == '"') {
        tok[len - 1] = '\0';
        if (outStr) ToWide(tok + 1, outStr, MAX_STR_LEN);
        if (isStr) *isStr = 1;
        return (INT_PTR)(outStr ? outStr : L"");
    }

    if (strncmp(tok, "sizeof(", 7) == 0 && tok[len - 1] == ')') {
char sname[MAX_NAME_LEN];
strncpy_s(sname, sizeof(sname), tok + 7, len - 8);
sname[len - 8] = '\0';
Trim(sname);
return (INT_PTR)QueryStructSize(sname);
}
if (strncmp(tok, "RGB(", 4) == 0 && tok[len - 1] == ')') {
char inner[MAX_NAME_LEN];
strncpy_s(inner, sizeof(inner), tok + 4, len - 5);
inner[len - 5] = '\0';
int r = 0, g = 0, b = 0;
sscanf_s(inner, "%d , %d , %d", &r, &g, &b);
return (INT_PTR)RGB(r, g, b);
}
if (strncmp(tok, "MAKEINTRESOURCE(", 16) == 0 && tok[len - 1] == ')') {
char inner[MAX_NAME_LEN];
strncpy_s(inner, sizeof(inner), tok + 16, len - 17);
inner[len - 17] = '\0';
Trim(inner);
return (INT_PTR)MAKEINTRESOURCEW((WORD)_strtoui64(inner, NULL, 0));
}
if (strcmp(tok, "IDC_ARROW") == 0)       return (INT_PTR)IDC_ARROW;
if (strcmp(tok, "IDC_IBEAM") == 0)       return (INT_PTR)IDC_IBEAM;
if (strcmp(tok, "IDC_WAIT") == 0)        return (INT_PTR)IDC_WAIT;
if (strcmp(tok, "IDC_CROSS") == 0)       return (INT_PTR)IDC_CROSS;
if (strcmp(tok, "IDC_HAND") == 0)        return (INT_PTR)IDC_HAND;
if (strcmp(tok, "IDI_APPLICATION") == 0) return (INT_PTR)IDI_APPLICATION;
if (strcmp(tok, "AvisWndProc") == 0)     return (INT_PTR)AvisWndProc;
if (strcmp(tok, "DefWindowProcW") == 0)  return (INT_PTR)DefWindowProcW;
if (strcmp(tok, "NULL") == 0)            return 0;
if (tok[0] == '&') {
char* dot = strchr(tok + 1, '.');
if (dot) {
dot = '\0';
Var v = FindVar(tok + 1);
return ReadStructField(v, dot + 1, 1);
}
Var* v = FindVar(tok + 1);
if (!v) return 0;
if (v->kind == VAR_STRUCT) return (INT_PTR)v->structMem;
return (INT_PTR)&v->iVal;
}
char* dot = strchr(tok, '.');
if (dot) {
dot = '\0';
Var v = FindVar(tok);
return ReadStructField(v, dot + 1, 0);
}
Var* v = FindVar(tok);
if (v) {
if (v->kind == VAR_STR) {
if (outStr) wcscpy_s(outStr, MAX_STR_LEN, v->sVal);
if (isStr) *isStr = 1;
return (INT_PTR)v->sVal;
}
if (v->kind == VAR_STRUCT) return (INT_PTR)v->structMem;
return v->iVal;
}
if (strncmp(tok, "0x", 2) == 0 || strncmp(tok, "0X", 2) == 0) {
return (INT_PTR)_strtoui64(tok, NULL, 16);
}
if (isdigit((unsigned char)tok[0]) || (tok[0] == '-' && isdigit((unsigned char)tok[1]))) {
return (INT_PTR)_strtoi64(tok, NULL, 10);
}
INT_PTR cval = 0;
if (QueryConst(tok, &cval)) {
return cval;
}
return 0;
}
static INT_PTR EvalExpr(const char* expr, wchar_t* outStr, int* isStr) {
char buf[MAX_STR_LEN];
strncpy_s(buf, sizeof(buf), expr, _TRUNCATE);
Trim(buf);
if (buf[0] != '"' && strchr(buf, '|') != NULL) {
INT_PTR acc = 0;
char* ctx = NULL;
char* part = strtok_s(buf, "|", &ctx);
while (part) {
acc |= EvalSingleToken(part, NULL, NULL);
part = strtok_s(NULL, "|", &ctx);
}
if (isStr) *isStr = 0;
return acc;
}
return EvalSingleToken(buf, outStr, isStr);
}
static int SplitArgs(const char* argStr, char args[MAX_ARGS][MAX_STR_LEN]) {
int count = 0, inQuotes = 0, parenDepth = 0, pos = 0;
for (const char* p = argStr; ; p++) {
char c = *p;
if (c == '"') inQuotes = !inQuotes;
else if (!inQuotes && c == '(') parenDepth++;
else if (!inQuotes && c == ')') parenDepth--;
if ((c == ',' && !inQuotes && parenDepth == 0) || c == '\0') {
args[count][pos] = '\0';
Trim(args[count]);
if (args[count][0] != '\0' || c == ',') {
count++;
if (count >= MAX_ARGS) break;
}
pos = 0;
if (c == '\0') break;
} else {
if (pos < MAX_STR_LEN - 1) {
args[count][pos++] = c;
}
}
}
return count;
}
static INT_PTR InvokeDynamicWin32(const char* funcName, const char* rawArgs) {
FARPROC proc = ResolveExport(funcName);
if (!proc) return 0;
char argTokens[MAX_ARGS][MAX_STR_LEN];
INT_PTR a[MAX_ARGS] = {0};
wchar_t strPool[MAX_ARGS][MAX_STR_LEN];
int isStr[MAX_ARGS] = {0};
int argc = SplitArgs(rawArgs, argTokens);
for (int i = 0; i < argc; i++) {
strPool[i][0] = L'\0';
a[i] = EvalExpr(argTokens[i], strPool[i], &isStr[i]);
if (isStr[i]) {
a[i] = (INT_PTR)strPool[i];
}
}
INT_PTR ret = 0;
switch (argc) {
case 0:  ret = ((INT_PTR (WINAPI )(void))(void)proc)(); break;
case 1:  ret = ((INT_PTR (WINAPI )(INT_PTR))(void)proc)(a[0]); break;
case 2:  ret = ((INT_PTR (WINAPI )(INT_PTR, INT_PTR))(void)proc)(a[0], a[1]); break;
case 3:  ret = ((INT_PTR (WINAPI )(INT_PTR, INT_PTR, INT_PTR))(void)proc)(a[0], a[1], a[2]); break;
case 4:  ret = ((INT_PTR (WINAPI )(INT_PTR, INT_PTR, INT_PTR, INT_PTR))(void)proc)(a[0], a[1], a[2], a[3]); break;
case 5:  ret = ((INT_PTR (WINAPI )(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR))(void)proc)(a[0], a[1], a[2], a[3], a[4]); break;
case 6:  ret = ((INT_PTR (WINAPI )(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR))(void)proc)(a[0], a[1], a[2], a[3], a[4], a[5]); break;
case 7:  ret = ((INT_PTR (WINAPI )(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR))(void)proc)(a[0], a[1], a[2], a[3], a[4], a[5], a[6]); break;
case 8:  ret = ((INT_PTR (WINAPI )(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR))(void)proc)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]); break;
case 9:  ret = ((INT_PTR (WINAPI )(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR))(void)proc)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8]); break;
case 10: ret = ((INT_PTR (WINAPI )(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR))(void)proc)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9]); break;
case 11: ret = ((INT_PTR (WINAPI )(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR))(void)proc)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9], a[10]); break;
default: ret = ((INT_PTR (WINAPI )(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR))(void)proc)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9], a[10], a[11]); break;
}
if (ret != 0 && (strcmp(funcName, "CreateWindowExW") == 0 || strcmp(funcName, "CreateWindowExA") == 0)) {
g_windowCount++;
}
return ret;
}
static int FindMatchingEnd(int startLine) {
int depth = 1;
for (int i = startLine + 1; i < g_lineCount; i++) {
char line[MAX_LINE_LEN];
strncpy_s(line, sizeof(line), g_lines[i], _TRUNCATE);
Trim(line);
if (strncmp(line, "while ", 6) == 0 || strncmp(line, "on_paint ", 9) == 0) depth++;
else if (strcmp(line, "end") == 0) {
depth--;
if (depth == 0) return i;
}
}
return g_lineCount - 1;
}
static INT_PTR EvalStatementRHS(const char* rhs, wchar_t* outStr, int* isStr) {
char buf[MAX_LINE_LEN];
strncpy_s(buf, sizeof(buf), rhs, _TRUNCATE);
Trim(buf);
char* openParen = strchr(buf, '(');
size_t len = strlen(buf);
if (openParen && buf[len - 1] == ')' &&
strncmp(buf, "RGB(", 4) != 0 &&
strncmp(buf, "sizeof(", 7) != 0 &&
strncmp(buf, "MAKEINTRESOURCE(", 16) != 0) {
*openParen = '\0';
char funcName[MAX_NAME_LEN];
strncpy_s(funcName, sizeof(funcName), buf, _TRUNCATE);
Trim(funcName);
char argPart[MAX_LINE_LEN];
size_t argLen = strlen(openParen + 1) - 1;
strncpy_s(argPart, sizeof(argPart), openParen + 1, argLen);
argPart[argLen] = '\0';
if (isStr) *isStr = 0;
return InvokeDynamicWin32(funcName, argPart);
}
return EvalExpr(buf, outStr, isStr);
}
static void ExecuteBlock(int startLine, int endLine) {
for (int i = startLine; i <= endLine; i++) {
g_curLineNum = i + 1;
char line[MAX_LINE_LEN];
strncpy_s(line, sizeof(line), g_lines[i], _TRUNCATE);
Trim(line);
if (line[0] == '\0' || line[0] == '#' || strncmp(line, "//", 2) == 0) continue;
if (strncmp(line, "use_header ", 11) == 0) {
wchar_t wdll[MAX_STR_LEN] = {0};
EvalExpr(line + 11, wdll, NULL);
if (wdll[0] != L'\0') LoadHeaderDll(wdll);
continue;
}
if (strncmp(line, "load_dll ", 9) == 0) {
wchar_t wdll[MAX_STR_LEN] = {0};
EvalExpr(line + 9, wdll, NULL);
if (wdll[0] != L'\0') LoadCodeDll(wdll);
continue;
}
if (strncmp(line, "on_paint ", 9) == 0) {
char winVar[MAX_NAME_LEN];
strncpy_s(winVar, sizeof(winVar), line + 9, _TRUNCATE);
Trim(winVar);
int blockEnd = FindMatchingEnd(i);
HWND targetHwnd = (HWND)EvalExpr(winVar, NULL, NULL);
if (targetHwnd && g_paintCount < MAX_PAINTS) {
int updated = 0;
for (int p = 0; p < g_paintCount; p++) {
if (g_paints[p].hwnd == targetHwnd) {
g_paints[p].startLine = i + 1;
g_paints[p].endLine = blockEnd - 1;
updated = 1;
break;
}
}
if (!updated) {
g_paints[g_paintCount].hwnd = targetHwnd;
g_paints[g_paintCount].startLine = i + 1;
g_paints[g_paintCount].endLine = blockEnd - 1;
g_paintCount++;
}
}
i = blockEnd;
continue;
}
if (strncmp(line, "while ", 6) == 0) {
char cond[MAX_LINE_LEN];
strncpy_s(cond, sizeof(cond), line + 6, _TRUNCATE);
Trim(cond);
int blockEnd = FindMatchingEnd(i);
while (EvalStatementRHS(cond, NULL, NULL) > 0) {
ExecuteBlock(i + 1, blockEnd - 1);
}
i = blockEnd;
continue;
}
char* space = strchr(line, ' ');
char* eq = strchr(line, '=');
char* openParen = strchr(line, '(');
if (space && (!eq || space < eq) && (!openParen || space < openParen)) {
char typeTok[MAX_NAME_LEN], varTok[MAX_NAME_LEN];
size_t tlen = (size_t)(space - line);
if (tlen < sizeof(typeTok)) {
memcpy(typeTok, line, tlen);
typeTok[tlen] = '\0';
Trim(typeTok);
strncpy_s(varTok, sizeof(varTok), space + 1, _TRUNCATE);
Trim(varTok);
size_t structSz = QueryStructSize(typeTok);
if (structSz > 0 && varTok[0] != '\0') {
Var* v = GetOrCreateVar(varTok, VAR_STRUCT);
if (v) {
v->kind = VAR_STRUCT;
strncpy_s(v->structType, sizeof(v->structType), typeTok, _TRUNCATE);
if (v->structMem) free(v->structMem);
v->structSize = structSz;
v->structMem = (BYTE*)calloc(1, structSz);
}
continue;
}
}
}
if (eq && (!openParen || eq < openParen)) {
*eq = '\0';
char lhs[MAX_NAME_LEN], rhs[MAX_LINE_LEN];
strncpy_s(lhs, sizeof(lhs), line, _TRUNCATE);
strncpy_s(rhs, sizeof(rhs), eq + 1, _TRUNCATE);
Trim(lhs);
Trim(rhs);
char* dot = strchr(lhs, '.');
if (dot) {
dot = '\0';
Var v = FindVar(lhs);
if (v && v->kind == VAR_STRUCT) {
wchar_t sRes[MAX_STR_LEN] = {0};
int isStr = 0;
INT_PTR val = EvalStatementRHS(rhs, sRes, &isStr);
WriteStructField(v, dot + 1, val, isStr, sRes);
}
} else {
wchar_t sRes[MAX_STR_LEN] = {0};
int isStr = 0;
INT_PTR val = EvalStatementRHS(rhs, sRes, &isStr);
Var* v = GetOrCreateVar(lhs, isStr ? VAR_STR : VAR_INT);
if (v) {
if (isStr) {
v->kind = VAR_STR;
wcscpy_s(v->sVal, MAX_STR_LEN, sRes);
} else {
v->kind = VAR_INT;
v->iVal = val;
}
}
}
continue;
}
EvalStatementRHS(line, NULL, NULL);
}
}
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
(void)hInstance;
(void)hPrevInstance;
(void)lpCmdLine;
(void)nCmdShow;
AddVectoredExceptionHandler(1, AvisCrashHandler);
GetModuleFileNameW(NULL, g_exeDir, MAX_PATH);
wchar_t* lastSlash = wcsrchr(g_exeDir, L'\');
if (lastSlash) *lastSlash = L'\0';
g_dlls[g_dllCount++] = GetModuleHandleW(L"kernel32.dll");
g_dlls[g_dllCount++] = LoadLibraryW(L"user32.dll");
g_dlls[g_dllCount++] = LoadLibraryW(L"gdi32.dll");
LoadHeaderDll(L"windows_hdr.dll");
int argc = 0;
LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
if (!argv || argc < 2) {
if (argv) LocalFree(argv);
MessageBoxW(NULL, L"Double-click a .avis file or run: avis.exe <script.avis>", L"AVIS Runtime", MB_OK | MB_ICONINFORMATION);
return 1;
}
FILE* fp = NULL;
if (_wfopen_s(&fp, argv[1], L"r") != 0 || !fp) {
LocalFree(argv);
MessageBoxW(NULL, L"Unable to open .avis file.", L"AVIS Runtime", MB_OK | MB_ICONERROR);
return 1;
}
LocalFree(argv);
while (g_lineCount < MAX_LINES && fgets(g_lines[g_lineCount], MAX_LINE_LEN, fp)) {
g_lineCount++;
}
fclose(fp);
ExecuteBlock(0, g_lineCount - 1);
return 0;
}