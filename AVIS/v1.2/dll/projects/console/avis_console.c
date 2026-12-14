#define AVIS_CONSOLE_EXPORTS
#include "avis_console.h"

// Direct Win32 Imports (Resolved automatically via kernel32.lib / user32.lib & windows_hdr.dll)
__declspec(dllimport) AVIS_HANDLE  AVIS_CALL GetModuleHandleW(const AVIS_WCHAR* lpModuleName);
__declspec(dllimport) AVIS_HANDLE  AVIS_CALL LoadLibraryW(const AVIS_WCHAR* lpLibFileName);
__declspec(dllimport) AVIS_BOOL    AVIS_CALL FreeLibrary(AVIS_HANDLE hLibModule);
__declspec(dllimport) AVIS_DWORD   AVIS_CALL GetCurrentThreadId(void);
__declspec(dllimport) void         AVIS_CALL Sleep(AVIS_DWORD dwMilliseconds);
__declspec(dllimport) AVIS_HANDLE  AVIS_CALL GetProcessHeap(void);
__declspec(dllimport) void*        AVIS_CALL HeapAlloc(AVIS_HANDLE hHeap, AVIS_DWORD dwFlags, size_t dwBytes);
__declspec(dllimport) AVIS_BOOL    AVIS_CALL HeapFree(AVIS_HANDLE hHeap, AVIS_DWORD dwFlags, void* lpMem);

__declspec(dllimport) AVIS_BOOL    AVIS_CALL IsWindow(AVIS_HANDLE hWnd);
__declspec(dllimport) AVIS_BOOL    AVIS_CALL DestroyWindow(AVIS_HANDLE hWnd);
__declspec(dllimport) AVIS_HANDLE  AVIS_CALL CreateWindowExW(AVIS_DWORD dwExStyle, const AVIS_WCHAR* lpClassName, const AVIS_WCHAR* lpWindowName, AVIS_DWORD dwStyle, int X, int Y, int nWidth, int nHeight, AVIS_HANDLE hWndParent, AVIS_HANDLE hMenu, AVIS_HANDLE hInstance, void* lpParam);
__declspec(dllimport) AVIS_BOOL    AVIS_CALL ShowWindow(AVIS_HANDLE hWnd, int nCmdShow);
__declspec(dllimport) AVIS_BOOL    AVIS_CALL UpdateWindow(AVIS_HANDLE hWnd);
__declspec(dllimport) AVIS_BOOL    AVIS_CALL PeekMessageW(void* lpMsg, AVIS_HANDLE hWnd, uint32_t wMsgFilterMin, uint32_t wMsgFilterMax, uint32_t wRemoveMsg);
__declspec(dllimport) AVIS_BOOL    AVIS_CALL TranslateMessage(const void* lpMsg);
__declspec(dllimport) AVIS_INT_PTR AVIS_CALL DispatchMessageW(const void* lpMsg);
__declspec(dllimport) AVIS_BOOL    AVIS_CALL PostThreadMessageW(AVIS_DWORD idThread, uint32_t Msg, AVIS_INT_PTR wParam, AVIS_INT_PTR lParam);

static AVIS_DWORD g_MainThreadId = 0;

static void ZeroBytes(void* dst, size_t sz) {
    uint8_t* p = (uint8_t*)dst;
    for (size_t i = 0; i < sz; i++) p[i] = 0;
}

static AVIS_WCHAR ToLowerW(AVIS_WCHAR c) {
    return (c >= L'A' && c <= L'Z') ? (AVIS_WCHAR)(c + 32) : c;
}

static void CopyWideSafe(AVIS_WCHAR* dst, const AVIS_WCHAR* src, size_t maxChars) {
    if (!dst || maxChars == 0) return;
    if (!src) { dst[0] = 0; return; }
    size_t i = 0;
    while (i < maxChars - 1 && src[i]) { dst[i] = src[i]; i++; }
    dst[i] = 0;
}

static void AppendWideSafe(AVIS_WCHAR* dst, const AVIS_WCHAR* src, size_t maxChars) {
    if (!dst || !src || maxChars == 0) return;
    size_t i = 0, j = 0;
    while (i < maxChars && dst[i]) i++;
    while (i < maxChars - 1 && src[j]) dst[i++] = src[j++];
    if (i < maxChars) dst[i] = 0;
}

static int EqualsNoCaseW(const AVIS_WCHAR* a, const AVIS_WCHAR* b) {
    if (!a || !b) return 0;
    size_t i = 0;
    while (a[i] && b[i]) {
        if (ToLowerW(a[i]) != ToLowerW(b[i])) return 0;
        i++;
    }
    return (a[i] == 0 && b[i] == 0) ? 1 : 0;
}

static int ContainsNoCaseW(const AVIS_WCHAR* hay, const AVIS_WCHAR* needle) {
    if (!hay || !needle) return 0;
    if (!needle[0]) return 1;
    for (size_t i = 0; hay[i]; i++) {
        size_t j = 0;
        while (needle[j] && hay[i + j] && ToLowerW(hay[i + j]) == ToLowerW(needle[j])) j++;
        if (!needle[j]) return 1;
    }
    return 0;
}

static void NormalizeExtensionW(const AVIS_WCHAR* ext, AVIS_WCHAR* outExt, size_t outSize) {
    if (!ext || ext[0] == 0) {
        CopyWideSafe(outExt, L"both", outSize);
        return;
    }
    const AVIS_WCHAR* clean = (ext[0] == L'.') ? (ext + 1) : ext;
    CopyWideSafe(outExt, clean, outSize);
}

static void SplitExtensionW(const AVIS_WCHAR* name, AVIS_WCHAR* outBase, size_t maxChars) {
    CopyWideSafe(outBase, name, maxChars);
    size_t len = 0;
    while (outBase[len]) len++;
    while (len > 0) {
        len--;
        if (outBase[len] == L'.') { outBase[len] = 0; return; }
        if (outBase[len] == L'\\' || outBase[len] == L'/') return;
    }
}

static void BuildSubfolderPathW(const AVIS_WCHAR* basePath, const AVIS_WCHAR* subFolder, AVIS_WCHAR* outPath, size_t outSize) {
    if (!basePath || basePath[0] == 0) {
        outPath[0] = 0;
        return;
    }
    CopyWideSafe(outPath, basePath, outSize);
    size_t len = 0;
    while (outPath[len]) len++;
    if (len > 0 && outPath[len - 1] != L'\\' && outPath[len - 1] != L'/') {
        AppendWideSafe(outPath, L"\\", outSize);
    }
    AppendWideSafe(outPath, subFolder, outSize);
}

// --- Tracked Module & Window Slot Management (Direct avis_tracker.h calls) ---

AVIS_CON_API int AVIS_CALL AvisCon_FindTrackedModuleSlotW(const AVIS_WCHAR* wBaseName) {
    if (!wBaseName || !wBaseName[0]) return -1;
    AVIS_WCHAR cleanBase[64] = { 0 };
    SplitExtensionW(wBaseName, cleanBase, 64);

    for (int i = 0; i < AVIS_MAX_MODULES; i++) {
        AVIS_TRACKED_MODULE* mod = (AVIS_TRACKED_MODULE*)_FG_Get((FG_Handle)(HANDLE_MODULE_BASE + (uint64_t)i));
        if (mod && mod->isLoaded && EqualsNoCaseW(mod->baseName, cleanBase)) {
            return i;
        }
    }
    return -1;
}

static int ResolveOrAllocateWindowSlotW(const AVIS_WCHAR* fname) {
    int slot = AvisCon_FindTrackedModuleSlotW(fname);
    if (slot >= 0) return slot;

    for (int i = 1; i < AVIS_MAX_MODULES; i++) {
        AVIS_RUNTIME_INSTANCE* inst = (AVIS_RUNTIME_INSTANCE*)_FG_Get((FG_Handle)(HANDLE_INSTANCE_BASE + (uint64_t)i));
        if (!inst || inst->hWindowInstance == NULL || !IsWindow(inst->hWindowInstance)) {
            return i;
        }
    }
    return 1;
}

static int FindWindowSlotByNameW(const AVIS_WCHAR* fname) {
    int slot = AvisCon_FindTrackedModuleSlotW(fname);
    if (slot >= 0) return slot;

    AVIS_WCHAR cleanBase[64] = { 0 };
    SplitExtensionW(fname, cleanBase, 64);

    for (int i = 0; i < AVIS_MAX_MODULES; i++) {
        AVIS_WINDOW_BLUEPRINT* bp = (AVIS_WINDOW_BLUEPRINT*)_FG_Get((FG_Handle)(HANDLE_BLUEPRINT_BASE + (uint64_t)i));
        if (bp && bp->windowName[0] != 0) {
            if (ContainsNoCaseW(bp->windowName, cleanBase)) return i;
        }
        AVIS_RUNTIME_INSTANCE* inst = (AVIS_RUNTIME_INSTANCE*)_FG_Get((FG_Handle)(HANDLE_INSTANCE_BASE + (uint64_t)i));
        if (inst && inst->hWindowInstance != NULL && i > 0) {
            return i;
        }
    }
    return -1;
}

static int LoadCompiledDllW(const AVIS_WCHAR* dllDir, const AVIS_WCHAR* fname) {
    AVIS_WCHAR fullPath[260] = { 0 };
    if (dllDir && dllDir[0] != 0) {
        CopyWideSafe(fullPath, dllDir, 260);
        AppendWideSafe(fullPath, L"\\", 260);
    }
    AppendWideSafe(fullPath, fname, 260);
    if (!ContainsNoCaseW(fname, L".dll")) {
        AppendWideSafe(fullPath, L".dll", 260);
    }

    AVIS_HANDLE hMod = GetModuleHandleW(fullPath);
    if (!hMod) hMod = LoadLibraryW(fullPath);
    if (!hMod) {
        AVIS_WCHAR extPath[260] = L"ext\\";
        AppendWideSafe(extPath, fname, 260);
        if (!ContainsNoCaseW(fname, L".dll")) AppendWideSafe(extPath, L".dll", 260);
        hMod = LoadLibraryW(extPath);
        if (hMod) CopyWideSafe(fullPath, extPath, 260);
    }
    if (!hMod) return 0;

    int slot = AvisCon_FindTrackedModuleSlotW(fname);
    if (slot < 0) {
        for (int i = 1; i < AVIS_MAX_MODULES; i++) {
            AVIS_TRACKED_MODULE* m = (AVIS_TRACKED_MODULE*)_FG_Get((FG_Handle)(HANDLE_MODULE_BASE + (uint64_t)i));
            if (!m || !m->isLoaded) { slot = i; break; }
        }
    }
    if (slot < 0) slot = 1;

    AVIS_TRACKED_MODULE rec;
    ZeroBytes(&rec, sizeof(rec));
    rec.slot     = slot;
    rec.isLoaded = 1;
    rec.hModule  = hMod;
    SplitExtensionW(fname, rec.baseName, 64);
    CopyWideSafe(rec.fullPath, fullPath, 260);

    _FG_Set((FG_Handle)(HANDLE_MODULE_BASE + (uint64_t)slot), &rec, sizeof(rec));
    return 1;
}

static void UnloadTrackedModuleW(const AVIS_WCHAR* fname) {
    int slot = AvisCon_FindTrackedModuleSlotW(fname);
    if (slot < 0) return;

    FG_Handle modHandle = (FG_Handle)(HANDLE_MODULE_BASE + (uint64_t)slot);
    AVIS_TRACKED_MODULE* mod = (AVIS_TRACKED_MODULE*)_FG_Get(modHandle);
    if (mod && mod->hModule) {
        FreeLibrary(mod->hModule);
        mod->hModule  = NULL;
        mod->isLoaded = 0;
    }
    _FG_DelEx(FG_NS_USER, modHandle);
}

AVIS_CON_API void AVIS_CALL AvisCon_UnloadAllTrackedAssets(void) {
    for (int i = 0; i < AVIS_MAX_MODULES; i++) {
        FG_Handle instH = (FG_Handle)(HANDLE_INSTANCE_BASE + (uint64_t)i);
        FG_Handle bpH   = (FG_Handle)(HANDLE_BLUEPRINT_BASE + (uint64_t)i);
        FG_Handle modH  = (FG_Handle)(HANDLE_MODULE_BASE + (uint64_t)i);

        AVIS_RUNTIME_INSTANCE* inst = (AVIS_RUNTIME_INSTANCE*)_FG_Get(instH);
        if (inst && inst->hWindowInstance && IsWindow(inst->hWindowInstance)) {
            DestroyWindow(inst->hWindowInstance);
            inst->hWindowInstance = NULL;
        }

        AVIS_TRACKED_MODULE* mod = (AVIS_TRACKED_MODULE*)_FG_Get(modH);
        if (mod && mod->hModule) {
            FreeLibrary(mod->hModule);
            mod->hModule  = NULL;
            mod->isLoaded = 0;
        }

        _FG_DelEx(FG_NS_USER, instH);
        _FG_DelEx(FG_NS_USER, bpH);
        _FG_DelEx(FG_NS_USER, modH);
    }
}

static int SpawnJsonWindowW(const AVIS_WCHAR* jsonDir, const AVIS_WCHAR* fname) {
    int slot = ResolveOrAllocateWindowSlotW(fname);
    FG_Handle bpHandle   = (FG_Handle)(HANDLE_BLUEPRINT_BASE + (uint64_t)slot);
    FG_Handle instHandle = (FG_Handle)(HANDLE_INSTANCE_BASE + (uint64_t)slot);

    AVIS_RUNTIME_INSTANCE* existing = (AVIS_RUNTIME_INSTANCE*)_FG_Get(instHandle);
    if (existing && existing->hWindowInstance && IsWindow(existing->hWindowInstance)) {
        DestroyWindow(existing->hWindowInstance);
        existing->hWindowInstance = NULL;
    }

    AVIS_WCHAR fullJsonPath[260] = { 0 };
    if (jsonDir && jsonDir[0] != 0) {
        CopyWideSafe(fullJsonPath, jsonDir, 260);
        AppendWideSafe(fullJsonPath, L"\\", 260);
    }
    AppendWideSafe(fullJsonPath, fname, 260);
    if (!ContainsNoCaseW(fname, L".json")) {
        AppendWideSafe(fullJsonPath, L".json", 260);
    }

    AVIS_JSON_HANDLE hJson = AvisJson_ParseFileW(fullJsonPath);
    if (!hJson) return 0;

    AVIS_WINDOW_BLUEPRINT bp;
    ZeroBytes(&bp, sizeof(bp));
    bp.slot      = slot;
    bp.dwExStyle = (uint32_t)AvisJson_GetIntW(hJson, L"exStyle", 0);
    bp.dwStyle   = (uint32_t)AvisJson_GetIntW(hJson, L"style", 0x00CF0000L);
    bp.x         = (int32_t)AvisJson_GetIntW(hJson, L"x", 160);
    bp.y         = (int32_t)AvisJson_GetIntW(hJson, L"y", 160);
    bp.width     = (int32_t)AvisJson_GetIntW(hJson, L"width", 640);
    bp.height    = (int32_t)AvisJson_GetIntW(hJson, L"height", 440);

    CopyWideSafe(bp.className, L"STATIC", 64);
    CopyWideSafe(bp.windowName, fname, 128);
    AvisJson_GetStringW(hJson, L"className", bp.className, 64);
    AvisJson_GetStringW(hJson, L"title", bp.windowName, 128);
    AvisJson_Free(hJson);

    _FG_Set(bpHandle, &bp, sizeof(bp));

    AVIS_HANDLE hWnd = CreateWindowExW(
        bp.dwExStyle, bp.className, bp.windowName, bp.dwStyle,
        bp.x, bp.y, bp.width, bp.height,
        NULL, NULL, GetModuleHandleW(NULL), NULL
    );
    if (!hWnd) return 0;

    ShowWindow(hWnd, 5);
    UpdateWindow(hWnd);

    AVIS_RUNTIME_INSTANCE instRec;
    ZeroBytes(&instRec, sizeof(instRec));
    instRec.slot = slot;
    instRec.hWindowInstance = hWnd;
    _FG_Set(instHandle, &instRec, sizeof(instRec));

    return 1;
}

static int InternalLoadW(const AVIS_WCHAR* path, const AVIS_WCHAR* name, const AVIS_WCHAR* ext) {
    if (!name || name[0] == 0) return 0;

    AVIS_WCHAR cleanExt[16]    = { 0 };
    AVIS_WCHAR fname[64]       = { 0 };
    AVIS_WCHAR dllDirBuf[260]  = { 0 };
    AVIS_WCHAR jsonDirBuf[260] = { 0 };
    const AVIS_WCHAR* dllPathArg  = NULL;
    const AVIS_WCHAR* jsonPathArg = NULL;

    NormalizeExtensionW(ext, cleanExt, 16);
    SplitExtensionW(name, fname, 64);

    if (path && path[0] != 0) {
        BuildSubfolderPathW(path, L"dll", dllDirBuf, 260);
        BuildSubfolderPathW(path, L"json", jsonDirBuf, 260);
        dllPathArg  = dllDirBuf;
        jsonPathArg = jsonDirBuf;
    }

    if (EqualsNoCaseW(cleanExt, L"dll"))  return LoadCompiledDllW(dllPathArg, fname);
    if (EqualsNoCaseW(cleanExt, L"json")) return SpawnJsonWindowW(jsonPathArg, fname);

    if (EqualsNoCaseW(cleanExt, L"both")) {
        if (!LoadCompiledDllW(dllPathArg, fname)) return 0;

        int elapsedMs = 0;
        int isReady = 0;
        uint8_t msgBuf[64];

        while (elapsedMs < 3000) {
            if (AvisCon_FindTrackedModuleSlotW(fname) >= 0) {
                isReady = 1;
                break;
            }
            Sleep(100);
            elapsedMs += 100;

            ZeroBytes(msgBuf, sizeof(msgBuf));
            while (PeekMessageW(msgBuf, NULL, 0, 0, 1)) {
                TranslateMessage(msgBuf);
                DispatchMessageW(msgBuf);
            }
        }

        if (!isReady) return 0;
        return SpawnJsonWindowW(jsonPathArg, fname);
    }

    return 0;
}

static int InternalUnloadW(const AVIS_WCHAR* name, const AVIS_WCHAR* ext) {
    AVIS_WCHAR cleanExt[16] = { 0 };
    NormalizeExtensionW(ext, cleanExt, 16);

    if (!name || name[0] == 0) {
        AvisCon_UnloadAllTrackedAssets();
        return 1;
    }

    if (EqualsNoCaseW(cleanExt, L"json")) {
        int slot = FindWindowSlotByNameW(name);
        if (slot < 0) return 0;

        FG_Handle bpHandle   = (FG_Handle)(HANDLE_BLUEPRINT_BASE + (uint64_t)slot);
        FG_Handle instHandle = (FG_Handle)(HANDLE_INSTANCE_BASE + (uint64_t)slot);

        AVIS_RUNTIME_INSTANCE* instance = (AVIS_RUNTIME_INSTANCE*)_FG_Get(instHandle);
        if (instance && instance->hWindowInstance && IsWindow(instance->hWindowInstance)) {
            DestroyWindow(instance->hWindowInstance);
            instance->hWindowInstance = NULL;
        }
        _FG_DelEx(FG_NS_USER, instHandle);
        _FG_DelEx(FG_NS_USER, bpHandle);
        return 1;
    }

    UnloadTrackedModuleW(name);
    return 1;
}

// --- Public Exports ---

AVIS_BOOL AVIS_CALL DllMain(AVIS_HANDLE hinstDLL, AVIS_DWORD fdwReason, void* lpvReserved) {
    (void)hinstDLL; (void)lpvReserved;
    if (fdwReason == 1) DC_InitHostInterface();
    return 1;
}

AVIS_CON_API void AVIS_CALL DC_InitHostInterface(void) {
    g_MainThreadId = GetCurrentThreadId();
}

AVIS_CON_API AVIS_DWORD AVIS_CALL DC_GetMainThreadId(void) {
    return g_MainThreadId;
}

AVIS_CON_API AVIS_HANDLE AVIS_CALL AvisCon_GetSlotHwnd(int slot) {
    if (slot < 0 || slot >= AVIS_MAX_MODULES) return NULL;
    AVIS_RUNTIME_INSTANCE* inst = (AVIS_RUNTIME_INSTANCE*)_FG_Get((FG_Handle)(HANDLE_INSTANCE_BASE + (uint64_t)slot));
    return inst ? inst->hWindowInstance : NULL;
}

AVIS_CON_API int AVIS_CALL AvisCon_ExecuteW(const AVIS_WCHAR* wMode, const AVIS_WCHAR* wPath, const AVIS_WCHAR* wName, const AVIS_WCHAR* wExt) {
    if (!wMode || wMode[0] == 0) return 0;

    if (EqualsNoCaseW(wMode, L"load"))   return InternalLoadW(wPath, wName, wExt);
    if (EqualsNoCaseW(wMode, L"unload")) return InternalUnloadW(wName, wExt);
    if (EqualsNoCaseW(wMode, L"reload")) {
        InternalUnloadW(wName, wExt);
        return InternalLoadW(wPath, wName, wExt);
    }
    if (EqualsNoCaseW(wMode, L"dos") || EqualsNoCaseW(wMode, L"cmd")) {
        return AvisDos_ExecCmdW(wName, NULL, 0);
    }
    if (EqualsNoCaseW(wMode, L"bat") || EqualsNoCaseW(wMode, L"batch")) {
        return AvisDos_ExecBatchFileW(wName, wPath, NULL, 0);
    }
    if (EqualsNoCaseW(wMode, L"compile_exe")) {
        return AvisDos_CompileScriptToExeW(wPath, wName, NULL);
    }
    return 0;
}

AVIS_CON_API int AVIS_CALL DC_DispatchSync(const char* mode, const char* path, const char* name, const char* extension) {
    if (!mode || mode[0] == '\0') return 0;

    AVIS_WCHAR wMode[16]  = { 0 };
    AVIS_WCHAR wPath[260] = { 0 };
    AVIS_WCHAR wName[260] = { 0 };
    AVIS_WCHAR wExt[16]   = { 0 };

    AvisRoot_Utf8ToWide(mode, wMode, 16);
    if (path)      AvisRoot_Utf8ToWide(path, wPath, 260);
    if (name)      AvisRoot_Utf8ToWide(name, wName, 260);
    if (extension) AvisRoot_Utf8ToWide(extension, wExt, 16);

    return AvisCon_ExecuteW(wMode, wPath, wName, wExt);
}

AVIS_CON_API int AVIS_CALL DC_ProcessHostMessage(const void* pMsg) {
    if (!pMsg) return 0;
    const uint8_t* raw = (const uint8_t*)pMsg;
    uint32_t message = *(const uint32_t*)(raw + 8);
    if (message != WM_DC_EXECUTE) return 0;

    DC_CommandPacket* pkt = *(DC_CommandPacket* const*)(raw + 24);
    if (pkt) {
        DC_DispatchSync(pkt->mode, pkt->path, pkt->name, pkt->extension);
        HeapFree(GetProcessHeap(), 0, pkt);
    }
    return 1;
}

AVIS_CON_API int AVIS_CALL DC_Execute(const char* mode, const char* path, const char* name, const char* extension) {
    if (!mode || mode[0] == '\0') return 0;

    if (g_MainThreadId && GetCurrentThreadId() != g_MainThreadId) {
        DC_CommandPacket* pkt = (DC_CommandPacket*)HeapAlloc(GetProcessHeap(), 0x08, sizeof(DC_CommandPacket));
        if (!pkt) return 0;

        for (int i = 0; i < 15 && mode[i]; i++) pkt->mode[i] = mode[i];
        if (path)      for (int i = 0; i < 259 && path[i]; i++) pkt->path[i] = path[i];
        if (name)      for (int i = 0; i < 259 && name[i]; i++) pkt->name[i] = name[i];
        if (extension) for (int i = 0; i < 15 && extension[i]; i++) pkt->extension[i] = extension[i];

        if (!PostThreadMessageW(g_MainThreadId, WM_DC_EXECUTE, 0, (AVIS_INT_PTR)pkt)) {
            HeapFree(GetProcessHeap(), 0, pkt);
            return 0;
        }
        return 1;
    }

    return DC_DispatchSync(mode, path, name, extension);
}
