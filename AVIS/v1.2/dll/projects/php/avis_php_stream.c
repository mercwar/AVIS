#include "avis_php.h"

static char     g_streamBuf[AVIS_PHP_STREAM_CAP];
static uint32_t g_streamLen = 0;

static uint8_t  g_cdataBuf[AVIS_PHP_STREAM_CAP];
static uint32_t g_cdataLen = 0;

typedef void     (AVIS_CALL *PFN_TrackSetEx)(FG_NAMESPACE ns, uint64_t id, void* src, size_t size);
typedef int      (AVIS_CALL *PFN_FioWriteAllUtf8W)(const AVIS_WCHAR* wFilePath, const char* utf8Data, uint32_t byteLen);
typedef char*    (AVIS_CALL *PFN_FioReadAllUtf8W)(const AVIS_WCHAR* wFilePath, uint32_t* outBytes);
typedef void     (AVIS_CALL *PFN_FioFreeBuffer)(void* ptr);

__declspec(dllimport) AVIS_HANDLE AVIS_CALL GetModuleHandleW(const AVIS_WCHAR* lpModuleName);
__declspec(dllimport) void*       AVIS_CALL GetProcAddress(AVIS_HANDLE hModule, const char* lpProcName);

void AvisPhp_StreamAppendUtf8(const char* str, size_t len) {
    if (!str || len == 0) return;
    uint32_t space = (AVIS_PHP_STREAM_CAP - 1) - g_streamLen;
    if (space == 0) return;
    uint32_t toCopy = ((uint32_t)len < space) ? (uint32_t)len : space;
    for (uint32_t i = 0; i < toCopy; i++) {
        g_streamBuf[g_streamLen + i] = str[i];
    }
    g_streamLen += toCopy;
    g_streamBuf[g_streamLen] = '\0';

    AVIS_PHP_INSTANCE* st = AvisPhp_GetState();
    if (st) st->streamWritePos = g_streamLen;
}

const char* AvisPhp_StreamGetRawUtf8(uint32_t* outLen) {
    if (outLen) *outLen = g_streamLen;
    return g_streamBuf;
}

void AvisPhp_SyncSessionToTracker(void) {
    AVIS_HANDLE hTrack = GetModuleHandleW(L"avis_tracker.dll");
    if (!hTrack) hTrack = GetModuleHandleW(L"ext\\avis_tracker.dll");
    if (!hTrack) return;

    PFN_TrackSetEx fnSetEx = (PFN_TrackSetEx)GetProcAddress(hTrack, "_FG_SetEx");
    if (fnSetEx) {
        AVIS_PHP_INSTANCE* st = AvisPhp_GetState();
        fnSetEx(FG_NS_ID64, AVIS_PHP_INSTANCE_KEY, st, sizeof(AVIS_PHP_INSTANCE));
    }
}

AVIS_PHP_API void AVIS_CALL AvisPhp_StreamClear(void) {
    g_streamLen = 0;
    g_streamBuf[0] = '\0';
    AVIS_PHP_INSTANCE* st = AvisPhp_GetState();
    if (st) st->streamWritePos = 0;
}

AVIS_PHP_API uint32_t AVIS_CALL AvisPhp_StreamReadW(AVIS_WCHAR* outWideBuf, int maxChars) {
    if (!outWideBuf || maxChars <= 0) return g_streamLen;
    if (g_streamLen == 0) {
        outWideBuf[0] = 0;
        return 0;
    }
    int n = AvisPhp_Utf8ToWide(g_streamBuf, outWideBuf, maxChars);
    return (n > 0) ? (uint32_t)(n - 1) : 0;
}

AVIS_PHP_API int AVIS_CALL AvisPhp_StreamFlushToFileW(const AVIS_WCHAR* wOutFilePath) {
    if (!wOutFilePath || !wOutFilePath[0]) return 0;
    AVIS_HANDLE hFio = GetModuleHandleW(L"avis_fio.dll");
    if (!hFio) hFio = GetModuleHandleW(L"ext\\avis_fio.dll");
    if (!hFio) return 0;

    PFN_FioWriteAllUtf8W fnWrite = (PFN_FioWriteAllUtf8W)GetProcAddress(hFio, "AvisFio_WriteAllUtf8W");
    if (!fnWrite) return 0;

    return fnWrite(wOutFilePath, g_streamBuf, g_streamLen);
}

AVIS_PHP_API int AVIS_CALL AvisPhp_StreamPushToHwnd(AVIS_HANDLE targetHwnd) {
    if (!targetHwnd) return 0;
    AVIS_FN4 fnSendMsg = (AVIS_FN4)AvisPhp_Win32Proc("SendMessageW");
    AVIS_FN0 fnGetHeap = (AVIS_FN0)AvisPhp_Win32Proc("GetProcessHeap");
    AVIS_FN3 fnAlloc   = (AVIS_FN3)AvisPhp_Win32Proc("HeapAlloc");
    AVIS_FN3 fnFree    = (AVIS_FN3)AvisPhp_Win32Proc("HeapFree");
    if (!fnSendMsg || !fnGetHeap || !fnAlloc || !fnFree) return 0;

    int maxChars = (int)g_streamLen + 4;
    AVIS_INT_PTR heap = fnGetHeap();
    AVIS_WCHAR* wideTmp = (AVIS_WCHAR*)fnAlloc(heap, 0x08, (AVIS_INT_PTR)maxChars * sizeof(AVIS_WCHAR));
    if (!wideTmp) return 0;

    AvisPhp_Utf8ToWide(g_streamBuf, wideTmp, maxChars);
    fnSendMsg((AVIS_INT_PTR)targetHwnd, 12, 0, (AVIS_INT_PTR)wideTmp); // 12 = WM_SETTEXT
    fnFree(heap, 0, (AVIS_INT_PTR)wideTmp);

    AVIS_PHP_INSTANCE* st = AvisPhp_GetState();
    if (st) st->targetHwnd = (uint64_t)(uintptr_t)targetHwnd;
    return (int)g_streamLen;
}

AVIS_PHP_API int AVIS_CALL AvisPhp_SetCData(const void* pData, uint32_t byteSize) {
    if (!pData || byteSize == 0) {
        g_cdataLen = 0;
        return 1;
    }
    if (byteSize > AVIS_PHP_STREAM_CAP) byteSize = AVIS_PHP_STREAM_CAP;
    const uint8_t* src = (const uint8_t*)pData;
    for (uint32_t i = 0; i < byteSize; i++) g_cdataBuf[i] = src[i];
    g_cdataLen = byteSize;

    AVIS_PHP_INSTANCE* st = AvisPhp_GetState();
    if (st) st->cdataPayloadSize = g_cdataLen;
    AvisPhp_SyncSessionToTracker();
    return 1;
}

AVIS_PHP_API uint32_t AVIS_CALL AvisPhp_GetCData(void* outBuf, uint32_t maxBytes) {
    if (!outBuf || maxBytes == 0) return g_cdataLen;
    uint32_t toCopy = (g_cdataLen < maxBytes) ? g_cdataLen : maxBytes;
    uint8_t* dst = (uint8_t*)outBuf;
    for (uint32_t i = 0; i < toCopy; i++) dst[i] = g_cdataBuf[i];
    return toCopy;
}
