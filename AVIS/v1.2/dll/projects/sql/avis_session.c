#define AVIS_SQL_EXPORTS
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include "avis_session.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AVIS_MAX_SESSIONS 32

static AVIS_USER_SESSION g_sessions[AVIS_MAX_SESSIONS];
static AVIS_WCHAR        g_avisRoot[260] = {0};
static AVIS_WCHAR        g_mdbDir[260]   = {0};
static AVIS_WCHAR        g_useDir[260]   = {0};
static int               g_pathsReady    = 0;

static void EnsureDirRecursiveW(const AVIS_WCHAR* wPath) {
    AVIS_WCHAR tmp[260] = {0};
    wcsncpy(tmp, wPath, 259);
    for (AVIS_WCHAR* p = tmp; *p; ++p) {
        if (*p == L'\\' || *p == L'/') {
            if (p > tmp && *(p - 1) != L':') {
                AVIS_WCHAR saved = *p;
                *p = 0;
                CreateDirectoryW(tmp, NULL);
                *p = saved;
            }
        }
    }
    CreateDirectoryW(tmp, NULL);
}

static void EnsureDefaultPaths(void) {
    if (g_pathsReady && g_avisRoot[0] != 0) return;

    HMODULE hSelf = NULL;
    GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        (LPCWSTR)&EnsureDefaultPaths,
        &hSelf
    );

    AVIS_WCHAR dllPath[260] = {0};
    GetModuleFileNameW(hSelf, dllPath, 260);

    // Strip "\ext\avis_sql.dll" to resolve AVIS root directory
    AVIS_WCHAR* lastSlash = wcsrchr(dllPath, L'\\');
    if (lastSlash) *lastSlash = 0;
    AVIS_WCHAR* parentSlash = wcsrchr(dllPath, L'\\');
    if (parentSlash) *parentSlash = 0;

    AvisSess_InitPathsW(dllPath);
}

AVIS_SQL_API int AVIS_CALL AvisSess_InitPathsW(const AVIS_WCHAR* wAvisRootDir) {
    if (!wAvisRootDir || !wAvisRootDir[0]) return 0;

    wcsncpy(g_avisRoot, wAvisRootDir, 259);
    g_avisRoot[259] = 0;

    size_t len = wcslen(g_avisRoot);
    while (len > 0 && (g_avisRoot[len - 1] == L'\\' || g_avisRoot[len - 1] == L'/')) {
        g_avisRoot[--len] = 0;
    }

    _snwprintf(g_useDir, 259, L"%s\\mdb\\workspaces\\users", g_avisRoot);
    _snwprintf(g_mdbDir, 259, L"%s\\mdb\\workspaces\\mdb", g_avisRoot);

    EnsureDirRecursiveW(g_useDir);
    EnsureDirRecursiveW(g_mdbDir);

    g_pathsReady = 1;
    return 1;
}

static AVIS_USER_SESSION* AllocSessionSlot(void) {
    for (int i = 0; i < AVIS_MAX_SESSIONS; ++i) {
        if (!g_sessions[i].isActive) {
            memset(&g_sessions[i], 0, sizeof(AVIS_USER_SESSION));
            g_sessions[i].isActive = 1;
            return &g_sessions[i];
        }
    }
    return NULL;
}

static AVIS_USER_SESSION* ResolveSession(AVIS_HANDLE hSession) {
    if (!hSession) return NULL;
    AVIS_USER_SESSION* s = (AVIS_USER_SESSION*)hSession;
    return s->isActive ? s : NULL;
}

static void BuildSessionTokenW(const AVIS_WCHAR* wUser, AVIS_WCHAR* outToken, int maxChars) {
    SYSTEMTIME st;
    GetLocalTime(&st);
    _snwprintf(
        outToken, maxChars - 1,
        L"%s-%04d%02d%02d-%02d%02d%02d-%04X",
        wUser, st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
        (unsigned int)(GetTickCount64() & 0xFFFF)
    );
    outToken[maxChars - 1] = 0;
}

static AVIS_HANDLE ConnectWorkspaceDbW(const AVIS_WCHAR* wDriver, const AVIS_WCHAR* wDbPath) {
    AVIS_WCHAR connStr[1024] = {0};
    _snwprintf(connStr, 1023, L"Driver=%s;Dbq=%s;", wDriver, wDbPath);
    return AvisSql_ConnectW(connStr);
}

AVIS_SQL_API AVIS_HANDLE AVIS_CALL AvisSess_LoginUserW(const AVIS_WCHAR* wUserName) {
    if (!wUserName || !wUserName[0]) return NULL;
    EnsureDefaultPaths();
    if (!AvisSql_Init()) return NULL;

    AVIS_WCHAR userIni[260] = {0};
    if (wcschr(wUserName, L'\\') || wcschr(wUserName, L'/')) {
        wcsncpy(userIni, wUserName, 259);
    } else if (wcsstr(wUserName, L".ini") != NULL) {
        _snwprintf(userIni, 259, L"%s\\%s", g_useDir, wUserName);
    } else {
        _snwprintf(userIni, 259, L"%s\\%s.ini", g_useDir, wUserName);
    }

    // Bootstrap default user INI in AVIS\mdb\workspaces\users\<user>.ini if missing
    if (!AvisFio_FileExistsW(userIni)) {
        AVIS_WCHAR defaultDb[128] = {0};
        _snwprintf(defaultDb, 127, L"%s_workspace.mdb", wUserName);

        AvisIni_WriteStrW(userIni, L"user", L"username", wUserName);
        AvisIni_WriteStrW(userIni, L"user", L"role", L"developer");
        AvisIni_WriteStrW(userIni, L"user", L"workspace", L"default");
        AvisIni_WriteStrW(userIni, L"user", L"db_file", defaultDb);
        AvisIni_WriteStrW(userIni, L"user", L"driver", L"{Microsoft Access Driver (*.mdb, *.accdb)}");
        AvisIni_WriteStrW(userIni, L"vars", L"created_by", L"avis_sql");
    }

    AVIS_USER_SESSION* sess = AllocSessionSlot();
    if (!sess) return NULL;

    wcsncpy(sess->userIniPath, userIni, 259);
    AvisIni_ReadStrW(userIni, L"user", L"username", wUserName, sess->username, 64);
    AvisIni_ReadStrW(userIni, L"user", L"role", L"developer", sess->role, 32);
    AvisIni_ReadStrW(userIni, L"user", L"workspace", L"default", sess->workspace, 64);

    AVIS_WCHAR dbFile[128] = {0};
    AVIS_WCHAR driver[128] = {0};
    AvisIni_ReadStrW(userIni, L"user", L"db_file", L"default.mdb", dbFile, 128);
    AvisIni_ReadStrW(userIni, L"user", L"driver", L"{Microsoft Access Driver (*.mdb, *.accdb)}", driver, 128);

    if (wcschr(dbFile, L'\\') || wcschr(dbFile, L'/')) {
        wcsncpy(sess->mdbFullPath, dbFile, 259);
    } else {
        _snwprintf(sess->mdbFullPath, 259, L"%s\\%s", g_mdbDir, dbFile);
    }

    BuildSessionTokenW(sess->username, sess->sessionId, 64);
    AvisIni_WriteStrW(userIni, L"session", L"session_id", sess->sessionId);
    AvisIni_WriteStrW(userIni, L"session", L"active_mdb", sess->mdbFullPath);

    // Connect ODBC handle if the .mdb file exists in AVIS\mdb\workspaces\mdb\
	
    if (AvisFio_FileExistsW(sess->mdbFullPath)) {
        sess->hDbc = ConnectWorkspaceDbW(driver, sess->mdbFullPath);
    }

    return (AVIS_HANDLE)sess;
}

AVIS_SQL_API void AVIS_CALL AvisSess_Logout(AVIS_HANDLE hSession) {
    AVIS_USER_SESSION* sess = ResolveSession(hSession);
    if (!sess) return;

    if (sess->hDbc) {
        AvisSql_Disconnect(sess->hDbc);
        sess->hDbc = NULL;
    }

    AvisIni_WriteStrW(sess->userIniPath, L"session", L"session_id", L"");
    sess->isActive = 0;
}

AVIS_SQL_API int AVIS_CALL AvisSess_SwitchWorkspaceW(AVIS_HANDLE hSession, const AVIS_WCHAR* wWorkspaceName, const AVIS_WCHAR* wDbFileName) {
    AVIS_USER_SESSION* sess = ResolveSession(hSession);
    if (!sess || !wWorkspaceName || !wDbFileName) return 0;

    if (sess->hDbc) {
        AvisSql_Disconnect(sess->hDbc);
        sess->hDbc = NULL;
    }

    wcsncpy(sess->workspace, wWorkspaceName, 63);
    sess->workspace[63] = 0;

    if (wcschr(wDbFileName, L'\\') || wcschr(wDbFileName, L'/')) {
        wcsncpy(sess->mdbFullPath, wDbFileName, 259);
    } else {
        _snwprintf(sess->mdbFullPath, 259, L"%s\\%s", g_mdbDir, wDbFileName);
    }

    AvisIni_WriteStrW(sess->userIniPath, L"user", L"workspace", sess->workspace);
    AvisIni_WriteStrW(sess->userIniPath, L"user", L"db_file", wDbFileName);
    AvisIni_WriteStrW(sess->userIniPath, L"session", L"active_mdb", sess->mdbFullPath);

    AVIS_WCHAR driver[128] = {0};
    AvisIni_ReadStrW(sess->userIniPath, L"user", L"driver", L"{Microsoft Access Driver (*.mdb, *.accdb)}", driver, 128);

    if (AvisFio_FileExistsW(sess->mdbFullPath)) {
        sess->hDbc = ConnectWorkspaceDbW(driver, sess->mdbFullPath);
    }
    return 1;
}

AVIS_SQL_API int AVIS_CALL AvisSess_GetUserVarW(AVIS_HANDLE hSession, const AVIS_WCHAR* wKey, const AVIS_WCHAR* wDefault, AVIS_WCHAR* outBuf, int maxChars) {
    AVIS_USER_SESSION* sess = ResolveSession(hSession);
    if (!sess || !wKey || !outBuf || maxChars <= 0) return 0;
    return AvisIni_ReadStrW(sess->userIniPath, L"vars", wKey, wDefault ? wDefault : L"", outBuf, maxChars);
}

AVIS_SQL_API int AVIS_CALL AvisSess_SetUserVarW(AVIS_HANDLE hSession, const AVIS_WCHAR* wKey, const AVIS_WCHAR* wValue) {
    AVIS_USER_SESSION* sess = ResolveSession(hSession);
    if (!sess || !wKey) return 0;
    return AvisIni_WriteStrW(sess->userIniPath, L"vars", wKey, wValue ? wValue : L"");
}

AVIS_SQL_API int AVIS_CALL AvisSess_GetInfo(AVIS_HANDLE hSession, AVIS_USER_SESSION* outInfo) {
    AVIS_USER_SESSION* sess = ResolveSession(hSession);
    if (!sess || !outInfo) return 0;
    memcpy(outInfo, sess, sizeof(AVIS_USER_SESSION));
    return 1;
}

AVIS_SQL_API int AVIS_CALL AvisSess_ExecW(AVIS_HANDLE hSession, const AVIS_WCHAR* wSql, AVIS_WCHAR* outErr, int maxErrChars) {
    AVIS_USER_SESSION* sess = ResolveSession(hSession);
    if (!sess || !sess->hDbc) return 0;
    return AvisSql_ExecW(sess->hDbc, wSql, outErr, maxErrChars);
}

AVIS_SQL_API int AVIS_CALL AvisSess_QueryJsonUtf8W(AVIS_HANDLE hSession, const AVIS_WCHAR* wSql, char* outJsonBuf, int maxJsonBytes) {
    AVIS_USER_SESSION* sess = ResolveSession(hSession);
    if (!sess || !sess->hDbc) return -1;
    return AvisSql_QueryJsonUtf8W(sess->hDbc, wSql, outJsonBuf, maxJsonBytes);
}

AVIS_SQL_API int AVIS_CALL AvisSess_ExportTemplateW(AVIS_HANDLE hSession, const AVIS_WCHAR* wSql, const AVIS_WCHAR* wOutFilePath, const char* rowTemplateUtf8) {
    AVIS_USER_SESSION* sess = ResolveSession(hSession);
    if (!sess || !sess->hDbc) return 0;
    return AvisSql_ExportTemplateW(sess->hDbc, wSql, wOutFilePath, rowTemplateUtf8);
}
