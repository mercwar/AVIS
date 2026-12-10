#ifndef AVIS_MACRO_H
#define AVIS_MACRO_H

#include "..\root\avis_root.h"
#include "..\tracker\avis_tracker.h"

#if defined(AVIS_MACRO_EXPORTS)
  #define AVIS_MACRO_API __declspec(dllexport)
#else
  #define AVIS_MACRO_API __declspec(dllimport)
#endif

/* Macro Engine Operating Modes */
#define AVIS_MACRO_MODE_OFF     0   /* Bypass: normal pass-through */
#define AVIS_MACRO_MODE_SAVE    1   /* Record incoming WndProc messages into buffer */
#define AVIS_MACRO_MODE_CLEAR   2   /* Flush/clear recorded buffer and reset to OFF */
#define AVIS_MACRO_MODE_IGNORE  3   /* Macro currently running (suppress re-entrant capture) */

/* Hot-Wire Forwarding Targets */
#define AVIS_HOTWIRE_NONE       0
#define AVIS_HOTWIRE_PHP        1   /* Forward WndProc event to AvisPhpBridge_DispatchEventW */
#define AVIS_HOTWIRE_CALLBACK   2   /* Forward WndProc event to native C/AVIS callback */

#define AVIS_MACRO_MAX_EVENTS   512
#define AVIS_MACRO_MAX_CUSTOM   64
#define AVIS_MACRO_TRACK_BASE   0x54000000ULL

#pragma pack(push, 1)
typedef struct _AVIS_MACRO_MSG {
    uint32_t seq;
    uint32_t tickMs;
    uint64_t hwnd;
    uint32_t uMsg;
    uint64_t wParam;
    int64_t  lParam;
    int32_t  slotId;
} AVIS_MACRO_MSG;

typedef struct _AVIS_CUSTOM_MACRO {
    int32_t    inUse;
    int32_t    macroId;
    int32_t    triggerMsg;      /* e.g. WM_COMMAND (0x0111) or WM_SIZE (0x0005) */
    int32_t    triggerId;       /* e.g. LOWORD(wParam) button ID, or -1 for any */
    int32_t    targetMode;      /* AVIS_HOTWIRE_PHP or AVIS_HOTWIRE_CALLBACK */
    AVIS_WCHAR name[64];
    AVIS_WCHAR scriptPath[260]; /* Target .php or .avis script */
    AVIS_WCHAR argPayload[260];
} AVIS_CUSTOM_MACRO;
#pragma pack(pop)

typedef intptr_t (AVIS_CALL *PFN_AVIS_MACRO_HOOK)(
    AVIS_HANDLE hwnd, uint32_t uMsg, uintptr_t wParam, intptr_t lParam, int* outHandled
);

#ifdef __cplusplus
extern "C" {
#endif

/* Core Mode & Hot-Wire WndProc Filter */
AVIS_MACRO_API int       AVIS_CALL AvisMacro_IsReady(void);
AVIS_MACRO_API int       AVIS_CALL AvisMacro_SetMode(int mode);
AVIS_MACRO_API int       AVIS_CALL AvisMacro_GetMode(void);
AVIS_MACRO_API int       AVIS_CALL AvisMacro_SetHotWirePhpW(int enabled, const AVIS_WCHAR* wPhpScript);
AVIS_MACRO_API int       AVIS_CALL AvisMacro_SetCallback(PFN_AVIS_MACRO_HOOK pfnHook);

/* Called directly inside AvisWndProc (and any subclassed child WndProc) */
AVIS_MACRO_API int       AVIS_CALL AvisMacro_FilterWndProc(AVIS_HANDLE hwnd, uint32_t uMsg, uintptr_t wParam, intptr_t lParam, intptr_t* outResult);

/* Recorded Message Buffer Inspection & Replay */
AVIS_MACRO_API int       AVIS_CALL AvisMacro_GetRecordedCount(void);
AVIS_MACRO_API int       AVIS_CALL AvisMacro_GetRecordedMsg(int index, AVIS_MACRO_MSG* outMsg);
AVIS_MACRO_API void      AVIS_CALL AvisMacro_ClearBuffer(void);
AVIS_MACRO_API int       AVIS_CALL AvisMacro_ReplayAll(AVIS_HANDLE overrideHwnd, uint32_t delayMs);

/* Custom Macro Registry (Tracker-indexed for TreeView browsing & hot-wiring) */
AVIS_MACRO_API int       AVIS_CALL AvisMacro_RegisterCustomW(const AVIS_WCHAR* wName, int triggerMsg, int triggerId, const AVIS_WCHAR* wScriptPath, const AVIS_WCHAR* wArgPayload);
AVIS_MACRO_API int       AVIS_CALL AvisMacro_RemoveCustom(int macroId);
AVIS_MACRO_API int       AVIS_CALL AvisMacro_GetCustomCount(void);
AVIS_MACRO_API int       AVIS_CALL AvisMacro_GetCustom(int index, AVIS_CUSTOM_MACRO* outMacro);
AVIS_MACRO_API int       AVIS_CALL AvisMacro_RunCustomById(int macroId);
AVIS_MACRO_API int       AVIS_CALL AvisMacro_RunCustomByNameW(const AVIS_WCHAR* wName);

#ifdef __cplusplus
}
#endif

#endif /* AVIS_MACRO_H */
