#include "avis.h"

static HeaderModule g_headers[MAX_MODULES];
static int g_headerCount = 0;

static HMODULE g_dlls[MAX_MODULES];
static int g_dllCount = 0;

static Var g_vars[MAX_VARS];
static int g_varCount = 0;

void Trim(char* s) {
    char* p = s;
    while (*p && isspace((unsigned char)*p)) p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    size_t l = strlen(s);
    while (l > 0 && isspace((unsigned char)s[l - 1])) s[--l] = 0;
}

void ToWide(const char* src, wchar_t* dst, size_t maxChars) {
    MultiByteToWideChar(CP_UTF8, 0, src, -1, dst, (int)maxChars);
}

static HMODULE LoadModuleSmart(const wchar_t* name) {
    HMODULE h = LoadLibraryW(name);
    if (h) return h;
    wchar_t full[MAX_PATH];
    swprintf_s(full, MAX_PATH, L"%s\\%s", g_exeDir, name);
    return LoadLibraryW(full);
}

int LoadHeaderDll(const wchar_t* dllName) {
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

void LoadCodeDll(const wchar_t* dllName) {
    if (g_dllCount >= MAX_MODULES) return;
    HMODULE h = LoadModuleSmart(dllName);
    if (h) g_dlls[g_dllCount++] = h;
}

int QueryConst(const char* name, INT_PTR* outVal) {
    for (int i = g_headerCount - 1; i >= 0; i--) {
        if (g_headers[i].getConst && g_headers[i].getConst(name, outVal)) return 1;
    }
    return 0;
}

size_t QueryStructSize(const char* sname) {
    for (int i = g_headerCount - 1; i >= 0; i--) {
        if (g_headers[i].getStructSize) {
            size_t sz = g_headers[i].getStructSize(sname);
            if (sz > 0) return sz;
        }
    }
    return 0;
}

int QueryFieldInfo(const char* sname, const char* fname, const char** outType, size_t* outOffset, size_t* outSize) {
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

FARPROC ResolveExport(const char* funcName) {
    for (int i = g_dllCount - 1; i >= 0; i--) {
        FARPROC p = GetProcAddress(g_dlls[i], funcName);
        if (p) return p;
    }
    return NULL;
}

Var* FindVar(const char* name) {
    for (int i = 0; i < g_varCount; i++) {
        if (strcmp(g_vars[i].name, name) == 0) return &g_vars[i];
    }
    return NULL;
}

Var* GetOrCreateVar(const char* name, VarKind kind) {
    Var* v = FindVar(name);
    if (v) return v;
    if (g_varCount >= MAX_VARS) return NULL;
    v = &g_vars[g_varCount++];
    memset(v, 0, sizeof(Var));
    strncpy_s(v->name, sizeof(v->name), name, _TRUNCATE);
    v->kind = kind;
    return v;
}

INT_PTR ReadStructField(Var* v, const char* fieldPath, int addrOf) {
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

void WriteStructField(Var* v, const char* fieldPath, INT_PTR val, int isStr, const wchar_t* strVal) {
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
