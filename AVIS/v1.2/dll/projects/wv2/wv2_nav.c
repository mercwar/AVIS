#include "avis_wv2_internal.h"

AVIS_WV2_API int AVIS_CALL AvisWv2_NavigateW(const AVIS_WCHAR* wUrl, uint32_t timeoutMs) {
    if (!wUrl || !wUrl[0]) return 0;
    if (!g_Eng.webView && !AvisWv2_InitW(NULL)) return 0;

    lstrcpynW(g_Eng.state.currentUrl, wUrl, 512);
    g_Eng.state.isNavigating = 1;
    InterlockedExchange(&g_Eng.isNavComplete, 0);

    if (FAILED(ICoreWebView2_Navigate(g_Eng.webView, wUrl))) {
        g_Eng.state.isNavigating = 0;
        return 0;
    }

    if (timeoutMs > 0) {
        LONG zeroVal = 0;
        DWORD start  = GetTickCount();
        while (!InterlockedOr(&g_Eng.isNavComplete, zeroVal)) {
            if (GetTickCount() - start > timeoutMs) break;
            Wv2_PumpMessagesBriefly();
            Sleep(5);
        }
    }
    return 1;
}

AVIS_WV2_API int AVIS_CALL AvisWv2_NavigateHtmlW(const AVIS_WCHAR* wHtml, uint32_t timeoutMs) {
    if (!wHtml) return 0;
    if (!g_Eng.webView && !AvisWv2_InitW(NULL)) return 0;

    lstrcpynW(g_Eng.state.currentUrl, L"about:srcdoc", 512);
    g_Eng.state.isNavigating = 1;
    InterlockedExchange(&g_Eng.isNavComplete, 0);

    if (FAILED(ICoreWebView2_NavigateToString(g_Eng.webView, wHtml))) {
        g_Eng.state.isNavigating = 0;
        return 0;
    }

    if (timeoutMs > 0) {
        LONG zeroVal = 0;
        DWORD start  = GetTickCount();
        while (!InterlockedOr(&g_Eng.isNavComplete, zeroVal)) {
            if (GetTickCount() - start > timeoutMs) break;
            Wv2_PumpMessagesBriefly();
            Sleep(5);
        }
    }
    return 1;
}

AVIS_WV2_API int AVIS_CALL AvisWv2_ExecScriptW(const AVIS_WCHAR* wJsCode, AVIS_WCHAR* outResultBuf, int maxChars, uint32_t timeoutMs) {
    if (!wJsCode || !wJsCode[0]) return 0;
    if (!g_Eng.webView && !AvisWv2_InitW(NULL)) return 0;

    HANDLE heap = GetProcessHeap();
    ExecCompletedHandler* execHandler = (ExecCompletedHandler*)HeapAlloc(heap, HEAP_ZERO_MEMORY, sizeof(ExecCompletedHandler));
    if (!execHandler) return 0;
    execHandler->lpVtbl   = &g_ExecVtbl;
    execHandler->refCount = 1;

    g_Eng.execResultWide     = outResultBuf;
    g_Eng.execResultMaxChars = (outResultBuf && maxChars > 0) ? (DWORD)maxChars : 0;
    InterlockedExchange(&g_Eng.isExecComplete, 0);

    HRESULT hr = ICoreWebView2_ExecuteScript(g_Eng.webView, wJsCode, (ICoreWebView2ExecuteScriptCompletedHandler*)execHandler);
    if (FAILED(hr)) {
        Wv2_GenericRelease(execHandler);
        return 0;
    }

    LONG zeroVal  = 0;
    DWORD maxWait = (timeoutMs > 0) ? timeoutMs : 10000;
    DWORD start   = GetTickCount();
    while (!InterlockedOr(&g_Eng.isExecComplete, zeroVal)) {
        if (GetTickCount() - start > maxWait) {
            g_Eng.execResultWide = NULL;
            Wv2_GenericRelease(execHandler);
            return 0;
        }
        Wv2_PumpMessagesBriefly();
        Sleep(5);
    }

    g_Eng.execResultWide = NULL;
    Wv2_GenericRelease(execHandler);
    return 1;
}

AVIS_WV2_API int AVIS_CALL AvisWv2_WaitWebMessageW(AVIS_WCHAR* outMsgBuf, int maxChars, uint32_t timeoutMs) {
    if (!g_Eng.webView) return 0;

    g_Eng.responseBuffer     = g_Eng.internalBuffer;
    g_Eng.responseBufferSize = AVIS_WV2_MAX_BUF;
    InterlockedExchange(&g_Eng.isComplete, 0);
    g_Eng.actualBytesWritten = 0;

    LONG zeroVal  = 0;
    DWORD maxWait = (timeoutMs > 0) ? timeoutMs : 15000;
    DWORD start   = GetTickCount();
    while (!InterlockedOr(&g_Eng.isComplete, zeroVal)) {
        if (GetTickCount() - start > maxWait) return 0;
        Wv2_PumpMessagesBriefly();
        Sleep(5);
    }

    if (outMsgBuf && maxChars > 0) {
        return AvisWv2_GetLastResponseW(outMsgBuf, maxChars);
    }
    return (int)g_Eng.actualBytesWritten;
}

AVIS_WV2_API AVIS_JSON_HANDLE AVIS_CALL AvisWv2_EvalToJsonW(const AVIS_WCHAR* wJsCode, uint32_t timeoutMs) {
    if (!wJsCode || !pfnJsonParseW) return 0;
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
