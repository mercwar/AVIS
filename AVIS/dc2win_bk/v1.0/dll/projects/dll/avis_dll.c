#define AVIS_DLL_EXPORTS
#include "avis_dll.h"

#define AVIS_DEF_SECTION_KEYWORD  "EXPORTS"
#define AVIS_DEF_COMMENT_CHAR     ';'
#define AVIS_DEF_ORDINAL_PREFIX   '@'
#define AVIS_DEF_LINE_BUFFER_SIZE 512

// Direct Win32 Imports (Resolved automatically via kernel32.lib & windows_hdr.dll)
__declspec(dllimport) AVIS_HANDLE AVIS_CALL LoadLibraryW(const AVIS_WCHAR* lpLibFileName);
__declspec(dllimport) AVIS_HANDLE AVIS_CALL LoadLibraryExW(const AVIS_WCHAR* lpLibFileName, AVIS_HANDLE hFile, AVIS_DWORD dwFlags);
__declspec(dllimport) AVIS_BOOL   AVIS_CALL FreeLibrary(AVIS_HANDLE hLibModule);
__declspec(dllimport) void*       AVIS_CALL GetProcAddress(AVIS_HANDLE hModule, const char* lpProcName);
__declspec(dllimport) AVIS_DWORD  AVIS_CALL GetFullPathNameW(const AVIS_WCHAR* lpFileName, AVIS_DWORD nBufferLength, AVIS_WCHAR* lpBuffer, AVIS_WCHAR** lpFilePart);
__declspec(dllimport) AVIS_HANDLE AVIS_CALL GetProcessHeap(void);
__declspec(dllimport) void*       AVIS_CALL HeapAlloc(AVIS_HANDLE hHeap, AVIS_DWORD dwFlags, size_t dwBytes);
__declspec(dllimport) AVIS_BOOL   AVIS_CALL HeapFree(AVIS_HANDLE hHeap, AVIS_DWORD dwFlags, void* lpMem);

static int        g_DefaultMaxExports = AVIS_DLL_DEFAULT_MAX_EXPORTS;
static AVIS_DWORD g_DefaultLoadFlags  = AVIS_DLL_DEFAULT_SEARCH_FLAGS;
static int        g_DefaultStrictBind = 0;

typedef struct {
    char     name[AVIS_DLL_DEFAULT_NAME_LEN];
    uint16_t ordinal;
    void*    proc;
} AvisExportEntry;

typedef struct {
    AVIS_HANDLE      hModule;
    char             dllPathUtf8[260];
    AVIS_WCHAR       dllPathWide[260];
    AVIS_WCHAR       defPathWide[260];
    AvisExportEntry* entries;
    int              count;
    int              capacity;
} AvisDllInstance;

// --- Zero-CRT Helpers ---

static int IsSpaceA(char c) {
    return (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f');
}

static int IsDigitA(char c) {
    return (c >= '0' && c <= '9');
}

static char ToLowerA(char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
}

static int StrCmpA(const char* a, const char* b) {
    if (!a || !b) return -1;
    size_t i = 0;
    while (a[i] && b[i]) {
        if (a[i] != b[i]) return (int)((unsigned char)a[i] - (unsigned char)b[i]);
        i++;
    }
    return (int)((unsigned char)a[i] - (unsigned char)b[i]);
}

static int StrNicmpA(const char* a, const char* b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        char ca = ToLowerA(a[i]);
        char cb = ToLowerA(b[i]);
        if (ca != cb) return (int)((unsigned char)ca - (unsigned char)cb);
        if (ca == '\0') return 0;
    }
    return 0;
}

static void CopyAnsiSafe(char* dst, const char* src, size_t maxBytes) {
    if (!dst || maxBytes == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    size_t i = 0;
    while (i < maxBytes - 1 && src[i]) { dst[i] = src[i]; i++; }
    dst[i] = '\0';
}

static void CopyWideSafe(AVIS_WCHAR* dst, const AVIS_WCHAR* src, size_t maxChars) {
    if (!dst || maxChars == 0) return;
    if (!src) { dst[0] = 0; return; }
    size_t i = 0;
    while (i < maxChars - 1 && src[i]) { dst[i] = src[i]; i++; }
    dst[i] = 0;
}

static char* TrimWhitespaceA(char* str) {
    if (!str) return NULL;
    while (*str && IsSpaceA(*str)) str++;
    size_t len = 0;
    while (str[len]) len++;
    while (len > 0 && IsSpaceA(str[len - 1])) {
        str[--len] = '\0';
    }
    return str;
}

// --- .DEF Parser & Export Binder (Direct avis_fio.h Calls) ---

static int ParseDefAndBind(AvisDllInstance* inst, const AVIS_WCHAR* wDefPath, int strictBind) {
    uint32_t rawLen = 0;
    char* rawText = AvisFio_ReadAllUtf8W(wDefPath, &rawLen);
    if (!rawText) return 0;

    char line[AVIS_DEF_LINE_BUFFER_SIZE];
    int inExports = 0;
    uint32_t pos = 0;

    while (pos < rawLen) {
        uint32_t li = 0;
        while (pos < rawLen && rawText[pos] != '\n' && li < AVIS_DEF_LINE_BUFFER_SIZE - 1) {
            line[li++] = rawText[pos++];
        }
        if (pos < rawLen && rawText[pos] == '\n') pos++;
        line[li] = '\0';

        for (uint32_t c = 0; line[c]; c++) {
            if (line[c] == AVIS_DEF_COMMENT_CHAR) {
                line[c] = '\0';
                break;
            }
        }

        char* trimmed = TrimWhitespaceA(line);
        if (!trimmed || *trimmed == '\0') continue;

        if (StrNicmpA(trimmed, AVIS_DEF_SECTION_KEYWORD, 7) == 0) {
            char after = trimmed[7];
            if (after == '\0' || IsSpaceA(after)) {
                inExports = 1;
                continue;
            }
        }

        if (!inExports) continue;

        if (StrNicmpA(trimmed, "SECTIONS", 8) == 0 ||
            StrNicmpA(trimmed, "IMPORTS", 7) == 0 ||
            StrNicmpA(trimmed, "VERSION", 7) == 0) {
            inExports = 0;
            continue;
        }

        char* p = trimmed;
        char symName[AVIS_DLL_DEFAULT_NAME_LEN] = { 0 };
        int ni = 0;
        while (*p && !IsSpaceA(*p) && *p != '=' && *p != AVIS_DEF_ORDINAL_PREFIX && ni < AVIS_DLL_DEFAULT_NAME_LEN - 1) {
            symName[ni++] = *p++;
        }
        symName[ni] = '\0';
        if (symName[0] == '\0') continue;

        int isDataSymbol = 0;
        for (char* scan = p; *scan; scan++) {
            if (StrNicmpA(scan, "DATA", 4) == 0 && (scan[4] == '\0' || IsSpaceA(scan[4]))) {
                isDataSymbol = 1;
                break;
            }
        }
        if (isDataSymbol) continue;

        uint16_t ordinal = 0;
        for (char* scan = p; *scan; scan++) {
            if (*scan == AVIS_DEF_ORDINAL_PREFIX && IsDigitA(*(scan + 1))) {
                uint32_t val = 0;
                scan++;
                while (IsDigitA(*scan)) {
                    val = (val * 10) + (uint32_t)(*scan - '0');
                    scan++;
                }
                ordinal = (uint16_t)val;
                break;
            }
        }

        void* fn = GetProcAddress(inst->hModule, symName);
        if (!fn && ordinal > 0) {
            fn = GetProcAddress(inst->hModule, (const char*)(uintptr_t)ordinal);
        }

        if (!fn) {
            if (strictBind) {
                AvisFio_FreeBuffer(rawText);
                return 0;
            }
            continue;
        }

        if (inst->count < inst->capacity) {
            AvisExportEntry* entry = &inst->entries[inst->count++];
            CopyAnsiSafe(entry->name, symName, sizeof(entry->name));
            entry->ordinal = ordinal;
            entry->proc    = fn;
        }
    }

    AvisFio_FreeBuffer(rawText);
    return 1;
}

// --- DLL Entry & Core API ---

AVIS_BOOL AVIS_CALL DllMain(AVIS_HANDLE hinstDLL, AVIS_DWORD fdwReason, void* lpvReserved) {
    (void)hinstDLL; (void)fdwReason; (void)lpvReserved;
    return 1;
}

AVIS_DLL_API void AVIS_CALL AvisDll_SetDefaults(int maxExports, AVIS_DWORD loadFlags, int strictBind) {
    if (maxExports > 0) g_DefaultMaxExports = maxExports;
    if (loadFlags != 0) g_DefaultLoadFlags  = loadFlags;
    g_DefaultStrictBind = strictBind ? 1 : 0;
}

static AVIS_DLL_HANDLE LoadInternalW(const AVIS_WCHAR* wDllPath, const AVIS_WCHAR* wDefPath, int maxExports, AVIS_DWORD loadFlags, int strictBind) {
    if (!wDllPath || !wDllPath[0]) return 0;

    int cap = (maxExports > 0) ? maxExports : g_DefaultMaxExports;
    AVIS_DWORD flags = (loadFlags != 0) ? loadFlags : g_DefaultLoadFlags;

    AVIS_WCHAR fullWide[260] = { 0 };
    if (GetFullPathNameW(wDllPath, 260, fullWide, NULL) == 0) {
        CopyWideSafe(fullWide, wDllPath, 260);
    }

    AVIS_HANDLE hMod = LoadLibraryExW(fullWide, NULL, flags);
    if (!hMod) hMod = LoadLibraryW(fullWide);
    if (!hMod) hMod = LoadLibraryW(wDllPath);
    if (!hMod) return 0;

    AVIS_HANDLE heap = GetProcessHeap();
    AvisDllInstance* inst = (AvisDllInstance*)HeapAlloc(heap, 0x08, sizeof(AvisDllInstance));
    if (!inst) {
        FreeLibrary(hMod);
        return 0;
    }

    inst->hModule  = hMod;
    inst->capacity = cap;
    inst->count    = 0;
    CopyWideSafe(inst->dllPathWide, fullWide, 260);
    AvisRoot_WideToUtf8(fullWide, inst->dllPathUtf8, 260);

    inst->entries = (AvisExportEntry*)HeapAlloc(heap, 0x08, (size_t)cap * sizeof(AvisExportEntry));
    if (!inst->entries) {
        FreeLibrary(hMod);
        HeapFree(heap, 0, inst);
        return 0;
    }

    if (wDefPath && wDefPath[0]) {
        CopyWideSafe(inst->defPathWide, wDefPath, 260);
        if (!ParseDefAndBind(inst, wDefPath, strictBind)) {
            AvisDll_Unload((AVIS_DLL_HANDLE)(uintptr_t)inst);
            return 0;
        }
    }

    uint64_t handleVal = (uint64_t)(uintptr_t)inst;
    _FG_SetEx(FG_NS_MODULE, (uint64_t)(uintptr_t)hMod, &handleVal, sizeof(uint64_t));
    _FG_SetEx(FG_NS_ID64, handleVal, inst, sizeof(AvisDllInstance));

    return handleVal;
}

AVIS_DLL_API AVIS_DLL_HANDLE AVIS_CALL AvisDll_LoadW(const AVIS_WCHAR* wDllPath, const AVIS_WCHAR* wDefPath, int strictBind) {
    return LoadInternalW(wDllPath, wDefPath, g_DefaultMaxExports, g_DefaultLoadFlags, strictBind);
}

AVIS_DLL_API void AVIS_CALL AvisDll_Unload(AVIS_DLL_HANDLE handle) {
    AvisDllInstance* inst = (AvisDllInstance*)(uintptr_t)handle;
    if (!inst) return;

    _FG_DelEx(FG_NS_ID64, handle);
    if (inst->hModule) _FG_DelEx(FG_NS_MODULE, (uint64_t)(uintptr_t)inst->hModule);

    AVIS_HANDLE heap = GetProcessHeap();
    if (inst->entries) HeapFree(heap, 0, inst->entries);
    if (inst->hModule) FreeLibrary(inst->hModule);
    HeapFree(heap, 0, inst);
}

AVIS_DLL_API void* AVIS_CALL AvisDll_GetProcW(AVIS_DLL_HANDLE handle, const AVIS_WCHAR* wFuncName) {
    AvisDllInstance* inst = (AvisDllInstance*)(uintptr_t)handle;
    if (!inst || !wFuncName || !wFuncName[0]) return NULL;

    char funcUtf8[AVIS_DLL_DEFAULT_NAME_LEN] = { 0 };
    AvisRoot_WideToUtf8(wFuncName, funcUtf8, AVIS_DLL_DEFAULT_NAME_LEN);

    for (int i = 0; i < inst->count; i++) {
        if (StrCmpA(inst->entries[i].name, funcUtf8) == 0) {
            return inst->entries[i].proc;
        }
    }
    return inst->hModule ? GetProcAddress(inst->hModule, funcUtf8) : NULL;
}

AVIS_DLL_API void* AVIS_CALL AvisDll_GetOrdinal(AVIS_DLL_HANDLE handle, uint16_t ordinal) {
    AvisDllInstance* inst = (AvisDllInstance*)(uintptr_t)handle;
    if (!inst || ordinal == 0) return NULL;
    for (int i = 0; i < inst->count; i++) {
        if (inst->entries[i].ordinal == ordinal) {
            return inst->entries[i].proc;
        }
    }
    return inst->hModule ? GetProcAddress(inst->hModule, (const char*)(uintptr_t)ordinal) : NULL;
}

AVIS_DLL_API int AVIS_CALL AvisDll_GetCount(AVIS_DLL_HANDLE handle) {
    AvisDllInstance* inst = (AvisDllInstance*)(uintptr_t)handle;
    return inst ? inst->count : 0;
}

AVIS_DLL_API int AVIS_CALL AvisDll_GetNameAtW(AVIS_DLL_HANDLE handle, int index, AVIS_WCHAR* outWideBuf, int maxChars) {
    AvisDllInstance* inst = (AvisDllInstance*)(uintptr_t)handle;
    if (!inst || index < 0 || index >= inst->count || !outWideBuf || maxChars <= 0) return 0;
    return AvisRoot_Utf8ToWide(inst->entries[index].name, outWideBuf, maxChars);
}

AVIS_DLL_API uint16_t AVIS_CALL AvisDll_GetOrdinalAt(AVIS_DLL_HANDLE handle, int index) {
    AvisDllInstance* inst = (AvisDllInstance*)(uintptr_t)handle;
    if (!inst || index < 0 || index >= inst->count) return 0;
    return inst->entries[index].ordinal;
}

AVIS_DLL_API void* AVIS_CALL AvisDll_GetProcAt(AVIS_DLL_HANDLE handle, int index) {
    AvisDllInstance* inst = (AvisDllInstance*)(uintptr_t)handle;
    if (!inst || index < 0 || index >= inst->count) return NULL;
    return inst->entries[index].proc;
}

AVIS_DLL_API int AVIS_CALL AvisDll_GetLoadedPathW(AVIS_DLL_HANDLE handle, AVIS_WCHAR* outWideBuf, int maxChars) {
    AvisDllInstance* inst = (AvisDllInstance*)(uintptr_t)handle;
    if (!inst || !outWideBuf || maxChars <= 0) return 0;
    CopyWideSafe(outWideBuf, inst->dllPathWide, (size_t)maxChars);
    int len = 0;
    while (outWideBuf[len]) len++;
    return len;
}

// --- Direct .avis Script Function Invokers ---

AVIS_DLL_API AVIS_INT_PTR AVIS_CALL AvisDll_Call0W(AVIS_DLL_HANDLE handle, const AVIS_WCHAR* wFuncName) {
    AVIS_FN0 fn = (AVIS_FN0)AvisDll_GetProcW(handle, wFuncName);
    return fn ? fn() : 0;
}

AVIS_DLL_API AVIS_INT_PTR AVIS_CALL AvisDll_Call1W(AVIS_DLL_HANDLE handle, const AVIS_WCHAR* wFuncName, AVIS_INT_PTR a1) {
    AVIS_FN1 fn = (AVIS_FN1)AvisDll_GetProcW(handle, wFuncName);
    return fn ? fn(a1) : 0;
}

AVIS_DLL_API AVIS_INT_PTR AVIS_CALL AvisDll_Call2W(AVIS_DLL_HANDLE handle, const AVIS_WCHAR* wFuncName, AVIS_INT_PTR a1, AVIS_INT_PTR a2) {
    AVIS_FN2 fn = (AVIS_FN2)AvisDll_GetProcW(handle, wFuncName);
    return fn ? fn(a1, a2) : 0;
}

AVIS_DLL_API AVIS_INT_PTR AVIS_CALL AvisDll_Call3W(AVIS_DLL_HANDLE handle, const AVIS_WCHAR* wFuncName, AVIS_INT_PTR a1, AVIS_INT_PTR a2, AVIS_INT_PTR a3) {
    AVIS_FN3 fn = (AVIS_FN3)AvisDll_GetProcW(handle, wFuncName);
    return fn ? fn(a1, a2, a3) : 0;
}

AVIS_DLL_API AVIS_INT_PTR AVIS_CALL AvisDll_Call4W(AVIS_DLL_HANDLE handle, const AVIS_WCHAR* wFuncName, AVIS_INT_PTR a1, AVIS_INT_PTR a2, AVIS_INT_PTR a3, AVIS_INT_PTR a4) {
    AVIS_FN4 fn = (AVIS_FN4)AvisDll_GetProcW(handle, wFuncName);
    return fn ? fn(a1, a2, a3, a4) : 0;
}

// --- Backward-Compatible DC2DLL C Exports ---

AVIS_DLL_API void AVIS_CALL DC2_SetDefaults(int maxExports, AVIS_DWORD loadFlags, int strictBind) {
    AvisDll_SetDefaults(maxExports, loadFlags, strictBind);
}

AVIS_DLL_API DC2DLL_HANDLE AVIS_CALL DC2_LoadEx(const DC2DllConfig* cfg) {
    if (!cfg || !cfg->dllPath || !cfg->dllPath[0]) return 0;

    AVIS_WCHAR wDll[260] = { 0 };
    AVIS_WCHAR wDef[260] = { 0 };
    AvisRoot_Utf8ToWide(cfg->dllPath, wDll, 260);
    if (cfg->defPath && cfg->defPath[0]) {
        AvisRoot_Utf8ToWide(cfg->defPath, wDef, 260);
    }

    return LoadInternalW(wDll, wDef[0] ? wDef : NULL, cfg->maxExports, cfg->loadFlags, cfg->strictBind);
}

AVIS_DLL_API DC2DLL_HANDLE AVIS_CALL DC2_Load(const char* dllPath, const char* defPath, int strictBind) {
    DC2DllConfig cfg;
    cfg.dllPath    = dllPath;
    cfg.defPath    = defPath;
    cfg.maxExports = g_DefaultMaxExports;
    cfg.loadFlags  = g_DefaultLoadFlags;
    cfg.strictBind = strictBind;
    return DC2_LoadEx(&cfg);
}

AVIS_DLL_API void AVIS_CALL DC2_Unload(DC2DLL_HANDLE handle) {
    AvisDll_Unload(handle);
}

AVIS_DLL_API void* AVIS_CALL DC2_GetProc(DC2DLL_HANDLE handle, const char* funcName) {
    AvisDllInstance* inst = (AvisDllInstance*)(uintptr_t)handle;
    if (!inst || !funcName || !*funcName) return NULL;
    for (int i = 0; i < inst->count; i++) {
        if (StrCmpA(inst->entries[i].name, funcName) == 0) {
            return inst->entries[i].proc;
        }
    }
    return inst->hModule ? GetProcAddress(inst->hModule, funcName) : NULL;
}

AVIS_DLL_API void* AVIS_CALL DC2_GetOrdinal(DC2DLL_HANDLE handle, uint16_t ordinal) {
    return AvisDll_GetOrdinal(handle, ordinal);
}

AVIS_DLL_API int AVIS_CALL DC2_GetCount(DC2DLL_HANDLE handle) {
    return AvisDll_GetCount(handle);
}

AVIS_DLL_API const char* AVIS_CALL DC2_GetNameAt(DC2DLL_HANDLE handle, int index) {
    AvisDllInstance* inst = (AvisDllInstance*)(uintptr_t)handle;
    if (!inst || index < 0 || index >= inst->count) return "";
    return inst->entries[index].name;
}

AVIS_DLL_API uint16_t AVIS_CALL DC2_GetOrdinalAt(DC2DLL_HANDLE handle, int index) {
    return AvisDll_GetOrdinalAt(handle, index);
}

AVIS_DLL_API void* AVIS_CALL DC2_GetProcAt(DC2DLL_HANDLE handle, int index) {
    return AvisDll_GetProcAt(handle, index);
}

AVIS_DLL_API const char* AVIS_CALL DC2_GetLoadedPath(DC2DLL_HANDLE handle) {
    AvisDllInstance* inst = (AvisDllInstance*)(uintptr_t)handle;
    return inst ? inst->dllPathUtf8 : "";
}
