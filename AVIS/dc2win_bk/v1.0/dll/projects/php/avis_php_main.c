#define AVIS_PHP_EXPORTS
#include "avis_php.h"

__declspec(dllimport) AVIS_HANDLE AVIS_CALL GetModuleHandleW(const AVIS_WCHAR* lpModuleName);
__declspec(dllimport) AVIS_HANDLE AVIS_CALL LoadLibraryW(const AVIS_WCHAR* lpLibFileName);
__declspec(dllimport) void*       AVIS_CALL GetProcAddress(AVIS_HANDLE hModule, const char* lpProcName);

typedef void* (AVIS_CALL *PFN_RootResolveWin32)(const char* funcName);
typedef int   (AVIS_CALL *PFN_RootUtf8ToWide)(const char* utf8, AVIS_WCHAR* outWide, int maxChars);
typedef int   (AVIS_CALL *PFN_RootWideToUtf8)(const AVIS_WCHAR* wide, char* outUtf8, int maxBytes);

static AVIS_HANDLE          g_hSelf        = NULL;
static AVIS_HANDLE          g_hRootDll     = NULL;
static AVIS_HANDLE          g_hTrackerDll  = NULL;
static AVIS_HANDLE          g_hFioDll      = NULL;
static AVIS_HANDLE          g_hJsonDll     = NULL;
static AVIS_HANDLE          g_hConsoleDll  = NULL;

static PFN_RootResolveWin32 pfnRootWin32   = NULL;
static PFN_RootUtf8ToWide   pfnUtf8ToWide  = NULL;
static PFN_RootWideToUtf8   pfnWideToUtf8  = NULL;

static AVIS_PHP_INSTANCE    g_phpState;
typedef int (AVIS_CALL *PFN_ConDcExecute)(const char* mode, const char* path, const char* name, const char* extension);

int AvisPhp_CallConsoleExecute(const char* mode, const char* path, const char* name, const char* extension) {
    if (!AvisPhp_BindHostDependencies() || !g_hConsoleDll) return 0;
    PFN_ConDcExecute fn = (PFN_ConDcExecute)GetProcAddress(g_hConsoleDll, "DC_Execute");
    return fn ? fn(mode, path, name, extension) : 0;
}

static void ShowMissingDepAlert(const AVIS_WCHAR* msgText) {
    AVIS_HANDLE hUser = GetModuleHandleW(L"user32.dll");
    if (!hUser) hUser = LoadLibraryW(L"user32.dll");
    if (hUser) {
        AVIS_FN4 fnMsgBox = (AVIS_FN4)GetProcAddress(hUser, "MessageBoxW");
        if (fnMsgBox) {
            fnMsgBox(0, (AVIS_INT_PTR)msgText, (AVIS_INT_PTR)L"AVIS PHP - Missing Dependency", 0x00000010L);
        }
    }
}

static void CopyWideSafe(AVIS_WCHAR* dst, const AVIS_WCHAR* src, size_t maxChars) {
    if (!dst || maxChars == 0) return;
    if (!src) { dst[0] = 0; return; }
    size_t i = 0;
    while (i < maxChars - 1 && src[i]) { dst[i] = src[i]; i++; }
    dst[i] = 0;
}

static int EqualsNoCaseW(const AVIS_WCHAR* a, const AVIS_WCHAR* b) {
    if (!a || !b) return 0;
    size_t i = 0;
    while (a[i] && b[i]) {
        AVIS_WCHAR ca = (a[i] >= L'A' && a[i] <= L'Z') ? (AVIS_WCHAR)(a[i] + 32) : a[i];
        AVIS_WCHAR cb = (b[i] >= L'A' && b[i] <= L'Z') ? (AVIS_WCHAR)(b[i] + 32) : b[i];
        if (ca != cb) return 0;
        i++;
    }
    return (a[i] == 0 && b[i] == 0) ? 1 : 0;
}

int AvisPhp_BindHostDependencies(void) {
    if (g_hRootDll && g_hTrackerDll && g_hFioDll && g_hJsonDll && g_hConsoleDll && pfnRootWin32) return 1;

    g_hRootDll = GetModuleHandleW(L"avis_root.dll");
    if (!g_hRootDll) g_hRootDll = GetModuleHandleW(L"ext\\avis_root.dll");
    if (!g_hRootDll) {
        ShowMissingDepAlert(
            L"avis_root.dll is not loaded in this AVIS instance.\n\n"
            L"Load all AVIS core DLLs before avis_php.dll:\n"
            L"    load_dll \"ext\\avis_root.dll\"\n"
            L"    load_dll \"ext\\avis_tracker.dll\"\n"
            L"    load_dll \"ext\\avis_fio.dll\"\n"
            L"    load_dll \"ext\\avis_json.dll\"\n"
            L"    load_dll \"ext\\avis_console.dll\""
        );
        return 0;
    }

    g_hTrackerDll = GetModuleHandleW(L"avis_tracker.dll");
    if (!g_hTrackerDll) g_hTrackerDll = GetModuleHandleW(L"ext\\avis_tracker.dll");
    if (!g_hTrackerDll) { ShowMissingDepAlert(L"avis_tracker.dll must be loaded before avis_php.dll."); return 0; }

    g_hFioDll = GetModuleHandleW(L"avis_fio.dll");
    if (!g_hFioDll) g_hFioDll = GetModuleHandleW(L"ext\\avis_fio.dll");
    if (!g_hFioDll) { ShowMissingDepAlert(L"avis_fio.dll must be loaded before avis_php.dll."); return 0; }

    g_hJsonDll = GetModuleHandleW(L"avis_json.dll");
    if (!g_hJsonDll) g_hJsonDll = GetModuleHandleW(L"ext\\avis_json.dll");
    if (!g_hJsonDll) { ShowMissingDepAlert(L"avis_json.dll must be loaded before avis_php.dll."); return 0; }

    g_hConsoleDll = GetModuleHandleW(L"avis_console.dll");
    if (!g_hConsoleDll) g_hConsoleDll = GetModuleHandleW(L"ext\\avis_console.dll");
    if (!g_hConsoleDll) { ShowMissingDepAlert(L"avis_console.dll must be loaded before avis_php.dll."); return 0; }

    pfnRootWin32  = (PFN_RootResolveWin32)GetProcAddress(g_hRootDll, "AvisRoot_ResolveWin32");
    pfnUtf8ToWide = (PFN_RootUtf8ToWide)GetProcAddress(g_hRootDll, "AvisRoot_Utf8ToWide");
    pfnWideToUtf8 = (PFN_RootWideToUtf8)GetProcAddress(g_hRootDll, "AvisRoot_WideToUtf8");

    return (pfnRootWin32 && pfnUtf8ToWide && pfnWideToUtf8) ? 1 : 0;
}

void* AvisPhp_Win32Proc(const char* funcName) {
    return pfnRootWin32 ? pfnRootWin32(funcName) : NULL;
}

int AvisPhp_Utf8ToWide(const char* utf8, AVIS_WCHAR* outWide, int maxChars) {
    return pfnUtf8ToWide ? pfnUtf8ToWide(utf8, outWide, maxChars) : 0;
}

int AvisPhp_WideToUtf8(const AVIS_WCHAR* wide, char* outUtf8, int maxBytes) {
    return pfnWideToUtf8 ? pfnWideToUtf8(wide, outUtf8, maxBytes) : 0;
}

AVIS_PHP_INSTANCE* AvisPhp_GetState(void) {
    return &g_phpState;
}

AVIS_BOOL AVIS_CALL DllMain(AVIS_HANDLE hinstDLL, AVIS_DWORD fdwReason, void* lpvReserved) {
    (void)lpvReserved;
    if (fdwReason == 1) { // DLL_PROCESS_ATTACH
        g_hSelf = hinstDLL;
        if (!AvisPhp_BindHostDependencies()) return 0;
        for (size_t i = 0; i < sizeof(g_phpState); i++) ((uint8_t*)&g_phpState)[i] = 0;
    } else if (fdwReason == 0) { // DLL_PROCESS_DETACH
        AvisPhp_ShutdownApp();
    }
    return 1;
}

AVIS_PHP_API int AVIS_CALL AvisPhp_IsReady(void) {
    return AvisPhp_BindHostDependencies();
}

AVIS_PHP_API int AVIS_CALL AvisPhp_SetIniFileW(const AVIS_WCHAR* wIniPath) {
    CopyWideSafe(g_phpState.iniPath, wIniPath, 260);
    AvisPhp_SyncSessionToTracker();
    return 1;
}

AVIS_PHP_API int AVIS_CALL AvisPhp_SetSessionFileW(const AVIS_WCHAR* wSessionFilePath) {
    CopyWideSafe(g_phpState.sessionFilePath, wSessionFilePath, 260);
    AvisPhp_SyncSessionToTracker();
    return 1;
}

AVIS_PHP_API int AVIS_CALL AvisPhp_InitAppW(const AVIS_WCHAR* wIniPath, const AVIS_WCHAR* wSessionFilePath) {
    if (!AvisPhp_BindHostDependencies()) return 0;

    if (wIniPath && wIniPath[0]) CopyWideSafe(g_phpState.iniPath, wIniPath, 260);
    if (wSessionFilePath && wSessionFilePath[0]) CopyWideSafe(g_phpState.sessionFilePath, wSessionFilePath, 260);

    char iniUtf8[260] = { 0 };
    if (g_phpState.iniPath[0]) {
        AvisPhp_WideToUtf8(g_phpState.iniPath, iniUtf8, 260);
    }

    if (!AvisPhp_SapiStartup(iniUtf8[0] ? iniUtf8 : NULL)) {
        return 0;
    }

    g_phpState.isInitialized = 1;
    AvisPhp_SyncSessionToTracker();
    return 1;
}

AVIS_PHP_API void AVIS_CALL AvisPhp_ShutdownApp(void) {
    if (!g_phpState.isInitialized) return;
    AvisPhp_SapiShutdown();
    g_phpState.isInitialized = 0;
    AvisPhp_SyncSessionToTracker();
}

AVIS_PHP_API int AVIS_CALL AvisPhp_RunFileW(const AVIS_WCHAR* wScriptPath) {
    if (!wScriptPath || !wScriptPath[0] || !AvisPhp_BindHostDependencies()) return 0;

    if (!g_phpState.isInitialized) {
        if (!AvisPhp_InitAppW(NULL, NULL)) return 0;
    }

    CopyWideSafe(g_phpState.activeScriptPath, wScriptPath, 260);
    AvisPhp_StreamClear();

    char scriptUtf8[260]  = { 0 };
    char sessionUtf8[260] = { 0 };
    AvisPhp_WideToUtf8(wScriptPath, scriptUtf8, 260);
    if (g_phpState.sessionFilePath[0]) {
        AvisPhp_WideToUtf8(g_phpState.sessionFilePath, sessionUtf8, 260);
    }

    g_phpState.isRequestActive = 1;
    int ok = AvisPhp_SapiExecFile(scriptUtf8, sessionUtf8[0] ? sessionUtf8 : NULL);
    g_phpState.isRequestActive = 0;
    g_phpState.requestCount++;
    g_phpState.lastExitStatus = ok ? 0 : 1;

    AvisPhp_SyncSessionToTracker();
    return ok;
}

AVIS_PHP_API int AVIS_CALL AvisPhp_EvalW(const AVIS_WCHAR* wPhpCode) {
    if (!wPhpCode || !wPhpCode[0] || !AvisPhp_BindHostDependencies()) return 0;

    if (!g_phpState.isInitialized) {
        if (!AvisPhp_InitAppW(NULL, NULL)) return 0;
    }

    AvisPhp_StreamClear();

    AVIS_FN0 fnGetHeap = (AVIS_FN0)AvisPhp_Win32Proc("GetProcessHeap");
    AVIS_FN3 fnAlloc   = (AVIS_FN3)AvisPhp_Win32Proc("HeapAlloc");
    AVIS_FN3 fnFree    = (AVIS_FN3)AvisPhp_Win32Proc("HeapFree");
    if (!fnGetHeap || !fnAlloc || !fnFree) return 0;

    size_t wLen = 0;
    while (wPhpCode[wLen]) wLen++;
    int maxUtf8 = (int)((wLen + 1) * 4);

    AVIS_INT_PTR heap = fnGetHeap();
    char* codeUtf8 = (char*)fnAlloc(heap, 0x08, maxUtf8);
    if (!codeUtf8) return 0;

    AvisPhp_WideToUtf8(wPhpCode, codeUtf8, maxUtf8);

    char sessionUtf8[260] = { 0 };
    if (g_phpState.sessionFilePath[0]) {
        AvisPhp_WideToUtf8(g_phpState.sessionFilePath, sessionUtf8, 260);
    }

    g_phpState.isRequestActive = 1;
    int ok = AvisPhp_SapiEvalCode(codeUtf8, sessionUtf8[0] ? sessionUtf8 : NULL);
    g_phpState.isRequestActive = 0;
    g_phpState.requestCount++;
    g_phpState.lastExitStatus = ok ? 0 : 1;

    fnFree(heap, 0, (AVIS_INT_PTR)codeUtf8);
    AvisPhp_SyncSessionToTracker();
    return ok;
}

// Special Command Dispatcher Reachable Directly from .avis Scripts
AVIS_PHP_API int AVIS_CALL AvisPhp_CommandW(const AVIS_WCHAR* wCmd, const AVIS_WCHAR* wArg1, const AVIS_WCHAR* wArg2) {
    if (!wCmd || !wCmd[0]) return 0;

    if (EqualsNoCaseW(wCmd, L"init")) {
        return AvisPhp_InitAppW(wArg1, wArg2);
    }
    if (EqualsNoCaseW(wCmd, L"ini")) {
        return AvisPhp_SetIniFileW(wArg1);
    }
    if (EqualsNoCaseW(wCmd, L"session")) {
        return AvisPhp_SetSessionFileW(wArg1);
    }
    if (EqualsNoCaseW(wCmd, L"run")) {
        return AvisPhp_RunFileW(wArg1);
    }
    if (EqualsNoCaseW(wCmd, L"eval")) {
        return AvisPhp_EvalW(wArg1);
    }
    if (EqualsNoCaseW(wCmd, L"save")) {
        return AvisPhp_StreamFlushToFileW(wArg1);
    }
    if (EqualsNoCaseW(wCmd, L"migrate_title")) {
        // Migrate PHP output stream straight to another program/window loaded by AVIS
        AVIS_FN2 fnFindWin = (AVIS_FN2)AvisPhp_Win32Proc("FindWindowW");
        AVIS_FN4 fnFindEx  = (AVIS_FN4)AvisPhp_Win32Proc("FindWindowExW");
        if (!fnFindWin || !wArg1) return 0;
        AVIS_INT_PTR hMain = fnFindWin(0, (AVIS_INT_PTR)wArg1);
        if (!hMain) return 0;
        AVIS_INT_PTR hTarget = (wArg2 && wArg2[0] && fnFindEx)
            ? fnFindEx(hMain, 0, (AVIS_INT_PTR)wArg2, 0)
            : hMain;
        return AvisPhp_StreamPushToHwnd((AVIS_HANDLE)hTarget);
    }
    if (EqualsNoCaseW(wCmd, L"shutdown")) {
        AvisPhp_ShutdownApp();
        return 1;
    }
    return 0;
}
