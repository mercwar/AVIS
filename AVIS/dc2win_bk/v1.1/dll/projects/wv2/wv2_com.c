#include "avis_wv2_internal.h"

static HRESULT STDMETHODCALLTYPE Generic_QueryInterface(void* This, REFIID riid, void** ppvObject) {
    (void)riid;
    if (!ppvObject) return E_POINTER;
    *ppvObject = This;
    return S_OK;
}

static ULONG STDMETHODCALLTYPE Generic_AddRef(void* This) {
    return InterlockedIncrement(&((EnvCompletedHandler*)This)->refCount);
}

ULONG STDMETHODCALLTYPE Wv2_GenericRelease(void* This) {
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
    }
    InterlockedExchange(&g_Eng.isControllerComplete, 1);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE Msg_Received(ICoreWebView2WebMessageReceivedEventHandler* This, ICoreWebView2* sender, ICoreWebView2WebMessageReceivedEventArgs* args) {
    (void)This;
    (void)sender;
    LPWSTR msgStr = NULL;
    if (SUCCEEDED(ICoreWebView2WebMessageReceivedEventArgs_TryGetWebMessageAsString(args, &msgStr)) && msgStr) {
        if (g_Eng.responseBuffer && g_Eng.responseBufferSize > 0) {
            if (wcsncmp(msgStr, L"ERROR:", 6) == 0) {
                int written = Wv2_WideToUtf8(msgStr, g_Eng.responseBuffer, (int)g_Eng.responseBufferSize);
                g_Eng.actualBytesWritten = (written > 0) ? (DWORD)(written - 1) : 0;
            } else {
                g_Eng.actualBytesWritten = Wv2_SafeBase64Decode(msgStr, g_Eng.responseBuffer, g_Eng.responseBufferSize);
                if (g_Eng.actualBytesWritten == 0) {
                    int written = Wv2_WideToUtf8(msgStr, g_Eng.responseBuffer, (int)g_Eng.responseBufferSize);
                    g_Eng.actualBytesWritten = (written > 0) ? (DWORD)(written - 1) : 0;
                }
            }
        }
        Wv2_SyncWebViewToTracker();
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
    Wv2_SyncWebViewToTracker();
    InterlockedExchange(&g_Eng.isNavComplete, 1);
    return S_OK;
}

typedef struct {
    HWND                                      hwndPopup;
    ICoreWebView2Controller*                  ctrl;
    ICoreWebView2*                            wv;
    ICoreWebView2NewWindowRequestedEventArgs* args;
    ICoreWebView2Deferral*                    deferral;
} Wv2PopupCtx;

static LRESULT CALLBACK Wv2_PopupWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    Wv2PopupCtx* pCtx = (Wv2PopupCtx*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (uMsg) {
        case WM_SIZE:
            if (pCtx && pCtx->ctrl) {
                RECT rc = { 0, 0, LOWORD(lParam), HIWORD(lParam) };
                ICoreWebView2Controller_put_Bounds(pCtx->ctrl, rc);
            }
            return 0;

        case WM_DESTROY:
            if (pCtx) {
                SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
                if (pCtx->wv) {
                    ICoreWebView2_Release(pCtx->wv);
                    pCtx->wv = NULL;
                }
                if (pCtx->ctrl) {
                    ICoreWebView2Controller_Close(pCtx->ctrl);
                    ICoreWebView2Controller_Release(pCtx->ctrl);
                    pCtx->ctrl = NULL;
                }
                HeapFree(GetProcessHeap(), 0, pCtx);
            }
            return 0;
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

typedef struct {
    ICoreWebView2CreateCoreWebView2ControllerCompletedHandlerVtbl* lpVtbl;
    LONG         refCount;
    Wv2PopupCtx* pCtx;
} PopupCtrlHandler;

static HRESULT STDMETHODCALLTYPE PopupCtrl_Completed(
    ICoreWebView2CreateCoreWebView2ControllerCompletedHandler* This,
    HRESULT result,
    ICoreWebView2Controller* ctrl
) {
    PopupCtrlHandler* self = (PopupCtrlHandler*)This;
    Wv2PopupCtx* pCtx = self ? self->pCtx : NULL;
    if (pCtx) {
        if (SUCCEEDED(result) && ctrl && IsWindow(pCtx->hwndPopup)) {
            pCtx->ctrl = ctrl;
            ICoreWebView2Controller_AddRef(ctrl);
            ICoreWebView2Controller_get_CoreWebView2(ctrl, &pCtx->wv);

            RECT rc = { 0 };
            GetClientRect(pCtx->hwndPopup, &rc);
            ICoreWebView2Controller_put_Bounds(ctrl, rc);
            ICoreWebView2Controller_put_IsVisible(ctrl, TRUE);

            if (pCtx->args && pCtx->wv) {
                ICoreWebView2NewWindowRequestedEventArgs_put_NewWindow(pCtx->args, pCtx->wv);
                ICoreWebView2NewWindowRequestedEventArgs_put_Handled(pCtx->args, TRUE);
            }
        }
        if (pCtx->deferral) {
            ICoreWebView2Deferral_Complete(pCtx->deferral);
            ICoreWebView2Deferral_Release(pCtx->deferral);
            pCtx->deferral = NULL;
        }
        if (pCtx->args) {
            ICoreWebView2NewWindowRequestedEventArgs_Release(pCtx->args);
            pCtx->args = NULL;
        }
    }
    return S_OK;
}

static ICoreWebView2CreateCoreWebView2ControllerCompletedHandlerVtbl g_PopupCtrlVtbl = {
    (HRESULT (STDMETHODCALLTYPE*)(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler*, REFIID, void**))Generic_QueryInterface,
    (ULONG (STDMETHODCALLTYPE*)(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler*))Generic_AddRef,
    (ULONG (STDMETHODCALLTYPE*)(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler*))Wv2_GenericRelease,
    PopupCtrl_Completed
};

static HRESULT STDMETHODCALLTYPE NewWindow_Requested(
    ICoreWebView2NewWindowRequestedEventHandler* This,
    ICoreWebView2* sender,
    ICoreWebView2NewWindowRequestedEventArgs* args
) {
    (void)This;
    (void)sender;
    if (!args || !g_Eng.webViewEnv) return S_OK;

    static BOOL s_clsRegistered = FALSE;
    if (!s_clsRegistered) {
        WNDCLASSEXW wc = { sizeof(WNDCLASSEXW) };
        wc.style         = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc   = Wv2_PopupWndProc;
        wc.hInstance     = GetModuleHandleW(NULL);
                wc.hCursor       = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));

        wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        wc.lpszClassName = L"AvisWv2PopupWindow";
        RegisterClassExW(&wc);
        s_clsRegistered = TRUE;
    }

    HANDLE heap = GetProcessHeap();
    Wv2PopupCtx* pCtx = (Wv2PopupCtx*)HeapAlloc(heap, HEAP_ZERO_MEMORY, sizeof(Wv2PopupCtx));
    if (!pCtx) return S_OK;

    ICoreWebView2Deferral* deferral = NULL;
    if (FAILED(ICoreWebView2NewWindowRequestedEventArgs_GetDeferral(args, &deferral)) || !deferral) {
        HeapFree(heap, 0, pCtx);
        return S_OK;
    }

    HWND hwndPop = CreateWindowExW(
        0, L"AvisWv2PopupWindow", L"AVIS Popup",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, 1024, 720,
        NULL, NULL, GetModuleHandleW(NULL), NULL
    );
    if (!hwndPop) {
        ICoreWebView2Deferral_Complete(deferral);
        ICoreWebView2Deferral_Release(deferral);
        HeapFree(heap, 0, pCtx);
        return S_OK;
    }

    SetWindowLongPtrW(hwndPop, GWLP_USERDATA, (LONG_PTR)pCtx);
    pCtx->hwndPopup = hwndPop;
    pCtx->args      = args;
    pCtx->deferral  = deferral;
    ICoreWebView2NewWindowRequestedEventArgs_AddRef(args);

    PopupCtrlHandler* handler = (PopupCtrlHandler*)HeapAlloc(heap, HEAP_ZERO_MEMORY, sizeof(PopupCtrlHandler));
    if (!handler) {
        DestroyWindow(hwndPop);
        return S_OK;
    }
    handler->lpVtbl   = &g_PopupCtrlVtbl;
    handler->refCount = 1;
    handler->pCtx     = pCtx;

    HRESULT hr = ICoreWebView2Environment_CreateCoreWebView2Controller(
        g_Eng.webViewEnv,
        hwndPop,
        (ICoreWebView2CreateCoreWebView2ControllerCompletedHandler*)handler
    );
    Wv2_GenericRelease(handler);

    if (FAILED(hr)) {
        ICoreWebView2Deferral_Complete(deferral);
        ICoreWebView2Deferral_Release(deferral);
        ICoreWebView2NewWindowRequestedEventArgs_Release(args);
        DestroyWindow(hwndPop);
    }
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

ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandlerVtbl g_EnvVtbl = {
    (HRESULT (STDMETHODCALLTYPE*)(ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*, REFIID, void**))Generic_QueryInterface,
    (ULONG (STDMETHODCALLTYPE*)(ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*))Generic_AddRef,
    (ULONG (STDMETHODCALLTYPE*)(ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*))Wv2_GenericRelease,
    Env_Completed
};

ICoreWebView2CreateCoreWebView2ControllerCompletedHandlerVtbl g_CtrlVtbl = {
    (HRESULT (STDMETHODCALLTYPE*)(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler*, REFIID, void**))Generic_QueryInterface,
    (ULONG (STDMETHODCALLTYPE*)(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler*))Generic_AddRef,
    (ULONG (STDMETHODCALLTYPE*)(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler*))Wv2_GenericRelease,
    Ctrl_Completed
};

ICoreWebView2WebMessageReceivedEventHandlerVtbl g_MsgVtbl = {
    (HRESULT (STDMETHODCALLTYPE*)(ICoreWebView2WebMessageReceivedEventHandler*, REFIID, void**))Generic_QueryInterface,
    (ULONG (STDMETHODCALLTYPE*)(ICoreWebView2WebMessageReceivedEventHandler*))Generic_AddRef,
    (ULONG (STDMETHODCALLTYPE*)(ICoreWebView2WebMessageReceivedEventHandler*))Wv2_GenericRelease,
    Msg_Received
};

ICoreWebView2NavigationCompletedEventHandlerVtbl g_NavVtbl = {
    (HRESULT (STDMETHODCALLTYPE*)(ICoreWebView2NavigationCompletedEventHandler*, REFIID, void**))Generic_QueryInterface,
    (ULONG (STDMETHODCALLTYPE*)(ICoreWebView2NavigationCompletedEventHandler*))Generic_AddRef,
    (ULONG (STDMETHODCALLTYPE*)(ICoreWebView2NavigationCompletedEventHandler*))Wv2_GenericRelease,
    Nav_Completed
};

ICoreWebView2NewWindowRequestedEventHandlerVtbl g_NewWinVtbl = {
    (HRESULT (STDMETHODCALLTYPE*)(ICoreWebView2NewWindowRequestedEventHandler*, REFIID, void**))Generic_QueryInterface,
    (ULONG (STDMETHODCALLTYPE*)(ICoreWebView2NewWindowRequestedEventHandler*))Generic_AddRef,
    (ULONG (STDMETHODCALLTYPE*)(ICoreWebView2NewWindowRequestedEventHandler*))Wv2_GenericRelease,
    NewWindow_Requested
};

ICoreWebView2ExecuteScriptCompletedHandlerVtbl g_ExecVtbl = {
    (HRESULT (STDMETHODCALLTYPE*)(ICoreWebView2ExecuteScriptCompletedHandler*, REFIID, void**))Generic_QueryInterface,
    (ULONG (STDMETHODCALLTYPE*)(ICoreWebView2ExecuteScriptCompletedHandler*))Generic_AddRef,
    (ULONG (STDMETHODCALLTYPE*)(ICoreWebView2ExecuteScriptCompletedHandler*))Wv2_GenericRelease,
    Exec_Completed
};
