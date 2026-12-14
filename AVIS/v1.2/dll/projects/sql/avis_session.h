#ifndef AVIS_SESSION_H
#define AVIS_SESSION_H

#include "avis_sql.h"
#include "..\ini\avis_ini.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct _AVIS_USER_SESSION {
    int32_t     isActive;
    AVIS_HANDLE hDbc;
    AVIS_WCHAR  username[64];
    AVIS_WCHAR  role[32];
    AVIS_WCHAR  workspace[64];
    AVIS_WCHAR  sessionId[64];
    AVIS_WCHAR  userIniPath[260];
    AVIS_WCHAR  mdbFullPath[260];
} AVIS_USER_SESSION;

AVIS_SQL_API int         AVIS_CALL AvisSess_InitPathsW(const AVIS_WCHAR* wAvisRootDir);
AVIS_SQL_API AVIS_HANDLE AVIS_CALL AvisSess_LoginUserW(const AVIS_WCHAR* wUserName);
AVIS_SQL_API void        AVIS_CALL AvisSess_Logout(AVIS_HANDLE hSession);

AVIS_SQL_API int         AVIS_CALL AvisSess_SwitchWorkspaceW(AVIS_HANDLE hSession, const AVIS_WCHAR* wWorkspaceName, const AVIS_WCHAR* wDbFileName);
AVIS_SQL_API int         AVIS_CALL AvisSess_GetUserVarW(AVIS_HANDLE hSession, const AVIS_WCHAR* wKey, const AVIS_WCHAR* wDefault, AVIS_WCHAR* outBuf, int maxChars);
AVIS_SQL_API int         AVIS_CALL AvisSess_SetUserVarW(AVIS_HANDLE hSession, const AVIS_WCHAR* wKey, const AVIS_WCHAR* wValue);

AVIS_SQL_API int         AVIS_CALL AvisSess_GetInfo(AVIS_HANDLE hSession, AVIS_USER_SESSION* outInfo);
AVIS_SQL_API int         AVIS_CALL AvisSess_ExecW(AVIS_HANDLE hSession, const AVIS_WCHAR* wSql, AVIS_WCHAR* outErr, int maxErrChars);
AVIS_SQL_API int         AVIS_CALL AvisSess_QueryJsonUtf8W(AVIS_HANDLE hSession, const AVIS_WCHAR* wSql, char* outJsonBuf, int maxJsonBytes);
AVIS_SQL_API int         AVIS_CALL AvisSess_ExportTemplateW(AVIS_HANDLE hSession, const AVIS_WCHAR* wSql, const AVIS_WCHAR* wOutFilePath, const char* rowTemplateUtf8);

#ifdef __cplusplus
}
#endif

#endif /* AVIS_SESSION_H */
