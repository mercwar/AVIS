#ifndef AVIS_CONSOLE_H
#define AVIS_CONSOLE_H

#include "avis_root.h"
#include "avis_tracker.h"
#include "avis_fio.h"
#include "avis_json.h"
#include "avis_dos.h"

#if defined(AVIS_CONSOLE_EXPORTS)
  #define AVIS_CON_API __declspec(dllexport)
#else
  #define AVIS_CON_API __declspec(dllimport)
#endif

#define WM_DC_EXECUTE          (0x0400 + 100) // WM_USER + 100
#define WM_APP_UNLOAD_SELF     (0x8000 + 201) // WM_APP + 201
#define AVIS_MAX_MODULES       64
#define HANDLE_MODULE_BASE     0x2000ULL
#define HANDLE_BLUEPRINT_BASE  0x3000ULL
#define HANDLE_INSTANCE_BASE   0x4000ULL

typedef struct _DC_CommandPacket {
    char mode[16];
    char path[260];
    char name[260];
    char extension[16];
} DC_CommandPacket;

typedef struct _AVIS_TRACKED_MODULE {
    int32_t     slot;
    int32_t     isLoaded;
    AVIS_HANDLE hModule;
    AVIS_WCHAR  baseName[64];
    AVIS_WCHAR  fullPath[260];
} AVIS_TRACKED_MODULE;

typedef struct _AVIS_WINDOW_BLUEPRINT {
    int32_t    slot;
    uint32_t   dwExStyle;
    uint32_t   dwStyle;
    int32_t    x;
    int32_t    y;
    int32_t    width;
    int32_t    height;
    AVIS_WCHAR className[64];
    AVIS_WCHAR windowName[128];
} AVIS_WINDOW_BLUEPRINT;

typedef struct _AVIS_RUNTIME_INSTANCE {
    int32_t     slot;
    AVIS_HANDLE hWindowInstance;
} AVIS_RUNTIME_INSTANCE;

#ifdef __cplusplus
extern "C" {
#endif

AVIS_CON_API void         AVIS_CALL DC_InitHostInterface(void);
AVIS_CON_API AVIS_DWORD   AVIS_CALL DC_GetMainThreadId(void);
AVIS_CON_API int          AVIS_CALL DC_ProcessHostMessage(const void* pMsg);

AVIS_CON_API int          AVIS_CALL DC_DispatchSync(const char* mode, const char* path, const char* name, const char* extension);
AVIS_CON_API int          AVIS_CALL DC_Execute(const char* mode, const char* path, const char* name, const char* extension);
AVIS_CON_API int          AVIS_CALL AvisCon_ExecuteW(const AVIS_WCHAR* wMode, const AVIS_WCHAR* wPath, const AVIS_WCHAR* wName, const AVIS_WCHAR* wExt);

AVIS_CON_API int          AVIS_CALL AvisCon_FindTrackedModuleSlotW(const AVIS_WCHAR* wBaseName);
AVIS_CON_API AVIS_HANDLE  AVIS_CALL AvisCon_GetSlotHwnd(int slot);
AVIS_CON_API void         AVIS_CALL AvisCon_UnloadAllTrackedAssets(void);

#ifdef __cplusplus
}
#endif

#endif // AVIS_CONSOLE_H
