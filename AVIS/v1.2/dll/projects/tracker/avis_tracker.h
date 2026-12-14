#ifndef AVIS_TRACKER_H
#define AVIS_TRACKER_H

#include "..\root\avis_root.h"

#ifdef AVIS_TRACKER_EXPORTS
#define AVIS_TRACK_API __declspec(dllexport)
#else
#define AVIS_TRACK_API __declspec(dllimport)
#endif

typedef uint64_t FG_Handle;

typedef enum {
    FG_NS_USER = 0,
    FG_NS_KERNEL,
    FG_NS_GDI,
    FG_NS_REG,
    FG_NS_MODULE,
    FG_NS_ID64,
    FG_NS_COUNT
} FG_NAMESPACE;

typedef struct FG_ENTRY {
    uint64_t         key;
    size_t           size;
    void*            data;
    struct FG_ENTRY* next;
} FG_ENTRY;

typedef struct AVIS_TAB_RECORD {
    int        tabIndex;
    int        isDirty;
    uint64_t   hTabCtrl;
    uint64_t   hEditorWnd;
    AVIS_WCHAR filePath[260];
    AVIS_WCHAR tabTitle[64];
} AVIS_TAB_RECORD;

#ifdef __cplusplus
extern "C" {
#endif

AVIS_TRACK_API extern FG_ENTRY*** MW_WINS;
AVIS_TRACK_API extern FG_ENTRY*** MW_GDI;
AVIS_TRACK_API extern FG_ENTRY*** MW_KERN;
AVIS_TRACK_API extern FG_ENTRY*** MW_MODS;
AVIS_TRACK_API extern FG_ENTRY*** MW_REG;
AVIS_TRACK_API extern FG_ENTRY*** MW_IDS;

AVIS_TRACK_API int         AVIS_CALL AvisTrack_IsRootLinked(void);
AVIS_TRACK_API int         AVIS_CALL InitTrackerEngine(void);
AVIS_TRACK_API void        AVIS_CALL ShutdownTrackerEngine(void);

AVIS_TRACK_API uint64_t    AVIS_CALL _FG_LetEx(FG_NAMESPACE ns, uint64_t id, size_t size);
AVIS_TRACK_API void*       AVIS_CALL _FG_GetEx(FG_NAMESPACE ns, uint64_t id);
AVIS_TRACK_API void        AVIS_CALL _FG_SetEx(FG_NAMESPACE ns, uint64_t id, void* src, size_t size);
AVIS_TRACK_API int         AVIS_CALL _FG_DelEx(FG_NAMESPACE ns, uint64_t id);

AVIS_TRACK_API FG_Handle   AVIS_CALL _FG_Let(FG_Handle hndl, size_t size);
AVIS_TRACK_API void*       AVIS_CALL _FG_Get(FG_Handle handle);
AVIS_TRACK_API void        AVIS_CALL _FG_Set(FG_Handle handle, void* src, size_t size);

AVIS_TRACK_API int         AVIS_CALL AvisTrack_RegisterTab(AVIS_HANDLE hTabCtrl, int tabIndex, AVIS_HANDLE hEditorWnd, const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wTitle);
AVIS_TRACK_API int         AVIS_CALL AvisTrack_FindOpenFileW(const AVIS_WCHAR* wFilePath, AVIS_TAB_RECORD* outRec);
AVIS_TRACK_API int         AVIS_CALL AvisTrack_GetTabByIndex(AVIS_HANDLE hTabCtrl, int tabIndex, AVIS_TAB_RECORD* outRec);
AVIS_TRACK_API AVIS_HANDLE AVIS_CALL AvisTrack_GetTabEditorHwnd(AVIS_HANDLE hTabCtrl, int tabIndex);
AVIS_TRACK_API int         AVIS_CALL AvisTrack_SetTabDirty(AVIS_HANDLE hTabCtrl, int tabIndex, int isDirty);
AVIS_TRACK_API int         AVIS_CALL AvisTrack_CloseTab(AVIS_HANDLE hTabCtrl, int tabIndex);
AVIS_TRACK_API int         AVIS_CALL AvisTrack_GetTabCount(AVIS_HANDLE hTabCtrl);

#ifdef __cplusplus
}
#endif

#endif /* AVIS_TRACKER_H */
