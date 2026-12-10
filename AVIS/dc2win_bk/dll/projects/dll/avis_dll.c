#define AVIS_DLL_EXPORTS
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "avis_dll.h"

#define MAX_LOADED_SLOTS 64

typedef struct {
    char     name[AVIS_DLL_DEFAULT_NAME_LEN];
    uint16_t ordinal;
    void*    proc;
} BoundExportEntry;

typedef struct {
    int               inUse;
    uint64_t          handleId;
    HMODULE           hMod;
    wchar_t           loadedPath[MAX_PATH];
    BoundExportEntry* exports;
    int               exportCount;
    int               exportCapacity;
} LoadedDllRecord;

typedef AVIS_INT_PTR (AVIS_CALL *PFN_Call0)(void);
typedef AVIS_INT_PTR (AVIS_CALL *PFN_Call1)(AVIS_INT_PTR);
typedef AVIS_INT_PTR (AVIS_CALL *PFN_Call2)(AVIS_INT_PTR, AVIS_INT_PTR);
typedef AVIS_INT_PTR (AVIS_CALL *PFN_Call3)(AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR);
typedef AVIS_INT_PTR (AVIS_CALL *PFN_Call4)(AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR);

static HMODULE          g_hSelfDll      = NULL;
static wchar_t          g_extDir[MAX_PATH] = {0};
static int              g_maxExports    = AVIS_DLL_DEFAULT_MAX_EXPORTS;
static AVIS_DWORD       g_loadFlags     = AVIS_DLL_DEFAULT_SEARCH_FLAGS;
static int              g_strictBind    = 0;
static uint64_t         g_nextHandleId  = 0x1000ULL;
static LoadedDllRecord  g_slots[MAX_LOADED_SLOTS];

static void ResolveExtDirectory(void) {
    if (g_extDir[0] != 0) return;
    if (g_hSelfDll && GetModuleFileNameW(g_hSelfDll, g_extDir, MAX_PATH)) {
        wchar_t* slash = wcsrchr(g_extDir, L'\\');
        if (slash) *slash = 0;
    }
}

static HMODULE LoadSiblingDep(const wchar_t* dllName) {
    HMODULE h = GetModuleHandleW(dllName);
    if (h) return h;

    ResolveExtDirectory();
    if (g_extDir[0] != 0) {
        wchar_t full[MAX_PATH] = {0};
        swprintf_s(full, MAX_PATH, L"%s\\%s", g_extDir, dllName);
        h = LoadLibraryExW(full, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (h) return h;
    }

    return LoadLibraryW(dllName);
}

static LoadedDllRecord* FindSlotByHandle(AVIS_DLL_HANDLE handle) {
    if (!handle) return NULL;
    for (int i = 0; i < MAX_LOADED_SLOTS; i++) {
        if (g_slots[i].inUse && g_slots[i].handleId == handle) {
            return &g_slots[i];
        }
    }
    return NULL;
}

static LoadedDllRecord* AllocSlot(void) {
    for (int i = 0; i < MAX_LOADED_SLOTS; i++) {
        if (!g_slots[i].inUse) {
            ZeroMemory(&g_slots[i], sizeof(LoadedDllRecord));
            g_slots[i].inUse    = 1;
            g_slots[i].handleId = g_nextHandleId++;
            return &g_slots[i];
        }
    }
    return NULL;
}

static void TrimAscii(char* s) {
    char* p = s;
    while (*p && isspace((unsigned char)*p)) p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) s[--len] = 0;
}

static void AddExportEntry(LoadedDllRecord* rec, const char* name, uint16_t ordinal, void* proc) {
    if (!rec || !proc || rec->exportCount >= rec->exportCapacity) return;
    BoundExportEntry* e = &rec->exports[rec->exportCount++];
    strncpy_s(e->name, AVIS_DLL_DEFAULT_NAME_LEN, name ? name : "", _TRUNCATE);
    e->ordinal = ordinal;
    e->proc    = proc;
}

/* Parses .def EXPORTS section and binds each symbol via GetProcAddress */
static int BindFromDefFile(LoadedDllRecord* rec, const wchar_t* wDefPath) {
    FILE* fp = NULL;
    if (_wfopen_s(&fp, wDefPath, L"r") != 0 || !fp) return 0;

    char line[512];
    int inExports = 0;

    while (fgets(line, sizeof(line), fp)) {
        char* comment = strchr(line, ';');
        if (comment) *comment = 0;
        TrimAscii(line);
        if (*line == 0) continue;

        if (_stricmp(line, "EXPORTS") == 0) {
            inExports = 1;
            continue;
        }
        if (_strnicmp(line, "LIBRARY", 7) == 0 ||
            _strnicmp(line, "SECTIONS", 8) == 0 ||
            _strnicmp(line, "VERSION", 7) == 0) {
            inExports = 0;
            continue;
        }
        if (!inExports) continue;

        /* Format: ExportName [= InternalName] [@Ordinal] [NONAME] [DATA] */
        char exportName[AVIS_DLL_DEFAULT_NAME_LEN] = {0};
        uint16_t ordinal = 0;

        char* atSign = strchr(line, '@');
        if (atSign) {
            ordinal = (uint16_t)atoi(atSign + 1);
            *atSign = 0;
            TrimAscii(line);
        }

        char* eqSign = strchr(line, '=');
        if (eqSign) {
            *eqSign = 0;
            TrimAscii(line);
        }

        char* space = strpbrk(line, " \t");
        if (space) *space = 0;
        strncpy_s(exportName, sizeof(exportName), line, _TRUNCATE);
        TrimAscii(exportName);

        if (exportName[0] == 0) continue;

        void* proc = (void*)GetProcAddress(rec->hMod, exportName);
        if (!proc && ordinal > 0) {
            proc = (void*)GetProcAddress(rec->hMod, MAKEINTRESOURCEA(ordinal));
        }

        if (proc) {
            AddExportEntry(rec, exportName, ordinal, proc);
        } else if (g_strictBind) {
            fclose(fp);
            return 0;
        }
    }

    fclose(fp);
    return 1;
}

/* Enumerates PE Export Directory directly when no .def file is supplied */
static void BindFromPeExports(LoadedDllRecord* rec) {
    BYTE* base = (BYTE*)rec->hMod;
    if (!base) return;

    IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)base;
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return;

    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return;

    IMAGE_DATA_DIRECTORY expData = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    if (expData.VirtualAddress == 0 || expData.Size == 0) return;

    IMAGE_EXPORT_DIRECTORY* expDir = (IMAGE_EXPORT_DIRECTORY*)(base + expData.VirtualAddress);
    DWORD* nameRVAs    = (DWORD*)(base + expDir->AddressOfNames);
    WORD*  nameOrds    = (WORD*)(base + expDir->AddressOfNameOrdinals);
    DWORD* funcRVAs    = (DWORD*)(base + expDir->AddressOfFunctions);

    for (DWORD i = 0; i < expDir->NumberOfNames && rec->exportCount < rec->exportCapacity; i++) {
        const char* funcName = (const char*)(base + nameRVAs[i]);
        WORD ordIndex        = nameOrds[i];
        DWORD funcRVA        = funcRVAs[ordIndex];
        if (funcRVA == 0) continue;

        /* Skip forwarded exports inside the export directory range */
        if (funcRVA >= expData.VirtualAddress && funcRVA < (expData.VirtualAddress + expData.Size)) {
            void* fwdProc = (void*)GetProcAddress(rec->hMod, funcName);
            if (fwdProc) {
                AddExportEntry(rec, funcName, (uint16_t)(expDir->Base + ordIndex), fwdProc);
            }
            continue;
        }

        void* proc = (void*)(base + funcRVA);
        AddExportEntry(rec, funcName, (uint16_t)(expDir->Base + ordIndex), proc);
    }
}

/* ============================================================================
 * Dependency Check & Configuration
 * ============================================================================ */

AVIS_DLL_API int AVIS_CALL AvisDll_IsReady(void) {
    ResolveExtDirectory();
    return 1;
}


AVIS_DLL_API void AVIS_CALL AvisDll_SetDefaults(int maxExports, AVIS_DWORD loadFlags, int strictBind) {
    if (maxExports > 0) g_maxExports = maxExports;
    if (loadFlags != 0) g_loadFlags  = loadFlags;
    g_strictBind = strictBind ? 1 : 0;
}

/* ============================================================================
 * AVIS Wide-String Load, Unload & Symbol Lookup API
 * ============================================================================ */

AVIS_DLL_API AVIS_DLL_HANDLE AVIS_CALL AvisDll_LoadW(const AVIS_WCHAR* wDllPath, const AVIS_WCHAR* wDefPath, int strictBind) {
    if (!wDllPath || !*wDllPath) return 0;

    ResolveExtDirectory();

    wchar_t resolvedPath[MAX_PATH] = {0};
    wcsncpy_s(resolvedPath, MAX_PATH, wDllPath, _TRUNCATE);

    /* If relative filename, check ext\ folder first */
    if (wcschr(wDllPath, L'\\') == NULL && wcschr(wDllPath, L'/') == NULL && g_extDir[0] != 0) {
        wchar_t candidate[MAX_PATH] = {0};
        swprintf_s(candidate, MAX_PATH, L"%s\\%s", g_extDir, wDllPath);
        DWORD attr = GetFileAttributesW(candidate);
        if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
            wcsncpy_s(resolvedPath, MAX_PATH, candidate, _TRUNCATE);
        }
    }

    HMODULE hMod = LoadLibraryExW(resolvedPath, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!hMod) {
        hMod = LoadLibraryW(resolvedPath);
    }
    if (!hMod) return 0;

    LoadedDllRecord* rec = AllocSlot();
    if (!rec) {
        FreeLibrary(hMod);
        return 0;
    }

    rec->hMod           = hMod;
    rec->exportCapacity = (g_maxExports > 0) ? g_maxExports : AVIS_DLL_DEFAULT_MAX_EXPORTS;
    rec->exports        = (BoundExportEntry*)calloc((size_t)rec->exportCapacity, sizeof(BoundExportEntry));
    if (!rec->exports) {
        rec->inUse = 0;
        FreeLibrary(hMod);
        return 0;
    }

    GetModuleFileNameW(hMod, rec->loadedPath, MAX_PATH);

    int prevStrict = g_strictBind;
    if (strictBind) g_strictBind = 1;

    if (wDefPath && *wDefPath) {
        if (!BindFromDefFile(rec, wDefPath)) {
            g_strictBind = prevStrict;
            AvisDll_Unload(rec->handleId);
            return 0;
        }
    } else {
        BindFromPeExports(rec);
    }

    g_strictBind = prevStrict;
    return rec->handleId;
}

AVIS_DLL_API void AVIS_CALL AvisDll_Unload(AVIS_DLL_HANDLE handle) {
    LoadedDllRecord* rec = FindSlotByHandle(handle);
    if (!rec) return;

    if (rec->exports) {
        free(rec->exports);
        rec->exports = NULL;
    }
    if (rec->hMod) {
        FreeLibrary(rec->hMod);
        rec->hMod = NULL;
    }
    rec->exportCount = 0;
    rec->inUse       = 0;
}

AVIS_DLL_API void* AVIS_CALL AvisDll_GetProcW(AVIS_DLL_HANDLE handle, const AVIS_WCHAR* wFuncName) {
    LoadedDllRecord* rec = FindSlotByHandle(handle);
    if (!rec || !wFuncName || !*wFuncName) return NULL;

    char funcA[AVIS_DLL_DEFAULT_NAME_LEN] = {0};
    WideCharToMultiByte(CP_UTF8, 0, wFuncName, -1, funcA, sizeof(funcA), NULL, NULL);

    for (int i = 0; i < rec->exportCount; i++) {
        if (strcmp(rec->exports[i].name, funcA) == 0) {
            return rec->exports[i].proc;
        }
    }

    /* Fallback to live GetProcAddress if not in cached table */
    void* live = (void*)GetProcAddress(rec->hMod, funcA);
    if (live && rec->exportCount < rec->exportCapacity) {
        AddExportEntry(rec, funcA, 0, live);
    }
    return live;
}

AVIS_DLL_API void* AVIS_CALL AvisDll_GetOrdinal(AVIS_DLL_HANDLE handle, uint16_t ordinal) {
    LoadedDllRecord* rec = FindSlotByHandle(handle);
    if (!rec || ordinal == 0) return NULL;

    for (int i = 0; i < rec->exportCount; i++) {
        if (rec->exports[i].ordinal == ordinal) {
            return rec->exports[i].proc;
        }
    }
    return (void*)GetProcAddress(rec->hMod, MAKEINTRESOURCEA(ordinal));
}

AVIS_DLL_API int AVIS_CALL AvisDll_GetCount(AVIS_DLL_HANDLE handle) {
    LoadedDllRecord* rec = FindSlotByHandle(handle);
    return rec ? rec->exportCount : 0;
}

AVIS_DLL_API int AVIS_CALL AvisDll_GetNameAtW(AVIS_DLL_HANDLE handle, int index, AVIS_WCHAR* outWideBuf, int maxChars) {
    if (!outWideBuf || maxChars <= 0) return 0;
    outWideBuf[0] = 0;

    LoadedDllRecord* rec = FindSlotByHandle(handle);
    if (!rec || index < 0 || index >= rec->exportCount) return 0;

    return MultiByteToWideChar(CP_UTF8, 0, rec->exports[index].name, -1, outWideBuf, maxChars);
}

AVIS_DLL_API uint16_t AVIS_CALL AvisDll_GetOrdinalAt(AVIS_DLL_HANDLE handle, int index) {
    LoadedDllRecord* rec = FindSlotByHandle(handle);
    if (!rec || index < 0 || index >= rec->exportCount) return 0;
    return rec->exports[index].ordinal;
}

AVIS_DLL_API void* AVIS_CALL AvisDll_GetProcAt(AVIS_DLL_HANDLE handle, int index) {
    LoadedDllRecord* rec = FindSlotByHandle(handle);
    if (!rec || index < 0 || index >= rec->exportCount) return NULL;
    return rec->exports[index].proc;
}

AVIS_DLL_API int AVIS_CALL AvisDll_GetLoadedPathW(AVIS_DLL_HANDLE handle, AVIS_WCHAR* outWideBuf, int maxChars) {
    if (!outWideBuf || maxChars <= 0) return 0;
    outWideBuf[0] = 0;

    LoadedDllRecord* rec = FindSlotByHandle(handle);
    if (!rec) return 0;

    wcsncpy_s(outWideBuf, (size_t)maxChars, rec->loadedPath, _TRUNCATE);
    return (int)wcslen(outWideBuf);
}

/* ============================================================================
 * Direct .avis Script Callers
 * ============================================================================ */

AVIS_DLL_API AVIS_INT_PTR AVIS_CALL AvisDll_Call0W(AVIS_DLL_HANDLE handle, const AVIS_WCHAR* wFuncName) {
    PFN_Call0 fn = (PFN_Call0)AvisDll_GetProcW(handle, wFuncName);
    return fn ? fn() : 0;
}

AVIS_DLL_API AVIS_INT_PTR AVIS_CALL AvisDll_Call1W(AVIS_DLL_HANDLE handle, const AVIS_WCHAR* wFuncName, AVIS_INT_PTR a1) {
    PFN_Call1 fn = (PFN_Call1)AvisDll_GetProcW(handle, wFuncName);
    return fn ? fn(a1) : 0;
}

AVIS_DLL_API AVIS_INT_PTR AVIS_CALL AvisDll_Call2W(AVIS_DLL_HANDLE handle, const AVIS_WCHAR* wFuncName, AVIS_INT_PTR a1, AVIS_INT_PTR a2) {
    PFN_Call2 fn = (PFN_Call2)AvisDll_GetProcW(handle, wFuncName);
    return fn ? fn(a1, a2) : 0;
}

AVIS_DLL_API AVIS_INT_PTR AVIS_CALL AvisDll_Call3W(AVIS_DLL_HANDLE handle, const AVIS_WCHAR* wFuncName, AVIS_INT_PTR a1, AVIS_INT_PTR a2, AVIS_INT_PTR a3) {
    PFN_Call3 fn = (PFN_Call3)AvisDll_GetProcW(handle, wFuncName);
    return fn ? fn(a1, a2, a3) : 0;
}

AVIS_DLL_API AVIS_INT_PTR AVIS_CALL AvisDll_Call4W(AVIS_DLL_HANDLE handle, const AVIS_WCHAR* wFuncName, AVIS_INT_PTR a1, AVIS_INT_PTR a2, AVIS_INT_PTR a3, AVIS_INT_PTR a4) {
    PFN_Call4 fn = (PFN_Call4)AvisDll_GetProcW(handle, wFuncName);
    return fn ? fn(a1, a2, a3, a4) : 0;
}

/* ============================================================================
 * Backward-Compatible DC2DLL C Exports
 * ============================================================================ */

AVIS_DLL_API void AVIS_CALL DC2_SetDefaults(int maxExports, AVIS_DWORD loadFlags, int strictBind) {
    AvisDll_SetDefaults(maxExports, loadFlags, strictBind);
}

AVIS_DLL_API DC2DLL_HANDLE AVIS_CALL DC2_LoadEx(const DC2DllConfig* cfg) {
    if (!cfg || !cfg->dllPath) return 0;

    int prevMax = g_maxExports;
    AVIS_DWORD prevFlags = g_loadFlags;
    if (cfg->maxExports > 0) g_maxExports = cfg->maxExports;
    if (cfg->loadFlags != 0) g_loadFlags  = cfg->loadFlags;

    wchar_t wDll[MAX_PATH] = {0};
    wchar_t wDef[MAX_PATH] = {0};
    MultiByteToWideChar(CP_UTF8, 0, cfg->dllPath, -1, wDll, MAX_PATH);
    if (cfg->defPath && cfg->defPath[0]) {
        MultiByteToWideChar(CP_UTF8, 0, cfg->defPath, -1, wDef, MAX_PATH);
    }

    DC2DLL_HANDLE h = AvisDll_LoadW(wDll, (cfg->defPath && cfg->defPath[0]) ? wDef : NULL, cfg->strictBind);
    g_maxExports = prevMax;
    g_loadFlags  = prevFlags;
    return h;
}

AVIS_DLL_API DC2DLL_HANDLE AVIS_CALL DC2_Load(const char* dllPath, const char* defPath, int strictBind) {
    DC2DllConfig cfg;
    ZeroMemory(&cfg, sizeof(cfg));
    cfg.dllPath    = dllPath;
    cfg.defPath    = defPath;
    cfg.strictBind = strictBind;
    return DC2_LoadEx(&cfg);
}

AVIS_DLL_API void AVIS_CALL DC2_Unload(DC2DLL_HANDLE handle) {
    AvisDll_Unload(handle);
}

AVIS_DLL_API void* AVIS_CALL DC2_GetProc(DC2DLL_HANDLE handle, const char* funcName) {
    if (!funcName || !*funcName) return NULL;
    wchar_t wName[AVIS_DLL_DEFAULT_NAME_LEN] = {0};
    MultiByteToWideChar(CP_UTF8, 0, funcName, -1, wName, AVIS_DLL_DEFAULT_NAME_LEN);
    return AvisDll_GetProcW(handle, wName);
}

AVIS_DLL_API void* AVIS_CALL DC2_GetOrdinal(DC2DLL_HANDLE handle, uint16_t ordinal) {
    return AvisDll_GetOrdinal(handle, ordinal);
}

AVIS_DLL_API int AVIS_CALL DC2_GetCount(DC2DLL_HANDLE handle) {
    return AvisDll_GetCount(handle);
}

AVIS_DLL_API const char* AVIS_CALL DC2_GetNameAt(DC2DLL_HANDLE handle, int index) {
    LoadedDllRecord* rec = FindSlotByHandle(handle);
    if (!rec || index < 0 || index >= rec->exportCount) return NULL;
    return rec->exports[index].name;
}

AVIS_DLL_API uint16_t AVIS_CALL DC2_GetOrdinalAt(DC2DLL_HANDLE handle, int index) {
    return AvisDll_GetOrdinalAt(handle, index);
}

AVIS_DLL_API void* AVIS_CALL DC2_GetProcAt(DC2DLL_HANDLE handle, int index) {
    return AvisDll_GetProcAt(handle, index);
}

AVIS_DLL_API const char* AVIS_CALL DC2_GetLoadedPath(DC2DLL_HANDLE handle) {
    static char pathBuf[MAX_PATH];
    LoadedDllRecord* rec = FindSlotByHandle(handle);
    if (!rec) return NULL;
    WideCharToMultiByte(CP_UTF8, 0, rec->loadedPath, -1, pathBuf, MAX_PATH, NULL, NULL);
    return pathBuf;
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)lpvReserved;
    if (fdwReason == DLL_PROCESS_ATTACH) {
        g_hSelfDll = hinstDLL;
        DisableThreadLibraryCalls(hinstDLL);
    } else if (fdwReason == DLL_PROCESS_DETACH) {
        for (int i = 0; i < MAX_LOADED_SLOTS; i++) {
            if (g_slots[i].inUse) {
                AvisDll_Unload(g_slots[i].handleId);
            }
        }
    }
    return TRUE;
}
