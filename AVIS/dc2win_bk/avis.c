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
}#include "avis.h"

HMODULE        g_hEngineDll                = NULL;
wchar_t        g_exeDir[MAX_PATH]          = { 0 };
wchar_t        g_curScriptDir[MAX_PATH]    = { 0 };
wchar_t        g_boundPhpScript[MAX_PATH]  = { 0 };
wchar_t        g_macroList[MAX_STR_LEN]    = { 0 };
char           g_lines[MAX_LINES][MAX_LINE_LEN];
int            g_lineCount                 = 0;
int            g_curLineNum                = 0;
HeaderModule   g_headers[MAX_MODULES];
int            g_headerCount               = 0;
HMODULE        g_codeDlls[MAX_MODULES];
int            g_codeDllCount              = 0;
TrackedWndProc g_procs[MAX_PROCS];
int            g_procCount                 = 0;
TrackedEvent   g_tracker[MAX_TRACKER];
int            g_trackerCount              = 0;
ScriptFunc     g_funcs[MAX_FUNCS];
int            g_funcCount                 = 0;
volatile LONG  g_inTeardown                = 0;

static Var                    g_vars[MAX_VARS];
static int                    g_varCount           = 0;
static HMODULE                g_hAvisDllExt        = NULL;
static PFN_AvisDll_InitW      pfnAvisDll_InitW     = NULL;
static PFN_AvisDll_LoadW      pfnAvisDll_LoadW     = NULL;
static PFN_AvisDll_GetProcW   pfnAvisDll_GetProcW  = NULL;
static PFN_AvisDll_UnloadAll  pfnAvisDll_UnloadAll = NULL;
static HMODULE                g_hMacroExt          = NULL;
static PFN_Macro_IsReady      pfnMacro_IsReady     = NULL;
static PFN_Macro_HotWirePhpW  pfnMacro_HotWirePhpW = NULL;
static PFN_Macro_Filter       pfnMacro_Filter      = NULL;
static PFN_Macro_Record4      pfnMacro_Record4     = NULL;

void Trim(char* s) {
    if (!s) return;
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t' || s[len - 1] == '\r' || s[len - 1] == '\n')) {
        s[--len] = '\0';
    }
    size_t start = 0;
    while (s[start] == ' ' || s[start] == '\t') start++;
    if (start > 0) memmove(s, s + start, strlen(s + start) + 1);
}

void StripQuotes(char* s) {
    if (!s) return;
    Trim(s);
    size_t len = strlen(s);
    if (len >= 2 && s[0] == '"' && s[len - 1] == '"') {
        s[len - 1] = '\0';
        memmove(s, s + 1, len - 1);
        Trim(s);
    }
}

void ToWide(const char* src, wchar_t* dst, size_t maxChars) {
    if (!dst || maxChars == 0) return;
    dst[0] = L'\0';
    if (!src) return;
    MultiByteToWideChar(CP_UTF8, 0, src, -1, dst, (int)maxChars);
    dst[maxChars - 1] = L'\0';
}

int EndsWithIgnoreCaseA(const char* str, const char* suffix) {
    if (!str || !suffix) return 0;
    size_t slen = strlen(str), xlen = strlen(suffix);
    if (xlen > slen) return 0;
    return _stricmp(str + slen - xlen, suffix) == 0;
}

static int FileExistsW(const wchar_t* path) {
    if (!path || !path[0]) return 0;
    DWORD attr = GetFileAttributesW(path);
    return (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY));
}

void AvisLoader_ResolveRootDir(const wchar_t* wOverrideDir) {
    if (wOverrideDir && wOverrideDir[0]) {
        wcsncpy_s(g_exeDir, MAX_PATH, wOverrideDir, _TRUNCATE);
    } else if (!g_exeDir[0]) {
        HMODULE hMod = g_hEngineDll ? g_hEngineDll : GetModuleHandleW(NULL);
        GetModuleFileNameW(hMod, g_exeDir, MAX_PATH);
        wchar_t* slash = wcsrchr(g_exeDir, L'\\');
        if (!slash) slash = wcsrchr(g_exeDir, L'/');
        if (slash) *slash = L'\0';
    }
    size_t len = wcslen(g_exeDir);
    while (len > 0 && (g_exeDir[len - 1] == L'\\' || g_exeDir[len - 1] == L'/')) {
        g_exeDir[--len] = L'\0';
    }
}

void AvisLoader_ResolvePathW(const wchar_t* wRelOrAbs, wchar_t* outFullPath, size_t maxChars) {
    if (!outFullPath || maxChars == 0) return;
    outFullPath[0] = L'\0';
    if (!wRelOrAbs || !wRelOrAbs[0]) return;

    if ((wRelOrAbs[0] && wRelOrAbs[1] == L':') ||
        (wRelOrAbs[0] == L'\\' && wRelOrAbs[1] == L'\\')) {
        wcsncpy_s(outFullPath, maxChars, wRelOrAbs, _TRUNCATE);
        return;
    }

    if (g_curScriptDir[0]) {
        wchar_t cand[MAX_PATH] = { 0 };
        _snwprintf_s(cand, MAX_PATH, _TRUNCATE, L"%s\\%s", g_curScriptDir, wRelOrAbs);
        if (FileExistsW(cand)) { wcsncpy_s(outFullPath, maxChars, cand, _TRUNCATE); return; }
    }

    if (g_exeDir[0]) {
        wchar_t cand[MAX_PATH] = { 0 };
        _snwprintf_s(cand, MAX_PATH, _TRUNCATE, L"%s\\%s", g_exeDir, wRelOrAbs);
        if (FileExistsW(cand)) { wcsncpy_s(outFullPath, maxChars, cand, _TRUNCATE); return; }
    }

    wchar_t cwd[MAX_PATH] = { 0 };
    if (GetCurrentDirectoryW(MAX_PATH, cwd) > 0) {
        wchar_t cand[MAX_PATH] = { 0 };
        _snwprintf_s(cand, MAX_PATH, _TRUNCATE, L"%s\\%s", cwd, wRelOrAbs);
        if (FileExistsW(cand)) { wcsncpy_s(outFullPath, maxChars, cand, _TRUNCATE); return; }
    }

    wcsncpy_s(outFullPath, maxChars, wRelOrAbs, _TRUNCATE);
}

static HMODULE LoadModuleSmartW(const wchar_t* dllName) {
    if (!dllName || !dllName[0]) return NULL;
    wchar_t resolved[MAX_PATH] = { 0 };
    AvisLoader_ResolvePathW(dllName, resolved, MAX_PATH);
    if (FileExistsW(resolved)) {
        HMODULE h = LoadLibraryExW(resolved, NULL,
            LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
        if (!h) h = LoadLibraryW(resolved);
        if (h) return h;
    }
    return LoadLibraryW(dllName);
}

int AvisLoader_BootstrapAvisDll(void) {
    if (g_hAvisDllExt) return 1;
    wchar_t extPath[MAX_PATH] = { 0 };
    AvisLoader_ResolvePathW(L"ext\\avis_dll.dll", extPath, MAX_PATH);
    if (!FileExistsW(extPath)) return 0;

    g_hAvisDllExt = LoadLibraryW(extPath);
    if (!g_hAvisDllExt) return 0;

    pfnAvisDll_InitW     = (PFN_AvisDll_InitW)GetProcAddress(g_hAvisDllExt, "AvisDll_InitW");
    pfnAvisDll_LoadW     = (PFN_AvisDll_LoadW)GetProcAddress(g_hAvisDllExt, "AvisDll_LoadW");
    pfnAvisDll_GetProcW  = (PFN_AvisDll_GetProcW)GetProcAddress(g_hAvisDllExt, "AvisDll_GetProcW");
    pfnAvisDll_UnloadAll = (PFN_AvisDll_UnloadAll)GetProcAddress(g_hAvisDllExt, "AvisDll_UnloadAll");

    if (pfnAvisDll_InitW && g_exeDir[0]) pfnAvisDll_InitW(g_exeDir);
    return 1;
}

void AvisLoader_EnsureDefaultHeaders(void) {
    if (g_headerCount > 0) return;
    wchar_t hdrPath[MAX_PATH] = { 0 };
    AvisLoader_ResolvePathW(L"ext\\windows_hdr.dll", hdrPath, MAX_PATH);
    if (FileExistsW(hdrPath)) AvisLoader_LoadHeaderDll(hdrPath);
}

int AvisLoader_LoadHeaderDll(const wchar_t* dllName) {
    if (!dllName || !dllName[0] || g_headerCount >= MAX_MODULES) return 0;
    HMODULE h = LoadModuleSmartW(dllName);
    if (!h) return 0;

    for (int i = 0; i < g_headerCount; i++) {
        if (g_headers[i].hMod == h) { FreeLibrary(h); return 1; }
    }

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

HMODULE AvisLoader_LoadCodeDll(const wchar_t* dllName) {
    if (!dllName || !dllName[0]) return NULL;
    if (pfnAvisDll_LoadW) {
        wchar_t resolved[MAX_PATH] = { 0 };
        AvisLoader_ResolvePathW(dllName, resolved, MAX_PATH);
        pfnAvisDll_LoadW(FileExistsW(resolved) ? resolved : dllName);
    }
    HMODULE h = LoadModuleSmartW(dllName);
    if (!h) return NULL;

    for (int i = 0; i < g_codeDllCount; i++) {
        if (g_codeDlls[i] == h) { FreeLibrary(h); return h; }
    }
    if (g_codeDllCount < MAX_MODULES) g_codeDlls[g_codeDllCount++] = h;
    return h;
}

FARPROC AvisLoader_ResolveExport(const char* funcName) {
    if (!funcName || !funcName[0]) return NULL;
    for (int i = g_codeDllCount - 1; i >= 0; i--) {
        if (g_codeDlls[i]) {
            FARPROC fp = GetProcAddress(g_codeDlls[i], funcName);
            if (fp) return fp;
        }
    }
    if (pfnAvisDll_GetProcW) {
        FARPROC fp = pfnAvisDll_GetProcW(NULL, funcName);
        if (fp) return fp;
    }
    const wchar_t* sysMods[] = { L"kernel32.dll", L"user32.dll", L"gdi32.dll" };
    for (int i = 0; i < 3; i++) {
        HMODULE hSys = GetModuleHandleW(sysMods[i]);
        if (hSys) {
            FARPROC fp = GetProcAddress(hSys, funcName);
            if (fp) return fp;
        }
    }
    return NULL;
}

void AvisLoader_BindMacroHotWire(void) {
    if (!g_hMacroExt) {
        HMODULE h = AvisLoader_LoadCodeDll(L"ext\\avis_macro.dll");
        if (h) {
            g_hMacroExt          = h;
            pfnMacro_IsReady     = (PFN_Macro_IsReady)GetProcAddress(h, "AvisMacro_IsReady");
            pfnMacro_HotWirePhpW = (PFN_Macro_HotWirePhpW)GetProcAddress(h, "AvisMacro_HotWirePhpW");
            pfnMacro_Filter      = (PFN_Macro_Filter)GetProcAddress(h, "AvisMacro_FilterWndProc");
            pfnMacro_Record4     = (PFN_Macro_Record4)GetProcAddress(h, "AvisMacro_RecordAndDispatch");
        }
    }
    if (pfnMacro_HotWirePhpW && g_boundPhpScript[0]) {
        wchar_t fullPhp[MAX_PATH] = { 0 };
        AvisLoader_ResolvePathW(g_boundPhpScript, fullPhp, MAX_PATH);
        pfnMacro_HotWirePhpW(fullPhp);
    }
}

int AvisLoader_ForwardToMacro4(void* procHandle, HWND p1, UINT p2, WPARAM p3, LPARAM p4, LRESULT* outRes) {
    if (!g_hMacroExt) {
        AvisLoader_BindMacroHotWire();
    }
    if (pfnMacro_Record4) {
        if (!pfnMacro_IsReady || pfnMacro_IsReady()) {
            if (pfnMacro_Record4(procHandle, p1, p2, p3, p4, outRes)) {
                return 1;
            }
        }
    }
    if (pfnMacro_Filter) {
        if (!pfnMacro_IsReady || pfnMacro_IsReady()) {
            if (pfnMacro_Filter(p1, p2, p3, p4, outRes)) {
                return 1;
            }
        }
    }
    return 0;
}

void AvisLoader_UnloadAll(void) {
    AvisProc_FreeAll();
    if (pfnAvisDll_UnloadAll) pfnAvisDll_UnloadAll();
    for (int i = g_headerCount - 1; i >= 0; i--) {
        if (g_headers[i].hMod) { FreeLibrary(g_headers[i].hMod); g_headers[i].hMod = NULL; }
    }
    g_headerCount = 0;
    for (int i = g_codeDllCount - 1; i >= 0; i--) {
        if (g_codeDlls[i]) { FreeLibrary(g_codeDlls[i]); g_codeDlls[i] = NULL; }
    }
    g_codeDllCount = 0;
    g_hMacroExt = NULL; pfnMacro_IsReady = NULL; pfnMacro_HotWirePhpW = NULL;
    pfnMacro_Filter = NULL; pfnMacro_Record4 = NULL;
    if (g_hAvisDllExt) { FreeLibrary(g_hAvisDllExt); g_hAvisDllExt = NULL; }
    pfnAvisDll_InitW = NULL; pfnAvisDll_LoadW = NULL; pfnAvisDll_GetProcW = NULL; pfnAvisDll_UnloadAll = NULL;
}

int QueryConst(const char* name, INT_PTR* outVal) {
    if (!name || !outVal) return 0;
    if (strcmp(name, "NULL") == 0 || strcmp(name, "FALSE") == 0) { *outVal = 0; return 1; }
    if (strcmp(name, "TRUE") == 0) { *outVal = 1; return 1; }
    AvisLoader_EnsureDefaultHeaders();
    for (int i = g_headerCount - 1; i >= 0; i--) {
        if (g_headers[i].getConst && g_headers[i].getConst(name, outVal)) return 1;
    }
    return 0;
}

size_t QueryStructSize(const char* sname) {
    if (!sname) return 0;
    AvisLoader_EnsureDefaultHeaders();
    for (int i = g_headerCount - 1; i >= 0; i--) {
        if (g_headers[i].getStructSize) {
            size_t sz = g_headers[i].getStructSize(sname);
            if (sz > 0) return sz;
            if (strncmp(sname, "tag", 3) != 0) {
                char tagName[MAX_NAME_LEN];
                snprintf(tagName, sizeof(tagName), "tag%s", sname);
                sz = g_headers[i].getStructSize(tagName);
                if (sz > 0) return sz;
            }
        }
    }
    return 0;
}

int QueryFieldInfo(const char* sname, const char* fname, const char** outType, size_t* outOffset, size_t* outSize) {
    if (!sname || !fname) return 0;
    AvisLoader_EnsureDefaultHeaders();
    for (int i = g_headerCount - 1; i >= 0; i--) {
        HeaderModule* hm = &g_headers[i];
        if (hm->getFieldInfo) {
            if (hm->getFieldInfo(sname, fname, outType, outOffset, outSize)) return 1;
            if (strncmp(sname, "tag", 3) != 0) {
                char tagName[MAX_NAME_LEN];
                snprintf(tagName, sizeof(tagName), "tag%s", sname);
                if (hm->getFieldInfo(tagName, fname, outType, outOffset, outSize)) return 1;
            }
        }
    }
    return 0;
}

Var* FindVar(const char* name) {
    if (!name) return NULL;
    for (int i = 0; i < g_varCount; i++) {
        if (strcmp(g_vars[i].name, name) == 0) return &g_vars[i];
    }
    return NULL;
}

Var* GetOrCreateVar(const char* name, VarKind kind) {
    Var* v = FindVar(name);
    if (v) {
        if (v->kind != kind && kind == VAR_STRUCT) {
            free(v->structMem);
            v->structMem = NULL;
            v->structSize = 0;
            v->kind = kind;
        }
        return v;
    }
    if (g_varCount >= MAX_VARS) return &g_vars[MAX_VARS - 1];
    v = &g_vars[g_varCount++];
    memset(v, 0, sizeof(*v));
    strncpy_s(v->name, MAX_NAME_LEN, name, _TRUNCATE);
    v->kind = kind;
    return v;
}

void SetVarInt(const char* name, INT_PTR val) {
    Var* v = GetOrCreateVar(name, VAR_INT);
    if (v) { v->kind = VAR_INT; v->iVal = val; }
}

void SetVarStr(const char* name, const wchar_t* val) {
    Var* v = GetOrCreateVar(name, VAR_STR);
    if (v) {
        v->kind = VAR_STR;
        wcsncpy_s(v->sVal, MAX_STR_LEN, val ? val : L"", _TRUNCATE);
        v->iVal = (INT_PTR)v->sVal;
    }
}

void ClearAllVars(void) {
    for (int i = 0; i < g_varCount; i++) {
        free(g_vars[i].structMem);
        g_vars[i].structMem = NULL;
        g_vars[i].structSize = 0;
    }
    g_varCount = 0;
}

INT_PTR ReadStructField(Var* v, const char* fieldPath, int addrOf) {
    if (!v || v->kind != VAR_STRUCT || !v->structMem || !fieldPath) return 0;
    char path[MAX_NAME_LEN];
    strncpy_s(path, MAX_NAME_LEN, fieldPath, _TRUNCATE);

    BYTE* basePtr = v->structMem;
    const char* curStruct = v->structType;
    char* ctx = NULL;
    char* part = strtok_s(path, ".", &ctx);

    while (part) {
        const char* ftype = NULL;
        size_t offset = 0, fsize = 0;
        if (!QueryFieldInfo(curStruct, part, &ftype, &offset, &fsize)) return 0;
        if ((size_t)(basePtr - v->structMem) + offset + fsize > v->structSize) return 0;

        char* nextPart = strtok_s(NULL, ".", &ctx);
        if (!nextPart) {
            BYTE* ptr = basePtr + offset;
            if (addrOf) return (INT_PTR)ptr;
            if (fsize == 1) return (INT_PTR)(*(uint8_t*)ptr);
            if (fsize == 2) return (INT_PTR)(*(uint16_t*)ptr);
            if (fsize == 4) return (INT_PTR)(*(int32_t*)ptr);
            if (fsize >= 8) return (INT_PTR)(*(INT_PTR*)ptr);
            return 0;
        }
        basePtr += offset;
        curStruct = ftype;
        part = nextPart;
    }
    return 0;
}

void WriteStructField(Var* v, const char* fieldPath, INT_PTR val, int isStr, const wchar_t* strVal) {
    if (!v || !fieldPath) return;
    if (v->kind != VAR_STRUCT || !v->structMem) {
        size_t sz = v->structSize > 0 ? v->structSize : QueryStructSize(v->structType);
        if (sz == 0) return;
        v->kind = VAR_STRUCT;
        v->structSize = sz;
        v->structMem = (BYTE*)calloc(1, sz);
        if (!v->structMem) return;
    }

    char path[MAX_NAME_LEN];
    strncpy_s(path, MAX_NAME_LEN, fieldPath, _TRUNCATE);

    BYTE* basePtr = v->structMem;
    const char* curStruct = v->structType;
    char* ctx = NULL;
    char* part = strtok_s(path, ".", &ctx);

    while (part) {
        const char* ftype = NULL;
        size_t offset = 0, fsize = 0;
        if (!QueryFieldInfo(curStruct, part, &ftype, &offset, &fsize)) return;
        if ((size_t)(basePtr - v->structMem) + offset + fsize > v->structSize) return;

        char* nextPart = strtok_s(NULL, ".", &ctx);
        if (!nextPart) {
            BYTE* ptr = basePtr + offset;
            if (isStr && strVal) {
                if (fsize > sizeof(wchar_t*)) {
                    wcsncpy_s((wchar_t*)ptr, fsize / sizeof(wchar_t), strVal, _TRUNCATE);
                } else if (fsize == sizeof(wchar_t*)) {
                    wcsncpy_s(v->sVal, MAX_STR_LEN, strVal, _TRUNCATE);
                    *(wchar_t**)ptr = v->sVal;
                }
                return;
            }
            if (fsize == 1) { *(uint8_t*)ptr = (uint8_t)val; }
            else if (fsize == 2) { *(uint16_t*)ptr = (uint16_t)val; }
            else if (fsize == 4) { *(uint32_t*)ptr = (uint32_t)val; }
            else if (fsize >= 8) { *(INT_PTR*)ptr = val; }
            return;
        }
        basePtr += offset;
        curStruct = ftype;
        part = nextPart;
    }
}

/* =========================================================================
 * Dynamic void* WNDPROC Thunk Allocator (x64 ABI-compliant executable thunk)
 * Forwards (HWND p1, UINT p2, WPARAM p3, LPARAM p4) -> AvisProc_MasterDispatch(slot, p1, p2, p3, p4)
 * ========================================================================= */
static void* AllocWndProcThunk(int slotIdx) {
#ifdef _M_X64
    /* x64 Windows calling convention:
     * Incoming: RCX=p1 (HWND), RDX=p2 (UINT), R8=p3 (WPARAM), R9=p4 (LPARAM)
     * Outgoing to AvisProc_MasterDispatch(int slotIdx, HWND p1, UINT p2, WPARAM p3, LPARAM p4):
     *   RCX = slotIdx
     *   RDX = p1 (old RCX)
     *   R8  = p2 (old RDX)
     *   R9  = p3 (old R8)
     *   [RSP+0x28] = p4 (old R9)
     */
    BYTE* code = (BYTE*)VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!code) return NULL;

    size_t k = 0;
    /* sub rsp, 0x38 (shadow space 0x20 + 5th arg 0x08 + alignment 0x10) */
    code[k++] = 0x48; code[k++] = 0x83; code[k++] = 0xEC; code[k++] = 0x38;
    /* mov [rsp+0x20], r9  (save p4 into 5th stack arg slot) */
    code[k++] = 0x4C; code[k++] = 0x89; code[k++] = 0x4C; code[k++] = 0x24; code[k++] = 0x20;
    /* mov r9, r8          (p3 -> arg4) */
    code[k++] = 0x4D; code[k++] = 0x89; code[k++] = 0xC1;
    /* mov r8, rdx         (p2 -> arg3) */
    code[k++] = 0x49; code[k++] = 0x89; code[k++] = 0xD0;
    /* mov rdx, rcx        (p1 -> arg2) */
    code[k++] = 0x48; code[k++] = 0x89; code[k++] = 0xCA;
    /* mov ecx, slotIdx    (slotIdx -> arg1) */
    code[k++] = 0xB9;
    memcpy(code + k, &slotIdx, 4); k += 4;
    /* mov rax, AvisProc_MasterDispatch */
    void* fn = (void*)AvisProc_MasterDispatch;
    code[k++] = 0x48; code[k++] = 0xB8;
    memcpy(code + k, &fn, 8); k += 8;
    /* call rax */
    code[k++] = 0xFF; code[k++] = 0xD0;
    /* add rsp, 0x38 */
    code[k++] = 0x48; code[k++] = 0x83; code[k++] = 0xC4; code[k++] = 0x38;
    /* ret */
    code[k++] = 0xC3;

    FlushInstructionCache(GetCurrentProcess(), code, k);
    return (void*)code;
#else
    (void)slotIdx;
    return NULL;
#endif
}

void* AvisProc_CreateTracked(const char* name, int startLine, int endLine, const wchar_t* phpScript) {
    /* Update existing tracked proc if same name */
    for (int i = 0; i < g_procCount; i++) {
        if (g_procs[i].active && name && strcmp(g_procs[i].name, name) == 0) {
            g_procs[i].startLine = startLine;
            g_procs[i].endLine   = endLine;
            if (phpScript && phpScript[0]) {
                wcsncpy_s(g_procs[i].phpScript, MAX_PATH, phpScript, _TRUNCATE);
            }
            return g_procs[i].procPtr;
        }
    }

    if (g_procCount >= MAX_PROCS) return NULL;
    int slot = g_procCount;
    void* thunk = AllocWndProcThunk(slot);
    if (!thunk) return NULL;

    TrackedWndProc* tp = &g_procs[slot];
    memset(tp, 0, sizeof(*tp));
    tp->id        = slot;
    tp->procPtr   = thunk;
    tp->userCtx   = malloc(sizeof(int));
    if (tp->userCtx) *(int*)tp->userCtx = slot;
    tp->startLine = startLine;
    tp->endLine   = endLine;
    tp->active    = 1;

    if (name && name[0]) {
        strncpy_s(tp->name, MAX_NAME_LEN, name, _TRUNCATE);
    } else {
        snprintf(tp->name, MAX_NAME_LEN, "wndproc_%d", slot);
    }

    if (phpScript && phpScript[0]) {
        wcsncpy_s(tp->phpScript, MAX_PATH, phpScript, _TRUNCATE);
    } else if (g_boundPhpScript[0]) {
        wcsncpy_s(tp->phpScript, MAX_PATH, g_boundPhpScript, _TRUNCATE);
    }

    g_procCount++;

    /* Expose void* handle directly as script variable */
    Var* v = GetOrCreateVar(tp->name, VAR_PTR);
    if (v) {
        v->kind = VAR_PTR;
        v->iVal = (INT_PTR)tp->procPtr;
    }
    return tp->procPtr;
}

void AvisProc_FreeAll(void) {
    for (int i = 0; i < g_procCount; i++) {
        if (g_procs[i].procPtr) {
            VirtualFree(g_procs[i].procPtr, 0, MEM_RELEASE);
            g_procs[i].procPtr = NULL;
        }
        if (g_procs[i].userCtx) {
            free(g_procs[i].userCtx);
            g_procs[i].userCtx = NULL;
        }
        g_procs[i].active = 0;
    }
    g_procCount = 0;
    g_trackerCount = 0;
}

LRESULT CALLBACK AvisProc_MasterDispatch(int slotIdx, HWND p1, UINT p2, WPARAM p3, LPARAM p4) {
    if (g_inTeardown || slotIdx < 0 || slotIdx >= g_procCount || !g_procs[slotIdx].active) {
        return DefWindowProcW(p1, p2, p3, p4);
    }

    TrackedWndProc* tp = &g_procs[slotIdx];

    /* 1. Record all 4 params + void* proc handle into Tracker */
    int tIdx = g_trackerCount % MAX_TRACKER;
    g_tracker[tIdx].procPtr         = tp->procPtr;
    g_tracker[tIdx].p1              = p1;
    g_tracker[tIdx].p2              = p2;
    g_tracker[tIdx].p3              = p3;
    g_tracker[tIdx].p4              = p4;
    g_tracker[tIdx].result          = 0;
    g_tracker[tIdx].consumedByMacro = 0;
    g_trackerCount++;

    /* 2. Forward all 4 params to macro system first; if macro handles/runs it, do not duplicate */
    LRESULT macroRes = 0;
    if (AvisLoader_ForwardToMacro4(tp->procPtr, p1, p2, p3, p4, &macroRes)) {
        g_tracker[tIdx].result          = macroRes;
        g_tracker[tIdx].consumedByMacro = 1;
        return macroRes;
    }

    /* 3. Expose tracked event state to .avis and .php */
    SetVarInt("proc",         (INT_PTR)tp->procPtr);
    SetVarInt("p1",           (INT_PTR)p1);
    SetVarInt("p2",           (INT_PTR)p2);
    SetVarInt("p3",           (INT_PTR)p3);
    SetVarInt("p4",           (INT_PTR)p4);
    SetVarInt("hwnd",         (INT_PTR)p1);
    SetVarInt("msg",          (INT_PTR)p2);
    SetVarInt("wParam",       (INT_PTR)p3);
    SetVarInt("lParam",       (INT_PTR)p4);
    SetVarInt("proc_handled", 0);
    SetVarInt("proc_result",  0);

    /* 4. Execute .avis wndproc block if defined in script */
    if (tp->startLine >= 0 && tp->endLine >= tp->startLine) {
        ExecuteBlock(tp->startLine, tp->endLine);
    }

    /* 5. Forward event to bound .php handler if configured and evaluate returned .avis code */
    if (tp->phpScript[0]) {
        char payload[256];
        snprintf(payload, sizeof(payload), "wndproc %s 0x%p %u %llu %lld",
            tp->name, tp->procPtr, p2, (unsigned long long)p3, (long long)p4);
        ExecutePhpAndEvalW(tp->phpScript, payload, NULL, NULL);
    }

    Var* vHandled = FindVar("proc_handled");
    Var* vResult  = FindVar("proc_result");
    LRESULT finalRes = vResult ? (LRESULT)vResult->iVal : 0;
    g_tracker[tIdx].result = finalRes;

    if (vHandled && vHandled->iVal != 0) {
        return finalRes;
    }
    return DefWindowProcW(p1, p2, p3, p4);
}
