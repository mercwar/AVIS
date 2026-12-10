#ifndef AVIS_SQL_H
#define AVIS_SQL_H

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef AVIS_SQL_EXPORTS
  #define AVIS_SQL_API __declspec(dllexport)
#else
  #define AVIS_SQL_API __declspec(dllimport)
#endif

#define AVIS_SQL_CALL __cdecl
#define MAX_SQL_WORKSPACES 16

/* Core Default-Workspace API (Backwards-Compatible with test_12.avis) */
AVIS_SQL_API int  AVIS_SQL_CALL AvisSql_OpenW(const wchar_t* wDbPath);
AVIS_SQL_API int  AVIS_SQL_CALL AvisSql_CreateDbW(const wchar_t* wDbPath);
AVIS_SQL_API int  AVIS_SQL_CALL AvisSql_ExecW(const wchar_t* wSql);
AVIS_SQL_API int  AVIS_SQL_CALL AvisSql_QueryWideW(const wchar_t* wSql, wchar_t* outBuf, int maxChars);
AVIS_SQL_API int  AVIS_SQL_CALL AvisSql_QueryJsonW(const wchar_t* wSql, wchar_t* outBuf, int maxChars);
AVIS_SQL_API int  AVIS_SQL_CALL AvisSql_LastErrorW(wchar_t* outBuf, int maxChars);
AVIS_SQL_API void AVIS_SQL_CALL AvisSql_Close(void);

/* Persistent Named Workspaces & Multi-Database API */
AVIS_SQL_API int  AVIS_SQL_CALL AvisSql_OpenWorkspaceW(const wchar_t* wWsName, const wchar_t* wDbPath, int createIfMissing);
AVIS_SQL_API int  AVIS_SQL_CALL AvisSql_SwitchWorkspaceW(const wchar_t* wWsName);
AVIS_SQL_API int  AVIS_SQL_CALL AvisSql_CloseWorkspaceW(const wchar_t* wWsName);
AVIS_SQL_API int  AVIS_SQL_CALL AvisSql_ListWorkspacesW(wchar_t* outBuf, int maxChars);

/* Transactions & Schema Utilities */
AVIS_SQL_API int  AVIS_SQL_CALL AvisSql_BeginTrans(void);
AVIS_SQL_API int  AVIS_SQL_CALL AvisSql_CommitTrans(void);
AVIS_SQL_API int  AVIS_SQL_CALL AvisSql_RollbackTrans(void);
AVIS_SQL_API int  AVIS_SQL_CALL AvisSql_TableExistsW(const wchar_t* wTableName);
AVIS_SQL_API int  AVIS_SQL_CALL AvisSql_ListTablesW(wchar_t* outBuf, int maxChars);
AVIS_SQL_API int  AVIS_SQL_CALL AvisSql_RowCountW(const wchar_t* wTableName);
AVIS_SQL_API int  AVIS_SQL_CALL AvisSql_CompactDbW(const wchar_t* wSrcDb, const wchar_t* wDstDb);

/* Internal 64-Bit Pipe Bridge Helpers (shared between avis_sql.c and avis_sql_ws.c) */
void AvisSql_SetErrW(const wchar_t* msg);
int  AvisSql_SendPacket(const char* op, const wchar_t* wArg, char* outUtf8, int outCap);

#endif /* AVIS_SQL_H */
