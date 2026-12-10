#ifndef AVIS_PHP_H
#define AVIS_PHP_H

#include "..\root\avis_root.h"
#include "..\tracker\avis_tracker.h"

#if defined(AVIS_PHP_EXPORTS)
  #define AVIS_PHP_API __declspec(dllexport)
#else
  #define AVIS_PHP_API __declspec(dllimport)
#endif

#define AVIS_PHP_STREAM_CAP   262144
#define AVIS_PHP_INSTANCE_KEY 0x50485030ULL

typedef struct _AVIS_PHP_INSTANCE {
    int32_t     isInitialized;
    int32_t     isRequestActive;
    uint32_t    requestCount;
    int32_t     lastExitStatus;
    uint32_t    streamWritePos;
    uint32_t    cdataPayloadSize;
    uint64_t    targetHwnd;
    AVIS_WCHAR  phpExePath[260];
    AVIS_WCHAR  iniPath[260];
    AVIS_WCHAR  sessionFilePath[260];
    AVIS_WCHAR  activeScriptPath[260];
} AVIS_PHP_INSTANCE;

#ifdef __cplusplus
extern "C" {
#endif

AVIS_PHP_API int      AVIS_CALL AvisPhp_IsReady(void);
AVIS_PHP_API int      AVIS_CALL AvisPhp_SetPhpExeW(const AVIS_WCHAR* wPhpExePath);
AVIS_PHP_API int      AVIS_CALL AvisPhp_InitAppW(const AVIS_WCHAR* wIniPath, const AVIS_WCHAR* wSessionFilePath);
AVIS_PHP_API void     AVIS_CALL AvisPhp_ShutdownApp(void);
AVIS_PHP_API int      AVIS_CALL AvisPhp_SetIniFileW(const AVIS_WCHAR* wIniPath);
AVIS_PHP_API int      AVIS_CALL AvisPhp_SetSessionFileW(const AVIS_WCHAR* wSessionFilePath);

AVIS_PHP_API int      AVIS_CALL AvisPhp_RunFileW(const AVIS_WCHAR* wScriptPath);
AVIS_PHP_API int      AVIS_CALL AvisPhp_EvalW(const AVIS_WCHAR* wPhpCode);
AVIS_PHP_API int      AVIS_CALL AvisPhp_CommandW(const AVIS_WCHAR* wCmd, const AVIS_WCHAR* wArg1, const AVIS_WCHAR* wArg2);

AVIS_PHP_API void     AVIS_CALL AvisPhp_StreamClear(void);
AVIS_PHP_API uint32_t AVIS_CALL AvisPhp_StreamReadW(AVIS_WCHAR* outWideBuf, int maxChars);
AVIS_PHP_API int      AVIS_CALL AvisPhp_StreamFlushToFileW(const AVIS_WCHAR* wOutFilePath);
AVIS_PHP_API int      AVIS_CALL AvisPhp_StreamPushToHwnd(AVIS_HANDLE targetHwnd);
AVIS_PHP_API int      AVIS_CALL AvisPhp_SetCData(const void* pData, uint32_t byteSize);
AVIS_PHP_API uint32_t AVIS_CALL AvisPhp_GetCData(void* outBuf, uint32_t maxBytes);

#ifdef __cplusplus
}
#endif

#endif /* AVIS_PHP_H */
