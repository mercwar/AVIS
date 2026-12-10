#include "avis.h"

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

static Var                            g_vars[MAX_VARS];
static int                            g_varCount              = 0;
static HMODULE                        g_hAvisDllExt           = NULL;
static PFN_AvisDll_InitW              pfnAvisDll_InitW        = NULL;
static PFN_AvisDll_LoadW              pfnAvisDll_LoadW        = NULL;
static PFN_AvisDll_GetProcW           pfnAvisDll_GetProcW     = NULL;
static PFN_AvisDll_UnloadAll          pfnAvisDll_UnloadAll    = NULL;

static HMODULE                        g_hMacroExt             = NULL;
static PFN_AvisMacro_IsReady          pfnMacro_IsReady        = NULL;
static PFN_AvisMacro_SetMode          pfnMacro_SetMode        = NULL;
static PFN_AvisMacro_GetMode          pfnMacro_GetMode        = NULL;
static PFN_AvisMacro_SetHotWirePhpW   pfnMacro_SetHotWirePhpW = NULL;
static PFN_AvisMacro_FilterWndProc    pfnMacro_FilterWndProc  = NULL;
static PFN_AvisMacro_RunCustomByNameW pfnMacro_RunByNameW     = NULL;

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
            g_hMacroExt             = h;
            pfnMacro_IsReady        = (PFN_AvisMacro_IsReady)GetProcAddress(h, "AvisMacro_IsReady");
            pfnMacro_SetMode        = (PFN_AvisMacro_SetMode)GetProcAddress(h, "AvisMacro_SetMode");
            pfnMacro_GetMode        = (PFN_AvisMacro_GetMode)GetProcAddress(h, "AvisMacro_GetMode");
            pfnMacro_SetHotWirePhpW = (PFN_AvisMacro_SetHotWirePhpW)GetProcAddress(h, "AvisMacro_SetHotWirePhpW");
            pfnMacro_FilterWndProc  = (PFN_AvisMacro_FilterWndProc)GetProcAddress(h, "AvisMacro_FilterWndProc");
            pfnMacro_RunByNameW     = (PFN_AvisMacro_RunCustomByNameW)GetProcAddress(h, "AvisMacro_RunCustomByNameW");
        }
    }

    if (pfnMacro_SetMode && pfnMacro_GetMode) {
        if (pfnMacro_GetMode() == AVIS_MACRO_MODE_OFF) {
            pfnMacro_SetMode(AVIS_MACRO_MODE_SAVE);
        }
    }

    if (pfnMacro_SetHotWirePhpW && g_boundPhpScript[0]) {
        wchar_t fullPhp[MAX_PATH] = { 0 };
        AvisLoader_ResolvePathW(g_boundPhpScript, fullPhp, MAX_PATH);
        pfnMacro_SetHotWirePhpW(1, fullPhp);
    }
}

int AvisLoader_ForwardToMacro4(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT* outRes) {
    if (!g_hMacroExt) {
        AvisLoader_BindMacroHotWire();
    }
    if (!pfnMacro_FilterWndProc) return 0;
    if (pfnMacro_IsReady && !pfnMacro_IsReady()) return 0;

    /* Prevent duplicate WndProc capture/execution while macro is actively running */
    if (pfnMacro_GetMode && pfnMacro_GetMode() == AVIS_MACRO_MODE_IGNORE) {
        return 0;
    }

    intptr_t mRes = 0;
    if (pfnMacro_FilterWndProc((void*)hwnd, (uint32_t)uMsg, (uintptr_t)wParam, (intptr_t)lParam, &mRes)) {
        if (outRes) *outRes = (LRESULT)mRes;
        return 1;
    }
    return 0;
}

void AvisLoader_RunMacroList(void) {
    if (!g_macroList[0]) return;
    if (!g_hMacroExt) AvisLoader_BindMacroHotWire();
    if (!pfnMacro_RunByNameW) return;

    char utf8List[MAX_STR_LEN] = { 0 };
    WideCharToMultiByte(CP_UTF8, 0, g_macroList, -1, utf8List, MAX_STR_LEN, NULL, NULL);
    Trim(utf8List);

    size_t len = strlen(utf8List);
    if (len >= 2 && utf8List[0] == '{' && utf8List[len - 1] == '}') {
        utf8List[len - 1] = '\0';
        memmove(utf8List, utf8List + 1, len - 1);
    }

    char* ctx = NULL;
    char* tok = strtok_s(utf8List, ",", &ctx);
    while (tok) {
        StripQuotes(tok);
        if (tok[0]) {
            wchar_t wName[64] = { 0 };
            ToWide(tok, wName, 64);
            pfnMacro_RunByNameW(wName);
        }
        tok = strtok_s(NULL, ",", &ctx);
    }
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
    g_hMacroExt = NULL; pfnMacro_IsReady = NULL; pfnMacro_SetMode = NULL;
    pfnMacro_GetMode = NULL; pfnMacro_SetHotWirePhpW = NULL;
    pfnMacro_FilterWndProc = NULL; pfnMacro_RunByNameW = NULL;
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
 * Windows 11 x64 Executable void* WNDPROC Thunk Allocator
 * ========================================================================= */
static void* AllocWndProcThunk(int slotIdx) {
    BYTE* code = (BYTE*)VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!code) return NULL;

    size_t k = 0;
    /* sub rsp, 0x38 */
    code[k++] = 0x48; code[k++] = 0x83; code[k++] = 0xEC; code[k++] = 0x38;
    /* mov [rsp+0x20], r9  (lParam -> 5th arg) */
    code[k++] = 0x4C; code[k++] = 0x89; code[k++] = 0x4C; code[k++] = 0x24; code[k++] = 0x20;
    /* mov r9, r8          (wParam -> 4th arg) */
    code[k++] = 0x4D; code[k++] = 0x89; code[k++] = 0xC1;
    /* mov r8, rdx         (uMsg -> 3rd arg) */
    code[k++] = 0x49; code[k++] = 0x89; code[k++] = 0xD0;
    /* mov rdx, rcx        (hwnd -> 2nd arg) */
    code[k++] = 0x48; code[k++] = 0x89; code[k++] = 0xCA;
    /* mov ecx, slotIdx    (slotIdx -> 1st arg) */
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
}

void* AvisProc_CreateTracked(const char* name, int startLine, int endLine, const wchar_t* phpScript) {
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
    tp->id             = slot;
    tp->procPtr        = thunk;
    tp->trackerSlotMem = malloc(sizeof(TrackedWndProc));
    tp->startLine      = startLine;
    tp->endLine        = endLine;
    tp->active         = 1;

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

    if (tp->trackerSlotMem) {
        memcpy(tp->trackerSlotMem, tp, sizeof(TrackedWndProc));
    }

    g_procCount++;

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
        if (g_procs[i].trackerSlotMem) {
            free(g_procs[i].trackerSlotMem);
            g_procs[i].trackerSlotMem = NULL;
        }
        g_procs[i].active = 0;
    }
    g_procCount = 0;
    g_trackerCount = 0;
}

LRESULT CALLBACK AvisProc_MasterDispatch(int slotIdx, HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    if (g_inTeardown || slotIdx < 0 || slotIdx >= g_procCount || !g_procs[slotIdx].active) {
        return DefWindowProcW(hwnd, uMsg, wParam, lParam);
    }

    TrackedWndProc* tp = &g_procs[slotIdx];

    /* 1. Record all 4 Windows parameters + void* procPtr into TrackedEvent */
    int tIdx = g_trackerCount % MAX_TRACKER;
    g_tracker[tIdx].procPtr = tp->procPtr;
    g_tracker[tIdx].hwnd    = hwnd;
    g_tracker[tIdx].uMsg    = uMsg;
    g_tracker[tIdx].wParam  = wParam;
    g_tracker[tIdx].lParam  = lParam;
    g_tracker[tIdx].result  = 0;
    g_trackerCount++;

    /* 2. Forward all 4 Windows parameters to AvisMacro_FilterWndProc first */
    LRESULT macroRes = 0;
    if (AvisLoader_ForwardToMacro4(hwnd, uMsg, wParam, lParam, &macroRes)) {
        g_tracker[tIdx].result = macroRes;
        return macroRes;
    }

    /* 3. Expose tracked event state to .avis and .php using Windows parameter names */
    SetVarInt("proc",         (INT_PTR)tp->procPtr);
    SetVarInt("hwnd",         (INT_PTR)hwnd);
    SetVarInt("uMsg",         (INT_PTR)uMsg);
    SetVarInt("wParam",       (INT_PTR)wParam);
    SetVarInt("lParam",       (INT_PTR)lParam);
    SetVarInt("proc_handled", 0);
    SetVarInt("proc_result",  0);

    /* 4. Execute .avis wndproc block if defined in script */
    if (tp->startLine >= 0 && tp->endLine >= tp->startLine) {
        ExecuteBlock(tp->startLine, tp->endLine);
    }

    /* 5. Forward event to bound .php handler and evaluate returned .avis code */
    if (tp->phpScript[0]) {
        char payload[256];
        snprintf(payload, sizeof(payload), "wndproc %s 0x%p %u %llu %lld",
            tp->name, tp->procPtr,
            uMsg, (unsigned long long)wParam, (long long)lParam);
        ExecutePhpAndEvalW(tp->phpScript, payload, NULL, NULL);
    }

    Var* vHandled = FindVar("proc_handled");
    Var* vResult  = FindVar("proc_result");
    LRESULT finalRes = vResult ? (LRESULT)vResult->iVal : 0;
    g_tracker[tIdx].result = finalRes;

    if (vHandled && vHandled->iVal != 0) {
        return finalRes;
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}
