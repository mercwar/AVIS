#define AVIS_WV2_EXPORTS
#include "avis_wv2.h"

#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <ole2.h>
#include <wincrypt.h>
#include <WebView2.h>

typedef int              (AVIS_CALL *PFN_RootUtf8ToWide)(const char* utf8, AVIS_WCHAR* outWide, int maxChars);
typedef int              (AVIS_CALL *PFN_RootWideToUtf8)(const AVIS_WCHAR* wide, char* outUtf8, int maxBytes);
typedef void             (AVIS_CALL *PFN_TrackSetEx)(FG_NAMESPACE ns, uint64_t id, void* src, size_t size);
typedef int              (AVIS_CALL *PFN_TrackDelEx)(FG_NAMESPACE ns, uint64_t id);
typedef int              (AVIS_CALL *PFN_FioWriteAllUtf8W)(const AVIS_WCHAR* wFilePath, const char* utf8Data, uint32_t byteLen);
typedef AVIS_JSON_HANDLE (AVIS_CALL *PFN_JsonParseStringW)(const AVIS_WCHAR* wJsonText);

static PFN_RootUtf8ToWide   pfnUtf8ToWide  = NULL;
static PFN_RootWideToUtf8   pfnWideToUtf8  = NULL;
static PFN_TrackSetEx       pfnTrackSetEx  = NULL;
static PFN_TrackDelEx       pfnTrackDelEx  = NULL;
static PFN_FioWriteAllUtf8W pfnFioWriteAll = NULL;
static PFN_JsonParseStringW pfnJsonParseW  = NULL;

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
    EventRegistrationToken      msgToken;
    EventRegistrationToken      navToken;
    AVIS_WV2_INSTANCE           state;
} HeadlessEngineCtx;

static HeadlessEngineCtx g_Eng = { 0 };

typedef struct { ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandlerVtbl* lpVtbl; LONG refCount; } EnvCompletedHandler;
typedef struct { ICoreWebView2CreateCoreWebView2ControllerCompletedHandlerVtbl* lpVtbl; LONG refCount; } CtrlCompletedHandler;
typedef struct { ICoreWebView2WebMessageReceivedEventHandlerVtbl* lpVtbl; LONG refCount; } MsgReceivedHandler;
typedef struct { ICoreWebView2NavigationCompletedEventHandlerVtbl* lpVtbl; LONG refCount; } NavCompletedHandler;
typedef struct { ICoreWebView2ExecuteScriptCompletedHandlerVtbl* lpVtbl; LONG refCount; } ExecCompletedHandler;

static void* FindExposedSymbol(const wchar_t* modName, const wchar_t* altModName, const char* procName) {
    HMODULE h = GetModuleHandleW(modName);
    if (!h && altModName) h = GetModuleHandleW(altModName);
    if (!h) h = GetModuleHandleW(NULL);
    return h ? (void*)GetProcAddress(h, procName) : NULL;
}

static int TryBindExposedAvisDefs(void) {
    if (!pfnUtf8ToWide)  pfnUtf8ToWide  = (PFN_RootUtf8ToWide)FindExposedSymbol(L"avis_root.dll", L"ext\\avis_root.dll", "AvisRoot_Utf8ToWide");
    if (!pfnWideToUtf8)  pfnWideToUtf8  = (PFN_RootWideToUtf8)FindExposedSymbol(L"avis_root.dll", L"ext\\avis_root.dll", "AvisRoot_WideToUtf8");

    if (!pfnTrackSetEx)  pfnTrackSetEx  = (PFN_TrackSetEx)FindExposedSymbol(L"avis_tracker.dll", L"ext\\avis_tracker.dll", "_FG_SetEx");
    if (!pfnTrackDelEx)  pfnTrackDelEx  = (PFN_TrackDelEx)FindExposedSymbol(L"avis_tracker.dll", L"ext\\avis_tracker.dll", "_FG_DelEx");

    if (!pfnFioWriteAll) pfnFioWriteAll = (PFN_FioWriteAllUtf8W)FindExposedSymbol(L"avis_fio.dll", L"ext\\avis_fio.dll", "AvisFio_WriteAllUtf8W");
    if (!pfnJsonParseW)  pfnJsonParseW  = (PFN_JsonParseStringW)FindExposedSymbol(L"avis_json.dll", L"ext\\avis_json.dll", "AvisJson_ParseStringW");

    return (pfnUtf8ToWide && pfnWideToUtf8) ? 1 : 0;
}

static void PumpMessagesBriefly(void) {
    MSG msg;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

static int WaitForExposedAvisDefs(uint32_t timeoutMs) {
    if (TryBindExposedAvisDefs()) return 1;

    DWORD maxWait = (timeoutMs > 0) ? timeoutMs : 3000;
    DWORD start = GetTickCount();
    while (GetTickCount() - start < maxWait) {
        if (TryBindExposedAvisDefs()) return 1;
        PumpMessagesBriefly();
        Sleep(25);
    }
    return TryBindExposedAvisDefs();
}

static void SyncWebViewToTracker(void) {
    if (!pfnTrackSetEx) return;
    g_Eng.state.hwndHost         = (uint64_t)(uintptr_t)g_Eng.hwndParent;
    g_Eng.state.pWebViewEnv      = (uint64_t)(uintptr_t)g_Eng.webViewEnv;
    g_Eng.state.pWebViewCtrl     = (uint64_t)(uintptr_t)g_Eng.webViewCtrl;
    g_Eng.state.pWebView         = (uint64_t)(uintptr_t)g_Eng.webView;
    g_Eng.state.lastBytesWritten = g_Eng.actualBytesWritten;

    pfnTrackSetEx(FG_NS_ID64, AVIS_WV2_INSTANCE_KEY, &g_Eng.state, sizeof(AVIS_WV2_INSTANCE));
    if (g_Eng.hwndParent) {
        pfnTrackSetEx(FG_NS_USER, (uint64_t)(uintptr_t)g_Eng.hwndParent, &g_Eng.state, sizeof(AVIS_WV2_INSTANCE));
    }
    if (g_Eng.webView) {
        pfnTrackSetEx(FG_NS_MODULE, (uint64_t)(uintptr_t)g_Eng.webView, &g_Eng.state, sizeof(AVIS_WV2_INSTANCE));
    }
}

// --- COM IUnknown & Event Handler VTable Methods ---

static HRESULT STDMETHODCALLTYPE Generic_QueryInterface(void* This, REFIID riid, void** ppvObject) {
    (void)riid;
    if (!ppvObject) return E_POINTER;
    *ppvObject = This;
    return S_OK;
}

static ULONG STDMETHODCALLTYPE Generic_AddRef(void* This) {
    return InterlockedIncrement(&((EnvCompletedHandler*)This)->refCount);
}

static ULONG STDMETHODCALLTYPE Generic_Release(void* This) {
    LONG val = InterlockedDecrement(&((EnvCompletedHandler*)This)->refCount);
    if (val == 0) HeapFree(GetProcessHeap(), 0, This);
    return val;
}

static HRESULT STDMETHODCALLTYPE Env_Completed(ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler* This, HRESULT result, ICoreWebView2Environment* env) {
    (void)This;
    if (SUCCEEDED(result) && env) {
        g_Eng.webViewEnv = env;
        ICoreWebView2Environment_AddRef(env);
    }
    InterlockedExchange(&g_Eng.isEnvComplete, 1);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE Ctrl_Completed(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler* This, HRESULT result, ICoreWebView2Controller* ctrl) {
    (void)This;
    if (SUCCEEDED(result) && ctrl) {
        g_Eng.webViewCtrl = ctrl;
        ICoreWebView2Controller_AddRef(ctrl);
        ICoreWebView2Controller_get_CoreWebView2(ctrl, &g_Eng.webView);
        if (g_Eng.webView) {
            ICoreWebView2_AddRef(g_Eng.webView);
        }
    }
    InterlockedExchange(&g_Eng.isControllerComplete, 1);
    return S_OK;
}

static DWORD SafeBase64Decode(const wchar_t* wSrc, char* dst, DWORD dstLen) {
    if (!wSrc || !dst || dstLen == 0) return 0;
    int wLen = lstrlenW(wSrc);
    if (wLen <= 0) return 0;

    HANDLE heap = GetProcessHeap();
    char* b64 = (char*)HeapAlloc(heap, HEAP_ZERO_MEMORY, (SIZE_T)wLen + 1);
    if (!b64) return 0;
    WideCharToMultiByte(CP_ACP, 0, wSrc, -1, b64, wLen + 1, NULL, NULL);

    DWORD decodedSize = dstLen - 1;
    if (!CryptStringToBinaryA(b64, 0, CRYPT_STRING_BASE64, (BYTE*)dst, &decodedSize, NULL, NULL)) {
        decodedSize = 0;
    } else {
        dst[decodedSize] = '\0';
    }

    HeapFree(heap, 0, b64);
    return decodedSize;
}

static HRESULT STDMETHODCALLTYPE Msg_Received(ICoreWebView2WebMessageReceivedEventHandler* This, ICoreWebView2* sender, ICoreWebView2WebMessageReceivedEventArgs* args) {
    (void)This;
    (void)sender;
    LPWSTR msgStr = NULL;
    if (SUCCEEDED(ICoreWebView2WebMessageReceivedEventArgs_TryGetWebMessageAsString(args, &msgStr)) && msgStr) {
        if (g_Eng.responseBuffer && g_Eng.responseBufferSize > 0) {
            if (wcsncmp(msgStr, L"ERROR:", 6) == 0) {
                int written = pfnWideToUtf8(msgStr, g_Eng.responseBuffer, (int)g_Eng.responseBufferSize);
                g_Eng.actualBytesWritten = (written > 0) ? (DWORD)(written - 1) : 0;
            } else {
                g_Eng.actualBytesWritten = SafeBase64Decode(msgStr, g_Eng.responseBuffer, g_Eng.responseBufferSize);
                if (g_Eng.actualBytesWritten == 0) {
                    int written = pfnWideToUtf8(msgStr, g_Eng.responseBuffer, (int)g_Eng.responseBufferSize);
                    g_Eng.actualBytesWritten = (written > 0) ? (DWORD)(written - 1) : 0;
                }
            }
        }
        SyncWebViewToTracker();
        InterlockedExchange(&g_Eng.isComplete, 1);
        CoTaskMemFree(msgStr);
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE Nav_Completed(ICoreWebView2NavigationCompletedEventHandler* This, ICoreWebView2* sender, ICoreWebView2NavigationCompletedEventArgs* args) {
    (void)This;
    (void)sender;
    (void)args;
    g_Eng.state.isNavigating = 0;
    g_Eng.state.navCount++;
    SyncWebViewToTracker();
    InterlockedExchange(&g_Eng.isNavComplete, 1);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE Exec_Completed(ICoreWebView2ExecuteScriptCompletedHandler* This, HRESULT errorCode, LPCWSTR resultObjectAsJson) {
    (void)This;
    if (SUCCEEDED(errorCode) && resultObjectAsJson && g_Eng.execResultWide && g_Eng.execResultMaxChars > 0) {
        lstrcpynW(g_Eng.execResultWide, resultObjectAsJson, (int)g_Eng.execResultMaxChars);
    } else if (g_Eng.execResultWide && g_Eng.execResultMaxChars > 0) {
        g_Eng.execResultWide[0] = 0;
    }
    InterlockedExchange(&g_Eng.isExecComplete, 1);
    return S_OK;
}

static ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandlerVtbl g_EnvVtbl = {
    (HRESULT (STDMETHODCALLTYPE*)(ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*, REFIID, void**))Generic_QueryInterface,
    (ULONG (STDMETHODCALLTYPE*)(ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*))Generic_AddRef,
    (ULONG (STDMETHODCALLTYPE*)(ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*))Generic_Release,
    Env_Completed
};

static ICoreWebView2CreateCoreWebView2ControllerCompletedHandlerVtbl g_CtrlVtbl = {
    (HRESULT (STDMETHODCALLTYPE*)(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler*, REFIID, void**))Generic_QueryInterface,
    (ULONG (STDMETHODCALLTYPE*)(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler*))Generic_AddRef,
    (ULONG (STDMETHODCALLTYPE*)(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler*))Generic_Release,
    Ctrl_Completed
};

static ICoreWebView2WebMessageReceivedEventHandlerVtbl g_MsgVtbl = {
    (HRESULT (STDMETHODCALLTYPE*)(ICoreWebView2WebMessageReceivedEventHandler*, REFIID, void**))Generic_QueryInterface,
    (ULONG (STDMETHODCALLTYPE*)(ICoreWebView2WebMessageReceivedEventHandler*))Generic_AddRef,
    (ULONG (STDMETHODCALLTYPE*)(ICoreWebView2WebMessageReceivedEventHandler*))Generic_Release,
    Msg_Received
};

static ICoreWebView2NavigationCompletedEventHandlerVtbl g_NavVtbl = {
    (HRESULT (STDMETHODCALLTYPE*)(ICoreWebView2NavigationCompletedEventHandler*, REFIID, void**))Generic_QueryInterface,
    (ULONG (STDMETHODCALLTYPE*)(ICoreWebView2NavigationCompletedEventHandler*))Generic_AddRef,
    (ULONG (STDMETHODCALLTYPE*)(ICoreWebView2NavigationCompletedEventHandler*))Generic_Release,
    Nav_Completed
};

static ICoreWebView2ExecuteScriptCompletedHandlerVtbl g_ExecVtbl = {
    (HRESULT (STDMETHODCALLTYPE*)(ICoreWebView2ExecuteScriptCompletedHandler*, REFIID, void**))Generic_QueryInterface,
    (ULONG (STDMETHODCALLTYPE*)(ICoreWebView2ExecuteScriptCompletedHandler*))Generic_AddRef,
    (ULONG (STDMETHODCALLTYPE*)(ICoreWebView2ExecuteScriptCompletedHandler*))Generic_Release,
    Exec_Completed
};

// --- Lifecycle & Public Exports ---

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)lpvReserved;
    if (fdwReason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinstDLL);
        TryBindExposedAvisDefs();
    } else if (fdwReason == DLL_PROCESS_DETACH) {
        DarkCom_ShutdownEngine();
    }
    return TRUE;
}

AVIS_WV2_API int AVIS_CALL AvisWv2_IsReady(void) {
    return WaitForExposedAvisDefs(3000);
}

AVIS_WV2_API AVIS_HANDLE AVIS_CALL AvisWv2_GetHostHwnd(void) {
    return (AVIS_HANDLE)g_Eng.hwndParent;
}

AVIS_WV2_API int AVIS_CALL AvisWv2_InitW(const AVIS_WCHAR* wUserDataDir) {
    if (!WaitForExposedAvisDefs(3000)) return 0;
    if (g_Eng.webView) return 1;

    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) return 0;

    HANDLE heap = GetProcessHeap();
    if (!g_Eng.internalBuffer) {
        g_Eng.internalBuffer = (char*)HeapAlloc(heap, HEAP_ZERO_MEMORY, AVIS_WV2_MAX_BUF);
    }
    g_Eng.responseBuffer = g_Eng.internalBuffer;
    g_Eng.responseBufferSize = AVIS_WV2_MAX_BUF;

    wchar_t cacheDir[MAX_PATH] = { 0 };
    if (wUserDataDir && wUserDataDir[0]) {
        lstrcpynW(cacheDir, wUserDataDir, MAX_PATH);
    } else {
        wchar_t tempPath[MAX_PATH] = { 0 };
        GetTempPathW(MAX_PATH, tempPath);
        wsprintfW(cacheDir, L"%sAvisWv2_Cache_%lu", tempPath, GetCurrentProcessId());
    }
    lstrcpynW(g_Eng.state.cacheDir, cacheDir, 260);

    EnvCompletedHandler* envHandler = (EnvCompletedHandler*)HeapAlloc(heap, HEAP_ZERO_MEMORY, sizeof(EnvCompletedHandler));
    if (!envHandler) return 0;
    envHandler->lpVtbl = &g_EnvVtbl;
    envHandler->refCount = 1;

    InterlockedExchange(&g_Eng.isEnvComplete, 0);
    hr = CreateCoreWebView2EnvironmentWithOptions(
        NULL, cacheDir, NULL,
        (ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*)envHandler
    );
    if (FAILED(hr)) {
        Generic_Release(envHandler);
        return 0;
    }

    LONG zeroVal = 0;
    DWORD start = GetTickCount();
    while (!InterlockedOr(&g_Eng.isEnvComplete, zeroVal)) {
        if (GetTickCount() - start > 15000) break;
        PumpMessagesBriefly();
        Sleep(5);
    }
    Generic_Release(envHandler);
    if (!g_Eng.webViewEnv) return 0;

    if (!g_Eng.hwndParent) {
        g_Eng.hwndParent = CreateWindowExW(
            0, L"STATIC", L"AvisWv2_HeadlessHost",
            WS_OVERLAPPED, 0, 0, 0, 0,
            NULL, NULL, NULL, NULL
        );
        if (!g_Eng.hwndParent) return 0;
    }

    CtrlCompletedHandler* ctrlHandler = (CtrlCompletedHandler*)HeapAlloc(heap, HEAP_ZERO_MEMORY, sizeof(CtrlCompletedHandler));
    if (!ctrlHandler) return 0;
    ctrlHandler->lpVtbl = &g_CtrlVtbl;
    ctrlHandler->refCount = 1;

    InterlockedExchange(&g_Eng.isControllerComplete, 0);
    hr = ICoreWebView2Environment_CreateCoreWebView2Controller(
        g_Eng.webViewEnv, g_Eng.hwndParent,
        (ICoreWebView2CreateCoreWebView2ControllerCompletedHandler*)ctrlHandler
    );
    if (FAILED(hr)) {
        Generic_Release(ctrlHandler);
        return 0;
    }

    start = GetTickCount();
    while (!InterlockedOr(&g_Eng.isControllerComplete, zeroVal)) {
        if (GetTickCount() - start > 15000) break;
        PumpMessagesBriefly();
        Sleep(5);
    }
    Generic_Release(ctrlHandler);
    if (!g_Eng.webViewCtrl || !g_Eng.webView) return 0;

    RECT bounds = { 0, 0, 1280, 800 };
    ICoreWebView2Controller_put_Bounds(g_Eng.webViewCtrl, bounds);
    ICoreWebView2Controller_put_IsVisible(g_Eng.webViewCtrl, FALSE);

    MsgReceivedHandler* msgHandler = (MsgReceivedHandler*)HeapAlloc(heap, HEAP_ZERO_MEMORY, sizeof(MsgReceivedHandler));
    if (msgHandler) {
        msgHandler->lpVtbl = &g_MsgVtbl;
        msgHandler->refCount = 1;
        ICoreWebView2_add_WebMessageReceived(g_Eng.webView, (ICoreWebView2WebMessageReceivedEventHandler*)msgHandler, &g_Eng.msgToken);
    }

    NavCompletedHandler* navHandler = (NavCompletedHandler*)HeapAlloc(heap, HEAP_ZERO_MEMORY, sizeof(NavCompletedHandler));
    if (navHandler) {
        navHandler->lpVtbl = &g_NavVtbl;
        navHandler->refCount = 1;
        ICoreWebView2_add_NavigationCompleted(g_Eng.webView, (ICoreWebView2NavigationCompletedEventHandler*)navHandler, &g_Eng.navToken);
    }

    g_Eng.state.isInitialized = 1;
    SyncWebViewToTracker();
    return 1;
}

AVIS_WV2_API void AVIS_CALL AvisWv2_Shutdown(void) {
    if (pfnTrackDelEx) {
        pfnTrackDelEx(FG_NS_ID64, AVIS_WV2_INSTANCE_KEY);
        if (g_Eng.hwndParent) pfnTrackDelEx(FG_NS_USER, (uint64_t)(uintptr_t)g_Eng.hwndParent);
        if (g_Eng.webView) pfnTrackDelEx(FG_NS_MODULE, (uint64_t)(uintptr_t)g_Eng.webView);
    }

    if (g_Eng.webView) {
        ICoreWebView2_remove_WebMessageReceived(g_Eng.webView, g_Eng.msgToken);
        ICoreWebView2_remove_NavigationCompleted(g_Eng.webView, g_Eng.navToken);
        ICoreWebView2_Release(g_Eng.webView);
        g_Eng.webView = NULL;
    }
    if (g_Eng.webViewCtrl) {
        ICoreWebView2Controller_Close(g_Eng.webViewCtrl);
        for (int i = 0; i < 20; i++) {
            PumpMessagesBriefly();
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
    if (g_Eng.internalBuffer) {
        HeapFree(GetProcessHeap(), 0, g_Eng.internalBuffer);
        g_Eng.internalBuffer = NULL;
    }
    CoUninitialize();
    SecureZeroMemory(&g_Eng, sizeof(g_Eng));
}

AVIS_WV2_API int AVIS_CALL DarkCom_InitEngine(void) {
    return AvisWv2_InitW(NULL);
}

AVIS_WV2_API void AVIS_CALL DarkCom_ShutdownEngine(void) {
    AvisWv2_Shutdown();
}

AVIS_WV2_API int AVIS_CALL DarkCom_ExecuteFetch(const char* url, const char* method, const char* postData, char* outBuffer, AVIS_DWORD outBufferSize) {
    if (!url || !WaitForExposedAvisDefs(3000)) return -1;
    if (!g_Eng.webView) {
        if (!DarkCom_InitEngine()) return -1;
    }

    char* targetBuf = (outBuffer && outBufferSize > 0) ? outBuffer : g_Eng.internalBuffer;
    DWORD targetCap = (outBuffer && outBufferSize > 0) ? outBufferSize : AVIS_WV2_MAX_BUF;

    g_Eng.responseBuffer = targetBuf;
    g_Eng.responseBufferSize = targetCap;
    g_Eng.actualBytesWritten = 0;
    if (targetBuf && targetCap > 0) targetBuf[0] = '\0';

    HANDLE heap = GetProcessHeap();
    LONG zeroVal = 0;

    if (method && lstrcmpiA(method, "SCRIPT") == 0) {
        int wLen = MultiByteToWideChar(CP_UTF8, 0, url, -1, NULL, 0);
        wchar_t* wScript = (wchar_t*)HeapAlloc(heap, HEAP_ZERO_MEMORY, (SIZE_T)wLen * sizeof(wchar_t));
        if (!wScript) return -1;
        MultiByteToWideChar(CP_UTF8, 0, url, -1, wScript, wLen);

        InterlockedExchange(&g_Eng.isComplete, 0);
        ExecCompletedHandler* execHandler = (ExecCompletedHandler*)HeapAlloc(heap, HEAP_ZERO_MEMORY, sizeof(ExecCompletedHandler));
        if (execHandler) {
            execHandler->lpVtbl = &g_ExecVtbl;
            execHandler->refCount = 1;
            ICoreWebView2_ExecuteScript(g_Eng.webView, wScript, (ICoreWebView2ExecuteScriptCompletedHandler*)execHandler);
        }
        HeapFree(heap, 0, wScript);

        DWORD tickStart = GetTickCount();
        while (!InterlockedOr(&g_Eng.isComplete, zeroVal)) {
            PumpMessagesBriefly();
            Sleep(5);
            if (GetTickCount() - tickStart > 15000) break;
        }
        if (execHandler) Generic_Release(execHandler);
        return (int)g_Eng.actualBytesWritten;
    }

    wchar_t wUrl[2048] = { 0 };
    MultiByteToWideChar(CP_UTF8, 0, url, -1, wUrl, 2048);
    lstrcpynW(g_Eng.state.currentUrl, wUrl, 512);

    LPWSTR currentSource = NULL;
    ICoreWebView2_get_Source(g_Eng.webView, &currentSource);

    if (!currentSource || lstrcmpW(currentSource, wUrl) != 0) {
        g_Eng.state.isNavigating = 1;
        InterlockedExchange(&g_Eng.isNavComplete, 0);
        SyncWebViewToTracker();

        ICoreWebView2_Navigate(g_Eng.webView, wUrl);

        DWORD navTick = GetTickCount();
        while (!InterlockedOr(&g_Eng.isNavComplete, zeroVal)) {
            PumpMessagesBriefly();
            Sleep(5);
            if (GetTickCount() - navTick > 8000) break;
        }
        g_Eng.state.isNavigating = 0;
    }
    if (currentSource) CoTaskMemFree(currentSource);

    InterlockedExchange(&g_Eng.isComplete, 0);

    wchar_t* jsScript = (wchar_t*)HeapAlloc(heap, HEAP_ZERO_MEMORY, 32768 * sizeof(wchar_t));
    if (!jsScript) return -1;

    const char* safeMethod = (method && method[0]) ? method : "GET";
    int hasBody = (postData && lstrcmpiA(safeMethod, "GET") != 0 && lstrcmpiA(safeMethod, "HEAD") != 0);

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

    wchar_t optHeaders[1024] = { 0 };
    wchar_t* optBody = (wchar_t*)HeapAlloc(heap, HEAP_ZERO_MEMORY, 16384 * sizeof(wchar_t));
    if (!optBody) {
        HeapFree(heap, 0, jsScript);
        return -1;
    }

    char envHeader[512] = { 0 };
    DWORD envLen = GetEnvironmentVariableA("DC2_CUSTOM_HEADER", envHeader, sizeof(envHeader));
    if (envLen > 0) {
        wchar_t wEnv[512] = { 0 };
        MultiByteToWideChar(CP_UTF8, 0, envHeader, -1, wEnv, 512);
        wsprintfW(optHeaders, L", headers: { 'api-key': '%ls', 'Content-Type': 'application/x-www-form-urlencoded' }", wEnv);
    } else {
        lstrcpynW(optHeaders, L", headers: { 'Content-Type': 'application/x-www-form-urlencoded' }", 1024);
    }

    if (hasBody && postData) {
        wchar_t* wPostData = (wchar_t*)HeapAlloc(heap, HEAP_ZERO_MEMORY, 8192 * sizeof(wchar_t));
        if (wPostData) {
            MultiByteToWideChar(CP_UTF8, 0, postData, -1, wPostData, 8192);
            wsprintfW(optBody, L", body: '%ls'", wPostData);
            HeapFree(heap, 0, wPostData);
        }
    }

    wsprintfW(jsScript, fetchTmpl, wUrl, safeMethod, optHeaders, optBody);
    HeapFree(heap, 0, optBody);

    ExecCompletedHandler* execHandler = (ExecCompletedHandler*)HeapAlloc(heap, HEAP_ZERO_MEMORY, sizeof(ExecCompletedHandler));
    if (execHandler) {
        execHandler->lpVtbl = &g_ExecVtbl;
        execHandler->refCount = 1;
        ICoreWebView2_ExecuteScript(g_Eng.webView, jsScript, (ICoreWebView2ExecuteScriptCompletedHandler*)execHandler);
    }
    HeapFree(heap, 0, jsScript);

    DWORD tickStart = GetTickCount();
    while (!InterlockedOr(&g_Eng.isComplete, zeroVal)) {
        PumpMessagesBriefly();
        Sleep(5);
        if (GetTickCount() - tickStart > 15000) break;
    }
    if (execHandler) Generic_Release(execHandler);

    if (targetBuf != g_Eng.internalBuffer && g_Eng.internalBuffer && g_Eng.actualBytesWritten > 0) {
        DWORD copyLen = (g_Eng.actualBytesWritten < AVIS_WV2_MAX_BUF - 1) ? g_Eng.actualBytesWritten : (AVIS_WV2_MAX_BUF - 1);
        CopyMemory(g_Eng.internalBuffer, targetBuf, copyLen);
        g_Eng.internalBuffer[copyLen] = '\0';
    }

    SyncWebViewToTracker();
    return (int)g_Eng.actualBytesWritten;
}

AVIS_WV2_API int AVIS_CALL RunHeadlessInit(void) {
    return DarkCom_InitEngine();
}

AVIS_WV2_API int AVIS_CALL RunHeadlessRequest(const char* url, const char* method, const char* postData, char* outBuffer, AVIS_DWORD outBufferSize) {
    return DarkCom_ExecuteFetch(url, method, postData, outBuffer, outBufferSize);
}

AVIS_WV2_API int AVIS_CALL RunHeadlessScript(const char* jsCode, char* outBuffer, AVIS_DWORD outBufferSize) {
    return DarkCom_ExecuteFetch(jsCode, "SCRIPT", NULL, outBuffer, outBufferSize);
}

AVIS_WV2_API void AVIS_CALL RunHeadlessShutdown(void) {
    DarkCom_ShutdownEngine();
}

AVIS_WV2_API int AVIS_CALL AvisWv2_FetchW(const AVIS_WCHAR* wUrl, const AVIS_WCHAR* wMethod, const AVIS_WCHAR* wPostData, AVIS_WCHAR* outWideBuf, int maxChars) {
    if (!wUrl || !wUrl[0] || !WaitForExposedAvisDefs(3000)) return -1;
    char urlUtf8[2048] = { 0 };
    char methodUtf8[32] = { 0 };
    char postUtf8[8192] = { 0 };

    pfnWideToUtf8(wUrl, urlUtf8, 2048);
    if (wMethod && wMethod[0]) pfnWideToUtf8(wMethod, methodUtf8, 32);
    else lstrcpynA(methodUtf8, "GET", 32);

    if (wPostData && wPostData[0]) pfnWideToUtf8(wPostData, postUtf8, 8192);

    int n = DarkCom_ExecuteFetch(urlUtf8, methodUtf8, postUtf8[0] ? postUtf8 : NULL, g_Eng.internalBuffer, AVIS_WV2_MAX_BUF);
    if (n > 0 && outWideBuf && maxChars > 0) {
        AvisWv2_GetLastResponseW(outWideBuf, maxChars);
    }
    return n;
}

AVIS_WV2_API int AVIS_CALL AvisWv2_NavigateW(const AVIS_WCHAR* wUrl, uint32_t timeoutMs) {
    if (!wUrl || !wUrl[0]) return 0;
    if (!g_Eng.webView && !AvisWv2_InitW(NULL)) return 0;

    lstrcpynW(g_Eng.state.currentUrl, wUrl, 512);
    g_Eng.state.isNavigating = 1;
    InterlockedExchange(&g_Eng.isNavComplete, 0);
    SyncWebViewToTracker();

    if (FAILED(ICoreWebView2_Navigate(g_Eng.webView, wUrl))) {
        g_Eng.state.isNavigating = 0;
        return 0;
    }

    LONG zeroVal = 0;
    DWORD maxWait = (timeoutMs > 0) ? timeoutMs : 15000;
    DWORD start = GetTickCount();
    while (!InterlockedOr(&g_Eng.isNavComplete, zeroVal)) {
        if (GetTickCount() - start > maxWait) return 0;
        PumpMessagesBriefly();
        Sleep(5);
    }
    return 1;
}

AVIS_WV2_API int AVIS_CALL AvisWv2_NavigateHtmlW(const AVIS_WCHAR* wHtml, uint32_t timeoutMs) {
    if (!wHtml || !wHtml[0]) return 0;
    if (!g_Eng.webView && !AvisWv2_InitW(NULL)) return 0;

    g_Eng.state.isNavigating = 1;
    InterlockedExchange(&g_Eng.isNavComplete, 0);

    if (FAILED(ICoreWebView2_NavigateToString(g_Eng.webView, wHtml))) {
        g_Eng.state.isNavigating = 0;
        return 0;
    }

    LONG zeroVal = 0;
    DWORD maxWait = (timeoutMs > 0) ? timeoutMs : 10000;
    DWORD start = GetTickCount();
    while (!InterlockedOr(&g_Eng.isNavComplete, zeroVal)) {
        if (GetTickCount() - start > maxWait) return 0;
        PumpMessagesBriefly();
        Sleep(5);
    }
    return 1;
}

AVIS_WV2_API int AVIS_CALL AvisWv2_ExecScriptW(const AVIS_WCHAR* wJsCode, AVIS_WCHAR* outResultBuf, int maxChars, uint32_t timeoutMs) {
    if (!wJsCode || !wJsCode[0]) return 0;
    if (!g_Eng.webView && !AvisWv2_InitW(NULL)) return 0;

    HANDLE heap = GetProcessHeap();
    ExecCompletedHandler* execHandler = (ExecCompletedHandler*)HeapAlloc(heap, HEAP_ZERO_MEMORY, sizeof(ExecCompletedHandler));
    if (!execHandler) return 0;
    execHandler->lpVtbl = &g_ExecVtbl;
    execHandler->refCount = 1;

    g_Eng.execResultWide = outResultBuf;
    g_Eng.execResultMaxChars = (outResultBuf && maxChars > 0) ? (DWORD)maxChars : 0;
    InterlockedExchange(&g_Eng.isExecComplete, 0);

    HRESULT hr = ICoreWebView2_ExecuteScript(g_Eng.webView, wJsCode, (ICoreWebView2ExecuteScriptCompletedHandler*)execHandler);
    if (FAILED(hr)) {
        Generic_Release(execHandler);
        return 0;
    }

    LONG zeroVal = 0;
    DWORD maxWait = (timeoutMs > 0) ? timeoutMs : 10000;
    DWORD start = GetTickCount();
    while (!InterlockedOr(&g_Eng.isExecComplete, zeroVal)) {
        if (GetTickCount() - start > maxWait) {
            g_Eng.execResultWide = NULL;
            Generic_Release(execHandler);
            return 0;
        }
        PumpMessagesBriefly();
        Sleep(5);
    }

    g_Eng.execResultWide = NULL;
    Generic_Release(execHandler);
    return 1;
}

AVIS_WV2_API int AVIS_CALL AvisWv2_WaitWebMessageW(AVIS_WCHAR* outMsgBuf, int maxChars, uint32_t timeoutMs) {
    if (!g_Eng.webView) return 0;

    g_Eng.responseBuffer = g_Eng.internalBuffer;
    g_Eng.responseBufferSize = AVIS_WV2_MAX_BUF;
    InterlockedExchange(&g_Eng.isComplete, 0);
    g_Eng.actualBytesWritten = 0;

    LONG zeroVal = 0;
    DWORD maxWait = (timeoutMs > 0) ? timeoutMs : 15000;
    DWORD start = GetTickCount();
    while (!InterlockedOr(&g_Eng.isComplete, zeroVal)) {
        if (GetTickCount() - start > maxWait) return 0;
        PumpMessagesBriefly();
        Sleep(5);
    }

    if (outMsgBuf && maxChars > 0) {
        return AvisWv2_GetLastResponseW(outMsgBuf, maxChars);
    }
    return (int)g_Eng.actualBytesWritten;
}

AVIS_WV2_API int AVIS_CALL AvisWv2_GetLastResponseW(AVIS_WCHAR* outBuf, int maxChars) {
    if (!outBuf || maxChars <= 0) return (int)g_Eng.actualBytesWritten;
    if (!g_Eng.internalBuffer || g_Eng.actualBytesWritten == 0 || !WaitForExposedAvisDefs(3000)) {
        outBuf[0] = 0;
        return 0;
    }
    int n = pfnUtf8ToWide(g_Eng.internalBuffer, outBuf, maxChars);
    return (n > 0) ? (n - 1) : 0;
}

AVIS_WV2_API int AVIS_CALL AvisWv2_SaveCaptureW(const AVIS_WCHAR* wOutFilePath) {
    if (!wOutFilePath || !g_Eng.internalBuffer || g_Eng.actualBytesWritten == 0 || !WaitForExposedAvisDefs(3000) || !pfnFioWriteAll) return 0;
    return pfnFioWriteAll(wOutFilePath, g_Eng.internalBuffer, g_Eng.actualBytesWritten);
}

AVIS_WV2_API AVIS_JSON_HANDLE AVIS_CALL AvisWv2_EvalToJsonW(const AVIS_WCHAR* wJsCode, uint32_t timeoutMs) {
    if (!wJsCode || !WaitForExposedAvisDefs(3000) || !pfnJsonParseW) return 0;
    HANDLE heap = GetProcessHeap();
    AVIS_WCHAR* tmpJson = (AVIS_WCHAR*)HeapAlloc(heap, HEAP_ZERO_MEMORY, 65536 * sizeof(AVIS_WCHAR));
    if (!tmpJson) return 0;

    AVIS_JSON_HANDLE hJson = 0;
    if (AvisWv2_ExecScriptW(wJsCode, tmpJson, 65536, timeoutMs)) {
        hJson = pfnJsonParseW(tmpJson);
    }
    HeapFree(heap, 0, tmpJson);
    return hJson;
}

AVIS_WV2_API int AVIS_CALL AvisWv2_PushResponseToHwnd(AVIS_HANDLE targetHwnd) {
    if (!targetHwnd || !g_Eng.internalBuffer || g_Eng.actualBytesWritten == 0) return 0;
    HANDLE heap = GetProcessHeap();
    int maxChars = (int)g_Eng.actualBytesWritten + 4;
    AVIS_WCHAR* wideTmp = (AVIS_WCHAR*)HeapAlloc(heap, HEAP_ZERO_MEMORY, (SIZE_T)maxChars * sizeof(AVIS_WCHAR));
    if (!wideTmp) return 0;

    AvisWv2_GetLastResponseW(wideTmp, maxChars);
    SendMessageW((HWND)targetHwnd, WM_SETTEXT, 0, (LPARAM)wideTmp);
    HeapFree(heap, 0, wideTmp);
    return (int)g_Eng.actualBytesWritten;
}
