#include "avis_wv2_internal.h"

AvisWv2Ctx           g_Eng          = { 0 };
PFN_RootUtf8ToWide   pfnUtf8ToWide  = NULL;
PFN_RootWideToUtf8   pfnWideToUtf8  = NULL;
PFN_TrackSetEx       pfnTrackSetEx  = NULL;
PFN_TrackDelEx       pfnTrackDelEx  = NULL;
PFN_FioWriteAllUtf8W pfnFioWriteAll = NULL;
PFN_JsonParseStringW pfnJsonParseW  = NULL;

static void* FindExposedSymbol(const wchar_t* modName, const wchar_t* altModName, const char* procName) {
    HMODULE h = GetModuleHandleW(modName);
    if (!h && altModName) h = GetModuleHandleW(altModName);
    if (!h) h = GetModuleHandleW(NULL);
    return h ? (void*)GetProcAddress(h, procName) : NULL;
}

int Wv2_TryBindExposedAvisDefs(void) {
    if (!pfnUtf8ToWide)  pfnUtf8ToWide  = (PFN_RootUtf8ToWide)FindExposedSymbol(L"avis_root.dll", L"ext\\avis_root.dll", "AvisRoot_Utf8ToWide");
    if (!pfnWideToUtf8)  pfnWideToUtf8  = (PFN_RootWideToUtf8)FindExposedSymbol(L"avis_root.dll", L"ext\\avis_root.dll", "AvisRoot_WideToUtf8");

    if (!pfnTrackSetEx)  pfnTrackSetEx  = (PFN_TrackSetEx)FindExposedSymbol(L"avis_tracker.dll", L"ext\\avis_tracker.dll", "_FG_SetEx");
    if (!pfnTrackDelEx)  pfnTrackDelEx  = (PFN_TrackDelEx)FindExposedSymbol(L"avis_tracker.dll", L"ext\\avis_tracker.dll", "_FG_DelEx");

    if (!pfnFioWriteAll) pfnFioWriteAll = (PFN_FioWriteAllUtf8W)FindExposedSymbol(L"avis_fio.dll", L"ext\\avis_fio.dll", "AvisFio_WriteAllUtf8W");
    if (!pfnJsonParseW)  pfnJsonParseW  = (PFN_JsonParseStringW)FindExposedSymbol(L"avis_json.dll", L"ext\\avis_json.dll", "AvisJson_ParseStringW");

    return 1;
}

int Wv2_WaitForExposedAvisDefs(uint32_t timeoutMs) {
    Wv2_TryBindExposedAvisDefs();
    if (pfnUtf8ToWide && pfnWideToUtf8) return 1;

    DWORD maxWait = (timeoutMs > 0) ? timeoutMs : 300;
    DWORD start   = GetTickCount();
    while (GetTickCount() - start < maxWait) {
        Wv2_TryBindExposedAvisDefs();
        if (pfnUtf8ToWide && pfnWideToUtf8) return 1;
        Wv2_PumpMessagesBriefly();
        Sleep(10);
    }
    // Fall back to Win32 MultiByteToWideChar/WideCharToMultiByte if avis_root.dll is not loaded
    return 1;
}

int Wv2_Utf8ToWide(const char* utf8, wchar_t* outWide, int maxChars) {
    if (!utf8 || !outWide || maxChars <= 0) return 0;
    if (pfnUtf8ToWide) return pfnUtf8ToWide(utf8, (AVIS_WCHAR*)outWide, maxChars);
    return MultiByteToWideChar(CP_UTF8, 0, utf8, -1, outWide, maxChars);
}

int Wv2_WideToUtf8(const wchar_t* wide, char* outUtf8, int maxBytes) {
    if (!wide || !outUtf8 || maxBytes <= 0) return 0;
    if (pfnWideToUtf8) return pfnWideToUtf8((const AVIS_WCHAR*)wide, outUtf8, maxBytes);
    return WideCharToMultiByte(CP_UTF8, 0, wide, -1, outUtf8, maxBytes, NULL, NULL);
}

void Wv2_PumpMessagesBriefly(void) {
    MSG msg;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

void Wv2_SyncWebViewToTracker(void) {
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

DWORD Wv2_SafeBase64Decode(const wchar_t* wSrc, char* dst, DWORD dstLen) {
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

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)lpvReserved;
    if (fdwReason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinstDLL);
        Wv2_TryBindExposedAvisDefs();
    } else if (fdwReason == DLL_PROCESS_DETACH) {
        AvisWv2_Shutdown();
    }
    return TRUE;
}
