#ifndef AVIS_DOS_H
#define AVIS_DOS_H

#include "..\root\avis_root.h"
#include "..\tracker\avis_tracker.h"
#include "..\fio\avis_fio.h"
#include "..\sql\avis_sql.h"
#include "..\sql\avis_session.h"

#if defined(AVIS_DOS_EXPORTS)
  #define AVIS_DOS_API __declspec(dllexport)
#else
  #define AVIS_DOS_API __declspec(dllimport)
#endif

#define FG_NS_DOS_BATCH  0x444F5310ULL

#ifdef __cplusplus
extern "C" {
#endif

// Session binding & DB table setup
AVIS_DOS_API int  AVIS_CALL AvisDos_BindSession(AVIS_HANDLE hSession);
AVIS_DOS_API int  AVIS_CALL AvisDos_InitBatchTable(AVIS_HANDLE hSession);

// Database-backed batch CRUD (exclusively DB-stored)
AVIS_DOS_API int  AVIS_CALL AvisDos_SaveBatchW(AVIS_HANDLE hSession, const AVIS_WCHAR* wBatchName, const AVIS_WCHAR* wCategory, const AVIS_WCHAR* wScriptBody);
AVIS_DOS_API int  AVIS_CALL AvisDos_DeleteBatchW(AVIS_HANDLE hSession, const AVIS_WCHAR* wBatchName);
AVIS_DOS_API int  AVIS_CALL AvisDos_ListBatchesJsonUtf8(AVIS_HANDLE hSession, char* outJsonBuf, int maxJsonBytes);
AVIS_DOS_API int  AVIS_CALL AvisDos_GetBatchBodyUtf8W(AVIS_HANDLE hSession, const AVIS_WCHAR* wBatchName, char* outBodyBuf, int maxBodyBytes);

// Pure pipe execution (streams DB batch script straight into cmd.exe stdin pipe & captures stdout/stderr)
AVIS_DOS_API int  AVIS_CALL AvisDos_PipeExecUtf8(const char* scriptUtf8, const AVIS_WCHAR* wWorkDir, AVIS_WCHAR* outCaptureBuf, int maxChars);
AVIS_DOS_API int  AVIS_CALL AvisDos_RunDbBatchW(AVIS_HANDLE hSession, const AVIS_WCHAR* wBatchName, const AVIS_WCHAR* wArgs, AVIS_WCHAR* outCaptureBuf, int maxChars);
AVIS_DOS_API int  AVIS_CALL AvisDos_ExecCmdW(const AVIS_WCHAR* wDosCmd, AVIS_WCHAR* outCaptureBuf, int maxChars);

#ifdef __cplusplus
}
#endif

#endif // AVIS_DOS_H
