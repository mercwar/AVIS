#define AVIS_JSON_EXPORTS
#include "avis_json.h"
#include "cJSON.h"

// Bootstrap PE Loader Imports
__declspec(dllimport) AVIS_HANDLE AVIS_CALL GetModuleHandleW(const AVIS_WCHAR* lpModuleName);
__declspec(dllimport) AVIS_HANDLE AVIS_CALL LoadLibraryW(const AVIS_WCHAR* lpLibFileName);
__declspec(dllimport) void*       AVIS_CALL GetProcAddress(AVIS_HANDLE hModule, const char* lpProcName);

// Function Pointers Resolved from avis_root.dll Exports
typedef void*    (AVIS_CALL *PFN_RootResolveWin32)(const char* funcName);
typedef int      (AVIS_CALL *PFN_RootUtf8ToWide)(const char* utf8, AVIS_WCHAR* outWide, int maxChars);
typedef int      (AVIS_CALL *PFN_RootWideToUtf8)(const AVIS_WCHAR* wide, char* outUtf8, int maxBytes);

// Function Pointers Resolved from avis_tracker.dll Exports
typedef void     (AVIS_CALL *PFN_TrackSetEx)(FG_NAMESPACE ns, uint64_t id, void* src, size_t size);
typedef int      (AVIS_CALL *PFN_TrackDelEx)(FG_NAMESPACE ns, uint64_t id);

// Function Pointers Resolved from avis_fio.dll Exports
typedef char*    (AVIS_CALL *PFN_FioReadAllUtf8W)(const AVIS_WCHAR* wFilePath, uint32_t* outBytes);
typedef int      (AVIS_CALL *PFN_FioWriteAllUtf8W)(const AVIS_WCHAR* wFilePath, const char* utf8Data, uint32_t byteLen);
typedef void     (AVIS_CALL *PFN_FioFreeBuffer)(void* ptr);

static AVIS_HANDLE           g_hRootDll     = NULL;
static AVIS_HANDLE           g_hTrackerDll  = NULL;
static AVIS_HANDLE           g_hFioDll      = NULL;

static PFN_RootResolveWin32  pfnRootWin32   = NULL;
static PFN_RootUtf8ToWide    pfnUtf8ToWide  = NULL;
static PFN_RootWideToUtf8    pfnWideToUtf8  = NULL;

static PFN_TrackSetEx        pfnTrackSetEx  = NULL;
static PFN_TrackDelEx        pfnTrackDelEx  = NULL;

static PFN_FioReadAllUtf8W   pfnFioReadAll  = NULL;
static PFN_FioWriteAllUtf8W  pfnFioWriteAll = NULL;
static PFN_FioFreeBuffer     pfnFioFreeBuf  = NULL;

static void ShowMissingDepAlert(const AVIS_WCHAR* msgText) {
    AVIS_HANDLE hUser = GetModuleHandleW(L"user32.dll");
    if (!hUser) hUser = LoadLibraryW(L"user32.dll");
    if (hUser) {
        AVIS_FN4 fnMsgBox = (AVIS_FN4)GetProcAddress(hUser, "MessageBoxW");
        if (fnMsgBox) {
            fnMsgBox(0, (AVIS_INT_PTR)msgText, (AVIS_INT_PTR)L"AVIS JSON - Missing Dependency", 0x00000010L);
        }
    }
}

static int VerifyAndBindDependencies(void) {
    if (g_hRootDll && g_hTrackerDll && g_hFioDll && pfnFioReadAll && pfnFioWriteAll && pfnFioFreeBuf) return 1;

    g_hRootDll = GetModuleHandleW(L"avis_root.dll");
    if (!g_hRootDll) g_hRootDll = GetModuleHandleW(L"ext\\avis_root.dll");
    if (!g_hRootDll) {
        ShowMissingDepAlert(
            L"avis_root.dll is not loaded in this AVIS instance.\n\n"
            L"Load dependencies in order before avis_json.dll:\n"
            L"    load_dll \"ext\\avis_root.dll\"\n"
            L"    load_dll \"ext\\avis_tracker.dll\"\n"
            L"    load_dll \"ext\\avis_fio.dll\""
        );
        return 0;
    }

    g_hTrackerDll = GetModuleHandleW(L"avis_tracker.dll");
    if (!g_hTrackerDll) g_hTrackerDll = GetModuleHandleW(L"ext\\avis_tracker.dll");
    if (!g_hTrackerDll) {
        ShowMissingDepAlert(
            L"avis_tracker.dll is not loaded in this AVIS instance.\n\n"
            L"Add before avis_json.dll:\n"
            L"    load_dll \"ext\\avis_tracker.dll\""
        );
        return 0;
    }

    g_hFioDll = GetModuleHandleW(L"avis_fio.dll");
    if (!g_hFioDll) g_hFioDll = GetModuleHandleW(L"ext\\avis_fio.dll");
    if (!g_hFioDll) {
        ShowMissingDepAlert(
            L"avis_fio.dll is not loaded in this AVIS instance.\n\n"
            L"Add before avis_json.dll:\n"
            L"    load_dll \"ext\\avis_fio.dll\""
        );
        return 0;
    }

    pfnRootWin32   = (PFN_RootResolveWin32)GetProcAddress(g_hRootDll, "AvisRoot_ResolveWin32");
    pfnUtf8ToWide  = (PFN_RootUtf8ToWide)GetProcAddress(g_hRootDll, "AvisRoot_Utf8ToWide");
    pfnWideToUtf8  = (PFN_RootWideToUtf8)GetProcAddress(g_hRootDll, "AvisRoot_WideToUtf8");

    pfnTrackSetEx  = (PFN_TrackSetEx)GetProcAddress(g_hTrackerDll, "_FG_SetEx");
    pfnTrackDelEx  = (PFN_TrackDelEx)GetProcAddress(g_hTrackerDll, "_FG_DelEx");

    pfnFioReadAll  = (PFN_FioReadAllUtf8W)GetProcAddress(g_hFioDll, "AvisFio_ReadAllUtf8W");
    pfnFioWriteAll = (PFN_FioWriteAllUtf8W)GetProcAddress(g_hFioDll, "AvisFio_WriteAllUtf8W");
    pfnFioFreeBuf  = (PFN_FioFreeBuffer)GetProcAddress(g_hFioDll, "AvisFio_FreeBuffer");

    if (!pfnRootWin32 || !pfnUtf8ToWide || !pfnWideToUtf8 || !pfnFioReadAll || !pfnFioWriteAll || !pfnFioFreeBuf) {
        return 0;
    }
    return 1;
}

AVIS_BOOL AVIS_CALL DllMain(AVIS_HANDLE hinstDLL, AVIS_DWORD fdwReason, void* lpvReserved) {
    (void)hinstDLL;
    (void)lpvReserved;
    if (fdwReason == 1) { // DLL_PROCESS_ATTACH
        if (!VerifyAndBindDependencies()) {
            return 0;
        }
    }
    return 1;
}

AVIS_JSON_API int AVIS_CALL AvisJson_IsReady(void) {
    return VerifyAndBindDependencies();
}

AVIS_JSON_API AVIS_JSON_HANDLE AVIS_CALL AvisJson_ParseFileW(const AVIS_WCHAR* wFilePath) {
    if (!wFilePath || !VerifyAndBindDependencies()) return 0;

    uint32_t rawBytes = 0;
    char* rawUtf8 = pfnFioReadAll(wFilePath, &rawBytes);
    if (!rawUtf8) return 0;

    cJSON* root = cJSON_Parse(rawUtf8);
    pfnFioFreeBuf(rawUtf8);

    if (!root) return 0;

    uint64_t hJson = (uint64_t)(uintptr_t)root;
    if (pfnTrackSetEx) {
        pfnTrackSetEx(FG_NS_ID64, hJson, &hJson, sizeof(uint64_t));
    }
    return hJson;
}

AVIS_JSON_API AVIS_JSON_HANDLE AVIS_CALL AvisJson_ParseStringW(const AVIS_WCHAR* wJsonText) {
    if (!wJsonText || !VerifyAndBindDependencies()) return 0;

    AVIS_FN0 fnGetHeap   = (AVIS_FN0)pfnRootWin32("GetProcessHeap");
    AVIS_FN3 fnHeapAlloc = (AVIS_FN3)pfnRootWin32("HeapAlloc");
    AVIS_FN3 fnHeapFree  = (AVIS_FN3)pfnRootWin32("HeapFree");
    if (!fnGetHeap || !fnHeapAlloc || !fnHeapFree) return 0;

    size_t wLen = 0;
    while (wJsonText[wLen]) wLen++;
    int maxUtf8 = (int)((wLen + 1) * 4);

    AVIS_INT_PTR heap = fnGetHeap();
    char* utf8 = (char*)fnHeapAlloc(heap, 0x08, maxUtf8);
    if (!utf8) return 0;

    pfnWideToUtf8(wJsonText, utf8, maxUtf8);
    cJSON* root = cJSON_Parse(utf8);
    fnHeapFree(heap, 0, (AVIS_INT_PTR)utf8);

    if (!root) return 0;

    uint64_t hJson = (uint64_t)(uintptr_t)root;
    if (pfnTrackSetEx) {
        pfnTrackSetEx(FG_NS_ID64, hJson, &hJson, sizeof(uint64_t));
    }
    return hJson;
}

AVIS_JSON_API int AVIS_CALL AvisJson_SaveFileW(AVIS_JSON_HANDLE hJson, const AVIS_WCHAR* wFilePath, int formatted) {
    if (!hJson || !wFilePath || !VerifyAndBindDependencies()) return 0;

    cJSON* root = (cJSON*)(uintptr_t)hJson;
    char* rendered = formatted ? cJSON_Print(root) : cJSON_PrintUnformatted(root);
    if (!rendered) return 0;

    uint32_t len = 0;
    while (rendered[len]) len++;

    int ok = pfnFioWriteAll(wFilePath, rendered, len);
    cJSON_free(rendered);
    return ok;
}

AVIS_JSON_API void AVIS_CALL AvisJson_Free(AVIS_JSON_HANDLE hJson) {
    if (!hJson) return;
    if (pfnTrackDelEx) {
        pfnTrackDelEx(FG_NS_ID64, hJson);
    }
    cJSON_Delete((cJSON*)(uintptr_t)hJson);
}

AVIS_JSON_API int AVIS_CALL AvisJson_GetStringW(AVIS_JSON_HANDLE hJson, const AVIS_WCHAR* wKey, AVIS_WCHAR* outBuf, int maxChars) {
    if (!hJson || !wKey || !outBuf || maxChars <= 0 || !VerifyAndBindDependencies()) return 0;
    outBuf[0] = 0;

    char keyUtf8[260] = { 0 };
    pfnWideToUtf8(wKey, keyUtf8, 260);

    cJSON* obj = (cJSON*)(uintptr_t)hJson;
    cJSON* item = cJSON_GetObjectItemCaseSensitive(obj, keyUtf8);
    if (!item || !cJSON_IsString(item) || !item->valuestring) return 0;

    return pfnUtf8ToWide(item->valuestring, outBuf, maxChars);
}

AVIS_JSON_API int AVIS_CALL AvisJson_SetStringW(AVIS_JSON_HANDLE hJson, const AVIS_WCHAR* wKey, const AVIS_WCHAR* wValue) {
    if (!hJson || !wKey || !wValue || !VerifyAndBindDependencies()) return 0;

    char keyUtf8[260] = { 0 };
    char valUtf8[4096] = { 0 };
    pfnWideToUtf8(wKey, keyUtf8, 260);
    pfnWideToUtf8(wValue, valUtf8, 4096);

    cJSON* obj = (cJSON*)(uintptr_t)hJson;
    cJSON* existing = cJSON_GetObjectItemCaseSensitive(obj, keyUtf8);
    if (existing) {
        cJSON_ReplaceItemInObjectCaseSensitive(obj, keyUtf8, cJSON_CreateString(valUtf8));
    } else {
        cJSON_AddStringToObject(obj, keyUtf8, valUtf8);
    }
    return 1;
}

AVIS_JSON_API AVIS_INT_PTR AVIS_CALL AvisJson_GetIntW(AVIS_JSON_HANDLE hJson, const AVIS_WCHAR* wKey, AVIS_INT_PTR defaultVal) {
    if (!hJson || !wKey || !VerifyAndBindDependencies()) return defaultVal;

    char keyUtf8[260] = { 0 };
    pfnWideToUtf8(wKey, keyUtf8, 260);

    cJSON* obj = (cJSON*)(uintptr_t)hJson;
    cJSON* item = cJSON_GetObjectItemCaseSensitive(obj, keyUtf8);
    if (!item || !cJSON_IsNumber(item)) return defaultVal;

    return (AVIS_INT_PTR)item->valueint;
}

AVIS_JSON_API int AVIS_CALL AvisJson_SetIntW(AVIS_JSON_HANDLE hJson, const AVIS_WCHAR* wKey, AVIS_INT_PTR val) {
    if (!hJson || !wKey || !VerifyAndBindDependencies()) return 0;

    char keyUtf8[260] = { 0 };
    pfnWideToUtf8(wKey, keyUtf8, 260);

    cJSON* obj = (cJSON*)(uintptr_t)hJson;
    cJSON* existing = cJSON_GetObjectItemCaseSensitive(obj, keyUtf8);
    if (existing) {
        cJSON_ReplaceItemInObjectCaseSensitive(obj, keyUtf8, cJSON_CreateNumber((double)val));
    } else {
        cJSON_AddNumberToObject(obj, keyUtf8, (double)val);
    }
    return 1;
}

AVIS_JSON_API int AVIS_CALL AvisJson_ArrayCount(AVIS_JSON_HANDLE hArray) {
    if (!hArray) return 0;
    cJSON* arr = (cJSON*)(uintptr_t)hArray;
    if (!cJSON_IsArray(arr)) return 0;
    return cJSON_GetArraySize(arr);
}

AVIS_JSON_API AVIS_JSON_HANDLE AVIS_CALL AvisJson_GetArrayItem(AVIS_JSON_HANDLE hArray, int index) {
    if (!hArray || index < 0) return 0;
    cJSON* arr = (cJSON*)(uintptr_t)hArray;
    if (!cJSON_IsArray(arr)) return 0;
    cJSON* item = cJSON_GetArrayItem(arr, index);
    return (AVIS_JSON_HANDLE)(uintptr_t)item;
}

AVIS_JSON_API AVIS_JSON_HANDLE AVIS_CALL AvisJson_GetObjectItemW(AVIS_JSON_HANDLE hObj, const AVIS_WCHAR* wKey) {
    if (!hObj || !wKey || !VerifyAndBindDependencies()) return 0;
    char keyUtf8[260] = { 0 };
    pfnWideToUtf8(wKey, keyUtf8, 260);
    cJSON* item = cJSON_GetObjectItemCaseSensitive((cJSON*)(uintptr_t)hObj, keyUtf8);
    return (AVIS_JSON_HANDLE)(uintptr_t)item;
}

AVIS_JSON_API int AVIS_CALL AvisJson_PushKeyToHwndW(AVIS_JSON_HANDLE hJson, const AVIS_WCHAR* wKey, AVIS_HANDLE targetHwnd) {
    if (!hJson || !wKey || !targetHwnd || !VerifyAndBindDependencies()) return 0;
    AVIS_WCHAR tmp[4096] = { 0 };
    int n = AvisJson_GetStringW(hJson, wKey, tmp, 4096);
    if (n > 0 && pfnRootWin32) {
        AVIS_FN4 fnSendMsg = (AVIS_FN4)pfnRootWin32("SendMessageW");
        if (fnSendMsg) {
            fnSendMsg((AVIS_INT_PTR)targetHwnd, 12, 0, (AVIS_INT_PTR)tmp); // 12 = WM_SETTEXT
        }
    }
    return n;
}
