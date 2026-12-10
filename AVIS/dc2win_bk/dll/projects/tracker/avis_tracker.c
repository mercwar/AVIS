#define AVIS_TRACKER_EXPORTS
#include "avis_tracker.h"

__declspec(dllimport) AVIS_HANDLE AVIS_CALL GetProcessHeap(void);
__declspec(dllimport) void*       AVIS_CALL HeapAlloc(AVIS_HANDLE hHeap, AVIS_DWORD dwFlags, size_t dwBytes);
__declspec(dllimport) AVIS_BOOL   AVIS_CALL HeapFree(AVIS_HANDLE hHeap, AVIS_DWORD dwFlags, void* lpMem);

AVIS_TRACK_API FG_ENTRY*** MW_WINS = NULL;
AVIS_TRACK_API FG_ENTRY*** MW_GDI  = NULL;
AVIS_TRACK_API FG_ENTRY*** MW_KERN = NULL;
AVIS_TRACK_API FG_ENTRY*** MW_MODS = NULL;
AVIS_TRACK_API FG_ENTRY*** MW_REG  = NULL;
AVIS_TRACK_API FG_ENTRY*** MW_IDS  = NULL;

static FG_ENTRY*** g_matrices[FG_NS_COUNT] = { NULL };
static int         g_engineRefs = 0;

static void* TrackAlloc(size_t bytes) {
    AVIS_HANDLE hHeap = GetProcessHeap();
    if (!hHeap) return NULL;
    return HeapAlloc(hHeap, 0x08, bytes);
}

static void TrackFree(void* ptr) {
    if (!ptr) return;
    AVIS_HANDLE hHeap = GetProcessHeap();
    if (hHeap) HeapFree(hHeap, 0, ptr);
}

static void CopyMem(void* dst, const void* src, size_t bytes) {
    uint8_t* d = (uint8_t*)dst;
    const uint8_t* s = (const uint8_t*)src;
    for (size_t i = 0; i < bytes; i++) d[i] = s[i];
}

static void CopyWideSafe(AVIS_WCHAR* dst, const AVIS_WCHAR* src, size_t maxChars) {
    if (!dst || maxChars == 0) return;
    if (!src) { dst[0] = 0; return; }
    size_t i = 0;
    while (i < maxChars - 1 && src[i] != 0) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = 0;
}

static AVIS_WCHAR ToLowerW(AVIS_WCHAR c) {
    return (c >= L'A' && c <= L'Z') ? (AVIS_WCHAR)(c + 32) : c;
}

static int PathEqualsNoCaseW(const AVIS_WCHAR* a, const AVIS_WCHAR* b) {
    if (!a || !b) return 0;
    size_t i = 0;
    while (a[i] != 0 && b[i] != 0) {
        AVIS_WCHAR ca = (a[i] == L'/') ? L'\\' : ToLowerW(a[i]);
        AVIS_WCHAR cb = (b[i] == L'/') ? L'\\' : ToLowerW(b[i]);
        if (ca != cb) return 0;
        i++;
    }
    return (a[i] == 0 && b[i] == 0) ? 1 : 0;
}

static void BucketIndex(uint64_t id, uint32_t* outRow, uint32_t* outCol) {
    uint64_t h = id ^ (id >> 16) ^ (id >> 32);
    *outRow = (uint32_t)((h >> 8) & 0xFF);
    *outCol = (uint32_t)(h & 0xFF);
}

static uint64_t HashPath64W(const AVIS_WCHAR* path) {
    uint64_t hash = 14695981039346656037ULL;
    if (!path) return hash;
    for (size_t i = 0; path[i] != 0; i++) {
        AVIS_WCHAR c = (path[i] == L'/') ? L'\\' : ToLowerW(path[i]);
        hash ^= (uint64_t)(uint16_t)c;
        hash *= 1099511628211ULL;
    }
    return hash;
}

static uint64_t MakeTabSlotKey(AVIS_HANDLE hTabCtrl, int tabIndex) {
    uint64_t base = (uint64_t)(uintptr_t)hTabCtrl;
    return (base ^ ((uint64_t)(uint32_t)tabIndex * 0x9E3779B97F4A7C15ULL)) | 0x8000000000000000ULL;
}

static FG_ENTRY*** AllocMatrix256(void) {
    FG_ENTRY*** rows = (FG_ENTRY***)TrackAlloc(256 * sizeof(FG_ENTRY**));
    if (!rows) return NULL;
    for (int r = 0; r < 256; r++) {
        rows[r] = (FG_ENTRY**)TrackAlloc(256 * sizeof(FG_ENTRY*));
        if (!rows[r]) {
            for (int k = 0; k < r; k++) TrackFree(rows[k]);
            TrackFree(rows);
            return NULL;
        }
    }
    return rows;
}

static void FreeMatrix256(FG_ENTRY*** rows) {
    if (!rows) return;
    for (int r = 0; r < 256; r++) {
        if (!rows[r]) continue;
        for (int c = 0; c < 256; c++) {
            FG_ENTRY* cur = rows[r][c];
            while (cur) {
                FG_ENTRY* nxt = cur->next;
                if (cur->data) TrackFree(cur->data);
                TrackFree(cur);
                cur = nxt;
            }
        }
        TrackFree(rows[r]);
    }
    TrackFree(rows);
}

AVIS_BOOL AVIS_CALL DllMain(AVIS_HANDLE hinstDLL, AVIS_DWORD fdwReason, void* lpvReserved) {
    (void)hinstDLL;
    (void)lpvReserved;
    if (fdwReason == 1) {
        InitTrackerEngine();
    } else if (fdwReason == 0) {
        if (g_engineRefs > 0) {
            g_engineRefs = 1;
            ShutdownTrackerEngine();
        }
    }
    return 1;
}

AVIS_TRACK_API int AVIS_CALL AvisTrack_IsRootLinked(void) {
    return 1;
}

AVIS_TRACK_API int AVIS_CALL InitTrackerEngine(void) {
    if (g_engineRefs > 0) {
        g_engineRefs++;
        return 1;
    }

    for (int ns = 0; ns < FG_NS_COUNT; ns++) {
        g_matrices[ns] = AllocMatrix256();
        if (!g_matrices[ns]) {
            for (int prev = 0; prev < ns; prev++) {
                FreeMatrix256(g_matrices[prev]);
                g_matrices[prev] = NULL;
            }
            return 0;
        }
    }

    MW_WINS = g_matrices[FG_NS_USER];
    MW_GDI  = g_matrices[FG_NS_GDI];
    MW_KERN = g_matrices[FG_NS_KERNEL];
    MW_MODS = g_matrices[FG_NS_MODULE];
    MW_REG  = g_matrices[FG_NS_REG];
    MW_IDS  = g_matrices[FG_NS_ID64];

    g_engineRefs = 1;
    return 1;
}

AVIS_TRACK_API void AVIS_CALL ShutdownTrackerEngine(void) {
    if (g_engineRefs <= 0) return;
    g_engineRefs--;
    if (g_engineRefs > 0) return;

    for (int ns = 0; ns < FG_NS_COUNT; ns++) {
        FreeMatrix256(g_matrices[ns]);
        g_matrices[ns] = NULL;
    }
    MW_WINS = MW_GDI = MW_KERN = MW_MODS = MW_REG = MW_IDS = NULL;
}

static FG_ENTRY* FindOrCreateEntry(FG_NAMESPACE ns, uint64_t id, size_t allocSize) {
    if (ns < 0 || ns >= FG_NS_COUNT) return NULL;
    if (!g_matrices[ns] && !InitTrackerEngine()) return NULL;

    uint32_t r = 0, c = 0;
    BucketIndex(id, &r, &c);

    FG_ENTRY* cur = g_matrices[ns][r][c];
    while (cur) {
        if (cur->key == id) {
            if (allocSize > 0 && cur->size != allocSize) {
                void* newData = TrackAlloc(allocSize);
                if (!newData) return NULL;
                if (cur->data) TrackFree(cur->data);
                cur->data = newData;
                cur->size = allocSize;
            }
            return cur;
        }
        cur = cur->next;
    }

    if (allocSize == 0) return NULL;

    FG_ENTRY* node = (FG_ENTRY*)TrackAlloc(sizeof(FG_ENTRY));
    if (!node) return NULL;
    node->data = TrackAlloc(allocSize);
    if (!node->data) {
        TrackFree(node);
        return NULL;
    }
    node->key  = id;
    node->size = allocSize;
    node->next = g_matrices[ns][r][c];
    g_matrices[ns][r][c] = node;
    return node;
}

AVIS_TRACK_API uint64_t AVIS_CALL _FG_LetEx(FG_NAMESPACE ns, uint64_t id, size_t size) {
    FG_ENTRY* e = FindOrCreateEntry(ns, id, size > 0 ? size : 8);
    return e ? e->key : 0;
}

AVIS_TRACK_API void* AVIS_CALL _FG_GetEx(FG_NAMESPACE ns, uint64_t id) {
    FG_ENTRY* e = FindOrCreateEntry(ns, id, 0);
    return e ? e->data : NULL;
}

AVIS_TRACK_API void AVIS_CALL _FG_SetEx(FG_NAMESPACE ns, uint64_t id, void* src, size_t size) {
    if (!src || size == 0) return;
    FG_ENTRY* e = FindOrCreateEntry(ns, id, size);
    if (e && e->data) CopyMem(e->data, src, size);
}

AVIS_TRACK_API int AVIS_CALL _FG_DelEx(FG_NAMESPACE ns, uint64_t id) {
    if (ns < 0 || ns >= FG_NS_COUNT || !g_matrices[ns]) return 0;
    uint32_t r = 0, c = 0;
    BucketIndex(id, &r, &c);

    FG_ENTRY* prev = NULL;
    FG_ENTRY* cur = g_matrices[ns][r][c];
    while (cur) {
        if (cur->key == id) {
            if (prev) prev->next = cur->next;
            else g_matrices[ns][r][c] = cur->next;
            if (cur->data) TrackFree(cur->data);
            TrackFree(cur);
            return 1;
        }
        prev = cur;
        cur = cur->next;
    }
    return 0;
}

AVIS_TRACK_API FG_Handle AVIS_CALL _FG_Let(FG_Handle hndl, size_t size) {
    return _FG_LetEx(FG_NS_USER, hndl, size);
}

AVIS_TRACK_API void* AVIS_CALL _FG_Get(FG_Handle handle) {
    return _FG_GetEx(FG_NS_USER, handle);
}

AVIS_TRACK_API void AVIS_CALL _FG_Set(FG_Handle handle, void* src, size_t size) {
    _FG_SetEx(FG_NS_USER, handle, src, size);
}

AVIS_TRACK_API int AVIS_CALL AvisTrack_RegisterTab(AVIS_HANDLE hTabCtrl, int tabIndex, AVIS_HANDLE hEditorWnd, const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wTitle) {
    if (!g_matrices[FG_NS_USER] && !InitTrackerEngine()) return 0;

    AVIS_TAB_RECORD rec;
    for (size_t i = 0; i < sizeof(rec); i++) ((uint8_t*)&rec)[i] = 0;

    rec.tabIndex   = tabIndex;
    rec.isDirty    = 0;
    rec.hTabCtrl   = (uint64_t)(uintptr_t)hTabCtrl;
    rec.hEditorWnd = (uint64_t)(uintptr_t)hEditorWnd;
    CopyWideSafe(rec.filePath, wFilePath, 260);
    CopyWideSafe(rec.tabTitle, wTitle, 64);

    uint64_t slotKey = MakeTabSlotKey(hTabCtrl, tabIndex);
    _FG_SetEx(FG_NS_USER, slotKey, &rec, sizeof(AVIS_TAB_RECORD));

    if (hEditorWnd) {
        _FG_SetEx(FG_NS_USER, (uint64_t)(uintptr_t)hEditorWnd, &rec, sizeof(AVIS_TAB_RECORD));
    }
    if (wFilePath && wFilePath[0] != 0) {
        _FG_SetEx(FG_NS_ID64, HashPath64W(wFilePath), &rec, sizeof(AVIS_TAB_RECORD));
    }
    return 1;
}

AVIS_TRACK_API int AVIS_CALL AvisTrack_FindOpenFileW(const AVIS_WCHAR* wFilePath, AVIS_TAB_RECORD* outRec) {
    if (!wFilePath || wFilePath[0] == 0) return -1;
    AVIS_TAB_RECORD* found = (AVIS_TAB_RECORD*)_FG_GetEx(FG_NS_ID64, HashPath64W(wFilePath));
    if (found && PathEqualsNoCaseW(found->filePath, wFilePath)) {
        if (outRec) CopyMem(outRec, found, sizeof(AVIS_TAB_RECORD));
        return found->tabIndex;
    }
    return -1;
}

AVIS_TRACK_API int AVIS_CALL AvisTrack_GetTabByIndex(AVIS_HANDLE hTabCtrl, int tabIndex, AVIS_TAB_RECORD* outRec) {
    AVIS_TAB_RECORD* found = (AVIS_TAB_RECORD*)_FG_GetEx(FG_NS_USER, MakeTabSlotKey(hTabCtrl, tabIndex));
    if (!found) return 0;
    if (outRec) CopyMem(outRec, found, sizeof(AVIS_TAB_RECORD));
    return 1;
}

AVIS_TRACK_API AVIS_HANDLE AVIS_CALL AvisTrack_GetTabEditorHwnd(AVIS_HANDLE hTabCtrl, int tabIndex) {
    AVIS_TAB_RECORD rec;
    if (!AvisTrack_GetTabByIndex(hTabCtrl, tabIndex, &rec)) return NULL;
    return (AVIS_HANDLE)(uintptr_t)rec.hEditorWnd;
}

AVIS_TRACK_API int AVIS_CALL AvisTrack_SetTabDirty(AVIS_HANDLE hTabCtrl, int tabIndex, int isDirty) {
    AVIS_TAB_RECORD* found = (AVIS_TAB_RECORD*)_FG_GetEx(FG_NS_USER, MakeTabSlotKey(hTabCtrl, tabIndex));
    if (!found) return 0;
    found->isDirty = isDirty;
    if (found->hEditorWnd) {
        AVIS_TAB_RECORD* byEd = (AVIS_TAB_RECORD*)_FG_GetEx(FG_NS_USER, found->hEditorWnd);
        if (byEd) byEd->isDirty = isDirty;
    }
    if (found->filePath[0] != 0) {
        AVIS_TAB_RECORD* byPath = (AVIS_TAB_RECORD*)_FG_GetEx(FG_NS_ID64, HashPath64W(found->filePath));
        if (byPath) byPath->isDirty = isDirty;
    }
    return 1;
}

AVIS_TRACK_API int AVIS_CALL AvisTrack_CloseTab(AVIS_HANDLE hTabCtrl, int tabIndex) {
    uint64_t slotKey = MakeTabSlotKey(hTabCtrl, tabIndex);
    AVIS_TAB_RECORD* found = (AVIS_TAB_RECORD*)_FG_GetEx(FG_NS_USER, slotKey);
    if (!found) return 0;
    if (found->hEditorWnd) _FG_DelEx(FG_NS_USER, found->hEditorWnd);
    if (found->filePath[0] != 0) _FG_DelEx(FG_NS_ID64, HashPath64W(found->filePath));
    _FG_DelEx(FG_NS_USER, slotKey);
    return 1;
}

AVIS_TRACK_API int AVIS_CALL AvisTrack_GetTabCount(AVIS_HANDLE hTabCtrl) {
    if (!g_matrices[FG_NS_USER]) return 0;
    uint64_t targetTab = (uint64_t)(uintptr_t)hTabCtrl;
    int count = 0;
    for (int r = 0; r < 256; r++) {
        for (int c = 0; c < 256; c++) {
            FG_ENTRY* cur = g_matrices[FG_NS_USER][r][c];
            while (cur) {
                if ((cur->key & 0x8000000000000000ULL) != 0 && cur->size == sizeof(AVIS_TAB_RECORD)) {
                    AVIS_TAB_RECORD* rec = (AVIS_TAB_RECORD*)cur->data;
                    if (rec && rec->hTabCtrl == targetTab) count++;
                }
                cur = cur->next;
            }
        }
    }
    return count;
}
