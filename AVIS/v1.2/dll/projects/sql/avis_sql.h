#ifndef AVIS_SQL_H
#define AVIS_SQL_H

#include "..\root\avis_root.h"
#include "..\fio\avis_fio.h"

#if defined(AVIS_SQL_EXPORTS)
  #define AVIS_SQL_API __declspec(dllexport)
#else
  #define AVIS_SQL_API __declspec(dllimport)
#endif

#ifdef __cplusplus
extern "C" {
#endif

AVIS_SQL_API int         AVIS_CALL AvisSql_Init(void);
AVIS_SQL_API void        AVIS_CALL AvisSql_Shutdown(void);

AVIS_SQL_API AVIS_HANDLE AVIS_CALL AvisSql_ConnectW(const AVIS_WCHAR* wConnStr);
AVIS_SQL_API void        AVIS_CALL AvisSql_Disconnect(AVIS_HANDLE hDbc);

AVIS_SQL_API int         AVIS_CALL AvisSql_ExecW(AVIS_HANDLE hDbc, const AVIS_WCHAR* wSql, AVIS_WCHAR* outErr, int maxErrChars);
AVIS_SQL_API int         AVIS_CALL AvisSql_QueryJsonUtf8W(AVIS_HANDLE hDbc, const AVIS_WCHAR* wSql, char* outJsonBuf, int maxJsonBytes);
AVIS_SQL_API int         AVIS_CALL AvisSql_ExportTemplateW(AVIS_HANDLE hDbc, const AVIS_WCHAR* wSql, const AVIS_WCHAR* wOutFilePath, const char* rowTemplateUtf8);

#ifdef __cplusplus
}
#endif

#endif /* AVIS_SQL_H */
