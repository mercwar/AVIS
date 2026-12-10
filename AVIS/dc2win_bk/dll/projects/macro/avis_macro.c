#define AVIS_MACRO_EXPORTS
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "avis_macro.h"

/* Dynamic Tracker & PHP Bridge Bindings (Zero Static .lib Lock) */
typedef void (AVIS_CALL *PFN_FG_SetEx)(FG_NAMESPACE ns, uint64_t id, void* src, size_t size);
typedef int  (AVIS_CALL *PFN_FG_DelEx)(FG_NAMESPACE ns, uint64_t id);
typedef int  (AVIS_CALL *PFN_AvisPhpBridge_DispatchEventW)(const AVIS_WCHAR* wPhpScript, int eventId, const AVIS_WCHAR* wArgText);

typedef struct {
    int32_t  mode;
    int32_t  hotWireMode;
    int32_t  recordedCount;
    int32_t  customCount;
    uint32_t dispatchCount;
    wchar_t  hotWirePhpScript[260];
} MACRO_TRACKER_HEADER;

static HMODULE                          g_hSelfDll       = NULL;
static PFN_FG_SetEx                     pfnFgSetEx       = NULL;
static PFN_FG_DelEx                     pfnFgDelEx       = NULL;
static PFN_AvisPhpBridge_DispatchEventW pfnPhpDispatchW  = NULL;

static int                              g_mode           = AVIS_MACRO_MODE_OFF;
static int                              g_hotWireMode    = AVIS_HOTWIRE_NONE;
static wchar_t                          g_hotWirePhp[260]= { 0 };
static PFN_AVIS_MACRO_HOOK              g_pfnHook        = NULL;

static AVIS_MACRO_MSG                   g_buffer[AVIS_MACRO_MAX_EVENTS];
static int                              g_bufCount       = 0;
static uint32_t                         g_seqCounter     = 1;

static AVIS_CUSTOM_MACRO                g_custom[AVIS_MACRO_MAX_CUSTOM];
static int                              g_nextMacroId    = 100;
static uint32_t                         g_dispatchCount  = 0;

static HMODULE LoadSiblingOrRootDll(const wchar_t* dllName) {
    HMODULE h = GetModuleHandleW(dllName);
    if (h) return h;

    if (g_hSelfDll) {
        wchar_t base[MAX_PATH] = { 0 };
        if (GetModuleFileNameW(g_hSelfDll, base, MAX_PATH)) {
            wchar_t* slash = wcsrchr(base, L'\\');
            if (slash) {
                *slash = 0;
                wchar_t probe[MAX_PATH] = { 0 };
                swprintf_s(probe, MAX_PATH, L"%ls\\%ls", base, dllName);
                h = GetModuleHandleW(probe);
                if (!h) h = LoadLibraryExW(probe, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
                if (h) return h;

                /* Also check parent root (AVIS\) when called from AVIS\ext\ */
                swprintf_s(probe, MAX_PATH, L"%ls\\..\\%ls", base, dllName);
                h = GetModuleHandleW(probe);
                if (!h) h = LoadLibraryExW(probe, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
                if (h) return h;
            }
        }
    }
    return LoadLibraryW(dllName);
}

static void BindHostModules(void) {
    if (!pfnFgSetEx) {
        HMODULE hTrack = GetModuleHandleW(L"avis_tracker.dll");
        if (!hTrack) hTrack = LoadSiblingOrRootDll(L"avis_tracker.dll");
        if (hTrack) {
            pfnFgSetEx = (PFN_FG_SetEx)GetProcAddress(hTrack, "_FG_SetEx");
            pfnFgDelEx = (PFN_FG_DelEx)GetProcAddress(hTrack, "_FG_DelEx");
        }
    }
    if (!pfnPhpDispatchW && g_hotWireMode == AVIS_HOTWIRE_PHP) {
        HMODULE hPhp = GetModuleHandleW(L"avis_php.dll");
        if (!hPhp) hPhp = LoadSiblingOrRootDll(L"avis_php.dll");
        if (hPhp) {
            pfnPhpDispatchW = (PFN_AvisPhpBridge_DispatchEventW)GetProcAddress(hPhp, "AvisPhpBridge_DispatchEventW");
        }
    }
}


static void SyncToTracker(void) {
    BindHostModules();
    if (!pfnFgSetEx) return;

    int activeCustom = 0;
    for (int i = 0; i < AVIS_MACRO_MAX_CUSTOM; i++) {
        if (g_custom[i].inUse) activeCustom++;
    }

    MACRO_TRACKER_HEADER hdr;
    ZeroMemory(&hdr, sizeof(hdr));
    hdr.mode          = g_mode;
    hdr.hotWireMode   = g_hotWireMode;
    hdr.recordedCount = g_bufCount;
    hdr.customCount   = activeCustom;
    hdr.dispatchCount = g_dispatchCount;
    wcsncpy_s(hdr.hotWirePhpScript, 260, g_hotWirePhp, _TRUNCATE);

    pfnFgSetEx(FG_NS_USER, AVIS_MACRO_TRACK_BASE, &hdr, sizeof(hdr));
}

static void SyncCustomSlotToTracker(int idx) {
    if (idx < 0 || idx >= AVIS_MACRO_MAX_CUSTOM) return;
    BindHostModules();
    uint64_t key = AVIS_MACRO_TRACK_BASE + 0x100ULL + (uint64_t)idx;
    if (g_custom[idx].inUse) {
        if (pfnFgSetEx) {
            pfnFgSetEx(FG_NS_USER, key, &g_custom[idx], sizeof(AVIS_CUSTOM_MACRO));
        }
    } else if (pfnFgDelEx) {
        pfnFgDelEx(FG_NS_USER, key);
    }
}

static int ShouldSkipNoiseMsg(uint32_t uMsg) {
    switch (uMsg) {
    case WM_MOUSEMOVE:
    case WM_NCMOUSEMOVE:
    case WM_NCHITTEST:
    case WM_SETCURSOR:
    case WM_TIMER:
    case WM_PAINT:
    case WM_ERASEBKGND:
    case WM_CTLCOLORBTN:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC:
        return 1;
    default:
        return 0;
    }
}

/* ============================================================================
 * Public AVIS Macro & Hot-Wire API
 * ============================================================================ */

AVIS_MACRO_API int AVIS_CALL AvisMacro_IsReady(void) {
    BindHostModules();
    SyncToTracker();
    return 1;
}

AVIS_MACRO_API int AVIS_CALL AvisMacro_SetMode(int mode) {
    if (mode == AVIS_MACRO_MODE_CLEAR) {
        AvisMacro_ClearBuffer();
        g_mode = AVIS_MACRO_MODE_OFF;
        SyncToTracker();
        return g_mode;
    }
    if (mode < AVIS_MACRO_MODE_OFF || mode > AVIS_MACRO_MODE_IGNORE) {
        return g_mode;
    }
    g_mode = mode;
    SyncToTracker();
    return g_mode;
}

AVIS_MACRO_API int AVIS_CALL AvisMacro_GetMode(void) {
    return g_mode;
}

AVIS_MACRO_API int AVIS_CALL AvisMacro_SetHotWirePhpW(int enabled, const AVIS_WCHAR* wPhpScript) {
    BindHostModules();
    if (enabled && wPhpScript && *wPhpScript) {
        wcsncpy_s(g_hotWirePhp, 260, wPhpScript, _TRUNCATE);
        g_hotWireMode = AVIS_HOTWIRE_PHP;
    } else {
        g_hotWirePhp[0] = 0;
        g_hotWireMode = AVIS_HOTWIRE_NONE;
    }
    SyncToTracker();
    return (g_hotWireMode == AVIS_HOTWIRE_PHP) ? 1 : 0;
}

AVIS_MACRO_API int AVIS_CALL AvisMacro_SetCallback(PFN_AVIS_MACRO_HOOK pfnHook) {
    g_pfnHook = pfnHook;
    if (pfnHook && g_hotWireMode == AVIS_HOTWIRE_NONE) {
        g_hotWireMode = AVIS_HOTWIRE_CALLBACK;
    }
    SyncToTracker();
    return 1;
}
AVIS_MACRO_API int AVIS_CALL AvisMacro_FilterWndProc(
    AVIS_HANDLE hwnd, uint32_t uMsg, uintptr_t wParam, intptr_t lParam, intptr_t* outResult)
{
    if (outResult) *outResult = 0;

    /* Mode 3 (IGNORE): macro is currently running — pass straight through */
    if (g_mode == AVIS_MACRO_MODE_IGNORE) {
        return 0;
    }

    /* Mode 2 (CLEAR): flush buffer on sight and reset to OFF */
    if (g_mode == AVIS_MACRO_MODE_CLEAR) {
        AvisMacro_ClearBuffer();
        g_mode = AVIS_MACRO_MODE_OFF;
        SyncToTracker();
    }

    /* Mode 1 (SAVE): record non-noise Win32 messages into buffer */
    if (g_mode == AVIS_MACRO_MODE_SAVE && !ShouldSkipNoiseMsg(uMsg)) {
        if (g_bufCount < AVIS_MACRO_MAX_EVENTS) {
            AVIS_MACRO_MSG* m = &g_buffer[g_bufCount];
            m->seq    = g_seqCounter++;
            m->tickMs = GetTickCount();
            m->hwnd   = (uint64_t)(uintptr_t)hwnd;
            m->uMsg   = uMsg;
            m->wParam = (uint64_t)wParam;
            m->lParam = (int64_t)lParam;
            m->slotId = g_bufCount;
            g_bufCount++;
            SyncToTracker();
        }
    }

    /* Check Custom Registered Macros matching (uMsg, triggerId) */
    int lowId = (int)(wParam & 0xFFFF);
    for (int i = 0; i < AVIS_MACRO_MAX_CUSTOM; i++) {
        if (g_custom[i].inUse && g_custom[i].triggerMsg == (int32_t)uMsg) {
            if (g_custom[i].triggerId < 0 || g_custom[i].triggerId == lowId) {
                int prevMode = g_mode;
                g_mode = AVIS_MACRO_MODE_IGNORE;
                g_dispatchCount++;
                SyncToTracker();

                BindHostModules();
                if (pfnPhpDispatchW && g_custom[i].scriptPath[0]) {
                    pfnPhpDispatchW(
                        g_custom[i].scriptPath,
                        (g_custom[i].triggerId >= 0) ? g_custom[i].triggerId : (int)uMsg,
                        g_custom[i].argPayload
                    );
                }

                g_mode = prevMode;
                SyncToTracker();
                if (outResult) *outResult = 0;
                return 1;
            }
        }
    }

    /* Hot-Wire Forward: WM_COMMAND (0x0111) button/menu clicks straight to PHP */
    if (g_hotWireMode == AVIS_HOTWIRE_PHP && g_hotWirePhp[0]) {
        if (uMsg == WM_COMMAND) {
            if (HIWORD(wParam) > 1) {
                return 0;
            }

            int prevMode = g_mode;
            g_mode = AVIS_MACRO_MODE_IGNORE;
            g_dispatchCount++;
            SyncToTracker();

            BindHostModules();
            if (pfnPhpDispatchW) {
                wchar_t argBuf[128] = { 0 };
                swprintf_s(argBuf, 128, L"hwnd=%llu;msg=%u;wparam=%llu;lparam=%lld",
                    (unsigned long long)(uintptr_t)hwnd, uMsg,
                    (unsigned long long)wParam, (long long)lParam);
                pfnPhpDispatchW(g_hotWirePhp, lowId, argBuf);
            }

            g_mode = prevMode;
            SyncToTracker();
            if (outResult) *outResult = 0;
            return 1;
        }
    } else if (g_hotWireMode == AVIS_HOTWIRE_CALLBACK && g_pfnHook) {
        int handled = 0;
        int prevMode = g_mode;
        g_mode = AVIS_MACRO_MODE_IGNORE;
        intptr_t res = g_pfnHook(hwnd, uMsg, wParam, lParam, &handled);
        g_mode = prevMode;
        if (handled) {
            if (outResult) *outResult = res;
            return 1;
        }
    }

    return 0;
}


AVIS_MACRO_API int AVIS_CALL AvisMacro_GetRecordedCount(void) {
    return g_bufCount;
}

AVIS_MACRO_API int AVIS_CALL AvisMacro_GetRecordedMsg(int index, AVIS_MACRO_MSG* outMsg) {
    if (index < 0 || index >= g_bufCount || !outMsg) return 0;
    *outMsg = g_buffer[index];
    return 1;
}

AVIS_MACRO_API void AVIS_CALL AvisMacro_ClearBuffer(void) {
    ZeroMemory(g_buffer, sizeof(g_buffer));
    g_bufCount = 0;
    SyncToTracker();
}

AVIS_MACRO_API int AVIS_CALL AvisMacro_ReplayAll(AVIS_HANDLE overrideHwnd, uint32_t delayMs) {
    if (g_bufCount <= 0) return 0;

    int prevMode = g_mode;
    g_mode = AVIS_MACRO_MODE_IGNORE;
    SyncToTracker();

    int replayed = 0;
    for (int i = 0; i < g_bufCount; i++) {
        HWND target = overrideHwnd ? (HWND)overrideHwnd : (HWND)(uintptr_t)g_buffer[i].hwnd;
        if (target && IsWindow(target)) {
            SendMessageW(target, g_buffer[i].uMsg, (WPARAM)g_buffer[i].wParam, (LPARAM)g_buffer[i].lParam);
            replayed++;
            if (delayMs > 0) Sleep(delayMs);
        }
    }

    g_mode = prevMode;
    SyncToTracker();
    return replayed;
}

AVIS_MACRO_API int AVIS_CALL AvisMacro_RegisterCustomW(
    const AVIS_WCHAR* wName,
    int triggerMsg,
    int triggerId,
    const AVIS_WCHAR* wScriptPath,
    const AVIS_WCHAR* wArgPayload)
{
    int slot = -1;
    for (int i = 0; i < AVIS_MACRO_MAX_CUSTOM; i++) {
        if (!g_custom[i].inUse) {
            slot = i;
            break;
        }
    }
    if (slot < 0) return -1;

    AVIS_CUSTOM_MACRO* cm = &g_custom[slot];
    ZeroMemory(cm, sizeof(AVIS_CUSTOM_MACRO));
    cm->inUse      = 1;
    cm->macroId    = g_nextMacroId++;
    cm->triggerMsg = triggerMsg;
    cm->triggerId  = triggerId;
    cm->targetMode = AVIS_HOTWIRE_PHP;

    if (wName && *wName) {
        wcsncpy_s(cm->name, 64, wName, _TRUNCATE);
    } else {
        swprintf_s(cm->name, 64, L"Macro_%d", cm->macroId);
    }
    if (wScriptPath && *wScriptPath) {
        wcsncpy_s(cm->scriptPath, 260, wScriptPath, _TRUNCATE);
    }
    if (wArgPayload && *wArgPayload) {
        wcsncpy_s(cm->argPayload, 260, wArgPayload, _TRUNCATE);
    }

    SyncCustomSlotToTracker(slot);
    SyncToTracker();
    return cm->macroId;
}

AVIS_MACRO_API int AVIS_CALL AvisMacro_RemoveCustom(int macroId) {
    for (int i = 0; i < AVIS_MACRO_MAX_CUSTOM; i++) {
        if (g_custom[i].inUse && g_custom[i].macroId == macroId) {
            ZeroMemory(&g_custom[i], sizeof(AVIS_CUSTOM_MACRO));
            SyncCustomSlotToTracker(i);
            SyncToTracker();
            return 1;
        }
    }
    return 0;
}

AVIS_MACRO_API int AVIS_CALL AvisMacro_GetCustomCount(void) {
    int count = 0;
    for (int i = 0; i < AVIS_MACRO_MAX_CUSTOM; i++) {
        if (g_custom[i].inUse) count++;
    }
    return count;
}

AVIS_MACRO_API int AVIS_CALL AvisMacro_GetCustom(int index, AVIS_CUSTOM_MACRO* outMacro) {
    if (index < 0 || !outMacro) return 0;
    int seen = 0;
    for (int i = 0; i < AVIS_MACRO_MAX_CUSTOM; i++) {
        if (g_custom[i].inUse) {
            if (seen == index) {
                *outMacro = g_custom[i];
                return 1;
            }
            seen++;
        }
    }
    return 0;
}

AVIS_MACRO_API int AVIS_CALL AvisMacro_RunCustomById(int macroId) {
    for (int i = 0; i < AVIS_MACRO_MAX_CUSTOM; i++) {
        if (g_custom[i].inUse && g_custom[i].macroId == macroId) {
            int prevMode = g_mode;
            g_mode = AVIS_MACRO_MODE_IGNORE;
            g_dispatchCount++;
            SyncToTracker();

            BindHostModules();
            int ok = 0;
            if (pfnPhpDispatchW && g_custom[i].scriptPath[0]) {
                ok = pfnPhpDispatchW(
                    g_custom[i].scriptPath,
                    (g_custom[i].triggerId >= 0) ? g_custom[i].triggerId : g_custom[i].macroId,
                    g_custom[i].argPayload
                );
            }

            g_mode = prevMode;
            SyncToTracker();
            return ok;
        }
    }
    return 0;
}

AVIS_MACRO_API int AVIS_CALL AvisMacro_RunCustomByNameW(const AVIS_WCHAR* wName) {
    if (!wName || !*wName) return 0;
    for (int i = 0; i < AVIS_MACRO_MAX_CUSTOM; i++) {
        if (g_custom[i].inUse && _wcsicmp(g_custom[i].name, wName) == 0) {
            return AvisMacro_RunCustomById(g_custom[i].macroId);
        }
    }
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)lpvReserved;
    if (fdwReason == DLL_PROCESS_ATTACH) {
        g_hSelfDll = hinstDLL;
        DisableThreadLibraryCalls(hinstDLL);
    }
    return TRUE;
}
