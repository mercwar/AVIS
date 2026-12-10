#ifndef AVIS_PHP_BRIDGE_H
#define AVIS_PHP_BRIDGE_H

#include "..\root\avis_root.h"

#if defined(AVIS_PHP_EXPORTS)
  #define AVIS_PHP_API __declspec(dllexport)
#else
  #define AVIS_PHP_API __declspec(dllimport)
#endif

#define AVIS_BRIDGE_SHM_NAME    L"Local\\AVIS_PHP_SHARED_BRIDGE"
#define AVIS_BRIDGE_SHM_SIZE    65536
#define AVIS_BRIDGE_MAX_HANDLES 32
#define AVIS_BRIDGE_MAGIC       0x53495641U /* 'AVIS' */

#pragma pack(push, 1)
typedef struct _AVIS_BRIDGE_SLOT {
    int32_t  controlId;
    int32_t  flags;
    uint64_t hwnd;
    char     tag[32];
} AVIS_BRIDGE_SLOT;

typedef struct _AVIS_BRIDGE_BLOCK {
    uint32_t         magic;
    uint32_t         version;
    uint64_t         mainHwnd;
    int32_t          lastEventId;
    int32_t          lastExitCode;
    uint32_t         slotCount;
    uint32_t         payloadBytes;
    AVIS_BRIDGE_SLOT slots[AVIS_BRIDGE_MAX_HANDLES];
    char             payload[49152];
} AVIS_BRIDGE_BLOCK;
#pragma pack(pop)

#ifdef __cplusplus
extern "C" {
#endif

/* Shared Memory & HWND Registry (Exposed to both .avis and PHP FFI) */
AVIS_PHP_API int         AVIS_CALL AvisPhpBridge_Open(void);
AVIS_PHP_API void        AVIS_CALL AvisPhpBridge_Close(void);
AVIS_PHP_API void*       AVIS_CALL AvisPhpBridge_GetBlockPtr(void);
AVIS_PHP_API int         AVIS_CALL AvisPhpBridge_SetMainHwnd(AVIS_HANDLE hMainWnd);
AVIS_PHP_API AVIS_HANDLE AVIS_CALL AvisPhpBridge_GetMainHwnd(void);
AVIS_PHP_API int         AVIS_CALL AvisPhpBridge_BindHwndA(int controlId, const char* tag, AVIS_HANDLE hwnd);
AVIS_PHP_API AVIS_HANDLE AVIS_CALL AvisPhpBridge_FindHwndById(int controlId);
AVIS_PHP_API AVIS_HANDLE AVIS_CALL AvisPhpBridge_FindHwndByTagA(const char* tag);

/* Payload & Return Migration Back Into avis.dll */
AVIS_PHP_API int         AVIS_CALL AvisPhpBridge_WritePayload(const void* data, uint32_t byteSize, int32_t eventId, int32_t exitCode);
AVIS_PHP_API uint32_t    AVIS_CALL AvisPhpBridge_ReadPayload(void* outBuf, uint32_t maxBytes);
AVIS_PHP_API int         AVIS_CALL AvisPhpBridge_GetLastEventId(void);
AVIS_PHP_API int         AVIS_CALL AvisPhpBridge_GetLastExitCode(void);
AVIS_PHP_API int         AVIS_CALL AvisPhpBridge_PostCommand(AVIS_HANDLE targetHwnd, int commandId, uintptr_t lParam);
AVIS_PHP_API int         AVIS_CALL AvisPhpBridge_SendCopyData(AVIS_HANDLE targetHwnd, uintptr_t dwData, const void* pData, uint32_t byteSize);
AVIS_PHP_API int         AVIS_CALL AvisPhpBridge_PushTextToControlW(int controlId, const AVIS_WCHAR* wText);

/* PHP Execution With Automatic Bridge Synchronization */
AVIS_PHP_API int         AVIS_CALL AvisPhpBridge_DispatchEventW(const AVIS_WCHAR* wPhpScript, int eventId, const AVIS_WCHAR* wArgText);

#ifdef __cplusplus
}
#endif

#endif /* AVIS_PHP_BRIDGE_H */
