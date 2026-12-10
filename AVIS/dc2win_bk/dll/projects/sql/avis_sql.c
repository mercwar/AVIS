#ifndef AVIS_SQL_EXPORTS
#define AVIS_SQL_EXPORTS
#endif
#include "avis_sql.h"

static HMODULE g_hSelf       = NULL;
static HANDLE  g_hChildProc  = NULL;
static HANDLE  g_hPipeInWr   = NULL;
static HANDLE  g_hPipeOutRd  = NULL;
static wchar_t g_lastErr[512] = { 0 };

void AvisSql_SetErrW(const wchar_t* msg) {
    wcsncpy_s(g_lastErr, 512, msg ? msg : L"", _TRUNCATE);
}

static int EnsureBridgeStarted(void) {
    if (g_hChildProc) {
        DWORD code = 0;
        if (GetExitCodeProcess(g_hChildProc, &code) && code == STILL_ACTIVE) return 1;
        AvisSql_Close();
    }

    wchar_t extDir[MAX_PATH] = { 0 };
    GetModuleFileNameW(g_hSelf, extDir, MAX_PATH);
    wchar_t* slash = wcsrchr(extDir, L'\\');
    if (slash) *slash = L'\0';

    wchar_t workerPath[MAX_PATH] = { 0 };
    _snwprintf_s(workerPath, MAX_PATH, _TRUNCATE, L"%s\\avis_dao32.exe", extDir);
    if (GetFileAttributesW(workerPath) == INVALID_FILE_ATTRIBUTES) {
        AvisSql_SetErrW(L"Missing ext\\avis_dao32.exe 32-bit DAO bridge.");
        return 0;
    }

    SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
    HANDLE hChildInRd = NULL, hChildInWr = NULL;
    HANDLE hChildOutRd = NULL, hChildOutWr = NULL;

    if (!CreatePipe(&hChildInRd, &hChildInWr, &sa, 0) ||
        !CreatePipe(&hChildOutRd, &hChildOutWr, &sa, 0)) {
        AvisSql_SetErrW(L"CreatePipe failed.");
        return 0;
    }

    SetHandleInformation(hChildInWr, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(hChildOutRd, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si = { 0 };
    si.cb          = sizeof(si);
    si.dwFlags     = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdInput   = hChildInRd;
    si.hStdOutput  = hChildOutWr;
    si.hStdError   = hChildOutWr;

    PROCESS_INFORMATION pi = { 0 };
    wchar_t cmdLine[MAX_PATH + 8];
    _snwprintf_s(cmdLine, MAX_PATH + 8, _TRUNCATE, L"\"%s\"", workerPath);

    BOOL ok = CreateProcessW(
        workerPath, cmdLine, NULL, NULL, TRUE,
        CREATE_NO_WINDOW, NULL, extDir, &si, &pi
    );

    CloseHandle(hChildInRd);
    CloseHandle(hChildOutWr);

    if (!ok) {
        CloseHandle(hChildInWr);
        CloseHandle(hChildOutRd);
        AvisSql_SetErrW(L"Failed launching 32-bit avis_dao32.exe.");
        return 0;
    }

    CloseHandle(pi.hThread);
    g_hChildProc = pi.hProcess;
    g_hPipeInWr  = hChildInWr;
    g_hPipeOutRd = hChildOutRd;
    return 1;
}

int AvisSql_SendPacket(const char* op, const wchar_t* wArg, char* outUtf8, int outCap) {
    if (!EnsureBridgeStarted()) return 0;

    int argBytes = 0;
    char* utf8Arg = NULL;
    if (wArg && wArg[0]) {
        argBytes = WideCharToMultiByte(CP_UTF8, 0, wArg, -1, NULL, 0, NULL, NULL);
        if (argBytes > 0) {
            utf8Arg = (char*)calloc(1, (size_t)argBytes + 1);
            WideCharToMultiByte(CP_UTF8, 0, wArg, -1, utf8Arg, argBytes, NULL, NULL);
            argBytes = (int)strlen(utf8Arg);
        }
    }

    char hdr[64];
    int hdrLen = _snprintf_s(hdr, sizeof(hdr), _TRUNCATE, "%s|%d\n", op, argBytes);
    DWORD written = 0;
    if (!WriteFile(g_hPipeInWr, hdr, (DWORD)hdrLen, &written, NULL) ||
        (argBytes > 0 && !WriteFile(g_hPipeInWr, utf8Arg, (DWORD)argBytes, &written, NULL))) {
        free(utf8Arg);
        AvisSql_SetErrW(L"Pipe write to avis_dao32.exe failed.");
        return 0;
    }
    free(utf8Arg);

    char respHdr[64] = { 0 };
    int pos = 0;
    while (pos < 63) {
        char ch = 0;
        DWORD rd = 0;
        if (!ReadFile(g_hPipeOutRd, &ch, 1, &rd, NULL) || rd == 0) {
            AvisSql_SetErrW(L"Pipe closed by avis_dao32.exe.");
            return 0;
        }
        if (ch == '\n') break;
        respHdr[pos++] = ch;
    }
    respHdr[pos] = '\0';

    int isOk = (strncmp(respHdr, "OK|", 3) == 0) ? 1 : 0;
    int payloadLen = atoi(respHdr + (isOk ? 3 : 4));

    char* payload = (char*)calloc(1, (size_t)payloadLen + 1);
    int totalRead = 0;
    while (totalRead < payloadLen) {
        DWORD rd = 0;
        if (!ReadFile(g_hPipeOutRd, payload + totalRead, (DWORD)(payloadLen - totalRead), &rd, NULL) || rd == 0) break;
        totalRead += (int)rd;
    }
    payload[totalRead] = '\0';

    if (!isOk) {
        MultiByteToWideChar(CP_UTF8, 0, payload, -1, g_lastErr, 512);
        free(payload);
        return 0;
    }

    if (outUtf8 && outCap > 0) strncpy_s(outUtf8, (size_t)outCap, payload, _TRUNCATE);
    free(payload);
    return 1;
}

AVIS_SQL_API int AVIS_SQL_CALL AvisSql_OpenW(const wchar_t* wDbPath) {
    return AvisSql_SendPacket("OPEN", wDbPath, NULL, 0);
}

AVIS_SQL_API int AVIS_SQL_CALL AvisSql_CreateDbW(const wchar_t* wDbPath) {
    return AvisSql_SendPacket("CREATE", wDbPath, NULL, 0);
}

AVIS_SQL_API int AVIS_SQL_CALL AvisSql_ExecW(const wchar_t* wSql) {
    return AvisSql_SendPacket("EXEC", wSql, NULL, 0);
}

AVIS_SQL_API int AVIS_SQL_CALL AvisSql_QueryWideW(const wchar_t* wSql, wchar_t* outBuf, int maxChars) {
    if (!outBuf || maxChars <= 0) return 0;
    outBuf[0] = L'\0';
    char* utf8 = (char*)calloc(1, 65536);
    if (!utf8) return 0;
    int ok = AvisSql_SendPacket("QUERY", wSql, utf8, 65536);
    if (ok) MultiByteToWideChar(CP_UTF8, 0, utf8, -1, outBuf, maxChars);
    free(utf8);
    return ok;
}

AVIS_SQL_API int AVIS_SQL_CALL AvisSql_LastErrorW(wchar_t* outBuf, int maxChars) {
    if (!outBuf || maxChars <= 0) return 0;
    wcsncpy_s(outBuf, (size_t)maxChars, g_lastErr, _TRUNCATE);
    return (int)wcslen(outBuf);
}

AVIS_SQL_API void AVIS_SQL_CALL AvisSql_Close(void) {
    if (g_hPipeInWr) {
        DWORD w = 0;
        WriteFile(g_hPipeInWr, "QUIT|0\n", 7, &w, NULL);
        CloseHandle(g_hPipeInWr);
        g_hPipeInWr = NULL;
    }
    if (g_hPipeOutRd) {
        CloseHandle(g_hPipeOutRd);
        g_hPipeOutRd = NULL;
    }
    if (g_hChildProc) {
        WaitForSingleObject(g_hChildProc, 1500);
        TerminateProcess(g_hChildProc, 0);
        CloseHandle(g_hChildProc);
        g_hChildProc = NULL;
    }
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)lpvReserved;
    if (fdwReason == DLL_PROCESS_ATTACH) {
        g_hSelf = hinstDLL;
        DisableThreadLibraryCalls(hinstDLL);
    } else if (fdwReason == DLL_PROCESS_DETACH) {
        AvisSql_Close();
    }
    return TRUE;
}
