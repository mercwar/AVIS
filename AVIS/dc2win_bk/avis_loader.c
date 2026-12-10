#include "avis.h"

/* ============================================================================
 * FLASH OBJECT (Top of File — Everything Else Loaded by .avis Script)
 * ============================================================================ */
static AvisFlashItem g_flashItems[] = {
    { L"avis_root.dll",         NULL, 0 },
    { L"ext\\avis_tracker.dll", NULL, 0 },
    { L"ext\\avis_fio.dll",     NULL, 0 },
    { L"avis_dll.dll",          NULL, 0 },
    { L"ext\\avis_macro.dll",   NULL, 0 }
};

static AvisFlashObject g_flashObj = {
    g_flashItems,
    (int)(sizeof(g_flashItems) / sizeof(g_flashItems[0])),
    0
};

typedef int  (AVIS_CALL *PFN_AvisRoot_GetRootDirW)(AVIS_WCHAR* outBuf, int maxChars);
typedef int  (AVIS_CALL *PFN_AvisRoot_SetWorkDirW)(const AVIS_WCHAR* wDir);
typedef int  (AVIS_CALL *PFN_AvisRoot_MakePathW)(const AVIS_WCHAR* wBase, const AVIS_WCHAR* wSub, AVIS_WCHAR* outBuf, int maxChars);
typedef int  (AVIS_CALL *PFN_InitTrackerEngine)(void);
typedef void (AVIS_CALL *PFN_ShutdownTrackerEngine)(void);

static PFN_AvisRoot_GetRootDirW   pfnRoot_GetRootDirW   = NULL;
static PFN_AvisRoot_SetWorkDirW   pfnRoot_SetWorkDirW   = NULL;
static PFN_AvisRoot_MakePathW     pfnRoot_MakePathW     = NULL;
static PFN_ShutdownTrackerEngine  pfnTracker_Shutdown   = NULL;

static HMODULE g_loadedDlls[MAX_MODULES];
static int     g_loadedCount = 0;

HeaderModule   g_headers[MAX_MODULES];
int            g_headerCount = 0;

static int FileExistsW(const wchar_t* path) {
    if (!path || !path[0]) return 0;
    DWORD attr = GetFileAttributesW(path);
    return (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY));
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

    if (g_exeDir[0]) {
        wchar_t cand[MAX_PATH] = { 0 };
        if (pfnRoot_MakePathW) {
            pfnRoot_MakePathW(g_exeDir, wRelOrAbs, cand, MAX_PATH);
        } else {
            _snwprintf_s(cand, MAX_PATH, _TRUNCATE, L"%s\\%s", g_exeDir, wRelOrAbs);
        }
        if (FileExistsW(cand)) {
            wcsncpy_s(outFullPath, maxChars, cand, _TRUNCATE);
            return;
        }
    }
    wcsncpy_s(outFullPath, maxChars, wRelOrAbs, _TRUNCATE);
}

HMODULE AvisLoader_LoadDllW(const wchar_t* dllPath) {
    if (!dllPath || !dllPath[0]) return NULL;

    wchar_t full[MAX_PATH] = { 0 };
    AvisLoader_ResolvePathW(dllPath, full, MAX_PATH);

    HMODULE h = FileExistsW(full) ? LoadLibraryW(full) : LoadLibraryW(dllPath);
    if (!h) return NULL;

    for (int i = 0; i < g_loadedCount; i++) {
        if (g_loadedDlls[i] == h) {
            FreeLibrary(h);
            return h;
        }
    }

    if (g_loadedCount < MAX_MODULES) {
        g_loadedDlls[g_loadedCount++] = h;
    }
    return h;
}

AvisFlashObject* AvisLoader_GetFlashObject(void) {
    return &g_flashObj;
}
int AvisLoader_FlashAll(const wchar_t* wOverrideRoot) {
    if (g_flashObj.flashed) return 1;

    if (wOverrideRoot && wOverrideRoot[0]) {
        wcsncpy_s(g_exeDir, MAX_PATH, wOverrideRoot, _TRUNCATE);
    } else if (!g_exeDir[0]) {
        HMODULE hMod = g_hEngineDll ? g_hEngineDll : GetModuleHandleW(NULL);
        GetModuleFileNameW(hMod, g_exeDir, MAX_PATH);
        wchar_t* slash = wcsrchr(g_exeDir, L'\\');
        if (!slash) slash = wcsrchr(g_exeDir, L'/');
        if (slash) *slash = L'\0';
    }

    if (g_exeDir[0]) {
        SetDllDirectoryW(g_exeDir);

        wchar_t oldPath[4096] = { 0 };
        wchar_t newPath[4600] = { 0 };
        GetEnvironmentVariableW(L"PATH", oldPath, _countof(oldPath));
        _snwprintf_s(newPath, _countof(newPath), _TRUNCATE, L"%s;%s\\ext;%s", g_exeDir, g_exeDir, oldPath);
        SetEnvironmentVariableW(L"PATH", newPath);
    }

    for (int i = 0; i < g_flashObj.count; i++) {
        HMODULE h = AvisLoader_LoadDllW(g_flashObj.items[i].dllPath);
        g_flashObj.items[i].hMod   = h;
        g_flashObj.items[i].loaded = (h != NULL);

        if (i == 0 && h) {
            pfnRoot_GetRootDirW = (PFN_AvisRoot_GetRootDirW)GetProcAddress(h, "AvisRoot_GetRootDirW");
            pfnRoot_SetWorkDirW = (PFN_AvisRoot_SetWorkDirW)GetProcAddress(h, "AvisRoot_SetWorkDirW");
            pfnRoot_MakePathW   = (PFN_AvisRoot_MakePathW)  GetProcAddress(h, "AvisRoot_MakePathW");

            if (pfnRoot_SetWorkDirW && g_exeDir[0]) {
                pfnRoot_SetWorkDirW(g_exeDir);
                SetDllDirectoryW(g_exeDir);
            }
        } else if (i == 1 && h) {
            PFN_InitTrackerEngine pfnInit = (PFN_InitTrackerEngine)GetProcAddress(h, "InitTrackerEngine");
            pfnTracker_Shutdown = (PFN_ShutdownTrackerEngine)GetProcAddress(h, "ShutdownTrackerEngine");
            if (pfnInit) pfnInit();
        }
    }

    g_flashObj.flashed = 1;
    return 1;
}

int AvisLoader_LoadHeaderDll(const wchar_t* dllName) {
    if (!dllName || !dllName[0] || g_headerCount >= MAX_MODULES) return 0;
    HMODULE h = AvisLoader_LoadDllW(dllName);
    if (!h) return 0;

    for (int i = 0; i < g_headerCount; i++) {
        if (g_headers[i].hMod == h) return 1;
    }

    HeaderModule* hm = &g_headers[g_headerCount];
    hm->hMod          = h;
    hm->getConst      = (PFN_AvisGetConst)     GetProcAddress(h, "AvisGetConst");
    hm->getType       = (PFN_AvisGetType)      GetProcAddress(h, "AvisGetType");
    hm->getStructSize = (PFN_AvisGetStructSize)GetProcAddress(h, "AvisGetStructSize");
    hm->getFieldInfo  = (PFN_AvisGetFieldInfo) GetProcAddress(h, "AvisGetFieldInfo");
    hm->getFunc       = (PFN_AvisGetFunc)      GetProcAddress(h, "AvisGetFunc");

    if (!hm->getConst || !hm->getStructSize || !hm->getFieldInfo) return 0;
    g_headerCount++;
    return 1;
}

void AvisLoader_EnsureDefaultHeaders(void) {
    if (g_headerCount > 0) return;
    AvisLoader_LoadHeaderDll(L"ext\\windows_hdr.dll");
}

uint64_t AvisLoader_RequestLoadDllW(const wchar_t* wDllPath, const wchar_t* wDefPath, int strictBind) {
    (void)wDefPath; (void)strictBind;
    return (uint64_t)(uintptr_t)AvisLoader_LoadDllW(wDllPath);
}

FARPROC AvisLoader_ResolveExport(const char* funcName) {
    if (!funcName || !funcName[0]) return NULL;
    for (int i = g_loadedCount - 1; i >= 0; i--) {
        if (g_loadedDlls[i]) {
            FARPROC fp = GetProcAddress(g_loadedDlls[i], funcName);
            if (fp) return fp;
        }
    }
    return NULL;
}

void AvisLoader_UnloadAll(void) {
    if (pfnTracker_Shutdown) {
        pfnTracker_Shutdown();
        pfnTracker_Shutdown = NULL;
    }

    for (int i = g_loadedCount - 1; i >= 0; i--) {
        if (g_loadedDlls[i]) {
            FreeLibrary(g_loadedDlls[i]);
            g_loadedDlls[i] = NULL;
        }
    }
    g_loadedCount = 0;
    g_headerCount = 0;

    for (int i = 0; i < g_flashObj.count; i++) {
        g_flashObj.items[i].hMod   = NULL;
        g_flashObj.items[i].loaded = 0;
    }
    g_flashObj.flashed  = 0;
    pfnRoot_GetRootDirW = NULL;
    pfnRoot_SetWorkDirW = NULL;
    pfnRoot_MakePathW   = NULL;
    SetDllDirectoryW(NULL);
}
