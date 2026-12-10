#ifndef AVIS_DOS_H
#define AVIS_DOS_H

#include "..\root\avis_root.h"
#include "..\tracker\avis_tracker.h"
#include "..\console\avis_console.h"

#if defined(AVIS_DOS_EXPORTS)
  #define AVIS_DOS_API __declspec(dllexport)
#else
  #define AVIS_DOS_API __declspec(dllimport)
#endif

typedef uint64_t AVIS_DOS_HANDLE;

#ifdef __cplusplus
extern "C" {
#endif

AVIS_DOS_API int             AVIS_CALL AvisDos_IsReady(void);
AVIS_DOS_API AVIS_DOS_HANDLE AVIS_CALL AvisDos_OpenHeadlessW(const AVIS_WCHAR* wWorkDir);
AVIS_DOS_API AVIS_DOS_HANDLE AVIS_CALL AvisDos_AttachConsole(AVIS_CON_HANDLE hCon);
AVIS_DOS_API int             AVIS_CALL AvisDos_ExecW(AVIS_DOS_HANDLE hDos, const AVIS_WCHAR* wCmdLine, AVIS_WCHAR* outBuf, int maxChars, uint32_t timeoutMs);
AVIS_DOS_API int             AVIS_CALL AvisDos_RunBatchW(AVIS_DOS_HANDLE hDos, const AVIS_WCHAR* wBatchScript, AVIS_WCHAR* outBuf, int maxChars, uint32_t timeoutMs);
AVIS_DOS_API int             AVIS_CALL AvisDos_RunFileW(AVIS_DOS_HANDLE hDos, const AVIS_WCHAR* wBatFilePath, const AVIS_WCHAR* wArgs, AVIS_WCHAR* outBuf, int maxChars, uint32_t timeoutMs);
AVIS_DOS_API int             AVIS_CALL AvisDos_SetEnvW(AVIS_DOS_HANDLE hDos, const AVIS_WCHAR* wName, const AVIS_WCHAR* wValue);
AVIS_DOS_API int             AVIS_CALL AvisDos_GetLastExitCode(AVIS_DOS_HANDLE hDos);
AVIS_DOS_API int             AVIS_CALL AvisDos_GetLastOutputW(AVIS_DOS_HANDLE hDos, AVIS_WCHAR* outBuf, int maxChars);
AVIS_DOS_API AVIS_CON_HANDLE AVIS_CALL AvisDos_GetConsoleHandle(AVIS_DOS_HANDLE hDos);
AVIS_DOS_API void            AVIS_CALL AvisDos_Close(AVIS_DOS_HANDLE hDos);
AVIS_DOS_API void            AVIS_CALL AvisDos_CloseAll(void);

#ifdef __cplusplus
}
#endif

#endif /* AVIS_DOS_H */
