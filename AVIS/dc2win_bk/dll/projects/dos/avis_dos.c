#define AVIS_DOS_EXPORTS
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "avis_dos.h"

#define MAX_DOS_SESSIONS     32
#define AVIS_DOS_TRACK_BASE  0x52000000ULL
#define DOS_MAX_OUTPUT_CHARS 262144

typedef void (AVIS_CALL *PFN_FG_SetEx)(FG_NAMESPACE ns, uint64_t id, void* src, size_t size);
typedef int  (AVIS_CALL *PFN_FG_DelEx)(FG_NAMESPACE ns, uint64_t id);

typedef int             (AVIS_CALL *PFN_AvisCon_IsReady)(void);
typedef AVIS_CON_HANDLE (AVIS_CALL *PFN_AvisCon_AllocInstanceW)(AVIS_HANDLE hTabCtrl, int tabIndex, AVIS_HANDLE hConsoleWnd, const AVIS_WCHAR* wTitle, const AVIS_WCHAR* wWorkDir);
typedef int             (AVIS_CALL *PFN_AvisCon_StartShellW)(AVIS_CON_HANDLE hCon, const AVIS_WCHAR* wShellCmd);
typedef int             (AVIS_CALL *PFN_AvisCon_SendCommandW)(AVIS_CON_HANDLE hCon, const AVIS_WCHAR* wCmdLine);
typedef int             (AVIS_CALL *PFN_AvisCon_GetInstance)(AVIS_CON_HANDLE hCon, AVIS_CONSOLE_INSTANCE* outInst);
typedef int             (AVIS_CALL *PFN_AvisCon_FreeInstance)(AVIS_CON_HANDLE hCon);

typedef struct {
    int32_t         inUse;
    int32_t         ownsConsole;
    int32_t         lastExitCode;
    uint32_t        cmdCount;
    AVIS_DOS_HANDLE handleId;
    AVIS_CON_HANDLE hCon;
    wchar_t         workDir[260];
    wchar_t*        lastOutput;
} DOS_SESSION;

static HMODULE                    g_hSelfDll   = NULL;
static PFN_FG_SetEx               pfnFgSetEx   = NULL;
static PFN_FG_DelEx               pfnFgDelEx   = NULL;

static PFN_AvisCon_IsReady        pfnConReady  = NULL;
static PFN_AvisCon_AllocInstanceW pfnConAlloc  = NULL;
static PFN_AvisCon_StartShellW    pfnConStart  = NULL;
static PFN_AvisCon_SendCommandW   pfnConSend   = NULL;
static PFN_AvisCon_GetInstance    pfnConGet    = NULL;
static PFN_AvisCon_FreeInstance   pfnConFree   = NULL;

static DOS_SESSION                g_sessions[MAX_DOS_SESSIONS];
static AVIS_DOS_HANDLE            g_nextDosHandle = 0x7000ULL;
static uint32_t                   g_markerSeq     = 1;

static HMODULE LoadSiblingDll(const wchar_t* dllName) {
    HMODULE h = GetModuleHandleW(dllName);
    if (h) return h;
    if (g_hSelfDll) {
        wchar_t path[MAX_PATH] = { 0 };
        if (GetModuleFileNameW(g_hSelfDll, path, MAX_PATH)) {
            wchar_t* slash = wcsrchr(path, L'\\');
            if (slash) {
                wcscpy_s(slash + 1, MAX_PATH - (slash + 1 - path), dllName);
                h = GetModuleHandleW(path);
                if (!h) h = LoadLibraryExW(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
                if (h) return h;
            }
        }
    }
    return LoadLibraryW(dllName);
}

static int BindDependencies(void) {
    if (!pfnFgSetEx) {
        HMODULE hTrack = LoadSiblingDll(L"avis_tracker.dll");
        if (hTrack) {
            pfnFgSetEx = (PFN_FG_SetEx)GetProcAddress(hTrack, "_FG_SetEx");
            pfnFgDelEx = (PFN_FG_DelEx)GetProcAddress(hTrack, "_FG_DelEx");
        }
    }
    if (!pfnConAlloc) {
        HMODULE hCon = LoadSiblingDll(L"avis_console.dll");
        if (!hCon) return 0;
        pfnConReady = (PFN_AvisCon_IsReady)GetProcAddress(hCon, "AvisCon_IsReady");
        pfnConAlloc = (PFN_AvisCon_AllocInstanceW)GetProcAddress(hCon, "AvisCon_AllocInstanceW");
        pfnConStart = (PFN_AvisCon_StartShellW)GetProcAddress(hCon, "AvisCon_StartShellW");
        pfnConSend  = (PFN_AvisCon_SendCommandW)GetProcAddress(hCon, "AvisCon_SendCommandW");
        pfnConGet   = (PFN_AvisCon_GetInstance)GetProcAddress(hCon, "AvisCon_GetInstance");
        pfnConFree  = (PFN_AvisCon_FreeInstance)GetProcAddress(hCon, "AvisCon_FreeInstance");
    }
    return (pfnConAlloc && pfnConStart && pfnConSend && pfnConGet && pfnConFree) ? 1 : 0;
}

static void SyncSessionToTracker(int idx) {
    if (idx < 0 || idx >= MAX_DOS_SESSIONS || !pfnFgSetEx) return;
    uint64_t key = AVIS_DOS_TRACK_BASE + (uint64_t)idx;
    if (g_sessions[idx].inUse) {
        pfnFgSetEx(FG_NS_USER, key, &g_sessions[idx], sizeof(DOS_SESSION));
    } else if (pfnFgDelEx) {
        pfnFgDelEx(FG_NS_USER, key);
    }
}

static DOS_SESSION* FindSession(AVIS_DOS_HANDLE hDos, int* outIdx) {
    if (!hDos) return NULL;
    for (int i = 0; i < MAX_DOS_SESSIONS; i++) {
        if (g_sessions[i].inUse && g_sessions[i].handleId == hDos) {
            if (outIdx) *outIdx = i;
            return &g_sessions[i];
        }
    }
    return NULL;
}

static int ReadHeadlessUntilMarker(
    HANDLE hPipe,
    const char* markerPrefix,
    wchar_t* outWideBuf,
    int maxChars,
    int* outExitCode,
    uint32_t timeoutMs)
{
    if (outWideBuf && maxChars > 0) outWideBuf[0] = 0;
    if (outExitCode) *outExitCode = 0;
    if (!hPipe || !markerPrefix) return 0;

    size_t cap = 65536;
    size_t len = 0;
    char* rawAcc = (char*)calloc(cap, 1);
    if (!rawAcc) return 0;

    DWORD startTick = GetTickCount();
    DWORD limitMs   = (timeoutMs > 0) ? timeoutMs : 15000;
    size_t markerLen = strlen(markerPrefix);
    int foundMarker  = 0;

    while ((GetTickCount() - startTick) < limitMs) {
        DWORD avail = 0;
        if (!PeekNamedPipe(hPipe, NULL, 0, NULL, &avail, NULL)) {
            break;
        }
        if (avail == 0) {
            Sleep(5);
            continue;
        }

        DWORD toRead = (avail > 4096) ? 4096 : avail;
        if (len + toRead + 16 >= cap) {
            size_t newCap = cap * 2;
            char* grown = (char*)realloc(rawAcc, newCap);
            if (!grown) break;
            rawAcc = grown;
            cap = newCap;
        }

        DWORD bytesRead = 0;
        if (!ReadFile(hPipe, rawAcc + len, toRead, &bytesRead, NULL) || bytesRead == 0) {
            break;
        }
        len += bytesRead;
        rawAcc[len] = '\0';

        char* hit = strstr(rawAcc, markerPrefix);
        if (hit) {
            char* lineEnd = strchr(hit, '\n');
            if (lineEnd) {
                if (outExitCode) {
                    *outExitCode = atoi(hit + markerLen);
                }
                while (hit > rawAcc && (hit[-1] == '\r' || hit[-1] == '\n')) {
                    hit--;
                }
                *hit = '\0';
                foundMarker = 1;
                break;
            }
        }
    }

    if (outWideBuf && maxChars > 0) {
        int wLen = MultiByteToWideChar(CP_OEMCP, 0, rawAcc, -1, outWideBuf, maxChars);
        if (wLen <= 0) {
            MultiByteToWideChar(CP_UTF8, 0, rawAcc, -1, outWideBuf, maxChars);
        }
    }

    free(rawAcc);
    return foundMarker;
}

AVIS_DOS_API int AVIS_CALL AvisDos_IsReady(void) {
    return BindDependencies();
}

AVIS_DOS_API AVIS_DOS_HANDLE AVIS_CALL AvisDos_OpenHeadlessW(const AVIS_WCHAR* wWorkDir) {
    if (!BindDependencies()) return 0;

    int slotIdx = -1;
    for (int i = 0; i < MAX_DOS_SESSIONS; i++) {
        if (!g_sessions[i].inUse) {
            slotIdx = i;
            break;
        }
    }
    if (slotIdx < 0) return 0;

    wchar_t dir[260] = { 0 };
    if (wWorkDir && *wWorkDir) {
        wcsncpy_s(dir, 260, wWorkDir, _TRUNCATE);
    } else {
        GetCurrentDirectoryW(260, dir);
    }

    AVIS_CON_HANDLE hCon = pfnConAlloc(NULL, -1, NULL, L"AVIS Headless DOS", dir);
    if (!hCon) return 0;

    if (!pfnConStart(hCon, L"cmd.exe /Q /D /K")) {
        pfnConFree(hCon);
        return 0;
    }

    DOS_SESSION* s = &g_sessions[slotIdx];
    ZeroMemory(s, sizeof(DOS_SESSION));
    s->inUse       = 1;
    s->ownsConsole = 1;
    s->handleId    = g_nextDosHandle++;
    s->hCon        = hCon;
    s->lastOutput  = (wchar_t*)calloc(DOS_MAX_OUTPUT_CHARS, sizeof(wchar_t));
    wcsncpy_s(s->workDir, 260, dir, _TRUNCATE);

    SyncSessionToTracker(slotIdx);
    return s->handleId;
}

AVIS_DOS_API AVIS_DOS_HANDLE AVIS_CALL AvisDos_AttachConsole(AVIS_CON_HANDLE hCon) {
    if (!BindDependencies() || !hCon) return 0;

    AVIS_CONSOLE_INSTANCE conInst;
    ZeroMemory(&conInst, sizeof(conInst));
    if (!pfnConGet(hCon, &conInst) || !conInst.inUse) return 0;

    int slotIdx = -1;
    for (int i = 0; i < MAX_DOS_SESSIONS; i++) {
        if (!g_sessions[i].inUse) {
            slotIdx = i;
            break;
        }
    }
    if (slotIdx < 0) return 0;

    DOS_SESSION* s = &g_sessions[slotIdx];
    ZeroMemory(s, sizeof(DOS_SESSION));
    s->inUse       = 1;
    s->ownsConsole = 0;
    s->handleId    = g_nextDosHandle++;
    s->hCon        = hCon;
    s->lastOutput  = (wchar_t*)calloc(DOS_MAX_OUTPUT_CHARS, sizeof(wchar_t));
    wcsncpy_s(s->workDir, 260, conInst.workDir, _TRUNCATE);

    SyncSessionToTracker(slotIdx);
    return s->handleId;
}

AVIS_DOS_API int AVIS_CALL AvisDos_ExecW(
    AVIS_DOS_HANDLE hDos, const AVIS_WCHAR* wCmdLine, AVIS_WCHAR* outBuf, int maxChars, uint32_t timeoutMs)
{
    if (outBuf && maxChars > 0) outBuf[0] = 0;
    int idx = -1;
    DOS_SESSION* s = FindSession(hDos, &idx);
    if (!s || !wCmdLine || !*wCmdLine) return 0;

    AVIS_CONSOLE_INSTANCE conInst;
    ZeroMemory(&conInst, sizeof(conInst));
    if (!pfnConGet(s->hCon, &conInst) || !conInst.hStdInWrite) return 0;

    uint32_t seq = InterlockedIncrement((volatile LONG*)&g_markerSeq);
    char markerPrefix[64];
    sprintf_s(markerPrefix, sizeof(markerPrefix), "__AVIS_DOS_DONE_%u__:", seq);

    /* Wrap command in parentheses so compound commands & ERRORLEVEL echo stay atomic */
    wchar_t fullCmd[4096] = { 0 };
    swprintf_s(fullCmd, 4096, L"(%ls) & call echo %hs%%ERRORLEVEL%%", wCmdLine, markerPrefix);

    if (!pfnConSend(s->hCon, fullCmd)) return 0;

    if (!conInst.hConsoleWnd && conInst.hStdOutRead) {
        int exitCode = 0;
        if (!s->lastOutput) {
            s->lastOutput = (wchar_t*)calloc(DOS_MAX_OUTPUT_CHARS, sizeof(wchar_t));
        }
        int ok = ReadHeadlessUntilMarker(
            (HANDLE)(uintptr_t)conInst.hStdOutRead,
            markerPrefix,
            s->lastOutput,
            DOS_MAX_OUTPUT_CHARS,
            &exitCode,
            timeoutMs
        );
        s->lastExitCode = exitCode;
        s->cmdCount++;
        SyncSessionToTracker(idx);

        if (outBuf && maxChars > 0 && s->lastOutput) {
            wcsncpy_s(outBuf, (size_t)maxChars, s->lastOutput, _TRUNCATE);
        }
        return ok;
    }

    s->cmdCount++;
    SyncSessionToTracker(idx);
    return 1;
}

AVIS_DOS_API int AVIS_CALL AvisDos_RunBatchW(
    AVIS_DOS_HANDLE hDos, const AVIS_WCHAR* wBatchScript, AVIS_WCHAR* outBuf, int maxChars, uint32_t timeoutMs)
{
    if (outBuf && maxChars > 0) outBuf[0] = 0;
    DOS_SESSION* s = FindSession(hDos, NULL);
    if (!s || !wBatchScript || !*wBatchScript) return 0;

    wchar_t tempDir[MAX_PATH] = { 0 };
    wchar_t batPath[MAX_PATH] = { 0 };
    GetTempPathW(MAX_PATH, tempDir);
    uint32_t seq = InterlockedIncrement((volatile LONG*)&g_markerSeq);
    swprintf_s(batPath, MAX_PATH, L"%savis_dos_%lu_%u.bat", tempDir, GetCurrentProcessId(), seq);

    FILE* fp = NULL;
    if (_wfopen_s(&fp, batPath, L"wb") != 0 || !fp) return 0;

    int oemLen = WideCharToMultiByte(CP_OEMCP, 0, wBatchScript, -1, NULL, 0, NULL, NULL);
    if (oemLen > 1) {
        char* oemText = (char*)calloc((size_t)oemLen, 1);
        if (oemText) {
            WideCharToMultiByte(CP_OEMCP, 0, wBatchScript, -1, oemText, oemLen, NULL, NULL);
            fwrite(oemText, 1, (size_t)(oemLen - 1), fp);
            fwrite("\r\n", 1, 2, fp);
            free(oemText);
        }
    }
    fclose(fp);

    wchar_t callCmd[MAX_PATH + 32] = { 0 };
    swprintf_s(callCmd, MAX_PATH + 32, L"call \"%ls\"", batPath);

    int ok = AvisDos_ExecW(hDos, callCmd, outBuf, maxChars, timeoutMs);
    DeleteFileW(batPath);
    return ok;
}

AVIS_DOS_API int AVIS_CALL AvisDos_RunFileW(
    AVIS_DOS_HANDLE hDos, const AVIS_WCHAR* wBatFilePath, const AVIS_WCHAR* wArgs, AVIS_WCHAR* outBuf, int maxChars, uint32_t timeoutMs)
{
    if (!wBatFilePath || !*wBatFilePath) return 0;
    wchar_t cmd[2048] = { 0 };
    if (wArgs && *wArgs) {
        swprintf_s(cmd, 2048, L"call \"%ls\" %ls", wBatFilePath, wArgs);
    } else {
        swprintf_s(cmd, 2048, L"call \"%ls\"", wBatFilePath);
    }
    return AvisDos_ExecW(hDos, cmd, outBuf, maxChars, timeoutMs);
}

AVIS_DOS_API int AVIS_CALL AvisDos_SetEnvW(AVIS_DOS_HANDLE hDos, const AVIS_WCHAR* wName, const AVIS_WCHAR* wValue) {
    if (!wName || !*wName) return 0;
    wchar_t cmd[2048] = { 0 };
    swprintf_s(cmd, 2048, L"set \"%ls=%ls\"", wName, wValue ? wValue : L"");
    return AvisDos_ExecW(hDos, cmd, NULL, 0, 5000);
}

AVIS_DOS_API int AVIS_CALL AvisDos_GetLastExitCode(AVIS_DOS_HANDLE hDos) {
    DOS_SESSION* s = FindSession(hDos, NULL);
    return s ? s->lastExitCode : -1;
}

AVIS_DOS_API int AVIS_CALL AvisDos_GetLastOutputW(AVIS_DOS_HANDLE hDos, AVIS_WCHAR* outBuf, int maxChars) {
    if (!outBuf || maxChars <= 0) return 0;
    outBuf[0] = 0;
    DOS_SESSION* s = FindSession(hDos, NULL);
    if (!s || !s->lastOutput) return 0;
    wcsncpy_s(outBuf, (size_t)maxChars, s->lastOutput, _TRUNCATE);
    return (int)wcslen(outBuf);
}

AVIS_DOS_API AVIS_CON_HANDLE AVIS_CALL AvisDos_GetConsoleHandle(AVIS_DOS_HANDLE hDos) {
    DOS_SESSION* s = FindSession(hDos, NULL);
    return s ? s->hCon : 0;
}

AVIS_DOS_API void AVIS_CALL AvisDos_Close(AVIS_DOS_HANDLE hDos) {
    int idx = -1;
    DOS_SESSION* s = FindSession(hDos, &idx);
    if (!s) return;

    if (s->ownsConsole && s->hCon && pfnConFree) {
        pfnConFree(s->hCon);
    }
    if (s->lastOutput) {
        free(s->lastOutput);
        s->lastOutput = NULL;
    }

    ZeroMemory(s, sizeof(DOS_SESSION));
    SyncSessionToTracker(idx);
}

AVIS_DOS_API void AVIS_CALL AvisDos_CloseAll(void) {
    for (int i = 0; i < MAX_DOS_SESSIONS; i++) {
        if (g_sessions[i].inUse) {
            AvisDos_Close(g_sessions[i].handleId);
        }
    }
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)lpvReserved;
    if (fdwReason == DLL_PROCESS_ATTACH) {
        g_hSelfDll = hinstDLL;
        DisableThreadLibraryCalls(hinstDLL);
    } else if (fdwReason == DLL_PROCESS_DETACH) {
        for (int i = 0; i < MAX_DOS_SESSIONS; i++) {
            if (g_sessions[i].lastOutput) {
                free(g_sessions[i].lastOutput);
                g_sessions[i].lastOutput = NULL;
            }
            g_sessions[i].inUse = 0;
        }
    }
    return TRUE;
}
