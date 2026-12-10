#include "avis_wv2_internal.h"

AVIS_WV2_API int AVIS_CALL DarkCom_InitEngine(void) {
    return AvisWv2_InitW(NULL);
}

AVIS_WV2_API void AVIS_CALL DarkCom_ShutdownEngine(void) {
    AvisWv2_Shutdown();
}

AVIS_WV2_API int AVIS_CALL DarkCom_ExecuteFetch(const char* url, const char* method, const char* postData, char* outBuffer, AVIS_DWORD outBufferSize) {
    if (!url) return -1;
    Wv2_WaitForExposedAvisDefs(300);
    if (!g_Eng.webView) {
        if (!DarkCom_InitEngine()) return -1;
    }

    char* targetBuf = (outBuffer && outBufferSize > 0) ? outBuffer : g_Eng.internalBuffer;
    DWORD targetCap = (outBuffer && outBufferSize > 0) ? outBufferSize : AVIS_WV2_MAX_BUF;

    g_Eng.responseBuffer     = targetBuf;
    g_Eng.responseBufferSize = targetCap;
    g_Eng.actualBytesWritten = 0;
    if (targetBuf && targetCap > 0) targetBuf[0] = '\0';

    HANDLE heap  = GetProcessHeap();
    LONG zeroVal = 0;

    if (method && lstrcmpiA(method, "SCRIPT") == 0) {
        int wLen = MultiByteToWideChar(CP_UTF8, 0, url, -1, NULL, 0);
        wchar_t* wScript = (wchar_t*)HeapAlloc(heap, HEAP_ZERO_MEMORY, (SIZE_T)wLen * sizeof(wchar_t));
        if (!wScript) return -1;
        MultiByteToWideChar(CP_UTF8, 0, url, -1, wScript, wLen);

        InterlockedExchange(&g_Eng.isComplete, 0);
        ExecCompletedHandler* execHandler = (ExecCompletedHandler*)HeapAlloc(heap, HEAP_ZERO_MEMORY, sizeof(ExecCompletedHandler));
        if (execHandler) {
            execHandler->lpVtbl   = &g_ExecVtbl;
            execHandler->refCount = 1;
            ICoreWebView2_ExecuteScript(g_Eng.webView, wScript, (ICoreWebView2ExecuteScriptCompletedHandler*)execHandler);
        }
        HeapFree(heap, 0, wScript);

        DWORD tickStart = GetTickCount();
        while (!InterlockedOr(&g_Eng.isComplete, zeroVal)) {
            Wv2_PumpMessagesBriefly();
            Sleep(5);
            if (GetTickCount() - tickStart > 15000) break;
        }
        if (execHandler) Wv2_GenericRelease(execHandler);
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
        Wv2_SyncWebViewToTracker();

        ICoreWebView2_Navigate(g_Eng.webView, wUrl);

        DWORD navTick = GetTickCount();
        while (!InterlockedOr(&g_Eng.isNavComplete, zeroVal)) {
            Wv2_PumpMessagesBriefly();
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
        execHandler->lpVtbl   = &g_ExecVtbl;
        execHandler->refCount = 1;
        ICoreWebView2_ExecuteScript(g_Eng.webView, jsScript, (ICoreWebView2ExecuteScriptCompletedHandler*)execHandler);
    }
    HeapFree(heap, 0, jsScript);

    DWORD tickStart = GetTickCount();
    while (!InterlockedOr(&g_Eng.isComplete, zeroVal)) {
        Wv2_PumpMessagesBriefly();
        Sleep(5);
        if (GetTickCount() - tickStart > 15000) break;
    }
    if (execHandler) Wv2_GenericRelease(execHandler);

    if (targetBuf != g_Eng.internalBuffer && g_Eng.internalBuffer && g_Eng.actualBytesWritten > 0) {
        DWORD copyLen = (g_Eng.actualBytesWritten < AVIS_WV2_MAX_BUF - 1) ? g_Eng.actualBytesWritten : (AVIS_WV2_MAX_BUF - 1);
        CopyMemory(g_Eng.internalBuffer, targetBuf, copyLen);
        g_Eng.internalBuffer[copyLen] = '\0';
    }

    Wv2_SyncWebViewToTracker();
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
    if (!wUrl || !wUrl[0]) return -1;
    char urlUtf8[2048]  = { 0 };
    char methodUtf8[32] = { 0 };
    char postUtf8[8192] = { 0 };

    Wv2_WideToUtf8(wUrl, urlUtf8, 2048);
    if (wMethod && wMethod[0]) Wv2_WideToUtf8(wMethod, methodUtf8, 32);
    else lstrcpynA(methodUtf8, "GET", 32);

    if (wPostData && wPostData[0]) Wv2_WideToUtf8(wPostData, postUtf8, 8192);

    int n = DarkCom_ExecuteFetch(urlUtf8, methodUtf8, postUtf8[0] ? postUtf8 : NULL, g_Eng.internalBuffer, AVIS_WV2_MAX_BUF);
    if (n > 0 && outWideBuf && maxChars > 0) {
        AvisWv2_GetLastResponseW(outWideBuf, maxChars);
    }
    return n;
}

AVIS_WV2_API int AVIS_CALL AvisWv2_GetLastResponseW(AVIS_WCHAR* outBuf, int maxChars) {
    if (!outBuf || maxChars <= 0) return (int)g_Eng.actualBytesWritten;
    if (!g_Eng.internalBuffer || g_Eng.actualBytesWritten == 0) {
        outBuf[0] = 0;
        return 0;
    }
    int n = Wv2_Utf8ToWide(g_Eng.internalBuffer, outBuf, maxChars);
    return (n > 0) ? (n - 1) : 0;
}

AVIS_WV2_API int AVIS_CALL AvisWv2_SaveCaptureW(const AVIS_WCHAR* wOutFilePath) {
    if (!wOutFilePath || !g_Eng.internalBuffer || g_Eng.actualBytesWritten == 0) return 0;
    if (pfnFioWriteAll) {
        return pfnFioWriteAll(wOutFilePath, g_Eng.internalBuffer, g_Eng.actualBytesWritten);
    }
    HANDLE hFile = CreateFileW(wOutFilePath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) return 0;
    DWORD written = 0;
    BOOL ok = WriteFile(hFile, g_Eng.internalBuffer, g_Eng.actualBytesWritten, &written, NULL);
    CloseHandle(hFile);
    return ok ? 1 : 0;
}
