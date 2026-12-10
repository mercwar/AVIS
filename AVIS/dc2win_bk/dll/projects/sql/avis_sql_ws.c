#ifndef AVIS_SQL_EXPORTS
#define AVIS_SQL_EXPORTS
#endif
#include "avis_sql.h"

AVIS_SQL_API int AVIS_SQL_CALL AvisSql_OpenWorkspaceW(const wchar_t* wWsName, const wchar_t* wDbPath, int createIfMissing) {
    if (!wWsName || !wWsName[0] || !wDbPath || !wDbPath[0]) {
        AvisSql_SetErrW(L"Workspace name and database path are required.");
        return 0;
    }
    wchar_t packed[MAX_PATH + 160];
    _snwprintf_s(packed, _countof(packed), _TRUNCATE, L"%s\t%d\t%s", wWsName, createIfMissing ? 1 : 0, wDbPath);
    return AvisSql_SendPacket("WS_OPEN", packed, NULL, 0);
}

AVIS_SQL_API int AVIS_SQL_CALL AvisSql_SwitchWorkspaceW(const wchar_t* wWsName) {
    if (!wWsName || !wWsName[0]) return 0;
    return AvisSql_SendPacket("WS_SWITCH", wWsName, NULL, 0);
}

AVIS_SQL_API int AVIS_SQL_CALL AvisSql_CloseWorkspaceW(const wchar_t* wWsName) {
    if (!wWsName || !wWsName[0]) return 0;
    return AvisSql_SendPacket("WS_CLOSE", wWsName, NULL, 0);
}

AVIS_SQL_API int AVIS_SQL_CALL AvisSql_ListWorkspacesW(wchar_t* outBuf, int maxChars) {
    if (!outBuf || maxChars <= 0) return 0;
    outBuf[0] = L'\0';
    char* utf8 = (char*)calloc(1, 16384);
    if (!utf8) return 0;
    int ok = AvisSql_SendPacket("WS_LIST", L"", utf8, 16384);
    if (ok) MultiByteToWideChar(CP_UTF8, 0, utf8, -1, outBuf, maxChars);
    free(utf8);
    return ok;
}

AVIS_SQL_API int AVIS_SQL_CALL AvisSql_QueryJsonW(const wchar_t* wSql, wchar_t* outBuf, int maxChars) {
    if (!outBuf || maxChars <= 0) return 0;
    outBuf[0] = L'\0';
    char* utf8 = (char*)calloc(1, 131072);
    if (!utf8) return 0;
    int ok = AvisSql_SendPacket("QUERY_JSON", wSql, utf8, 131072);
    if (ok) MultiByteToWideChar(CP_UTF8, 0, utf8, -1, outBuf, maxChars);
    free(utf8);
    return ok;
}

AVIS_SQL_API int AVIS_SQL_CALL AvisSql_BeginTrans(void) {
    return AvisSql_SendPacket("TX_BEGIN", L"", NULL, 0);
}

AVIS_SQL_API int AVIS_SQL_CALL AvisSql_CommitTrans(void) {
    return AvisSql_SendPacket("TX_COMMIT", L"", NULL, 0);
}

AVIS_SQL_API int AVIS_SQL_CALL AvisSql_RollbackTrans(void) {
    return AvisSql_SendPacket("TX_ROLLBACK", L"", NULL, 0);
}

AVIS_SQL_API int AVIS_SQL_CALL AvisSql_TableExistsW(const wchar_t* wTableName) {
    if (!wTableName || !wTableName[0]) return 0;
    char resp[64] = { 0 };
    if (!AvisSql_SendPacket("TBL_EXISTS", wTableName, resp, sizeof(resp))) return 0;
    return atoi(resp);
}

AVIS_SQL_API int AVIS_SQL_CALL AvisSql_ListTablesW(wchar_t* outBuf, int maxChars) {
    if (!outBuf || maxChars <= 0) return 0;
    outBuf[0] = L'\0';
    char* utf8 = (char*)calloc(1, 16384);
    if (!utf8) return 0;
    int ok = AvisSql_SendPacket("TBL_LIST", L"", utf8, 16384);
    if (ok) MultiByteToWideChar(CP_UTF8, 0, utf8, -1, outBuf, maxChars);
    free(utf8);
    return ok;
}

AVIS_SQL_API int AVIS_SQL_CALL AvisSql_RowCountW(const wchar_t* wTableName) {
    if (!wTableName || !wTableName[0]) return -1;
    wchar_t sql[256];
    _snwprintf_s(sql, _countof(sql), _TRUNCATE, L"SELECT COUNT(*) FROM [%s]", wTableName);
    char resp[64] = { 0 };
    if (!AvisSql_SendPacket("QUERY", sql, resp, sizeof(resp))) return -1;
    return atoi(resp);
}

AVIS_SQL_API int AVIS_SQL_CALL AvisSql_CompactDbW(const wchar_t* wSrcDb, const wchar_t* wDstDb) {
    if (!wSrcDb || !wDstDb) return 0;
    wchar_t packed[MAX_PATH * 2 + 8];
    _snwprintf_s(packed, _countof(packed), _TRUNCATE, L"%s\t%s", wSrcDb, wDstDb);
    return AvisSql_SendPacket("COMPACT", packed, NULL, 0);
}
