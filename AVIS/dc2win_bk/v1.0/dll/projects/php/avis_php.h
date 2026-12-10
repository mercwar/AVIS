#ifndef AVIS_PHP_H
#define AVIS_PHP_H

#include "avis_root.h"
#include "avis_tracker.h"
#include "avis_fio.h"
#include "avis_json.h"
#include "avis_console.h"

#if defined(AVIS_PHP_EXPORTS)
  #define AVIS_PHP_API __declspec(dllexport)
#elif defined(_USRDLL) || defined(_WINDLL) || defined(AVIS_PHP_IMPORT)
  #define AVIS_PHP_API __declspec(dllimport)
#else
  #define AVIS_PHP_API
#endif

#define AVIS_PHP_STREAM_CAP 65536
#define AVIS_PHP_INSTANCE_KEY 0x50485030ULL

typedef struct _AVIS_PHP_INSTANCE {
    int32_t     isInitialized;
    int32_t     isRequestActive;
    uint32_t    requestCount;
    int32_t     lastExitStatus;
    uint32_t    streamWritePos;
    uint32_t    cdataPayloadSize;
    uint64_t    targetHwnd;
    AVIS_WCHAR  iniPath[260];
    AVIS_WCHAR  sessionFilePath[260];
    AVIS_WCHAR  activeScriptPath[260];
} AVIS_PHP_INSTANCE;

#ifdef __cplusplus
extern "C" {
#endif

// Application-Level Instance & INI / Session File Configuration (Apache-style SAPI)
AVIS_PHP_API int          AVIS_CALL AvisPhp_IsReady(void);
AVIS_PHP_API int          AVIS_CALL AvisPhp_InitAppW(const AVIS_WCHAR* wIniPath, const AVIS_WCHAR* wSessionFilePath);
AVIS_PHP_API void         AVIS_CALL AvisPhp_ShutdownApp(void);
AVIS_PHP_API int          AVIS_CALL AvisPhp_SetIniFileW(const AVIS_WCHAR* wIniPath);
AVIS_PHP_API int          AVIS_CALL AvisPhp_SetSessionFileW(const AVIS_WCHAR* wSessionFilePath);

// Script & Inline Execution inside the Live Application Instance
AVIS_PHP_API int          AVIS_CALL AvisPhp_RunFileW(const AVIS_WCHAR* wScriptPath);
AVIS_PHP_API int          AVIS_CALL AvisPhp_EvalW(const AVIS_WCHAR* wPhpCode);
AVIS_PHP_API int          AVIS_CALL AvisPhp_CommandW(const AVIS_WCHAR* wCmd, const AVIS_WCHAR* wArg1, const AVIS_WCHAR* wArg2);

// Live Bidirectional Data Stream & Cross-Program CData Migration
AVIS_PHP_API void         AVIS_CALL AvisPhp_StreamClear(void);
AVIS_PHP_API uint32_t     AVIS_CALL AvisPhp_StreamReadW(AVIS_WCHAR* outWideBuf, int maxChars);
AVIS_PHP_API int          AVIS_CALL AvisPhp_StreamFlushToFileW(const AVIS_WCHAR* wOutFilePath);
AVIS_PHP_API int          AVIS_CALL AvisPhp_StreamPushToHwnd(AVIS_HANDLE targetHwnd);
AVIS_PHP_API int          AVIS_CALL AvisPhp_SetCData(const void* pData, uint32_t byteSize);
AVIS_PHP_API uint32_t     AVIS_CALL AvisPhp_GetCData(void* outBuf, uint32_t maxBytes);

// Internal Module Hooks (Shared across avis_php_*.c)
int          AvisPhp_BindHostDependencies(void);
void*        AvisPhp_Win32Proc(const char* funcName);
int          AvisPhp_Utf8ToWide(const char* utf8, AVIS_WCHAR* outWide, int maxChars);
int          AvisPhp_WideToUtf8(const AVIS_WCHAR* wide, char* outUtf8, int maxBytes);
AVIS_PHP_INSTANCE* AvisPhp_GetState(void);

void         AvisPhp_StreamAppendUtf8(const char* str, size_t len);
const char*  AvisPhp_StreamGetRawUtf8(uint32_t* outLen);
void         AvisPhp_SyncSessionToTracker(void);

int          AvisPhp_SapiStartup(const char* iniPathUtf8);
void         AvisPhp_SapiShutdown(void);
int          AvisPhp_SapiExecFile(const char* scriptUtf8, const char* sessionUtf8);
int          AvisPhp_SapiEvalCode(const char* codeUtf8, const char* sessionUtf8);

#ifdef __cplusplus
}
#endif

#endif // AVIS_PHP_H
