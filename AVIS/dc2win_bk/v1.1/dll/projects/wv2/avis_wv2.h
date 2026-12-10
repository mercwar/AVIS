#ifndef AVIS_WV2_H
#define AVIS_WV2_H

#include "avis_root.h"
#include "avis_tracker.h"
#include "avis_fio.h"
#include "avis_json.h"

#if defined(AVIS_WV2_EXPORTS)
  #define AVIS_WV2_API __declspec(dllexport)
#else
  #define AVIS_WV2_API __declspec(dllimport)
#endif

#define AVIS_WV2_INSTANCE_KEY 0x57563230ULL
#define AVIS_WV2_MAX_BUF      262144

typedef struct _AVIS_WV2_INSTANCE {
    int32_t     isInitialized;
    int32_t     isNavigating;
    uint32_t    lastBytesWritten;
    uint32_t    navCount;
    uint64_t    hwndHost;
    uint64_t    pWebViewEnv;
    uint64_t    pWebViewCtrl;
    uint64_t    pWebView;
    AVIS_WCHAR  cacheDir[260];
    AVIS_WCHAR  currentUrl[512];
} AVIS_WV2_INSTANCE;

#ifdef __cplusplus
extern "C" {
#endif

// Lifecycle & Visible UI Window Attachment
AVIS_WV2_API int              AVIS_CALL AvisWv2_IsReady(void);
AVIS_WV2_API int              AVIS_CALL AvisWv2_InitW(const AVIS_WCHAR* wUserDataDir);
AVIS_WV2_API int              AVIS_CALL AvisWv2_AttachW(AVIS_HANDLE parentHwnd, const AVIS_WCHAR* wUserDataDir);
AVIS_WV2_API int              AVIS_CALL AvisWv2_Resize(int x, int y, int width, int height);
AVIS_WV2_API void             AVIS_CALL AvisWv2_Shutdown(void);
AVIS_WV2_API AVIS_HANDLE      AVIS_CALL AvisWv2_GetHostHwnd(void);

// Navigation, Scripting & DOM/JSON Bridge
AVIS_WV2_API int              AVIS_CALL AvisWv2_NavigateW(const AVIS_WCHAR* wUrl, uint32_t timeoutMs);
AVIS_WV2_API int              AVIS_CALL AvisWv2_NavigateHtmlW(const AVIS_WCHAR* wHtml, uint32_t timeoutMs);
AVIS_WV2_API int              AVIS_CALL AvisWv2_ExecScriptW(const AVIS_WCHAR* wJsCode, AVIS_WCHAR* outResultBuf, int maxChars, uint32_t timeoutMs);
AVIS_WV2_API int              AVIS_CALL AvisWv2_WaitWebMessageW(AVIS_WCHAR* outMsgBuf, int maxChars, uint32_t timeoutMs);
AVIS_WV2_API AVIS_JSON_HANDLE AVIS_CALL AvisWv2_EvalToJsonW(const AVIS_WCHAR* wJsCode, uint32_t timeoutMs);
AVIS_WV2_API int              AVIS_CALL AvisWv2_PushResponseToHwnd(AVIS_HANDLE targetHwnd);

// Headless Fetch & Capture API
AVIS_WV2_API int              AVIS_CALL AvisWv2_FetchW(const AVIS_WCHAR* wUrl, const AVIS_WCHAR* wMethod, const AVIS_WCHAR* wPostData, AVIS_WCHAR* outWideBuf, int maxChars);
AVIS_WV2_API int              AVIS_CALL AvisWv2_GetLastResponseW(AVIS_WCHAR* outBuf, int maxChars);
AVIS_WV2_API int              AVIS_CALL AvisWv2_SaveCaptureW(const AVIS_WCHAR* wOutFilePath);

// DarkCom Headless Compatibility Exports
AVIS_WV2_API int              AVIS_CALL DarkCom_InitEngine(void);
AVIS_WV2_API void             AVIS_CALL DarkCom_ShutdownEngine(void);
AVIS_WV2_API int              AVIS_CALL DarkCom_ExecuteFetch(const char* url, const char* method, const char* postData, char* outBuffer, AVIS_DWORD outBufferSize);
AVIS_WV2_API int              AVIS_CALL RunHeadlessInit(void);
AVIS_WV2_API int              AVIS_CALL RunHeadlessRequest(const char* url, const char* method, const char* postData, char* outBuffer, AVIS_DWORD outBufferSize);
AVIS_WV2_API int              AVIS_CALL RunHeadlessScript(const char* jsCode, char* outBuffer, AVIS_DWORD outBufferSize);
AVIS_WV2_API void             AVIS_CALL RunHeadlessShutdown(void);

#ifdef __cplusplus
}
#endif

#endif // AVIS_WV2_H
