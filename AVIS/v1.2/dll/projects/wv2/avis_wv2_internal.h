#ifndef AVIS_WV2_INTERNAL_H
#define AVIS_WV2_INTERNAL_H

#define AVIS_WV2_EXPORTS
#include "avis_wv2.h"

#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <ole2.h>
#include <shellapi.h>
#include <wincrypt.h>
#include <WebView2.h>


typedef int              (AVIS_CALL *PFN_RootUtf8ToWide)(const char* utf8, AVIS_WCHAR* outWide, int maxChars);
typedef int              (AVIS_CALL *PFN_RootWideToUtf8)(const AVIS_WCHAR* wide, char* outUtf8, int maxBytes);
typedef void             (AVIS_CALL *PFN_TrackSetEx)(FG_NAMESPACE ns, uint64_t id, void* src, size_t size);
typedef int              (AVIS_CALL *PFN_TrackDelEx)(FG_NAMESPACE ns, uint64_t id);
typedef int              (AVIS_CALL *PFN_FioWriteAllUtf8W)(const AVIS_WCHAR* wFilePath, const char* utf8Data, uint32_t byteLen);
typedef AVIS_JSON_HANDLE (AVIS_CALL *PFN_JsonParseStringW)(const AVIS_WCHAR* wJsonText);

typedef struct {
    char*                       internalBuffer;
    char*                       responseBuffer;
    DWORD                       responseBufferSize;
    DWORD                       actualBytesWritten;
    volatile LONG               isComplete;
    volatile LONG               isNavComplete;
    volatile LONG               isEnvComplete;
    volatile LONG               isControllerComplete;
    volatile LONG               isExecComplete;
    wchar_t*                    execResultWide;
    DWORD                       execResultMaxChars;
    ICoreWebView2Environment*   webViewEnv;
    ICoreWebView2Controller*    webViewCtrl;
    ICoreWebView2*              webView;
    HWND                        hwndParent;
    int                         ownsHostHwnd;
    BOOL                        didInitOle;
    EventRegistrationToken      msgToken;
    EventRegistrationToken      navToken;
    EventRegistrationToken      newWinToken;
    AVIS_WV2_INSTANCE           state;
} AvisWv2Ctx;

typedef struct { ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandlerVtbl* lpVtbl; LONG refCount; } EnvCompletedHandler;
typedef struct { ICoreWebView2CreateCoreWebView2ControllerCompletedHandlerVtbl* lpVtbl; LONG refCount; } CtrlCompletedHandler;
typedef struct { ICoreWebView2WebMessageReceivedEventHandlerVtbl* lpVtbl; LONG refCount; } MsgReceivedHandler;
typedef struct { ICoreWebView2NavigationCompletedEventHandlerVtbl* lpVtbl; LONG refCount; } NavCompletedHandler;
typedef struct { ICoreWebView2NewWindowRequestedEventHandlerVtbl* lpVtbl; LONG refCount; } NewWindowRequestedHandler;
typedef struct { ICoreWebView2ExecuteScriptCompletedHandlerVtbl* lpVtbl; LONG refCount; } ExecCompletedHandler;

extern AvisWv2Ctx           g_Eng;
extern PFN_RootUtf8ToWide   pfnUtf8ToWide;
extern PFN_RootWideToUtf8   pfnWideToUtf8;
extern PFN_TrackSetEx       pfnTrackSetEx;
extern PFN_TrackDelEx       pfnTrackDelEx;
extern PFN_FioWriteAllUtf8W pfnFioWriteAll;
extern PFN_JsonParseStringW pfnJsonParseW;

extern ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandlerVtbl g_EnvVtbl;
extern ICoreWebView2CreateCoreWebView2ControllerCompletedHandlerVtbl  g_CtrlVtbl;
extern ICoreWebView2WebMessageReceivedEventHandlerVtbl               g_MsgVtbl;
extern ICoreWebView2NavigationCompletedEventHandlerVtbl              g_NavVtbl;
extern ICoreWebView2NewWindowRequestedEventHandlerVtbl               g_NewWinVtbl;
extern ICoreWebView2ExecuteScriptCompletedHandlerVtbl                g_ExecVtbl;

// wv2_core.c helpers
int   Wv2_TryBindExposedAvisDefs(void);
int   Wv2_WaitForExposedAvisDefs(uint32_t timeoutMs);
void  Wv2_PumpMessagesBriefly(void);
void  Wv2_SyncWebViewToTracker(void);
int   Wv2_Utf8ToWide(const char* utf8, wchar_t* outWide, int maxChars);
int   Wv2_WideToUtf8(const wchar_t* wide, char* outUtf8, int maxBytes);
DWORD Wv2_SafeBase64Decode(const wchar_t* wSrc, char* dst, DWORD dstLen);

// wv2_com.c helpers
ULONG STDMETHODCALLTYPE Wv2_GenericRelease(void* This);

#endif // AVIS_WV2_INTERNAL_H
