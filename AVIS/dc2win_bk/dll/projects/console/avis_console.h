#ifndef AVIS_CONSOLE_H
#define AVIS_CONSOLE_H

#include "..\root\avis_root.h"
#include "..\tracker\avis_tracker.h"

#if defined(AVIS_CONSOLE_EXPORTS)
  #define AVIS_CON_API __declspec(dllexport)
#else
  #define AVIS_CON_API __declspec(dllimport)
#endif

typedef uint64_t AVIS_CON_HANDLE;

typedef struct _AVIS_CONSOLE_INSTANCE {
    int32_t     inUse;
    int32_t     tabIndex;
    uint32_t    processId;
    uint64_t    handleId;
    uint64_t    hTabCtrl;
    uint64_t    hConsoleWnd;
    uint64_t    hProcess;
    uint64_t    hStdInWrite;
    uint64_t    hStdOutRead;
    uint64_t    hReaderThread;
    AVIS_WCHAR  title[128];
    AVIS_WCHAR  workDir[260];
} AVIS_CONSOLE_INSTANCE;

#ifdef __cplusplus
extern "C" {
#endif

AVIS_CON_API int             AVIS_CALL AvisCon_IsReady(void);
AVIS_CON_API AVIS_CON_HANDLE AVIS_CALL AvisCon_AllocInstanceW(AVIS_HANDLE hTabCtrl, int tabIndex, AVIS_HANDLE hConsoleWnd, const AVIS_WCHAR* wTitle, const AVIS_WCHAR* wWorkDir);
AVIS_CON_API int             AVIS_CALL AvisCon_StartShellW(AVIS_CON_HANDLE hCon, const AVIS_WCHAR* wShellCmd);
AVIS_CON_API int             AVIS_CALL AvisCon_SendCommandW(AVIS_CON_HANDLE hCon, const AVIS_WCHAR* wCmdLine);
AVIS_CON_API int             AVIS_CALL AvisCon_GetInstance(AVIS_CON_HANDLE hCon, AVIS_CONSOLE_INSTANCE* outInst);
AVIS_CON_API AVIS_CON_HANDLE AVIS_CALL AvisCon_GetByTabIndex(AVIS_HANDLE hTabCtrl, int tabIndex);
AVIS_CON_API AVIS_HANDLE     AVIS_CALL AvisCon_GetHwnd(AVIS_CON_HANDLE hCon);
AVIS_CON_API int             AVIS_CALL AvisCon_Count(AVIS_HANDLE hTabCtrl);
AVIS_CON_API int             AVIS_CALL AvisCon_FreeInstance(AVIS_CON_HANDLE hCon);
AVIS_CON_API void            AVIS_CALL AvisCon_FreeAll(void);

#ifdef __cplusplus
}
#endif

#endif /* AVIS_CONSOLE_H */
