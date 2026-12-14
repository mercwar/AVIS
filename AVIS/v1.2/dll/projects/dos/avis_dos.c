#define AVIS_DOS_EXPORTS
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include "avis_dos.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#pragma comment(lib, "avis_sql.lib")
#pragma comment(lib, "avis_tracker.lib")
#pragma comment(lib, "avis_fio.lib")
#pragma comment(lib, "avis_root.lib")

static AVIS_HANDLE g_activeSession = NULL;

static uint64_t HashWide64(const AVIS_WCHAR* s) {
    uint64_t h = 14695981039346656037ULL;
    if (!s) return h;
    for (size_t i = 0; s[i] != 0; ++i) {
        h ^= (uint64_t)s[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static void EscapeSqlSingleQuotesW(const AVIS_WCHAR* src, AVIS_WCHAR* dst, size_t maxChars) {
    if (!dst || maxChars == 0) return;
    if (!src) { dst[0] = 0; return; }
    size_t j = 0;
    for (size_t i = 0; src[i] != 0 && j + 2 < maxChars; ++i) {
        if (src[i] == L'\'') {
            dst[j++] = L'\'';
            dst[j++] = L'\'';
        } else {
            dst[j++] = src[i];
        }
    }
    dst[j] = 0;
}

static int ExtractJsonFieldUtf8(const char* json, const char* key, char* outVal, size_t maxVal) {
    if (!json || !key || !outVal || maxVal == 0) return 0;
    outVal[0] = 0;

    char pat[160];
    snprintf(pat, sizeof(pat), "\"%s\":\"", key);
    const char* p = strstr(json, pat);
    if (!p) return 0;
    p += strlen(pat);

    size_t j = 0;
    while (*p && *p != '"' && j + 1 < maxVal) {
        if (*p == '\\' && *(p + 1)) {
            p++;
            if (*p == 'n')      outVal[j++] = '\n';
            else if (*p == 'r') outVal[j++] = '\r';
            else if (*p == 't') outVal[j++] = '\t';
            else                outVal[j++] = *p;
        } else {
            outVal[j++] = *p;
        }
        p++;
    }
    outVal[j] = 0;
    return 1;
}

AVIS_BOOL AVIS_CALL DllMain(AVIS_HANDLE hinstDLL, AVIS_DWORD fdwReason, void* lpvReserved) {
    (void)hinstDLL; (void)fdwReason; (void)lpvReserved;
    return 1;
}

AVIS_DOS_API int AVIS_CALL AvisDos_BindSession(AVIS_HANDLE hSession) {
    if (!hSession) return 0;
    g_activeSession = hSession;

    uint64_t kSess = HashWide64(L"active_session");
    _FG_SetEx(FG_NS_DOS_BATCH, kSess, &hSession, sizeof(hSession));

    return AvisDos_InitBatchTable(hSession);
}

AVIS_DOS_API int AVIS_CALL AvisDos_InitBatchTable(AVIS_HANDLE hSession) {
    AVIS_HANDLE sess = hSession ? hSession : g_activeSession;
    if (!sess) return 0;

    AVIS_WCHAR err[256] = {0};
    const AVIS_WCHAR* ddl =
        L"CREATE TABLE avis_batches ("
        L"id COUNTER PRIMARY KEY, "
        L"batch_name TEXT(128), "
        L"category TEXT(64), "
        L"script_body LONGTEXT)";

    AvisSess_ExecW(sess, ddl, err, 256);

    char probe[128] = {0};
    return (AvisSess_QueryJsonUtf8W(sess, L"SELECT TOP 1 id FROM avis_batches", probe, sizeof(probe)) >= 0) ? 1 : 0;
}

AVIS_DOS_API int AVIS_CALL AvisDos_SaveBatchW(AVIS_HANDLE hSession, const AVIS_WCHAR* wBatchName, const AVIS_WCHAR* wCategory, const AVIS_WCHAR* wScriptBody) {
    AVIS_HANDLE sess = hSession ? hSession : g_activeSession;
    if (!sess || !wBatchName || !wBatchName[0] || !wScriptBody) return 0;

    AvisDos_InitBatchTable(sess);

    AVIS_WCHAR escName[256] = {0};
    AVIS_WCHAR escCat[128]  = {0};
    AVIS_WCHAR* escBody     = (AVIS_WCHAR*)calloc(32768, sizeof(AVIS_WCHAR));
    AVIS_WCHAR* sql         = (AVIS_WCHAR*)calloc(34000, sizeof(AVIS_WCHAR));
    if (!escBody || !sql) {
        free(escBody);
        free(sql);
        return 0;
    }

    EscapeSqlSingleQuotesW(wBatchName, escName, 256);
    EscapeSqlSingleQuotesW((wCategory && wCategory[0]) ? wCategory : L"general", escCat, 128);
    EscapeSqlSingleQuotesW(wScriptBody, escBody, 32768);

    AVIS_WCHAR delSql[512] = {0};
    AVIS_WCHAR err[256]    = {0};
    _snwprintf(delSql, 511, L"DELETE FROM avis_batches WHERE batch_name = '%s'", escName);
    AvisSess_ExecW(sess, delSql, err, 256);

    _snwprintf(
        sql, 33999,
        L"INSERT INTO avis_batches (batch_name, category, script_body) VALUES ('%s', '%s', '%s')",
        escName, escCat, escBody
    );

    int ok = AvisSess_ExecW(sess, sql, err, 256);

    if (ok) {
        uint64_t hKey = HashWide64(wBatchName);
        _FG_SetEx(FG_NS_DOS_BATCH, hKey, (void*)wBatchName, (uint32_t)((wcslen(wBatchName) + 1) * sizeof(AVIS_WCHAR)));
    }

    free(escBody);
    free(sql);
    return ok;
}

AVIS_DOS_API int AVIS_CALL AvisDos_DeleteBatchW(AVIS_HANDLE hSession, const AVIS_WCHAR* wBatchName) {
    AVIS_HANDLE sess = hSession ? hSession : g_activeSession;
    if (!sess || !wBatchName || !wBatchName[0]) return 0;

    AVIS_WCHAR escName[256] = {0};
    AVIS_WCHAR sql[512]     = {0};
    AVIS_WCHAR err[256]     = {0};

    EscapeSqlSingleQuotesW(wBatchName, escName, 256);
    _snwprintf(sql, 511, L"DELETE FROM avis_batches WHERE batch_name = '%s'", escName);

    int ok = AvisSess_ExecW(sess, sql, err, 256);
    if (ok) {
        _FG_DelEx(FG_NS_DOS_BATCH, HashWide64(wBatchName));
    }
    return ok;
}

AVIS_DOS_API int AVIS_CALL AvisDos_ListBatchesJsonUtf8(AVIS_HANDLE hSession, char* outJsonBuf, int maxJsonBytes) {
    AVIS_HANDLE sess = hSession ? hSession : g_activeSession;
    if (!sess || !outJsonBuf || maxJsonBytes < 4) return -1;

    AvisDos_InitBatchTable(sess);
    return AvisSess_QueryJsonUtf8W(
        sess,
        L"SELECT id, batch_name, category FROM avis_batches ORDER BY category, batch_name",
        outJsonBuf,
        maxJsonBytes
    );
}

AVIS_DOS_API int AVIS_CALL AvisDos_GetBatchBodyUtf8W(AVIS_HANDLE hSession, const AVIS_WCHAR* wBatchName, char* outBodyBuf, int maxBodyBytes) {
    AVIS_HANDLE sess = hSession ? hSession : g_activeSession;
    if (!sess || !wBatchName || !outBodyBuf || maxBodyBytes <= 0) return 0;
    outBodyBuf[0] = 0;

    AVIS_WCHAR escName[256] = {0};
    AVIS_WCHAR sql[512]     = {0};
    EscapeSqlSingleQuotesW(wBatchName, escName, 256);
    _snwprintf(sql, 511, L"SELECT TOP 1 script_body FROM avis_batches WHERE batch_name = '%s'", escName);

    char* json = (char*)calloc(65536, 1);
    if (!json) return 0;

    int rows = AvisSess_QueryJsonUtf8W(sess, sql, json, 65536);
    int ok   = (rows > 0 && ExtractJsonFieldUtf8(json, "script_body", outBodyBuf, (size_t)maxBodyBytes)) ? 1 : 0;

    free(json);
    return ok;
}

AVIS_DOS_API int AVIS_CALL AvisDos_PipeExecUtf8(const char* scriptUtf8, const AVIS_WCHAR* wWorkDir, AVIS_WCHAR* outCaptureBuf, int maxChars) {
    if (outCaptureBuf && maxChars > 0) outCaptureBuf[0] = 0;
    if (!scriptUtf8 || !scriptUtf8[0]) return -1;

    SECURITY_ATTRIBUTES sa;
    sa.nLength = sizeof(SECURITY_ATTRIBUTES);
    sa.bInheritHandle = TRUE;
    sa.lpSecurityDescriptor = NULL;

    HANDLE hInRead = NULL, hInWrite = NULL;
    HANDLE hOutRead = NULL, hOutWrite = NULL;

    if (!CreatePipe(&hInRead, &hInWrite, &sa, 0)) return -1;
    SetHandleInformation(hInWrite, HANDLE_FLAG_INHERIT, 0);

    if (!CreatePipe(&hOutRead, &hOutWrite, &sa, 0)) {
        CloseHandle(hInRead);
        CloseHandle(hInWrite);
        return -1;
    }
    SetHandleInformation(hOutRead, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si;
    ZeroMemory(&si, sizeof(STARTUPINFOW));
    si.cb          = sizeof(STARTUPINFOW);
    si.dwFlags     = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdInput   = hInRead;
    si.hStdOutput  = hOutWrite;
    si.hStdError   = hOutWrite;

    PROCESS_INFORMATION pi;
    ZeroMemory(&pi, sizeof(PROCESS_INFORMATION));

    AVIS_WCHAR cmdLine[] = L"cmd.exe /Q /D";
    BOOL ok = CreateProcessW(
        NULL,
        cmdLine,
        NULL,
        NULL,
        TRUE,
        CREATE_NO_WINDOW,
        NULL,
        (wWorkDir && wWorkDir[0]) ? wWorkDir : NULL,
        &si,
        &pi
    );

    CloseHandle(hInRead);
    CloseHandle(hOutWrite);

    if (!ok) {
        CloseHandle(hInWrite);
        CloseHandle(hOutRead);
        return -1;
    }

    DWORD written = 0;
    const char* prefix = "@echo off\r\n";
    const char* suffix = "\r\nexit\r\n";
    WriteFile(hInWrite, prefix, (DWORD)strlen(prefix), &written, NULL);
    WriteFile(hInWrite, scriptUtf8, (DWORD)strlen(scriptUtf8), &written, NULL);
    WriteFile(hInWrite, suffix, (DWORD)strlen(suffix), &written, NULL);
    CloseHandle(hInWrite);

    size_t cap = 65536;
    size_t len = 0;
    char* rawOut = (char*)calloc(cap, 1);
    if (rawOut) {
        char chunk[4096];
        DWORD bytesRead = 0;
        while (ReadFile(hOutRead, chunk, sizeof(chunk) - 1, &bytesRead, NULL) && bytesRead > 0) {
            if (len + bytesRead + 1 >= cap) {
                cap *= 2;
                char* grown = (char*)realloc(rawOut, cap);
                if (!grown) break;
                rawOut = grown;
            }
            memcpy(rawOut + len, chunk, bytesRead);
            len += bytesRead;
            rawOut[len] = 0;
        }
    }

    CloseHandle(hOutRead);
    WaitForSingleObject(pi.hProcess, INFINITE);

    DWORD exitCode = 0;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    if (rawOut) {
        if (outCaptureBuf && maxChars > 0 && len > 0) {
            MultiByteToWideChar(CP_UTF8, 0, rawOut, -1, outCaptureBuf, maxChars);
            outCaptureBuf[maxChars - 1] = 0;
        }
        free(rawOut);
    }

    return (int)exitCode;
}
AVIS_DOS_API int AVIS_CALL AvisDos_RunDbBatchW(AVIS_HANDLE hSession, const AVIS_WCHAR* wBatchName, const AVIS_WCHAR* wArgs, AVIS_WCHAR* outCaptureBuf, int maxChars) {
    if (outCaptureBuf && maxChars > 0) outCaptureBuf[0] = 0;
    AVIS_HANDLE sess = hSession ? hSession : g_activeSession;
    if (!sess || !wBatchName || !wBatchName[0]) return -1;

    char* bodyUtf8 = (char*)calloc(32768, 1);
    if (!bodyUtf8) return -1;

    if (!AvisDos_GetBatchBodyUtf8W(sess, wBatchName, bodyUtf8, 32768)) {
        free(bodyUtf8);
        if (outCaptureBuf && maxChars > 0) {
            _snwprintf(outCaptureBuf, (size_t)(maxChars - 1), L"[ERR] Batch '%s' not found in workspace DB.\r\n", wBatchName);
        }
        return -1;
    }

    _FG_SetEx(FG_NS_DOS_BATCH, HashWide64(L"last_batch"), (void*)wBatchName, (uint32_t)((wcslen(wBatchName) + 1) * sizeof(AVIS_WCHAR)));

    char argsUtf8[4096] = {0};
    if (wArgs && wArgs[0]) {
        WideCharToMultiByte(CP_UTF8, 0, wArgs, -1, argsUtf8, sizeof(argsUtf8), NULL, NULL);
    }

    char* pipedScript = (char*)calloc(65536, 1);
    if (!pipedScript) {
        free(bodyUtf8);
        return -1;
    }

    const char* src = bodyUtf8;
    size_t dstPos = 0;
    size_t argLen = strlen(argsUtf8);

    while (*src && dstPos + 2 < 65536) {
        if (src[0] == '%' && src[1] == '*') {
            if (dstPos + argLen + 2 < 65536) {
                memcpy(pipedScript + dstPos, argsUtf8, argLen);
                dstPos += argLen;
            }
            src += 2;
        } else {
            pipedScript[dstPos++] = *src++;
        }
    }
    pipedScript[dstPos] = 0;

    int rc = AvisDos_PipeExecUtf8(pipedScript, NULL, outCaptureBuf, maxChars);

    free(pipedScript);
    free(bodyUtf8);
    return rc;
}

AVIS_DOS_API int AVIS_CALL AvisDos_ExecCmdW(const AVIS_WCHAR* wDosCmd, AVIS_WCHAR* outCaptureBuf, int maxChars) {
    if (!wDosCmd || !wDosCmd[0]) return -1;
    char cmdUtf8[8192] = {0};
    WideCharToMultiByte(CP_UTF8, 0, wDosCmd, -1, cmdUtf8, sizeof(cmdUtf8), NULL, NULL);
    return AvisDos_PipeExecUtf8(cmdUtf8, NULL, outCaptureBuf, maxChars);
}
