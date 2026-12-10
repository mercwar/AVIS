#include "avis.h"
#include "avis_root.h"
#include "avis_tracker.h"
#include "avis_dll.h"
#include "avis_macro.h"

extern AVIS_DLL_HANDLE AvisLoader_RequestLoadDllW(const wchar_t* wDllPath, const wchar_t* wDefPath, int strictBind);
extern FARPROC         AvisLoader_ResolveExport(const char* funcName);
extern int             AvisLoader_LoadHeaderDll(const wchar_t* dllName);

typedef int (AVIS_CALL *PFN_Root_GetRootDirW)(AVIS_WCHAR* outBuf, int maxChars);
typedef int (AVIS_CALL *PFN_Root_SetWorkDirW)(const AVIS_WCHAR* wDir);
typedef int (AVIS_CALL *PFN_Root_MakePathW)(const AVIS_WCHAR* wBase, const AVIS_WCHAR* wSub, AVIS_WCHAR* outBuf, int maxChars);

static HMODULE              g_hRootDll         = NULL;
static PFN_Root_GetRootDirW pfnRootGetRootDirW = NULL;
static PFN_Root_SetWorkDirW pfnRootSetWorkDirW = NULL;
static PFN_Root_MakePathW   pfnRootMakePathW   = NULL;

static int FileExistsLocalW(const wchar_t* path) {
    if (!path || !path[0]) return 0;
    DWORD attr = GetFileAttributesW(path);
    return (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY));
}

/* Step 1: Hard-load avis_root.dll first */
int AvisBoot_FlashRoot(const wchar_t* wOverrideRoot) {
    AvisLoader_ResolveRootDir(wOverrideRoot);

    if (!g_hRootDll) {
        const wchar_t* cands[2] = { L"avis_root.dll", L"ext\\avis_root.dll" };
        for (int i = 0; i < 2 && !g_hRootDll; i++) {
            wchar_t full[MAX_PATH] = { 0 };
            _snwprintf_s(full, MAX_PATH, _TRUNCATE, L"%s\\%s", g_exeDir, cands[i]);
            if (FileExistsLocalW(full)) g_hRootDll = LoadLibraryW(full);
        }
        if (!g_hRootDll) g_hRootDll = LoadLibraryW(L"avis_root.dll");
        if (!g_hRootDll) return 0;
    }

    pfnRootGetRootDirW = (PFN_Root_GetRootDirW)GetProcAddress(g_hRootDll, "AvisRoot_GetRootDirW");
    pfnRootSetWorkDirW = (PFN_Root_SetWorkDirW)GetProcAddress(g_hRootDll, "AvisRoot_SetWorkDirW");
    pfnRootMakePathW   = (PFN_Root_MakePathW)  GetProcAddress(g_hRootDll, "AvisRoot_MakePathW");

    if (wOverrideRoot && wOverrideRoot[0] && pfnRootSetWorkDirW) {
        pfnRootSetWorkDirW(wOverrideRoot);
    } else if (pfnRootGetRootDirW) {
        wchar_t rootBuf[MAX_PATH] = { 0 };
        if (pfnRootGetRootDirW(rootBuf, MAX_PATH) > 0 && rootBuf[0]) {
            wcsncpy_s(g_exeDir, MAX_PATH, rootBuf, _TRUNCATE);
        }
    }
    return 1;
}

int AvisBoot_MakePathW(const wchar_t* wBase, const wchar_t* wSub, wchar_t* outBuf, int maxChars) {
    if (pfnRootMakePathW) return pfnRootMakePathW(wBase, wSub, outBuf, maxChars);
    _snwprintf_s(outBuf, (size_t)maxChars, _TRUNCATE, L"%s\\%s", wBase ? wBase : g_exeDir, wSub);
    return (int)wcslen(outBuf);
}

/* Step 2: Flash-boot core native DLLs only (avis_php.dll is NOT flashed here) */
int AvisBoot_FlashAll(const wchar_t* wOverrideRoot) {
    if (!AvisBoot_FlashRoot(wOverrideRoot)) return 0;
    if (!AvisLoader_BootstrapAvisDll()) return 0;

    AvisLoader_RequestLoadDllW(L"avis_root.dll",         NULL, 0);
    AvisLoader_RequestLoadDllW(L"ext\\avis_tracker.dll", NULL, 0);
    AvisLoader_RequestLoadDllW(L"ext\\avis_fio.dll",     NULL, 0);
    AvisLoader_RequestLoadDllW(L"avis_dll.dll",          L"avis_dll.def", 0);
    AvisLoader_RequestLoadDllW(L"ext\\avis_macro.dll",   NULL, 0);

    /* Load precompiled Win32 header metadata if present */
    wchar_t hdrPath[MAX_PATH] = { 0 };
    AvisLoader_ResolvePathW(L"ext\\windows_hdr.dll", hdrPath, MAX_PATH);
    if (FileExistsLocalW(hdrPath)) {
        AvisLoader_LoadHeaderDll(hdrPath);
    }

    typedef int (AVIS_CALL *PFN_IsRootLinked)(void);
    typedef int (AVIS_CALL *PFN_InitTracker)(void);
    typedef int (AVIS_CALL *PFN_MacroReady)(void);

    PFN_IsRootLinked pfnRootLinked  = (PFN_IsRootLinked)AvisLoader_ResolveExport("AvisTrack_IsRootLinked");
    PFN_InitTracker  pfnInitTracker = (PFN_InitTracker) AvisLoader_ResolveExport("InitTrackerEngine");
    PFN_MacroReady   pfnMacroReady  = (PFN_MacroReady)  AvisLoader_ResolveExport("AvisMacro_IsReady");

    if (pfnRootLinked && !pfnRootLinked()) return 0;
    if (pfnInitTracker) pfnInitTracker();
    if (pfnMacroReady)  pfnMacroReady();

    return 1;
}

void AvisBoot_Shutdown(void) {
    AvisLoader_UnloadAll();
    if (g_hRootDll) {
        FreeLibrary(g_hRootDll);
        g_hRootDll = NULL;
    }
    pfnRootGetRootDirW = NULL;
    pfnRootSetWorkDirW = NULL;
    pfnRootMakePathW   = NULL;
}
