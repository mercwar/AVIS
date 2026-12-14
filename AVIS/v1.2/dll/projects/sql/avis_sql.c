#define AVIS_SQL_EXPORTS
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include "avis_sql.h"
#include <sql.h>
#include <sqlext.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


#pragma comment(lib, "odbc32.lib")

static SQLHENV g_hEnv = SQL_NULL_HENV;

AVIS_SQL_API int AVIS_CALL AvisSql_Init(void) {
    if (g_hEnv != SQL_NULL_HENV) return 1;
    if (!SQL_SUCCEEDED(SQLAllocHandle(SQL_HANDLE_ENV, SQL_NULL_HANDLE, &g_hEnv))) {
        return 0;
    }
    SQLSetEnvAttr(g_hEnv, SQL_ATTR_ODBC_VERSION, (SQLPOINTER)SQL_OV_ODBC3, 0);
    return 1;
}

AVIS_SQL_API void AVIS_CALL AvisSql_Shutdown(void) {
    if (g_hEnv != SQL_NULL_HENV) {
        SQLFreeHandle(SQL_HANDLE_ENV, g_hEnv);
        g_hEnv = SQL_NULL_HENV;
    }
}

AVIS_SQL_API AVIS_HANDLE AVIS_CALL AvisSql_ConnectW(const AVIS_WCHAR* wConnStr) {
    if (!AvisSql_Init() || !wConnStr) return NULL;

    SQLHDBC hDbc = SQL_NULL_HDBC;
    if (!SQL_SUCCEEDED(SQLAllocHandle(SQL_HANDLE_DBC, g_hEnv, &hDbc))) {
        return NULL;
    }

    SQLRETURN rc = SQLDriverConnectW(
        hDbc, NULL, (SQLWCHAR*)wConnStr, SQL_NTS,
        NULL, 0, NULL, SQL_DRIVER_NOPROMPT
    );

    if (!SQL_SUCCEEDED(rc)) {
        SQLFreeHandle(SQL_HANDLE_DBC, hDbc);
        return NULL;
    }
    return (AVIS_HANDLE)hDbc;
}

AVIS_SQL_API void AVIS_CALL AvisSql_Disconnect(AVIS_HANDLE hDbc) {
    if (hDbc) {
        SQLDisconnect((SQLHDBC)hDbc);
        SQLFreeHandle(SQL_HANDLE_DBC, (SQLHDBC)hDbc);
    }
}

static void GetStmtErrorW(SQLHSTMT hStmt, AVIS_WCHAR* outErr, int maxErrChars) {
    if (!outErr || maxErrChars <= 0) return;
    SQLWCHAR state[6] = {0};
    SQLINTEGER native = 0;
    SQLSMALLINT len = 0;
    SQLGetDiagRecW(SQL_HANDLE_STMT, hStmt, 1, state, &native, (SQLWCHAR*)outErr, (SQLSMALLINT)maxErrChars, &len);
}

AVIS_SQL_API int AVIS_CALL AvisSql_ExecW(AVIS_HANDLE hDbc, const AVIS_WCHAR* wSql, AVIS_WCHAR* outErr, int maxErrChars) {
    if (!hDbc || !wSql) return 0;

    SQLHSTMT hStmt = SQL_NULL_HSTMT;
    if (!SQL_SUCCEEDED(SQLAllocHandle(SQL_HANDLE_STMT, (SQLHDBC)hDbc, &hStmt))) {
        return 0;
    }

    SQLRETURN rc = SQLExecDirectW(hStmt, (SQLWCHAR*)wSql, SQL_NTS);
    int ok = SQL_SUCCEEDED(rc) ? 1 : 0;
    if (!ok) {
        GetStmtErrorW(hStmt, outErr, maxErrChars);
    }

    SQLFreeHandle(SQL_HANDLE_STMT, hStmt);
    return ok;
}

static void AppendJsonEscaped(char* dst, size_t cap, size_t* pos, const char* src) {
    if (!src) return;
    for (const char* p = src; *p && (*pos + 8 < cap); ++p) {
        unsigned char c = (unsigned char)*p;
        if (c == '"' || c == '\\') {
            dst[(*pos)++] = '\\'; dst[(*pos)++] = (char)c;
        } else if (c == '\r') {
            dst[(*pos)++] = '\\'; dst[(*pos)++] = 'r';
        } else if (c == '\n') {
            dst[(*pos)++] = '\\'; dst[(*pos)++] = 'n';
        } else if (c == '\t') {
            dst[(*pos)++] = '\\'; dst[(*pos)++] = 't';
        } else {
            dst[(*pos)++] = (char)c;
        }
    }
    dst[*pos] = 0;
}

AVIS_SQL_API int AVIS_CALL AvisSql_QueryJsonUtf8W(AVIS_HANDLE hDbc, const AVIS_WCHAR* wSql, char* outJsonBuf, int maxJsonBytes) {
    if (!hDbc || !wSql || !outJsonBuf || maxJsonBytes < 4) return -1;

    SQLHSTMT hStmt = SQL_NULL_HSTMT;
    if (!SQL_SUCCEEDED(SQLAllocHandle(SQL_HANDLE_STMT, (SQLHDBC)hDbc, &hStmt))) {
        return -1;
    }

    if (!SQL_SUCCEEDED(SQLExecDirectW(hStmt, (SQLWCHAR*)wSql, SQL_NTS))) {
        SQLFreeHandle(SQL_HANDLE_STMT, hStmt);
        return -1;
    }

    SQLSMALLINT colCount = 0;
    SQLNumResultCols(hStmt, &colCount);

    size_t pos = 0;
    size_t cap = (size_t)maxJsonBytes;
    outJsonBuf[pos++] = '[';
    outJsonBuf[pos] = 0;

    int rowCount = 0;
    while (SQL_SUCCEEDED(SQLFetch(hStmt))) {
        if (rowCount > 0 && pos + 2 < cap) outJsonBuf[pos++] = ',';
        if (pos + 2 < cap) outJsonBuf[pos++] = '{';

        for (SQLSMALLINT c = 1; c <= colCount; ++c) {
            if (c > 1 && pos + 2 < cap) outJsonBuf[pos++] = ',';

            SQLWCHAR wColName[128] = {0};
            SQLSMALLINT nameLen = 0;
            SQLDescribeColW(hStmt, c, wColName, 128, &nameLen, NULL, NULL, NULL, NULL);

            char colName[256] = {0};
            WideCharToMultiByte(CP_UTF8, 0, wColName, -1, colName, sizeof(colName), NULL, NULL);

            if (pos + 2 < cap) outJsonBuf[pos++] = '"';
            AppendJsonEscaped(outJsonBuf, cap, &pos, colName);
            if (pos + 3 < cap) { outJsonBuf[pos++] = '"'; outJsonBuf[pos++] = ':'; }

            SQLWCHAR wVal[4096] = {0};
            SQLLEN ind = 0;
            SQLRETURN gRc = SQLGetData(hStmt, c, SQL_C_WCHAR, wVal, sizeof(wVal), &ind);

            if (!SQL_SUCCEEDED(gRc) || ind == SQL_NULL_DATA) {
                if (pos + 5 < cap) { memcpy(outJsonBuf + pos, "null", 4); pos += 4; }
            } else {
                char u8Val[8192] = {0};
                WideCharToMultiByte(CP_UTF8, 0, wVal, -1, u8Val, sizeof(u8Val), NULL, NULL);
                if (pos + 2 < cap) outJsonBuf[pos++] = '"';
                AppendJsonEscaped(outJsonBuf, cap, &pos, u8Val);
                if (pos + 2 < cap) outJsonBuf[pos++] = '"';
            }
        }
        if (pos + 2 < cap) outJsonBuf[pos++] = '}';
        rowCount++;
    }

    if (pos + 2 < cap) outJsonBuf[pos++] = ']';
    outJsonBuf[pos] = 0;
    SQLFreeHandle(SQL_HANDLE_STMT, hStmt);
    return rowCount;
}

AVIS_SQL_API int AVIS_CALL AvisSql_ExportTemplateW(AVIS_HANDLE hDbc, const AVIS_WCHAR* wSql, const AVIS_WCHAR* wOutFilePath, const char* rowTemplateUtf8) {
    if (!hDbc || !wSql || !wOutFilePath) return 0;

    SQLHSTMT hStmt = SQL_NULL_HSTMT;
    if (!SQL_SUCCEEDED(SQLAllocHandle(SQL_HANDLE_STMT, (SQLHDBC)hDbc, &hStmt))) {
        return 0;
    }
    if (!SQL_SUCCEEDED(SQLExecDirectW(hStmt, (SQLWCHAR*)wSql, SQL_NTS))) {
        SQLFreeHandle(SQL_HANDLE_STMT, hStmt);
        return 0;
    }

    SQLSMALLINT colCount = 0;
    SQLNumResultCols(hStmt, &colCount);

    size_t cap = 65536;
    size_t len = 0;
    char* outBuf = (char*)calloc(cap, 1);
    if (!outBuf) {
        SQLFreeHandle(SQL_HANDLE_STMT, hStmt);
        return 0;
    }

    while (SQL_SUCCEEDED(SQLFetch(hStmt))) {
        char line[8192] = {0};
        if (rowTemplateUtf8 && *rowTemplateUtf8) {
            strncpy(line, rowTemplateUtf8, sizeof(line) - 1);
            for (SQLSMALLINT c = 1; c <= colCount; ++c) {
                SQLWCHAR wColName[128] = {0};
                SQLDescribeColW(hStmt, c, wColName, 128, NULL, NULL, NULL, NULL, NULL);
                char colName[256] = {0};
                WideCharToMultiByte(CP_UTF8, 0, wColName, -1, colName, sizeof(colName), NULL, NULL);

                SQLWCHAR wVal[4096] = {0};
                SQLLEN ind = 0;
                char u8Val[8192] = {0};
                if (SQL_SUCCEEDED(SQLGetData(hStmt, c, SQL_C_WCHAR, wVal, sizeof(wVal), &ind)) && ind != SQL_NULL_DATA) {
                    WideCharToMultiByte(CP_UTF8, 0, wVal, -1, u8Val, sizeof(u8Val), NULL, NULL);
                }

                char token[300];
                snprintf(token, sizeof(token), "{%s}", colName);
                size_t tokLen = strlen(token);
                size_t valLen = strlen(u8Val);

                char* hit = NULL;
                while ((hit = strstr(line, token)) != NULL) {
                    size_t tailLen = strlen(hit + tokLen);
                    if ((hit - line) + valLen + tailLen + 1 >= sizeof(line)) break;
                    memmove(hit + valLen, hit + tokLen, tailLen + 1);
                    memcpy(hit, u8Val, valLen);
                }
            }
        } else {
            for (SQLSMALLINT c = 1; c <= colCount; ++c) {
                SQLWCHAR wVal[4096] = {0};
                SQLLEN ind = 0;
                char u8Val[8192] = {0};
                if (SQL_SUCCEEDED(SQLGetData(hStmt, c, SQL_C_WCHAR, wVal, sizeof(wVal), &ind)) && ind != SQL_NULL_DATA) {
                    WideCharToMultiByte(CP_UTF8, 0, wVal, -1, u8Val, sizeof(u8Val), NULL, NULL);
                }
                if (c > 1) strncat(line, " ", sizeof(line) - strlen(line) - 1);
                strncat(line, u8Val, sizeof(line) - strlen(line) - 1);
            }
        }

        size_t lineLen = strlen(line);
        if (len + lineLen + 4 >= cap) {
            cap *= 2;
            char* grown = (char*)realloc(outBuf, cap);
            if (!grown) break;
            outBuf = grown;
        }
        memcpy(outBuf + len, line, lineLen);
        len += lineLen;
        outBuf[len++] = '\r';
        outBuf[len++] = '\n';
        outBuf[len] = 0;
    }

    SQLFreeHandle(SQL_HANDLE_STMT, hStmt);
    int ok = AvisFio_WriteAllUtf8W(wOutFilePath, outBuf, (uint32_t)len);
    free(outBuf);
    return ok;
}
