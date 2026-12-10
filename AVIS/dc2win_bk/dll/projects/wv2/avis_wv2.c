#define AVIS_WV2_EXPORTS
#define COBJMACROS
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <objbase.h>
#include <ole2.h>
#include <wincrypt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "WebView2.h"
#include "avis_wv2.h"

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "crypt32.lib")

typedef HRESULT (STDAPICALLTYPE *PFN_CreateCoreWebView2EnvironmentWithOptions)(
    PCWSTR browserExecutableFolder,
    PCWSTR userDataFolder,
    ICoreWebView2EnvironmentOptions* environmentOptions,
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler* environmentCreatedHandler
);

/* Dynamic SDK Imports (Tracker, FIO, JSON) */
typedef void*            (AVIS_CALL *PFN_FG_GetEx)(FG_NAMESPACE ns, uint64_t id);
typedef void             (AVIS_CALL *PFN_FG_SetEx)(FG_NAMESPACE ns, uint64_t id, void* src, size_t size);
typedef int              (AVIS_CALL *PFN_FG_DelEx)(FG_NAMESPACE ns, uint64_t id);
typedef int              (AVIS_CALL *PFN_AvisFio_WriteTextW)(const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wText);
typedef AVIS_JSON_HANDLE (AVIS_CALL *PFN_AvisJson_ParseStringW)(const AVIS_WCHAR* wJsonText);

/* ============================================================================
 * COM Handler Structs (Pure C WebView2.h Vtables)
 * ============================================================================ */

typedef struct {
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandlerVtbl* lpVtbl;
    LONG refCount;
} EnvCompletedHandler;

typedef struct {
    ICoreWebView2CreateCoreWebView2ControllerCompletedHandlerVtbl* lpVtbl;
    LONG refCount;
} CtrlCompletedHandler;

typedef struct {
    ICoreWebView2WebMessageReceivedEventHandlerVtbl* lpVtbl;
    LONG refCount;
} MsgReceivedHandler;

typedef struct {
    ICoreWebView2NavigationCompletedEventHandlerVtbl* lpVtbl;
    LONG refCount;
} NavCompletedHandler;

typedef struct {
    ICoreWebView2ExecuteScriptCompletedHandlerVtbl* lpVtbl;
    LONG refCount;
} ExecCompletedHandler;

/* ============================================================================
 * Headless Engine Context & Tracker Sync
 * ============================================================================ */

typedef struct {
    ICoreWebView2Environment* webViewEnv;
    ICoreWebView2Controller*  webViewCtrl;
    ICoreWebView2*            webView;
    HWND                      hwndParent;
    EventRegistrationToken    msgToken;
    EventRegistrationToken    navToken;

    volatile LONG             isEnvComplete;
    volatile LONG             isControllerComplete;
    volatile LONG             isNavComplete;
    volatile LONG             isScriptComplete;
    volatile LONG             isMsgComplete;

    int                       rawBase64Mode;
    char*                     rawOutBuffer;
    DWORD                     rawOutBufferSize;
    DWORD                     rawBytesWritten;

    AVIS_WCHAR*               lastResponseW;
    AVIS_WCHAR*               lastScriptJsonW;
    AVIS_WCHAR*               lastWebMsgW;
} HeadlessCtx;

static HMODULE          g_hSelfDll     = NULL;
static HMODULE          g_hWv2Loader   = NULL;
static PFN_CreateCoreWebView2EnvironmentWithOptions pfnCreateEnv = NULL;

static PFN_FG_GetEx              pfnFgGetEx    = NULL;
static PFN_FG_SetEx              pfnFgSetEx    = NULL;
static PFN_FG_DelEx              pfnFgDelEx    = NULL;
static PFN_AvisFio_WriteTextW    pfnFioWriteW  = NULL;
static PFN_AvisJson_ParseStringW pfnJsonParseW = NULL;

static HeadlessCtx       g_Eng       = { 0 };
static AVIS_WV2_INSTANCE g_localInst = { 0 };

static HMODULE GetSiblingModule(const wchar_t* name) {
    HMODULE h = GetModuleHandleW(name);
    if (h) return h;
    if (g_hSelfDll) {
        wchar_t path[MAX_PATH] = { 0 };
        if (GetModuleFileNameW(g_hSelfDll, path, MAX_PATH)) {
            wchar_t* slash = wcsrchr(path, L'\\');
            if (slash) {
                wcscpy_s(slash + 1, MAX_PATH - (slash + 1 - path), name);
                h = GetModuleHandleW(path);
                if (!h) h = LoadLibraryExW(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
                if (h) return h;
            }
        }
    }
    return LoadLibraryW(name);
}

static void BindOptionalSdkExports(void) {
    if (!pfnFgSetEx) {
        HMODULE hTrack = GetSiblingModule(L"avis_tracker.dll");
        if (hTrack) {
            pfnFgGetEx = (PFN_FG_GetEx)GetProcAddress(hTrack, "_FG_GetEx");
            pfnFgSetEx = (PFN_FG_SetEx)GetProcAddress(hTrack, "_FG_SetEx");
            pfnFgDelEx = (PFN_FG_DelEx)GetProcAddress(hTrack, "_FG_DelEx");
        }
    }
    if (!pfnFioWriteW) {
        HMODULE hFio = GetSiblingModule(L"avis_fio.dll");
        if (hFio) {
            pfnFioWriteW = (PFN_AvisFio_WriteTextW)GetProcAddress(hFio, "AvisFio_WriteTextW");
        }
    }
    if (!pfnJsonParseW) {
        HMODULE hJson = GetSiblingModule(L"avis_json.dll");
        if (hJson) {
            pfnJsonParseW = (PFN_AvisJson_ParseStringW)GetProcAddress(hJson, "AvisJson_ParseStringW");
        }
    }
}

static AVIS_WV2_INSTANCE* GetInstance(void) {
    BindOptionalSdkExports();
    if (pfnFgGetEx && pfnFgSetEx) {
        AVIS_WV2_INSTANCE* tracked = (AVIS_WV2_INSTANCE*)pfnFgGetEx(FG_NS_USER, AVIS_WV2_INSTANCE_KEY);
        if (!tracked) {
            pfnFgSetEx(FG_NS_USER, AVIS_WV2_INSTANCE_KEY, &g_localInst, sizeof(AVIS_WV2_INSTANCE));
            tracked = (AVIS_WV2_INSTANCE*)pfnFgGetEx(FG_NS_USER, AVIS_WV2_INSTANCE_KEY);
        }
        if (tracked) return tracked;
    }
    return &g_localInst;
}

static void SyncInstance(AVIS_WV2_INSTANCE* inst) {
    if (!inst) return;
    if (inst != &g_localInst) {
        g_localInst = *inst;
    } else if (pfnFgSetEx) {
        pfnFgSetEx(FG_NS_USER, AVIS_WV2_INSTANCE_KEY, &g_localInst, sizeof(AVIS_WV2_INSTANCE));
    }
}

static int EnsureWebView2Loader(void) {
    if (g_hWv2Loader && pfnCreateEnv) return 1;
    g_hWv2Loader = GetSiblingModule(L"WebView2Loader.dll");
    if (!g_hWv2Loader) return 0;

    pfnCreateEnv = (PFN_CreateCoreWebView2EnvironmentWithOptions)GetProcAddress(
        g_hWv2Loader, "CreateCoreWebView2EnvironmentWithOptions"
    );
    return (pfnCreateEnv != NULL) ? 1 : 0;
}

static void EnsureBuffers(void) {
    if (!g_Eng.lastResponseW)   g_Eng.lastResponseW   = (AVIS_WCHAR*)calloc(AVIS_WV2_MAX_BUF, sizeof(AVIS_WCHAR));
    if (!g_Eng.lastScriptJsonW) g_Eng.lastScriptJsonW = (AVIS_WCHAR*)calloc(AVIS_WV2_MAX_BUF, sizeof(AVIS_WCHAR));
    if (!g_Eng.lastWebMsgW)     g_Eng.lastWebMsgW     = (AVIS_WCHAR*)calloc(AVIS_WV2_MAX_BUF, sizeof(AVIS_WCHAR));
}

static int WaitWithPump(volatile LONG* flag, uint32_t timeoutMs) {
    LONG zero = 0;
    DWORD start = GetTickCount();
    DWORD limit = (timeoutMs > 0) ? timeoutMs : 15000;

    while (!InterlockedOr(flag, zero)) {
        MSG msg;
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if ((GetTickCount() - start) >= limit) {
            return 0;
        }
        Sleep(5);
    }
    return 1;
}

static DWORD SafeBase64Decode(const wchar_t* wSrc, char* dst, DWORD dstLen) {
    if (!wSrc || !dst || dstLen == 0) return 0;
    DWORD wLen = (DWORD)wcslen(wSrc);
    if (wLen == 0) return 0;

    char* b64 = (char*)malloc((size_t)wLen + 1);
    if (!b64) return 0;
    WideCharToMultiByte(CP_ACP, 0, wSrc, -1, b64, (int)wLen + 1, NULL, NULL);

    DWORD decodedSize = dstLen;
    if (!CryptStringToBinaryA(b64, 0, CRYPT_STRING_BASE64, (BYTE*)dst, &decodedSize, NULL, NULL)) {
        decodedSize = 0;
    }

    free(b64);
    return decodedSize;
}

static int UnquoteJsonStringW(const wchar_t* jsonStr, wchar_t* outBuf, int maxChars) {
    if (!outBuf || maxChars <= 0) return 0;
    outBuf[0] = 0;
    if (!jsonStr) return 0;

    size_t len = wcslen(jsonStr);
    if (len < 2 || jsonStr[0] != L'"' || jsonStr[len - 1] != L'"') {
        wcsncpy_s(outBuf, (size_t)maxChars, jsonStr, _TRUNCATE);
        return (int)wcslen(outBuf);
    }

    int outPos = 0;
    for (size_t i = 1; i + 1 < len && outPos < maxChars - 1; i++) {
        wchar_t c = jsonStr[i];
        if (c == L'\\' && i + 2 < len) {
            wchar_t esc = jsonStr[++i];
            switch (esc) {
                case L'"':  outBuf[outPos++] = L'"'; break;
                case L'\\': outBuf[outPos++] = L'\\'; break;
                case L'/':  outBuf[outPos++] = L'/'; break;
                case L'b':  outBuf[outPos++] = L'\b'; break;
                case L'f':  outBuf[outPos++] = L'\f'; break;
                case L'n':  outBuf[outPos++] = L'\n'; break;
                case L'r':  outBuf[outPos++] = L'\r'; break;
                case L't':  outBuf[outPos++] = L'\t'; break;
                case L'u': {
                    if (i + 4 < len - 1) {
                        wchar_t hex[5] = { jsonStr[i+1], jsonStr[i+2], jsonStr[i+3], jsonStr[i+4], 0 };
                        outBuf[outPos++] = (wchar_t)wcstoul(hex, NULL, 16);
                        i += 4;
                    }
                    break;
                }
                default: outBuf[outPos++] = esc; break;
            }
        } else {
            outBuf[outPos++] = c;
        }
    }
    outBuf[outPos] = 0;
    return outPos;
}

static void EscapeJsSingleQuotedW(const wchar_t* src, wchar_t* dst, size_t maxChars) {
    if (!dst || maxChars == 0) return;
    dst[0] = 0;
    if (!src) return;

    size_t pos = 0;
    for (size_t i = 0; src[i] != 0 && pos + 6 < maxChars; i++) {
        wchar_t c = src[i];
        switch (c) {
            case L'\'': dst[pos++] = L'\\'; dst[pos++] = L'\''; break;
            case L'\\': dst[pos++] = L'\\'; dst[pos++] = L'\\'; break;
            case L'\r': dst[pos++] = L'\\'; dst[pos++] = L'r';  break;
            case L'\n': dst[pos++] = L'\\'; dst[pos++] = L'n';  break;
            default:    dst[pos++] = c; break;
        }
    }
    dst[pos] = 0;
}

/* ============================================================================
 * COM Callbacks (Explicit STDMETHODCALLTYPE + Correct Slot 0 QueryInterface)
 * ============================================================================ */

static HRESULT STDMETHODCALLTYPE Env_QueryInterface(
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler* This, REFIID riid, void** ppvObject)
{
    if (!ppvObject) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) ||
        IsEqualIID(riid, &IID_ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler)) {
        *ppvObject = This;
        This->lpVtbl->AddRef(This);
        return S_OK;
    }
    *ppvObject = NULL;
    return E_NOINTERFACE;
}

static HRESULT STDMETHODCALLTYPE Ctrl_QueryInterface(
    ICoreWebView2CreateCoreWebView2ControllerCompletedHandler* This, REFIID riid, void** ppvObject)
{
    if (!ppvObject) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) ||
        IsEqualIID(riid, &IID_ICoreWebView2CreateCoreWebView2ControllerCompletedHandler)) {
        *ppvObject = This;
        This->lpVtbl->AddRef(This);
        return S_OK;
    }
    *ppvObject = NULL;
    return E_NOINTERFACE;
}

static HRESULT STDMETHODCALLTYPE Msg_QueryInterface(
    ICoreWebView2WebMessageReceivedEventHandler* This, REFIID riid, void** ppvObject)
{
    if (!ppvObject) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) ||
        IsEqualIID(riid, &IID_ICoreWebView2WebMessageReceivedEventHandler)) {
        *ppvObject = This;
        This->lpVtbl->AddRef(This);
        return S_OK;
    }
    *ppvObject = NULL;
    return E_NOINTERFACE;
}

static HRESULT STDMETHODCALLTYPE Nav_QueryInterface(
    ICoreWebView2NavigationCompletedEventHandler* This, REFIID riid, void** ppvObject)
{
    if (!ppvObject) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) ||
        IsEqualIID(riid, &IID_ICoreWebView2NavigationCompletedEventHandler)) {
        *ppvObject = This;
        This->lpVtbl->AddRef(This);
        return S_OK;
    }
    *ppvObject = NULL;
    return E_NOINTERFACE;
}

static HRESULT STDMETHODCALLTYPE Exec_QueryInterface(
    ICoreWebView2ExecuteScriptCompletedHandler* This, REFIID riid, void** ppvObject)
{
    if (!ppvObject) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) ||
        IsEqualIID(riid, &IID_ICoreWebView2ExecuteScriptCompletedHandler)) {
        *ppvObject = This;
        This->lpVtbl->AddRef(This);
        return S_OK;
    }
    *ppvObject = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE Generic_AddRef(void* This) {
    return (ULONG)InterlockedIncrement(&((EnvCompletedHandler*)This)->refCount);
}

static ULONG STDMETHODCALLTYPE Generic_Release(void* This) {
    LONG val = InterlockedDecrement(&((EnvCompletedHandler*)This)->refCount);
    if (val == 0) free(This);
    return (ULONG)val;
}

static HRESULT STDMETHODCALLTYPE Env_Completed(
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler* This,
    HRESULT result,
    ICoreWebView2Environment* env)
{
    (void)This;
    if (SUCCEEDED(result) && env) {
        g_Eng.webViewEnv = env;
        ICoreWebView2Environment_AddRef(env);
    }
    InterlockedExchange(&g_Eng.isEnvComplete, 1);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE Ctrl_Completed(
    ICoreWebView2CreateCoreWebView2ControllerCompletedHandler* This,
    HRESULT result,
    ICoreWebView2Controller* ctrl)
{
    (void)This;
    if (SUCCEEDED(result) && ctrl) {
        g_Eng.webViewCtrl = ctrl;
        ICoreWebView2Controller_AddRef(ctrl);
        ICoreWebView2Controller_put_IsVisible(ctrl, FALSE);
        ICoreWebView2Controller_get_CoreWebView2(ctrl, &g_Eng.webView);
    }
    InterlockedExchange(&g_Eng.isControllerComplete, 1);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE Msg_Received(
    ICoreWebView2WebMessageReceivedEventHandler* This,
    ICoreWebView2* sender,
    ICoreWebView2WebMessageReceivedEventArgs* args)
{
    (void)This;
    (void)sender;
    LPWSTR msgStr = NULL;
    if (SUCCEEDED(ICoreWebView2WebMessageReceivedEventArgs_TryGetWebMessageAsString(args, &msgStr)) && msgStr) {
        EnsureBuffers();
        if (g_Eng.lastWebMsgW) {
            wcsncpy_s(g_Eng.lastWebMsgW, AVIS_WV2_MAX_BUF, msgStr, _TRUNCATE);
        }

        if (g_Eng.rawBase64Mode) {
            if (g_Eng.rawOutBuffer && g_Eng.rawOutBufferSize > 0) {
                if (wcsncmp(msgStr, L"ERROR:", 6) == 0) {
                    WideCharToMultiByte(CP_UTF8, 0, msgStr, -1, g_Eng.rawOutBuffer, (int)g_Eng.rawOutBufferSize, NULL, NULL);
                    g_Eng.rawBytesWritten = (DWORD)strlen(g_Eng.rawOutBuffer);
                } else {
                    g_Eng.rawBytesWritten = SafeBase64Decode(msgStr, g_Eng.rawOutBuffer, g_Eng.rawOutBufferSize);
                }
            }
        } else if (g_Eng.lastResponseW) {
            wcsncpy_s(g_Eng.lastResponseW, AVIS_WV2_MAX_BUF, msgStr, _TRUNCATE);
        }

        InterlockedExchange(&g_Eng.isMsgComplete, 1);
        CoTaskMemFree(msgStr);
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE Nav_Completed(
    ICoreWebView2NavigationCompletedEventHandler* This,
    ICoreWebView2* sender,
    ICoreWebView2NavigationCompletedEventArgs* args)
{
    (void)This;
    (void)sender;
    (void)args;
    AVIS_WV2_INSTANCE* inst = GetInstance();
    inst->isNavigating = 0;
    inst->navCount++;
    SyncInstance(inst);
    InterlockedExchange(&g_Eng.isNavComplete, 1);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE Exec_Completed(
    ICoreWebView2ExecuteScriptCompletedHandler* This,
    HRESULT result,
    LPCWSTR resultObjectAsJson)
{
    (void)This;
    EnsureBuffers();
    if (g_Eng.lastScriptJsonW) {
        g_Eng.lastScriptJsonW[0] = 0;
        if (SUCCEEDED(result) && resultObjectAsJson) {
            wcsncpy_s(g_Eng.lastScriptJsonW, AVIS_WV2_MAX_BUF, resultObjectAsJson, _TRUNCATE);
        }
    }
    InterlockedExchange(&g_Eng.isScriptComplete, 1);
    return S_OK;
}

static ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandlerVtbl envVtbl = {
    Env_QueryInterface, Generic_AddRef, Generic_Release, Env_Completed
};
static ICoreWebView2CreateCoreWebView2ControllerCompletedHandlerVtbl ctrlVtbl = {
    Ctrl_QueryInterface, Generic_AddRef, Generic_Release, Ctrl_Completed
};
static ICoreWebView2WebMessageReceivedEventHandlerVtbl msgVtbl = {
    Msg_QueryInterface, Generic_AddRef, Generic_Release, Msg_Received
};
static ICoreWebView2NavigationCompletedEventHandlerVtbl navVtbl = {
    Nav_QueryInterface, Generic_AddRef, Generic_Release, Nav_Completed
};
static ICoreWebView2ExecuteScriptCompletedHandlerVtbl execVtbl = {
    Exec_QueryInterface, Generic_AddRef, Generic_Release, Exec_Completed
};

/* ============================================================================
 * AVIS Wide-String API
 * ============================================================================ */

AVIS_WV2_API int AVIS_CALL AvisWv2_IsReady(void) {
    return EnsureWebView2Loader();
}

AVIS_WV2_API int AVIS_CALL AvisWv2_InitW(const AVIS_WCHAR* wUserDataDir) {
    if (g_Eng.webView) return 1;
    if (!EnsureWebView2Loader()) return 0;

    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) return 0;

    EnsureBuffers();

    AVIS_WV2_INSTANCE* inst = GetInstance();
    ZeroMemory(inst, sizeof(AVIS_WV2_INSTANCE));

    if (wUserDataDir && *wUserDataDir) {
        wcsncpy_s(inst->cacheDir, 260, wUserDataDir, _TRUNCATE);
    } else {
        wchar_t tempPath[MAX_PATH] = { 0 };
        GetTempPathW(MAX_PATH, tempPath);
        swprintf_s(inst->cacheDir, 260, L"%sAvisWv2_Cache_%lu", tempPath, GetCurrentProcessId());
    }

    InterlockedExchange(&g_Eng.isEnvComplete, 0);
    InterlockedExchange(&g_Eng.isControllerComplete, 0);

    EnvCompletedHandler* envHandler = (EnvCompletedHandler*)calloc(1, sizeof(EnvCompletedHandler));
    if (!envHandler) return 0;
    envHandler->lpVtbl   = &envVtbl;
    envHandler->refCount = 1;

    hr = pfnCreateEnv(NULL, inst->cacheDir, NULL,
        (ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*)envHandler);
    if (FAILED(hr)) {
        free(envHandler);
        return 0;
    }

    if (!WaitWithPump(&g_Eng.isEnvComplete, 15000) || !g_Eng.webViewEnv) {
        return 0;
    }

    g_Eng.hwndParent = CreateWindowExW(
        0, L"STATIC", L"AvisWv2_HeadlessHost",
        WS_OVERLAPPED, 0, 0, 0, 0,
        NULL, NULL, NULL, NULL
    );

    CtrlCompletedHandler* ctrlHandler = (CtrlCompletedHandler*)calloc(1, sizeof(CtrlCompletedHandler));
    if (!ctrlHandler) {
        AvisWv2_Shutdown();
        return 0;
    }
    ctrlHandler->lpVtbl   = &ctrlVtbl;
    ctrlHandler->refCount = 1;

    hr = ICoreWebView2Environment_CreateCoreWebView2Controller(
        g_Eng.webViewEnv, g_Eng.hwndParent,
        (ICoreWebView2CreateCoreWebView2ControllerCompletedHandler*)ctrlHandler
    );
    if (FAILED(hr)) {
        free(ctrlHandler);
        AvisWv2_Shutdown();
        return 0;
    }

    if (!WaitWithPump(&g_Eng.isControllerComplete, 15000) || !g_Eng.webView) {
        AvisWv2_Shutdown();
        return 0;
    }

    MsgReceivedHandler* msgHandler = (MsgReceivedHandler*)calloc(1, sizeof(MsgReceivedHandler));
    if (msgHandler) {
        msgHandler->lpVtbl   = &msgVtbl;
        msgHandler->refCount = 1;
        ICoreWebView2_add_WebMessageReceived(
            g_Eng.webView, (ICoreWebView2WebMessageReceivedEventHandler*)msgHandler, &g_Eng.msgToken);
    }

    NavCompletedHandler* navHandler = (NavCompletedHandler*)calloc(1, sizeof(NavCompletedHandler));
    if (navHandler) {
        navHandler->lpVtbl   = &navVtbl;
        navHandler->refCount = 1;
        ICoreWebView2_add_NavigationCompleted(
            g_Eng.webView, (ICoreWebView2NavigationCompletedEventHandler*)navHandler, &g_Eng.navToken);
    }

    inst->isInitialized = 1;
    inst->hwndHost      = (uint64_t)(uintptr_t)g_Eng.hwndParent;
    inst->pWebViewEnv   = (uint64_t)(uintptr_t)g_Eng.webViewEnv;
    inst->pWebViewCtrl  = (uint64_t)(uintptr_t)g_Eng.webViewCtrl;
    inst->pWebView      = (uint64_t)(uintptr_t)g_Eng.webView;
    SyncInstance(inst);

    return 1;
}

AVIS_WV2_API void AVIS_CALL AvisWv2_Shutdown(void) {
    if (g_Eng.webView) {
        if (g_Eng.msgToken.value != 0) {
            ICoreWebView2_remove_WebMessageReceived(g_Eng.webView, g_Eng.msgToken);
            g_Eng.msgToken.value = 0;
        }
        if (g_Eng.navToken.value != 0) {
            ICoreWebView2_remove_NavigationCompleted(g_Eng.webView, g_Eng.navToken);
            g_Eng.navToken.value = 0;
        }
        ICoreWebView2_Release(g_Eng.webView);
        g_Eng.webView = NULL;
    }
    if (g_Eng.webViewCtrl) {
        ICoreWebView2Controller_Close(g_Eng.webViewCtrl);
        for (int i = 0; i < 20; i++) {
            MSG msg;
            while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            Sleep(5);
        }
        ICoreWebView2Controller_Release(g_Eng.webViewCtrl);
        g_Eng.webViewCtrl = NULL;
    }
    if (g_Eng.webViewEnv) {
        ICoreWebView2Environment_Release(g_Eng.webViewEnv);
        g_Eng.webViewEnv = NULL;
    }
    if (g_Eng.hwndParent) {
        DestroyWindow(g_Eng.hwndParent);
        g_Eng.hwndParent = NULL;
    }

    AVIS_WV2_INSTANCE* inst = GetInstance();
    ZeroMemory(inst, sizeof(AVIS_WV2_INSTANCE));
    SyncInstance(inst);
    if (pfnFgDelEx) pfnFgDelEx(FG_NS_USER, AVIS_WV2_INSTANCE_KEY);

    CoUninitialize();
}

AVIS_WV2_API AVIS_HANDLE AVIS_CALL AvisWv2_GetHostHwnd(void) {
    return (AVIS_HANDLE)g_Eng.hwndParent;
}

static void CaptureDomToLastResponse(uint32_t timeoutMs) {
    EnsureBuffers();
    if (!g_Eng.lastResponseW) return;
    g_Eng.lastResponseW[0] = 0;

    if (AvisWv2_ExecScriptW(L"document.documentElement.outerHTML", NULL, 0, timeoutMs) && g_Eng.lastScriptJsonW) {
        int chars = UnquoteJsonStringW(g_Eng.lastScriptJsonW, g_Eng.lastResponseW, AVIS_WV2_MAX_BUF);
        AVIS_WV2_INSTANCE* inst = GetInstance();
        inst->lastBytesWritten = (uint32_t)(chars * sizeof(AVIS_WCHAR));
        SyncInstance(inst);
    }
}

AVIS_WV2_API int AVIS_CALL AvisWv2_NavigateW(const AVIS_WCHAR* wUrl, uint32_t timeoutMs) {
    if (!wUrl || !*wUrl) return 0;
    if (!AvisWv2_InitW(NULL)) return 0;

    AVIS_WV2_INSTANCE* inst = GetInstance();
    wcsncpy_s(inst->currentUrl, 512, wUrl, _TRUNCATE);
    inst->isNavigating = 1;
    SyncInstance(inst);

    InterlockedExchange(&g_Eng.isNavComplete, 0);
    if (FAILED(ICoreWebView2_Navigate(g_Eng.webView, wUrl))) {
        inst->isNavigating = 0;
        SyncInstance(inst);
        return 0;
    }

    if (!WaitWithPump(&g_Eng.isNavComplete, timeoutMs)) {
        inst->isNavigating = 0;
        SyncInstance(inst);
        return 0;
    }

    CaptureDomToLastResponse(timeoutMs);
    return 1;
}

AVIS_WV2_API int AVIS_CALL AvisWv2_NavigateHtmlW(const AVIS_WCHAR* wHtml, uint32_t timeoutMs) {
    if (!wHtml) return 0;
    if (!AvisWv2_InitW(NULL)) return 0;

    AVIS_WV2_INSTANCE* inst = GetInstance();
    wcscpy_s(inst->currentUrl, 512, L"about:blank");
    inst->isNavigating = 1;
    SyncInstance(inst);

    InterlockedExchange(&g_Eng.isNavComplete, 0);
    if (FAILED(ICoreWebView2_NavigateToString(g_Eng.webView, wHtml))) {
        inst->isNavigating = 0;
        SyncInstance(inst);
        return 0;
    }

    if (!WaitWithPump(&g_Eng.isNavComplete, timeoutMs)) {
        inst->isNavigating = 0;
        SyncInstance(inst);
        return 0;
    }

    CaptureDomToLastResponse(timeoutMs);
    return 1;
}

AVIS_WV2_API int AVIS_CALL AvisWv2_ExecScriptW(const AVIS_WCHAR* wJsCode, AVIS_WCHAR* outResultBuf, int maxChars, uint32_t timeoutMs) {
    if (outResultBuf && maxChars > 0) outResultBuf[0] = 0;
    if (!wJsCode || !*wJsCode) return 0;
    if (!AvisWv2_InitW(NULL)) return 0;

    EnsureBuffers();
    InterlockedExchange(&g_Eng.isScriptComplete, 0);

    ExecCompletedHandler* execHandler = (ExecCompletedHandler*)calloc(1, sizeof(ExecCompletedHandler));
    if (!execHandler) return 0;
    execHandler->lpVtbl   = &execVtbl;
    execHandler->refCount = 1;

    HRESULT hr = ICoreWebView2_ExecuteScript(
        g_Eng.webView, wJsCode, (ICoreWebView2ExecuteScriptCompletedHandler*)execHandler);
    if (FAILED(hr)) {
        free(execHandler);
        return 0;
    }

    if (!WaitWithPump(&g_Eng.isScriptComplete, timeoutMs)) {
        return 0;
    }

    if (outResultBuf && maxChars > 0 && g_Eng.lastScriptJsonW) {
        wcsncpy_s(outResultBuf, (size_t)maxChars, g_Eng.lastScriptJsonW, _TRUNCATE);
        return (int)wcslen(outResultBuf);
    }
    return 1;
}

AVIS_WV2_API int AVIS_CALL AvisWv2_WaitWebMessageW(AVIS_WCHAR* outMsgBuf, int maxChars, uint32_t timeoutMs) {
    if (!outMsgBuf || maxChars <= 0) return 0;
    outMsgBuf[0] = 0;
    EnsureBuffers();

    if (!WaitWithPump(&g_Eng.isMsgComplete, timeoutMs)) {
        return 0;
    }

    InterlockedExchange(&g_Eng.isMsgComplete, 0);
    if (g_Eng.lastWebMsgW) {
        wcsncpy_s(outMsgBuf, (size_t)maxChars, g_Eng.lastWebMsgW, _TRUNCATE);
        return (int)wcslen(outMsgBuf);
    }
    return 0;
}

AVIS_WV2_API int AVIS_CALL AvisWv2_FetchW(const AVIS_WCHAR* wUrl, const AVIS_WCHAR* wMethod, const AVIS_WCHAR* wPostData, AVIS_WCHAR* outWideBuf, int maxChars) {
    if (outWideBuf && maxChars > 0) outWideBuf[0] = 0;
    if (!wUrl || !*wUrl) return 0;
    if (!AvisWv2_InitW(NULL)) return 0;

    if (!wMethod || !*wMethod || _wcsicmp(wMethod, L"GET") == 0) {
        if (!AvisWv2_NavigateW(wUrl, 15000)) return 0;
        return outWideBuf ? AvisWv2_GetLastResponseW(outWideBuf, maxChars) : 1;
    }

    wchar_t escUrl[4096] = { 0 };
    wchar_t escMethod[64] = { 0 };
    wchar_t escBody[16384] = { 0 };
    EscapeJsSingleQuotedW(wUrl, escUrl, 4096);
    EscapeJsSingleQuotedW(wMethod, escMethod, 64);
    if (wPostData && *wPostData) {
        EscapeJsSingleQuotedW(wPostData, escBody, 16384);
    }

    wchar_t* js = (wchar_t*)calloc(32768, sizeof(wchar_t));
    if (!js) return 0;

    swprintf_s(js, 32768,
        L"(async function() {"
        L"  try {"
        L"    let res = await fetch('%ls', { method: '%ls', headers: { 'Content-Type': 'application/x-www-form-urlencoded' }%ls%ls%ls, redirect: 'follow' });"
        L"    let txt = await res.text();"
        L"    window.chrome.webview.postMessage(txt);"
        L"  } catch(e) { window.chrome.webview.postMessage('ERROR: ' + e.toString()); }"
        L"})();",
        escUrl, escMethod,
        (wPostData && *wPostData) ? L", body: '" : L"",
        (wPostData && *wPostData) ? escBody : L"",
        (wPostData && *wPostData) ? L"'" : L""
    );

    g_Eng.rawBase64Mode = 0;
    InterlockedExchange(&g_Eng.isMsgComplete, 0);
    AvisWv2_ExecScriptW(js, NULL, 0, 5000);
    free(js);

    if (!WaitWithPump(&g_Eng.isMsgComplete, 15000)) {
        return 0;
    }

    AVIS_WV2_INSTANCE* inst = GetInstance();
    inst->lastBytesWritten = g_Eng.lastResponseW ? (uint32_t)(wcslen(g_Eng.lastResponseW) * sizeof(AVIS_WCHAR)) : 0;
    SyncInstance(inst);

    if (outWideBuf && maxChars > 0) {
        return AvisWv2_GetLastResponseW(outWideBuf, maxChars);
    }
    return 1;
}

AVIS_WV2_API int AVIS_CALL AvisWv2_GetLastResponseW(AVIS_WCHAR* outBuf, int maxChars) {
    if (!outBuf || maxChars <= 0) return 0;
    outBuf[0] = 0;
    if (!g_Eng.lastResponseW) return 0;
    wcsncpy_s(outBuf, (size_t)maxChars, g_Eng.lastResponseW, _TRUNCATE);
    return (int)wcslen(outBuf);
}

AVIS_WV2_API int AVIS_CALL AvisWv2_SaveCaptureW(const AVIS_WCHAR* wOutFilePath) {
    if (!wOutFilePath || !*wOutFilePath || !g_Eng.lastResponseW) return 0;
    BindOptionalSdkExports();

    if (pfnFioWriteW) {
        return pfnFioWriteW(wOutFilePath, g_Eng.lastResponseW);
    }

    FILE* fp = NULL;
    if (_wfopen_s(&fp, wOutFilePath, L"wb") != 0 || !fp) return 0;
    int bytes = WideCharToMultiByte(CP_UTF8, 0, g_Eng.lastResponseW, -1, NULL, 0, NULL, NULL);
    if (bytes > 1) {
        char* utf8 = (char*)calloc((size_t)bytes, 1);
        if (utf8) {
            WideCharToMultiByte(CP_UTF8, 0, g_Eng.lastResponseW, -1, utf8, bytes, NULL, NULL);
            fwrite(utf8, 1, (size_t)(bytes - 1), fp);
            free(utf8);
        }
    }
    fclose(fp);
    return 1;
}

AVIS_WV2_API AVIS_JSON_HANDLE AVIS_CALL AvisWv2_EvalToJsonW(const AVIS_WCHAR* wJsCode, uint32_t timeoutMs) {
    BindOptionalSdkExports();
    if (!pfnJsonParseW) return 0;

    AVIS_WCHAR* buf = (AVIS_WCHAR*)calloc(65536, sizeof(AVIS_WCHAR));
    if (!buf) return 0;

    AVIS_JSON_HANDLE hJson = 0;
    if (AvisWv2_ExecScriptW(wJsCode, buf, 65536, timeoutMs) > 0) {
        hJson = pfnJsonParseW(buf);
    }
    free(buf);
    return hJson;
}

AVIS_WV2_API int AVIS_CALL AvisWv2_PushResponseToHwnd(AVIS_HANDLE targetHwnd) {
    if (!targetHwnd || !g_Eng.lastResponseW) return 0;
    return SetWindowTextW((HWND)targetHwnd, g_Eng.lastResponseW) ? 1 : 0;
}

/* ============================================================================
 * DarkCom Headless Compatibility Exports (Binary Base64 Fetch + Custom Header)
 * ============================================================================ */

AVIS_WV2_API int AVIS_CALL DarkCom_InitEngine(void) {
    return AvisWv2_InitW(NULL);
}

AVIS_WV2_API void AVIS_CALL DarkCom_ShutdownEngine(void) {
    AvisWv2_Shutdown();
}

AVIS_WV2_API int AVIS_CALL DarkCom_ExecuteFetch(
    const char* url, const char* method, const char* postData, char* outBuffer, AVIS_DWORD outBufferSize)
{
    if (!g_Eng.webView) {
        if (!DarkCom_InitEngine()) return -1;
    }

    g_Eng.rawBase64Mode    = 1;
    g_Eng.rawOutBuffer     = outBuffer;
    g_Eng.rawOutBufferSize = outBufferSize;
    g_Eng.rawBytesWritten  = 0;
    if (outBuffer && outBufferSize > 0) outBuffer[0] = '\0';

    wchar_t wUrl[2048] = { 0 };
    MultiByteToWideChar(CP_UTF8, 0, url ? url : "", -1, wUrl, 2048);

    LPWSTR currentSource = NULL;
    ICoreWebView2_get_Source(g_Eng.webView, &currentSource);
    if (!currentSource || wcscmp(currentSource, wUrl) != 0) {
        InterlockedExchange(&g_Eng.isNavComplete, 0);
        ICoreWebView2_Navigate(g_Eng.webView, wUrl);
        WaitWithPump(&g_Eng.isNavComplete, 8000);
    }
    if (currentSource) CoTaskMemFree(currentSource);

    InterlockedExchange(&g_Eng.isMsgComplete, 0);

    wchar_t* jsScript = (wchar_t*)malloc(32768 * sizeof(wchar_t));
    if (!jsScript) {
        g_Eng.rawBase64Mode = 0;
        return -1;
    }

    const char* safeMethod = (method && *method) ? method : "GET";
    int hasBody = (postData && _stricmp(safeMethod, "GET") != 0 && _stricmp(safeMethod, "HEAD") != 0);

    const wchar_t* fetchTmpl =
        L"(async function() {"
        L"  try {"
        L"    let res = await fetch('%ls', { method: '%S'%ls%ls, redirect: 'follow' });"
        L"    if (!res.ok) { window.chrome.webview.postMessage('ERROR: HTTP status ' + res.status); return; }"
        L"    let buf = await res.arrayBuffer();"
        L"    let bytes = new Uint8Array(buf);"
        L"    let CHUNK = 0x8000;"
        L"    let binary = '';"
        L"    for (let i = 0; i < bytes.length; i += CHUNK) {"
        L"      let chunk = bytes.subarray(i, Math.min(i + CHUNK, bytes.length));"
        L"      binary += String.fromCharCode.apply(null, chunk);"
        L"    }"
        L"    window.chrome.webview.postMessage(btoa(binary));"
        L"  } catch(e) { window.chrome.webview.postMessage('ERROR:' + e.toString()); }"
        L"})();";

    wchar_t escUrl[4096] = { 0 };
    EscapeJsSingleQuotedW(wUrl, escUrl, 4096);

    wchar_t optHeaders[1024] = L", headers: { 'Content-Type': 'application/x-www-form-urlencoded' }";
    char envHeader[512] = { 0 };
    DWORD envLen = GetEnvironmentVariableA("DC2_CUSTOM_HEADER", envHeader, sizeof(envHeader));
    if (envLen > 0) {
        wchar_t wEnv[512] = { 0 };
        wchar_t escEnv[1024] = { 0 };
        MultiByteToWideChar(CP_UTF8, 0, envHeader, -1, wEnv, 512);
        EscapeJsSingleQuotedW(wEnv, escEnv, 1024);
        swprintf_s(optHeaders, 1024,
            L", headers: { 'api-key': '%ls', 'Content-Type': 'application/x-www-form-urlencoded' }", escEnv);
    }

    wchar_t optBody[16384] = L"";
    if (hasBody && postData) {
        wchar_t wPost[8192] = { 0 };
        wchar_t escPost[16384] = { 0 };
        MultiByteToWideChar(CP_UTF8, 0, postData, -1, wPost, 8192);
        EscapeJsSingleQuotedW(wPost, escPost, 16384);
        swprintf_s(optBody, 16384, L", body: '%ls'", escPost);
    }

    swprintf_s(jsScript, 32768, fetchTmpl, escUrl, safeMethod, optHeaders, optBody);

    ExecCompletedHandler* execHandler = (ExecCompletedHandler*)calloc(1, sizeof(ExecCompletedHandler));
    if (execHandler) {
        execHandler->lpVtbl   = &execVtbl;
        execHandler->refCount = 1;
        ICoreWebView2_ExecuteScript(
            g_Eng.webView, jsScript, (ICoreWebView2ExecuteScriptCompletedHandler*)execHandler);
    }
    free(jsScript);

    WaitWithPump(&g_Eng.isMsgComplete, 15000);
    g_Eng.rawBase64Mode = 0;

    AVIS_WV2_INSTANCE* inst = GetInstance();
    inst->lastBytesWritten = g_Eng.rawBytesWritten;
    SyncInstance(inst);

    return (int)g_Eng.rawBytesWritten;
}

AVIS_WV2_API int AVIS_CALL RunHeadlessInit(void) {
    return DarkCom_InitEngine();
}

AVIS_WV2_API int AVIS_CALL RunHeadlessRequest(
    const char* url, const char* method, const char* postData, char* outBuffer, AVIS_DWORD outBufferSize)
{
    return DarkCom_ExecuteFetch(url, method, postData, outBuffer, outBufferSize);
}

AVIS_WV2_API int AVIS_CALL RunHeadlessScript(const char* jsCode, char* outBuffer, AVIS_DWORD outBufferSize) {
    if (outBuffer && outBufferSize > 0) outBuffer[0] = '\0';
    if (!jsCode || !*jsCode) return 0;

    int len = MultiByteToWideChar(CP_UTF8, 0, jsCode, -1, NULL, 0);
    if (len <= 0) return 0;

    wchar_t* wJs = (wchar_t*)calloc((size_t)len, sizeof(wchar_t));
    if (!wJs) return 0;
    MultiByteToWideChar(CP_UTF8, 0, jsCode, -1, wJs, len);

    int ok = AvisWv2_ExecScriptW(wJs, NULL, 0, 15000);
    free(wJs);
    if (!ok || !g_Eng.lastScriptJsonW) return 0;

    if (outBuffer && outBufferSize > 0) {
        int written = WideCharToMultiByte(CP_UTF8, 0, g_Eng.lastScriptJsonW, -1, outBuffer, (int)outBufferSize, NULL, NULL);
        return (written > 0) ? (written - 1) : 0;
    }
    return 1;
}

AVIS_WV2_API void AVIS_CALL RunHeadlessShutdown(void) {
    DarkCom_ShutdownEngine();
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)lpvReserved;
    if (fdwReason == DLL_PROCESS_ATTACH) {
        g_hSelfDll = hinstDLL;
        DisableThreadLibraryCalls(hinstDLL);
    } else if (fdwReason == DLL_PROCESS_DETACH) {
        DarkCom_ShutdownEngine();
        if (g_Eng.lastResponseW)   { free(g_Eng.lastResponseW);   g_Eng.lastResponseW   = NULL; }
        if (g_Eng.lastScriptJsonW) { free(g_Eng.lastScriptJsonW); g_Eng.lastScriptJsonW = NULL; }
        if (g_Eng.lastWebMsgW)     { free(g_Eng.lastWebMsgW);     g_Eng.lastWebMsgW     = NULL; }
    }
    return TRUE;
}
