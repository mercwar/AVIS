#ifndef AVIS_MSVCEX_EXPORTS
#define AVIS_MSVCEX_EXPORTS
#endif

#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <wchar.h>
#include <stdio.h>
#include "avis_msvcex.h"

#define DBG_LOG_CAP 65536

static CRITICAL_SECTION g_dbgLock;
static int              g_lockInit      = 0;
static HANDLE           g_hTargetProc   = NULL;
static HANDLE           g_hDbgThread    = NULL;
static DWORD            g_targetPid     = 0;
static DWORD            g_lastExitCode  = 0;
static volatile LONG    g_isRunning     = 0;
static wchar_t          g_dbgLog[DBG_LOG_CAP] = { 0 };

typedef struct _DBG_LAUNCH_CTX {
    wchar_t cmdLine[4096];
    wchar_t workDir[MAX_PATH];
    int     debugMode;
    DWORD   attachPid;
    HANDLE  hReadyEvent;
} DBG_LAUNCH_CTX;

static void EnsureLock(void) {
    if (!g_lockInit) {
        InitializeCriticalSection(&g_dbgLock);
        g_lockInit = 1;
    }
}

static void AppendLogW(const wchar_t* line) {
    if (!line || !*line) return;
    EnsureLock();
    EnterCriticalSection(&g_dbgLock);
    size_t cur = wcslen(g_dbgLog);
    size_t add = wcslen(line);
    if (cur + add + 4 >= DBG_LOG_CAP) {
        /* Keep recent half of log buffer when full */
        size_t half = DBG_LOG_CAP / 2;
        wmemmove(g_dbgLog, g_dbgLog + half, cur - half + 1);
        cur = wcslen(g_dbgLog);
    }
    wcsncat_s(g_dbgLog, DBG_LOG_CAP, line, _TRUNCATE);
    LeaveCriticalSection(&g_dbgLock);
}

static DWORD WINAPI DebugWorkerThread(LPVOID lpParam) {
    DBG_LAUNCH_CTX* ctx = (DBG_LAUNCH_CTX*)lpParam;
    if (!ctx) return 0;

    PROCESS_INFORMATION pi;
    SecureZeroMemory(&pi, sizeof(pi));

    if (ctx->attachPid != 0) {
        g_targetPid = ctx->attachPid;
        g_hTargetProc = OpenProcess(PROCESS_ALL_ACCESS, FALSE, g_targetPid);
        if (!g_hTargetProc || !DebugActiveProcess(g_targetPid)) {
            AppendLogW(L"[DBG] Failed to attach to target PID.\r\n");
            if (g_hTargetProc) { CloseHandle(g_hTargetProc); g_hTargetProc = NULL; }
            g_targetPid = 0;
            SetEvent(ctx->hReadyEvent);
            HeapFree(GetProcessHeap(), 0, ctx);
            return 0;
        }
        DebugSetProcessKillOnExit(FALSE);
        InterlockedExchange(&g_isRunning, 1);
        SetEvent(ctx->hReadyEvent);

        wchar_t msg[256];
        _snwprintf_s(msg, 256, _TRUNCATE, L"[DBG] Attached to PID %lu.\r\n", g_targetPid);
        AppendLogW(msg);
    } else {
        STARTUPINFOW si;
        SecureZeroMemory(&si, sizeof(si));
        si.cb = sizeof(si);

        DWORD flags = ctx->debugMode ? (DEBUG_ONLY_THIS_PROCESS | CREATE_NEW_CONSOLE) : CREATE_NEW_CONSOLE;
        const wchar_t* cwd = (ctx->workDir[0]) ? ctx->workDir : NULL;

        if (!CreateProcessW(NULL, ctx->cmdLine, NULL, NULL, FALSE, flags, NULL, cwd, &si, &pi)) {
            AppendLogW(L"[DBG] CreateProcessW failed for target.\r\n");
            SetEvent(ctx->hReadyEvent);
            HeapFree(GetProcessHeap(), 0, ctx);
            return 0;
        }

        g_hTargetProc = pi.hProcess;
        g_targetPid   = pi.dwProcessId;
        CloseHandle(pi.hThread);
        InterlockedExchange(&g_isRunning, 1);
        SetEvent(ctx->hReadyEvent);

        wchar_t msg[256];
        _snwprintf_s(msg, 256, _TRUNCATE, L"[DBG] Started PID %lu (DebugMode=%d).\r\n", g_targetPid, ctx->debugMode);
        AppendLogW(msg);
    }

    int debugMode = ctx->debugMode || (ctx->attachPid != 0);
    HeapFree(GetProcessHeap(), 0, ctx);

    if (debugMode) {
        DEBUG_EVENT ev;
        int done = 0;
        while (!done && WaitForDebugEvent(&ev, 250)) {
            DWORD contStatus = DBG_CONTINUE;
            switch (ev.dwDebugEventCode) {
                case OUTPUT_DEBUG_STRING_EVENT: {
                    OUTPUT_DEBUG_STRING_INFO* info = &ev.u.DebugString;
                    if (info->lpDebugStringData && info->nDebugStringLength > 0 && g_hTargetProc) {
                        SIZE_T nBytes = info->nDebugStringLength;
                        if (nBytes > 4096) nBytes = 4096;
                        BYTE buf[4100] = { 0 };
                        SIZE_T readBytes = 0;
                        if (ReadProcessMemory(g_hTargetProc, info->lpDebugStringData, buf, nBytes, &readBytes) && readBytes > 0) {
                            wchar_t wLine[2060] = { 0 };
                            if (info->fUnicode) {
                                wcsncpy_s(wLine, 2060, (const wchar_t*)buf, _TRUNCATE);
                            } else {
                                MultiByteToWideChar(CP_ACP, 0, (const char*)buf, -1, wLine, 2050);
                            }
                            AppendLogW(L"[ODS] ");
                            AppendLogW(wLine);
                            AppendLogW(L"\r\n");
                        }
                    }
                    break;
                }
                case EXCEPTION_DEBUG_EVENT: {
                    DWORD code = ev.u.Exception.ExceptionRecord.ExceptionCode;
                    if (code != EXCEPTION_BREAKPOINT && code != EXCEPTION_SINGLE_STEP) {
                        wchar_t exMsg[256];
                        _snwprintf_s(exMsg, 256, _TRUNCATE, L"[DBG] Exception 0x%08lX (FirstChance=%lu)\r\n",
                            code, ev.u.Exception.dwFirstChance);
                        AppendLogW(exMsg);
                        contStatus = DBG_EXCEPTION_NOT_HANDLED;
                    }
                    break;
                }
                case EXIT_PROCESS_DEBUG_EVENT: {
                    g_lastExitCode = ev.u.ExitProcess.dwExitCode;
                    wchar_t exitMsg[128];
                    _snwprintf_s(exitMsg, 128, _TRUNCATE, L"[DBG] Target exited with code %lu (0x%08lX).\r\n",
                        g_lastExitCode, g_lastExitCode);
                    AppendLogW(exitMsg);
                    done = 1;
                    break;
                }
                default:
                    break;
            }
            ContinueDebugEvent(ev.dwProcessId, ev.dwThreadId, contStatus);
        }
    } else if (g_hTargetProc) {
        WaitForSingleObject(g_hTargetProc, INFINITE);
        GetExitCodeProcess(g_hTargetProc, &g_lastExitCode);
        wchar_t exitMsg[128];
        _snwprintf_s(exitMsg, 128, _TRUNCATE, L"[RUN] Target exited with code %lu.\r\n", g_lastExitCode);
        AppendLogW(exitMsg);
    }

    if (g_hTargetProc) {
        CloseHandle(g_hTargetProc);
        g_hTargetProc = NULL;
    }
    g_targetPid = 0;
    InterlockedExchange(&g_isRunning, 0);
    return 0;
}

AVIS_MSVCEX_API int AVIS_CALL AvisMsvcEx_IsReady(void) {
    return 1;
}

AVIS_MSVCEX_API uint32_t AVIS_CALL AvisMsvcEx_LaunchTargetW(const AVIS_WCHAR* wExePath, const AVIS_WCHAR* wArgs, const AVIS_WCHAR* wWorkDir, int debugMode) {
    if (!wExePath || !*wExePath) return 0;
    if (InterlockedCompareExchange(&g_isRunning, 0, 0) != 0) {
        AvisMsvcEx_StopTarget();
    }

    DBG_LAUNCH_CTX* ctx = (DBG_LAUNCH_CTX*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(DBG_LAUNCH_CTX));
    if (!ctx) return 0;

    if (wArgs && *wArgs) {
        _snwprintf_s(ctx->cmdLine, 4096, _TRUNCATE, L"\"%s\" %s", wExePath, wArgs);
    } else {
        _snwprintf_s(ctx->cmdLine, 4096, _TRUNCATE, L"\"%s\"", wExePath);
    }
    if (wWorkDir && *wWorkDir) {
        wcsncpy_s(ctx->workDir, MAX_PATH, wWorkDir, _TRUNCATE);
    }
    ctx->debugMode = debugMode ? 1 : 0;
    ctx->hReadyEvent = CreateEventW(NULL, TRUE, FALSE, NULL);

    if (g_hDbgThread) {
        CloseHandle(g_hDbgThread);
        g_hDbgThread = NULL;
    }

    g_hDbgThread = CreateThread(NULL, 0, DebugWorkerThread, ctx, 0, NULL);
    if (!g_hDbgThread) {
        if (ctx->hReadyEvent) CloseHandle(ctx->hReadyEvent);
        HeapFree(GetProcessHeap(), 0, ctx);
        return 0;
    }

    if (ctx->hReadyEvent) {
        WaitForSingleObject(ctx->hReadyEvent, 5000);
        CloseHandle(ctx->hReadyEvent);
    }
    return (uint32_t)g_targetPid;
}

AVIS_MSVCEX_API int AVIS_CALL AvisMsvcEx_AttachPid(uint32_t pid) {
    if (pid == 0) return 0;
    if (InterlockedCompareExchange(&g_isRunning, 0, 0) != 0) {
        AvisMsvcEx_StopTarget();
    }

    DBG_LAUNCH_CTX* ctx = (DBG_LAUNCH_CTX*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(DBG_LAUNCH_CTX));
    if (!ctx) return 0;

    ctx->attachPid = pid;
    ctx->debugMode = 1;
    ctx->hReadyEvent = CreateEventW(NULL, TRUE, FALSE, NULL);

    if (g_hDbgThread) {
        CloseHandle(g_hDbgThread);
        g_hDbgThread = NULL;
    }

    g_hDbgThread = CreateThread(NULL, 0, DebugWorkerThread, ctx, 0, NULL);
    if (!g_hDbgThread) {
        if (ctx->hReadyEvent) CloseHandle(ctx->hReadyEvent);
        HeapFree(GetProcessHeap(), 0, ctx);
        return 0;
    }

    if (ctx->hReadyEvent) {
        WaitForSingleObject(ctx->hReadyEvent, 5000);
        CloseHandle(ctx->hReadyEvent);
    }
    return (g_targetPid == pid) ? 1 : 0;
}

AVIS_MSVCEX_API int AVIS_CALL AvisMsvcEx_StopTarget(void) {
    if (g_hTargetProc) {
        TerminateProcess(g_hTargetProc, 1);
    }
    if (g_hDbgThread) {
        WaitForSingleObject(g_hDbgThread, 3000);
        CloseHandle(g_hDbgThread);
        g_hDbgThread = NULL;
    }
    InterlockedExchange(&g_isRunning, 0);
    return 1;
}

AVIS_MSVCEX_API int AVIS_CALL AvisMsvcEx_IsRunning(void) {
    return (int)InterlockedCompareExchange(&g_isRunning, 0, 0);
}

AVIS_MSVCEX_API uint32_t AVIS_CALL AvisMsvcEx_GetLastExitCode(void) {
    return (uint32_t)g_lastExitCode;
}

AVIS_MSVCEX_API int AVIS_CALL AvisMsvcEx_ReadDebugLogW(AVIS_WCHAR* outLogBuf, int maxChars) {
    if (!outLogBuf || maxChars <= 0) return 0;
    EnsureLock();
    EnterCriticalSection(&g_dbgLock);
    wcsncpy_s(outLogBuf, (size_t)maxChars, g_dbgLog, _TRUNCATE);
    int len = (int)wcslen(outLogBuf);
    LeaveCriticalSection(&g_dbgLock);
    return len;
}

AVIS_MSVCEX_API void AVIS_CALL AvisMsvcEx_ClearDebugLog(void) {
    EnsureLock();
    EnterCriticalSection(&g_dbgLock);
    g_dbgLog[0] = 0;
    LeaveCriticalSection(&g_dbgLock);
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)lpvReserved;
    if (fdwReason == DLL_PROCESS_ATTACH) {
        EnsureLock();
        DisableThreadLibraryCalls(hinstDLL);
    } else if (fdwReason == DLL_PROCESS_DETACH) {
        AvisMsvcEx_StopTarget();
    }
    return TRUE;
}
