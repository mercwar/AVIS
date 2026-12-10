#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef COBJMACROS
#define COBJMACROS
#endif

#include <windows.h>
#include <objbase.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <WebView2.h>

#define AVIS_WV2_UI_EXPORTS
#include "avis_wv2_ui.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "kernel32.lib")
#pragma comment(lib, "ole32.lib")

#define IDC_WV_URL_CTRL 2104

typedef HRESULT (STDAPICALLTYPE *PFN_CreateCoreWebView2EnvironmentWithOptions)(
    PCWSTR browserExecutableFolder,
    PCWSTR userDataFolder,
    ICoreWebView2EnvironmentOptions* environmentOptions,
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler* environmentCreatedHandler
);

typedef struct AvisBrowserC AvisBrowserC;

typedef struct {
    ICoreWebView2SourceChangedEventHandlerVtbl* lpVtbl;
    LONG          refCount;
    AvisBrowserC* inst;
} SourceChangedHandlerC;

typedef struct {
    ICoreWebView2CreateCoreWebView2ControllerCompletedHandlerVtbl* lpVtbl;
    LONG          refCount;
    AvisBrowserC* inst;
} CtrlCompletedHandlerC;

typedef struct {
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandlerVtbl* lpVtbl;
    LONG          refCount;
    AvisBrowserC* inst;
} EnvCompletedHandlerC;

struct AvisBrowserC {
    HWND                      hwndHost;
    BOOL                      isClosed;
    ICoreWebView2Environment* pEnv;
    ICoreWebView2Controller*  pCtrl;
    ICoreWebView2*            pWebView;
    EventRegistrationToken    sourceChangedToken;
    wchar_t*                  pendingUrl;
    wchar_t*                  pendingHtml;
};

static HMODULE g_hLoader = NULL;
static PFN_CreateCoreWebView2EnvironmentWithOptions g_pfnCreateEnv = NULL;

static int EnsureLoader(void) {
    if (g_pfnCreateEnv) return 1;
    g_hLoader = GetModuleHandleW(L"WebView2Loader.dll");
    if (!g_hLoader) g_hLoader = LoadLibraryW(L"ext\\WebView2Loader.dll");
    if (!g_hLoader) g_hLoader = LoadLibraryW(L"WebView2Loader.dll");
    if (!g_hLoader) return 0;
    g_pfnCreateEnv = (PFN_CreateCoreWebView2EnvironmentWithOptions)GetProcAddress(
        g_hLoader, "CreateCoreWebView2EnvironmentWithOptions"
    );
    return g_pfnCreateEnv != NULL ? 1 : 0;
}

static void SyncWebViewBoundsExplicit(AvisBrowserC* inst, int width, int height) {
    RECT rc;
    if (!inst || !inst->pCtrl) return;
    rc.left   = 0;
    rc.top    = 0;
    rc.right  = width > 0 ? width : 1;
    rc.bottom = height > 0 ? height : 1;
    inst->pCtrl->lpVtbl->put_Bounds(inst->pCtrl, rc);
}

static void SyncWebViewBounds(AvisBrowserC* inst) {
    RECT rc;
    if (!inst || !inst->pCtrl || !inst->hwndHost || !IsWindow(inst->hwndHost)) return;
    GetClientRect(inst->hwndHost, &rc);
    SyncWebViewBoundsExplicit(inst, rc.right - rc.left, rc.bottom - rc.top);
}


static void PushUrlToParentAddressBar(AvisBrowserC* inst, const wchar_t* wUrl) {
    HWND hParent;
    if (!inst || !wUrl || !wUrl[0]) return;
    if (inst->hwndHost && IsWindow(inst->hwndHost)) {
        hParent = GetParent(inst->hwndHost);
        if (hParent && IsWindow(hParent)) {
            SetDlgItemTextW(hParent, IDC_WV_URL_CTRL, wUrl);
        }
    }
}

/* ---- SourceChanged Event Handler (Follows Every WebView2 Navigation) ---- */
static HRESULT STDMETHODCALLTYPE Src_QueryInterface(ICoreWebView2SourceChangedEventHandler* This, REFIID riid, void** ppv) {
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_ICoreWebView2SourceChangedEventHandler)) {
        *ppv = This;
        This->lpVtbl->AddRef(This);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE Src_AddRef(ICoreWebView2SourceChangedEventHandler* This) {
    SourceChangedHandlerC* h = (SourceChangedHandlerC*)This;
    return (ULONG)InterlockedIncrement(&h->refCount);
}

static ULONG STDMETHODCALLTYPE Src_Release(ICoreWebView2SourceChangedEventHandler* This) {
    SourceChangedHandlerC* h = (SourceChangedHandlerC*)This;
    ULONG r = (ULONG)InterlockedDecrement(&h->refCount);
    if (r == 0) free(h);
    return r;
}

static HRESULT STDMETHODCALLTYPE Src_Invoke(ICoreWebView2SourceChangedEventHandler* This, ICoreWebView2* sender, ICoreWebView2SourceChangedEventArgs* args) {
    SourceChangedHandlerC* h = (SourceChangedHandlerC*)This;
    AvisBrowserC* inst = h->inst;
    LPWSTR uri = NULL;
    (void)args;

    if (sender && inst && !inst->isClosed) {
        if (SUCCEEDED(sender->lpVtbl->get_Source(sender, &uri)) && uri) {
            if (inst->pendingUrl) free(inst->pendingUrl);
            inst->pendingUrl = _wcsdup(uri);
            PushUrlToParentAddressBar(inst, uri);
            CoTaskMemFree(uri);
        }
    }
    return S_OK;
}

static ICoreWebView2SourceChangedEventHandlerVtbl g_SrcVtbl = {
    Src_QueryInterface,
    Src_AddRef,
    Src_Release,
    Src_Invoke
};

/* ---- Controller Completed Handler (Pure C COM) ---- */
static HRESULT STDMETHODCALLTYPE Ctrl_QueryInterface(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler* This, REFIID riid, void** ppv) {
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_ICoreWebView2CreateCoreWebView2ControllerCompletedHandler)) {
        *ppv = This;
        This->lpVtbl->AddRef(This);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE Ctrl_AddRef(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler* This) {
    CtrlCompletedHandlerC* h = (CtrlCompletedHandlerC*)This;
    return (ULONG)InterlockedIncrement(&h->refCount);
}

static ULONG STDMETHODCALLTYPE Ctrl_Release(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler* This) {
    CtrlCompletedHandlerC* h = (CtrlCompletedHandlerC*)This;
    ULONG r = (ULONG)InterlockedDecrement(&h->refCount);
    if (r == 0) free(h);
    return r;
}

static HRESULT STDMETHODCALLTYPE Ctrl_Invoke(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler* This, HRESULT result, ICoreWebView2Controller* controller) {
    CtrlCompletedHandlerC* h = (CtrlCompletedHandlerC*)This;
    AvisBrowserC* inst = h->inst;
    if (SUCCEEDED(result) && controller && inst && !inst->isClosed) {
        inst->pCtrl = controller;
        inst->pCtrl->lpVtbl->AddRef(inst->pCtrl);
        inst->pCtrl->lpVtbl->get_CoreWebView2(inst->pCtrl, &inst->pWebView);
        inst->pCtrl->lpVtbl->put_IsVisible(inst->pCtrl, TRUE);
        SyncWebViewBounds(inst);

        if (inst->pWebView) {
            SourceChangedHandlerC* srcCb = (SourceChangedHandlerC*)calloc(1, sizeof(SourceChangedHandlerC));
            if (srcCb) {
                srcCb->lpVtbl   = &g_SrcVtbl;
                srcCb->refCount = 1;
                srcCb->inst     = inst;
                inst->pWebView->lpVtbl->add_SourceChanged(
                    inst->pWebView,
                    (ICoreWebView2SourceChangedEventHandler*)srcCb,
                    &inst->sourceChangedToken
                );
                srcCb->lpVtbl->Release((ICoreWebView2SourceChangedEventHandler*)srcCb);
            }

            if (inst->pendingHtml && inst->pendingHtml[0]) {
                inst->pWebView->lpVtbl->NavigateToString(inst->pWebView, inst->pendingHtml);
            } else if (inst->pendingUrl && inst->pendingUrl[0]) {
                PushUrlToParentAddressBar(inst, inst->pendingUrl);
                inst->pWebView->lpVtbl->Navigate(inst->pWebView, inst->pendingUrl);
            }
        }
    }
    return S_OK;
}

static ICoreWebView2CreateCoreWebView2ControllerCompletedHandlerVtbl g_CtrlVtbl = {
    Ctrl_QueryInterface,
    Ctrl_AddRef,
    Ctrl_Release,
    Ctrl_Invoke
};

/* ---- Environment Completed Handler (Pure C COM) ---- */
static HRESULT STDMETHODCALLTYPE Env_QueryInterface(ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler* This, REFIID riid, void** ppv) {
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler)) {
        *ppv = This;
        This->lpVtbl->AddRef(This);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE Env_AddRef(ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler* This) {
    EnvCompletedHandlerC* h = (EnvCompletedHandlerC*)This;
    return (ULONG)InterlockedIncrement(&h->refCount);
}

static ULONG STDMETHODCALLTYPE Env_Release(ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler* This) {
    EnvCompletedHandlerC* h = (EnvCompletedHandlerC*)This;
    ULONG r = (ULONG)InterlockedDecrement(&h->refCount);
    if (r == 0) free(h);
    return r;
}

static HRESULT STDMETHODCALLTYPE Env_Invoke(ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler* This, HRESULT result, ICoreWebView2Environment* env) {
    EnvCompletedHandlerC* h = (EnvCompletedHandlerC*)This;
    AvisBrowserC* inst = h->inst;
    if (SUCCEEDED(result) && env && inst && !inst->isClosed && IsWindow(inst->hwndHost)) {
        CtrlCompletedHandlerC* ctrlCb = (CtrlCompletedHandlerC*)calloc(1, sizeof(CtrlCompletedHandlerC));
        inst->pEnv = env;
        inst->pEnv->lpVtbl->AddRef(inst->pEnv);
        if (ctrlCb) {
            ctrlCb->lpVtbl   = &g_CtrlVtbl;
            ctrlCb->refCount = 1;
            ctrlCb->inst     = inst;
            env->lpVtbl->CreateCoreWebView2Controller(
                env,
                inst->hwndHost,
                (ICoreWebView2CreateCoreWebView2ControllerCompletedHandler*)ctrlCb
            );
            ctrlCb->lpVtbl->Release((ICoreWebView2CreateCoreWebView2ControllerCompletedHandler*)ctrlCb);
        }
    }
    return S_OK;
}

static ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandlerVtbl g_EnvVtbl = {
    Env_QueryInterface,
    Env_AddRef,
    Env_Release,
    Env_Invoke
};

static LRESULT CALLBACK HostChildWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    AvisBrowserC* inst = (AvisBrowserC*)GetPropW(hwnd, L"AVIS_INST");
    if (uMsg == WM_SIZE && inst) {
        int w = (int)(short)LOWORD(lParam);
        int h = (int)(short)HIWORD(lParam);
        SyncWebViewBoundsExplicit(inst, w, h);
        return 0;
    }
    if (uMsg == WM_DESTROY && inst) {
        inst->isClosed = TRUE;
        RemovePropW(hwnd, L"AVIS_INST");
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}


static void EnsureHostChildClass(void) {
    static int registered = 0;
    WNDCLASSEXW wc;
    if (registered) return;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = HostChildWndProc;
    wc.hInstance     = GetModuleHandleW(NULL);
    wc.hCursor       = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"AvisWv2ChildSurface";
    RegisterClassExW(&wc);
    registered = 1;
}

AVIS_WV2_UI_API int AVIS_CALL AvisBrowser_IsReady(void) {
    return EnsureLoader();
}

AVIS_WV2_UI_API AVIS_BROWSER_HANDLE AVIS_CALL AvisBrowser_AttachW(AVIS_HANDLE parentHwnd, const AVIS_WCHAR* wInitialUrl, const AVIS_WCHAR* wUserDataDir) {
    HWND hParent = (HWND)parentHwnd;
    RECT rc;
    int w, h;
    HWND hwndHost;
    AvisBrowserC* inst;
    EnvCompletedHandlerC* envCb;
    HRESULT hr;

    if (!hParent || !IsWindow(hParent) || !EnsureLoader()) return 0;

    OleInitialize(NULL);
    EnsureHostChildClass();

    GetClientRect(hParent, &rc);
    w = (rc.right - rc.left) > 0 ? (rc.right - rc.left) : 700;
    h = (rc.bottom - rc.top) > 30 ? (rc.bottom - rc.top - 30) : 450;

    hwndHost = CreateWindowExW(
        0,
        L"AvisWv2ChildSurface",
        L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
        0, 30, w, h,
        hParent,
        NULL,
        GetModuleHandleW(NULL),
        NULL
    );
    if (!hwndHost) return 0;

    inst = (AvisBrowserC*)calloc(1, sizeof(AvisBrowserC));
    if (!inst) {
        DestroyWindow(hwndHost);
        return 0;
    }

    inst->hwndHost = hwndHost;
    if (wInitialUrl && wInitialUrl[0]) {
        inst->pendingUrl = _wcsdup(wInitialUrl);
        PushUrlToParentAddressBar(inst, wInitialUrl);
    }

       SetPropW(hwndHost, L"AVIS_INST", (HANDLE)inst);


    envCb = (EnvCompletedHandlerC*)calloc(1, sizeof(EnvCompletedHandlerC));
    if (!envCb) {
        DestroyWindow(hwndHost);
        if (inst->pendingUrl) free(inst->pendingUrl);
        free(inst);
        return 0;
    }

    envCb->lpVtbl   = &g_EnvVtbl;
    envCb->refCount = 1;
    envCb->inst     = inst;

    hr = g_pfnCreateEnv(
        NULL,
        (wUserDataDir && wUserDataDir[0]) ? wUserDataDir : NULL,
        NULL,
        (ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*)envCb
    );
    envCb->lpVtbl->Release((ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*)envCb);

    if (FAILED(hr)) {
        DestroyWindow(hwndHost);
        if (inst->pendingUrl) free(inst->pendingUrl);
        free(inst);
        return 0;
    }

    return (AVIS_BROWSER_HANDLE)(UINT_PTR)inst;
}

AVIS_WV2_UI_API AVIS_BROWSER_HANDLE AVIS_CALL AvisBrowser_OpenWindowW(const AVIS_WCHAR* wTitle, int x, int y, int width, int height, const AVIS_WCHAR* wInitialUrl) {
    (void)wTitle; (void)x; (void)y; (void)width; (void)height; (void)wInitialUrl;
    return 0;
}

AVIS_WV2_UI_API AVIS_BROWSER_HANDLE AVIS_CALL AvisBrowser_OpenToolbarWindowW(const AVIS_WCHAR* wTitle, int x, int y, int width, int height, const AVIS_WCHAR* wInitialUrl) {
    (void)wTitle; (void)x; (void)y; (void)width; (void)height; (void)wInitialUrl;
    return 0;
}

AVIS_WV2_UI_API int AVIS_CALL AvisBrowser_NavigateW(AVIS_BROWSER_HANDLE hBrowser, const AVIS_WCHAR* wUrl) {
    AvisBrowserC* inst = (AvisBrowserC*)(UINT_PTR)hBrowser;
    if (!inst || !wUrl || !wUrl[0]) return 0;
    if (inst->pendingUrl) free(inst->pendingUrl);
    inst->pendingUrl = _wcsdup(wUrl);
    PushUrlToParentAddressBar(inst, wUrl);
    if (inst->pWebView) {
        return SUCCEEDED(inst->pWebView->lpVtbl->Navigate(inst->pWebView, wUrl)) ? 1 : 0;
    }
    return 1;
}

AVIS_WV2_UI_API int AVIS_CALL AvisBrowser_SetHtmlW(AVIS_BROWSER_HANDLE hBrowser, const AVIS_WCHAR* wHtml) {
    AvisBrowserC* inst = (AvisBrowserC*)(UINT_PTR)hBrowser;
    if (!inst || !wHtml) return 0;
    if (inst->pendingHtml) free(inst->pendingHtml);
    inst->pendingHtml = _wcsdup(wHtml);
    if (inst->pWebView) {
        return SUCCEEDED(inst->pWebView->lpVtbl->NavigateToString(inst->pWebView, wHtml)) ? 1 : 0;
    }
    return 1;
}

AVIS_WV2_UI_API int AVIS_CALL AvisBrowser_ExecScriptW(AVIS_BROWSER_HANDLE hBrowser, const AVIS_WCHAR* wJavaScript) {
    AvisBrowserC* inst = (AvisBrowserC*)(UINT_PTR)hBrowser;
    if (!inst || !inst->pWebView || !wJavaScript) return 0;
    return SUCCEEDED(inst->pWebView->lpVtbl->ExecuteScript(inst->pWebView, wJavaScript, NULL)) ? 1 : 0;
}

AVIS_WV2_UI_API int AVIS_CALL AvisBrowser_Resize(AVIS_BROWSER_HANDLE hBrowser, int x, int y, int width, int height) {
    AvisBrowserC* inst = (AvisBrowserC*)(UINT_PTR)hBrowser;
    if (!inst || !inst->hwndHost || !IsWindow(inst->hwndHost)) return 0;
    if (width < 1) width = 1;
    if (height < 1) height = 1;
    SetWindowPos(inst->hwndHost, HWND_TOP, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
    SyncWebViewBoundsExplicit(inst, width, height);
    return 1;
}


AVIS_WV2_UI_API int AVIS_CALL AvisBrowser_SetVisible(AVIS_BROWSER_HANDLE hBrowser, int visible) {
    AvisBrowserC* inst = (AvisBrowserC*)(UINT_PTR)hBrowser;
    if (!inst) return 0;
    if (inst->hwndHost && IsWindow(inst->hwndHost)) {
        ShowWindow(inst->hwndHost, visible ? SW_SHOW : SW_HIDE);
    }
    if (inst->pCtrl) {
        inst->pCtrl->lpVtbl->put_IsVisible(inst->pCtrl, visible ? TRUE : FALSE);
    }
    return 1;
}

AVIS_WV2_UI_API int AVIS_CALL AvisBrowser_GoBack(AVIS_BROWSER_HANDLE hBrowser) {
    AvisBrowserC* inst = (AvisBrowserC*)(UINT_PTR)hBrowser;
    if (!inst || !inst->pWebView) return 0;
    return SUCCEEDED(inst->pWebView->lpVtbl->GoBack(inst->pWebView)) ? 1 : 0;
}

AVIS_WV2_UI_API int AVIS_CALL AvisBrowser_GoForward(AVIS_BROWSER_HANDLE hBrowser) {
    AvisBrowserC* inst = (AvisBrowserC*)(UINT_PTR)hBrowser;
    if (!inst || !inst->pWebView) return 0;
    return SUCCEEDED(inst->pWebView->lpVtbl->GoForward(inst->pWebView)) ? 1 : 0;
}

AVIS_WV2_UI_API int AVIS_CALL AvisBrowser_Reload(AVIS_BROWSER_HANDLE hBrowser) {
    AvisBrowserC* inst = (AvisBrowserC*)(UINT_PTR)hBrowser;
    if (!inst || !inst->pWebView) return 0;
    return SUCCEEDED(inst->pWebView->lpVtbl->Reload(inst->pWebView)) ? 1 : 0;
}

AVIS_WV2_UI_API AVIS_HANDLE AVIS_CALL AvisBrowser_GetHwnd(AVIS_BROWSER_HANDLE hBrowser) {
    AvisBrowserC* inst = (AvisBrowserC*)(UINT_PTR)hBrowser;
    return inst ? (AVIS_HANDLE)inst->hwndHost : NULL;
}

AVIS_WV2_UI_API void AVIS_CALL AvisBrowser_WaitClosed(AVIS_BROWSER_HANDLE hBrowser) {
    (void)hBrowser;
}

AVIS_WV2_UI_API void AVIS_CALL AvisBrowser_Close(AVIS_BROWSER_HANDLE hBrowser) {
    AvisBrowserC* inst = (AvisBrowserC*)(UINT_PTR)hBrowser;
    if (!inst) return;
    inst->isClosed = TRUE;
    if (inst->pWebView && inst->sourceChangedToken.value != 0) {
        inst->pWebView->lpVtbl->remove_SourceChanged(inst->pWebView, inst->sourceChangedToken);
    }
    if (inst->pCtrl) {
        inst->pCtrl->lpVtbl->Close(inst->pCtrl);
        inst->pCtrl->lpVtbl->Release(inst->pCtrl);
        inst->pCtrl = NULL;
    }
    if (inst->pWebView) {
        inst->pWebView->lpVtbl->Release(inst->pWebView);
        inst->pWebView = NULL;
    }
    if (inst->pEnv) {
        inst->pEnv->lpVtbl->Release(inst->pEnv);
        inst->pEnv = NULL;
    }
    if (inst->hwndHost && IsWindow(inst->hwndHost)) {
        SetWindowLongPtrW(inst->hwndHost, GWLP_USERDATA, 0);
        DestroyWindow(inst->hwndHost);
    }
    if (inst->pendingUrl) free(inst->pendingUrl);
    if (inst->pendingHtml) free(inst->pendingHtml);
    free(inst);
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)hinstDLL; (void)fdwReason; (void)lpvReserved;
    return TRUE;
}
