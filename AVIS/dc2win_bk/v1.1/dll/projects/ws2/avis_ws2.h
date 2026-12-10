#ifndef AVIS_WS2_H
#define AVIS_WS2_H

#include "avis_root.h"
#include "avis_tracker.h"

#ifndef FG_NAMESPACE_DEFINED
#define FG_NAMESPACE_DEFINED
typedef enum _FG_NAMESPACE {
    FG_NS_USER   = 0,
    FG_NS_KERNEL = 1,
    FG_NS_GDI    = 2,
    FG_NS_REG    = 3,
    FG_NS_MODULE = 4,
    FG_NS_ID64   = 5
} FG_NAMESPACE;
#endif


#include "avis_fio.h"
#include "avis_json.h"

#if defined(AVIS_WS2_EXPORTS)
  #define AVIS_WS2_API __declspec(dllexport)
#else
  #define AVIS_WS2_API __declspec(dllimport)
#endif

#define AVIS_WS2_STATE_KEY 0x57533230ULL

typedef enum _LogLevel {
    LOG_LEVEL_INFO  = 0,
    LOG_LEVEL_WARN  = 1,
    LOG_LEVEL_ERROR = 2
} LogLevel;

typedef void (*Dc2ws2LogCallback)(LogLevel level, const char* message);

typedef struct _NetworkConfig {
    int               enable_logging;
    Dc2ws2LogCallback log_callback;
    char              custom_user_agent[256];
    uint32_t          timeout_ms;
} NetworkConfig;

typedef struct _AVIS_WS2_TRANSFER {
    int32_t     isRunning;
    int32_t     lastStatus;
    uint32_t    bytesDownloaded;
    uint64_t    hThread;
    AVIS_WCHAR  url[512];
    AVIS_WCHAR  destPath[260];
} AVIS_WS2_TRANSFER;

#ifdef __cplusplus
extern "C" {
#endif

// AVIS Wide-String & Synchronous/Async Network API
AVIS_WS2_API int              AVIS_CALL AvisWs2_IsReady(void);
AVIS_WS2_API int              AVIS_CALL AvisWs2_Init(void);
AVIS_WS2_API void             AVIS_CALL AvisWs2_Cleanup(void);
AVIS_WS2_API int              AVIS_CALL AvisWs2_DownloadW(const AVIS_WCHAR* wUrl, const AVIS_WCHAR* wDestPath, const AVIS_WCHAR* wUserAgent);
AVIS_WS2_API AVIS_HANDLE      AVIS_CALL AvisWs2_DownloadAsyncW(const AVIS_WCHAR* wUrl, const AVIS_WCHAR* wDestPath, const AVIS_WCHAR* wUserAgent);
AVIS_WS2_API int              AVIS_CALL AvisWs2_WaitTransfer(AVIS_HANDLE hThread, uint32_t timeoutMs);
AVIS_WS2_API int              AVIS_CALL AvisWs2_FetchToWideW(const AVIS_WCHAR* wUrl, const AVIS_WCHAR* wUserAgent, AVIS_WCHAR* outWideBuf, int maxChars);
AVIS_WS2_API AVIS_JSON_HANDLE AVIS_CALL AvisWs2_FetchToJsonW(const AVIS_WCHAR* wUrl, const AVIS_WCHAR* wUserAgent);

// Backward-Compatible dc2ws2 C API
AVIS_WS2_API int              AVIS_CALL Dc2ws2Init(void);
AVIS_WS2_API void             AVIS_CALL Dc2ws2Cleanup(void);
AVIS_WS2_API AVIS_HANDLE      AVIS_CALL Dc2ws2DownloadAsync(const char* url, const char* dest_path, const NetworkConfig* config);

#ifdef __cplusplus
}
#endif

#endif // AVIS_WS2_H
