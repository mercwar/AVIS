#include "avis_wv2_internal.h"

static WNDPROC g_OrigContainerProc = NULL;

static LRESULT CALLBACK Wv2_ContainerSubclassProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
        case WM_ERASEBKGND:
            return 1;

        case WM_SIZE: {
            if (g_Eng.webViewCtrl) {
                RECT rc = { 0, 0, LOWORD(lParam), HIWORD(lParam) };
                ICoreWebView2Controller_put_Bounds(g_Eng.webViewCtrl, rc);
            }
            return 0;
        }

        case WM_DESTROY: {
            WNDPROC orig = g_OrigContainerProc;
            g_OrigContainerProc = NULL;
            if (orig) {
                SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)orig);
            }
            AvisWv2_Shutdown();
            if (orig) return CallWindowProcW(orig, hwnd, uMsg, wParam, lParam);
            return 0;
        }
    }

    if (g_OrigContainerProc) {
        return CallWindowProcW(g_OrigContainerProc, hwnd, uMsg, wParam, lParam);
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}




AVIS_WV2_API int AVIS_CALL AvisWv2_IsReady(void) {
    return Wv2_WaitForExposedAvisDefs(300);
}

AVIS_WV2_API AVIS_HANDLE AVIS_CALL AvisWv2_GetHostHwnd(void) {
    return (AVIS_HANDLE)g_Eng.hwndParent;
}

AVIS_WV2_API int AVIS_CALL AvisWv2_InitW(const AVIS_WCHAR* wUserDataDir) {
    Wv2_WaitForExposedAvisDefs(300);
    if (g_Eng.webView) return 1;

    HRESULT hr = OleInitialize(NULL);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) return 0;
    g_Eng.didInitOle = (hr == S_OK || hr == S_FALSE) ? TRUE : FALSE;

    HANDLE heap = GetProcessHeap();
    if (!g_Eng.internalBuffer) {
        g_Eng.internalBuffer = (char*)HeapAlloc(heap, HEAP_ZERO_MEMORY, AVIS_WV2_MAX_BUF);
    }
    g_Eng.responseBuffer     = g_Eng.internalBuffer;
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
    envHandler->lpVtbl   = &g_EnvVtbl;
    envHandler->refCount = 1;

    InterlockedExchange(&g_Eng.isEnvComplete, 0);
    hr = CreateCoreWebView2EnvironmentWithOptions(
        NULL, cacheDir, NULL,
        (ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*)envHandler
    );
    if (FAILED(hr)) {
        Wv2_GenericRelease(envHandler);
        return 0;
    }

    LONG zeroVal = 0;
    DWORD start  = GetTickCount();
    while (!InterlockedOr(&g_Eng.isEnvComplete, zeroVal)) {
        if (GetTickCount() - start > 15000) break;
        Wv2_PumpMessagesBriefly();
        Sleep(5);
    }
    Wv2_GenericRelease(envHandler);
    if (!g_Eng.webViewEnv) return 0;

    if (!g_Eng.hwndParent) {
        g_Eng.hwndParent = CreateWindowExW(
            0, L"STATIC", L"AvisWv2_HeadlessHost",
            WS_OVERLAPPED, 0, 0, 0, 0,
            NULL, NULL, NULL, NULL
        );
        if (!g_Eng.hwndParent) return 0;
        g_Eng.ownsHostHwnd = 1;
    }

    CtrlCompletedHandler* ctrlHandler = (CtrlCompletedHandler*)HeapAlloc(heap, HEAP_ZERO_MEMORY, sizeof(CtrlCompletedHandler));
    if (!ctrlHandler) return 0;
    ctrlHandler->lpVtbl   = &g_CtrlVtbl;
    ctrlHandler->refCount = 1;

    InterlockedExchange(&g_Eng.isControllerComplete, 0);
    hr = ICoreWebView2Environment_CreateCoreWebView2Controller(
        g_Eng.webViewEnv, g_Eng.hwndParent,
        (ICoreWebView2CreateCoreWebView2ControllerCompletedHandler*)ctrlHandler
    );
    if (FAILED(hr)) {
        Wv2_GenericRelease(ctrlHandler);
        return 0;
    }

    start = GetTickCount();
    while (!InterlockedOr(&g_Eng.isControllerComplete, zeroVal)) {
        if (GetTickCount() - start > 15000) break;
        Wv2_PumpMessagesBriefly();
        Sleep(5);
    }
    Wv2_GenericRelease(ctrlHandler);
    if (!g_Eng.webViewCtrl || !g_Eng.webView) return 0;

    RECT bounds = { 0, 0, 1280, 800 };
    ICoreWebView2Controller_put_Bounds(g_Eng.webViewCtrl, bounds);
    ICoreWebView2Controller_put_IsVisible(g_Eng.webViewCtrl, FALSE);

    MsgReceivedHandler* msgHandler = (MsgReceivedHandler*)HeapAlloc(heap, HEAP_ZERO_MEMORY, sizeof(MsgReceivedHandler));
    if (msgHandler) {
        msgHandler->lpVtbl   = &g_MsgVtbl;
        msgHandler->refCount = 1;
        ICoreWebView2_add_WebMessageReceived(g_Eng.webView, (ICoreWebView2WebMessageReceivedEventHandler*)msgHandler, &g_Eng.msgToken);
        Wv2_GenericRelease(msgHandler);
    }

    NavCompletedHandler* navHandler = (NavCompletedHandler*)HeapAlloc(heap, HEAP_ZERO_MEMORY, sizeof(NavCompletedHandler));
    if (navHandler) {
        navHandler->lpVtbl   = &g_NavVtbl;
        navHandler->refCount = 1;
        ICoreWebView2_add_NavigationCompleted(g_Eng.webView, (ICoreWebView2NavigationCompletedEventHandler*)navHandler, &g_Eng.navToken);
        Wv2_GenericRelease(navHandler);
    }

    NewWindowRequestedHandler* newWinHandler = (NewWindowRequestedHandler*)HeapAlloc(heap, HEAP_ZERO_MEMORY, sizeof(NewWindowRequestedHandler));
    if (newWinHandler) {
        newWinHandler->lpVtbl   = &g_NewWinVtbl;
        newWinHandler->refCount = 1;
        ICoreWebView2_add_NewWindowRequested(g_Eng.webView, (ICoreWebView2NewWindowRequestedEventHandler*)newWinHandler, &g_Eng.newWinToken);
        Wv2_GenericRelease(newWinHandler);
    }

    g_Eng.state.isInitialized = 1;
    Wv2_SyncWebViewToTracker();
    return 1;
}

AVIS_WV2_API int AVIS_CALL AvisWv2_AttachW(AVIS_HANDLE parentHwnd, const AVIS_WCHAR* wUserDataDir) {
    HWND hParent = (HWND)(uintptr_t)parentHwnd;
    if (!hParent || !IsWindow(hParent)) return 0;

    if (g_Eng.webView) {
        AvisWv2_Shutdown();
    }

    g_Eng.hwndParent   = hParent;
    g_Eng.ownsHostHwnd = 0;

    if (!AvisWv2_InitW(wUserDataDir)) {
        g_Eng.hwndParent   = NULL;
        g_Eng.ownsHostHwnd = 0;
        return 0;
    }

    if (g_Eng.webViewCtrl) {
        RECT rc = { 0 };
        GetClientRect(hParent, &rc);
        if (rc.right <= rc.left) rc.right = 1000;
        if (rc.bottom <= rc.top) rc.bottom = 650;
        ICoreWebView2Controller_put_Bounds(g_Eng.webViewCtrl, rc);
        ICoreWebView2Controller_put_IsVisible(g_Eng.webViewCtrl, TRUE);
        ICoreWebView2Controller_MoveFocus(g_Eng.webViewCtrl, COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
    }


    if (!g_OrigContainerProc) {
        g_OrigContainerProc = (WNDPROC)SetWindowLongPtrW(hParent, GWLP_WNDPROC, (LONG_PTR)Wv2_ContainerSubclassProc);
    }
    return 1;
}

AVIS_WV2_API int AVIS_CALL AvisWv2_Resize(int x, int y, int width, int height) {
    if (!g_Eng.webViewCtrl) return 0;
    RECT bounds = { x, y, x + width, y + height };
    ICoreWebView2Controller_put_Bounds(g_Eng.webViewCtrl, bounds);
    ICoreWebView2Controller_put_IsVisible(g_Eng.webViewCtrl, TRUE);
    return 1;
}

AVIS_WV2_API void AVIS_CALL AvisWv2_Shutdown(void) {
    BOOL hadOle = g_Eng.didInitOle;

    if (g_Eng.hwndParent && g_OrigContainerProc) {
        SetWindowLongPtrW(g_Eng.hwndParent, GWLP_WNDPROC, (LONG_PTR)g_OrigContainerProc);
        g_OrigContainerProc = NULL;
    }

    if (pfnTrackDelEx) {
        pfnTrackDelEx(FG_NS_ID64, AVIS_WV2_INSTANCE_KEY);
        if (g_Eng.hwndParent) pfnTrackDelEx(FG_NS_USER, (uint64_t)(uintptr_t)g_Eng.hwndParent);
        if (g_Eng.webView)    pfnTrackDelEx(FG_NS_MODULE, (uint64_t)(uintptr_t)g_Eng.webView);
    }

    if (g_Eng.webView) {
        ICoreWebView2_remove_WebMessageReceived(g_Eng.webView, g_Eng.msgToken);
        ICoreWebView2_remove_NavigationCompleted(g_Eng.webView, g_Eng.navToken);
        ICoreWebView2_remove_NewWindowRequested(g_Eng.webView, g_Eng.newWinToken);
        ICoreWebView2_Release(g_Eng.webView);
        g_Eng.webView = NULL;
    }
    if (g_Eng.webViewCtrl) {
        ICoreWebView2Controller_Close(g_Eng.webViewCtrl);
        for (int i = 0; i < 10; i++) {
            Wv2_PumpMessagesBriefly();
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
        if (g_Eng.ownsHostHwnd) {
            DestroyWindow(g_Eng.hwndParent);
        }
        g_Eng.hwndParent   = NULL;
        g_Eng.ownsHostHwnd = 0;
    }
    if (g_Eng.internalBuffer) {
        HeapFree(GetProcessHeap(), 0, g_Eng.internalBuffer);
        g_Eng.internalBuffer = NULL;
    }
    if (hadOle) {
        OleUninitialize();
    }
    SecureZeroMemory(&g_Eng, sizeof(g_Eng));
}
