#ifndef AVIS_CONSOLE_EXPORTS
#define AVIS_CONSOLE_EXPORTS
#endif

#include <stddef.h>
#include <stdint.h>

#define AVIS_CALL    __stdcall
#define AVIS_CON_API __declspec(dllexport)
#define MAX_CONSOLE_INSTANCES 32

typedef intptr_t  AVIS_INT_PTR;
typedef uintptr_t AVIS_UINT_PTR;
typedef uint32_t  AVIS_DWORD;
typedef int32_t   AVIS_BOOL;
typedef void*     AVIS_HANDLE;
typedef wchar_t   AVIS_WCHAR;
typedef uint64_t  AVIS_CON_HANDLE;

typedef enum {
    FG_NS_USER = 0,
    FG_NS_KERNEL,
    FG_NS_GDI,
    FG_NS_REG,
    FG_NS_MODULE,
    FG_NS_ID64,
    FG_NS_COUNT
} FG_NAMESPACE;

typedef struct _AVIS_CONSOLE_INSTANCE {
    int32_t     inUse;
    int32_t     tabIndex;
    uint32_t    processId;
    uint64_t    handleId;
    uint64_t    hTabCtrl;
    uint64_t    hConsoleWnd;
    uint64_t    hProcess;
    uint64_t    hStdInWrite;
    uint64_t    hStdOutRead;
    uint64_t    hReaderThread;
    AVIS_WCHAR  title[128];
    AVIS_WCHAR  workDir[260];
} AVIS_CONSOLE_INSTANCE;

typedef struct {
    uint32_t cb;
    void*    lpReserved;
    void*    lpDesktop;
    void*    lpTitle;
    uint32_t dwX, dwY, dwXSize, dwYSize;
    uint32_t dwXCountChars, dwYCountChars, dwFillAttribute, dwFlags;
    uint16_t wShowWindow, cbReserved2;
    uint8_t* lpReserved2;
    AVIS_HANDLE hStdInput, hStdOutput, hStdError;
} AVIS_STARTUPINFOW;

typedef struct {
    AVIS_HANDLE hProcess, hThread;
    uint32_t    dwProcessId, dwThreadId;
} AVIS_PROCESS_INFORMATION;

typedef struct {
    uint32_t nLength;
    void*    lpSecurityDescriptor;
    AVIS_BOOL bInheritHandle;
} AVIS_SECURITY_ATTRIBUTES;

__declspec(dllimport) AVIS_HANDLE AVIS_CALL GetModuleHandleW(const AVIS_WCHAR* lpModuleName);
__declspec(dllimport) AVIS_HANDLE AVIS_CALL LoadLibraryW(const AVIS_WCHAR* lpLibFileName);
__declspec(dllimport) void*       AVIS_CALL GetProcAddress(AVIS_HANDLE hModule, const char* lpProcName);
__declspec(dllimport) int         AVIS_CALL MultiByteToWideChar(uint32_t CodePage, uint32_t dwFlags, const char* lpMultiByteStr, int cbMultiByte, AVIS_WCHAR* lpWideCharStr, int cchWideChar);
__declspec(dllimport) int         AVIS_CALL WideCharToMultiByte(uint32_t CodePage, uint32_t dwFlags, const AVIS_WCHAR* lpWideCharStr, int cchWideChar, char* lpMultiByteStr, int cbMultiByte, const char* lpDefaultChar, AVIS_BOOL* lpUsedDefaultChar);
__declspec(dllimport) AVIS_BOOL   AVIS_CALL CreatePipe(AVIS_HANDLE* hReadPipe, AVIS_HANDLE* hWritePipe, AVIS_SECURITY_ATTRIBUTES* lpPipeAttributes, uint32_t nSize);
__declspec(dllimport) AVIS_BOOL   AVIS_CALL SetHandleInformation(AVIS_HANDLE hObject, uint32_t dwMask, uint32_t dwFlags);
__declspec(dllimport) AVIS_BOOL   AVIS_CALL CreateProcessW(const AVIS_WCHAR* lpApplicationName, AVIS_WCHAR* lpCommandLine, void* lpProcessAttributes, void* lpThreadAttributes, AVIS_BOOL bInheritHandles, uint32_t dwCreationFlags, void* lpEnvironment, const AVIS_WCHAR* lpCurrentDirectory, AVIS_STARTUPINFOW* lpStartupInfo, AVIS_PROCESS_INFORMATION* lpProcessInformation);
__declspec(dllimport) AVIS_HANDLE AVIS_CALL CreateThread(void* lpThreadAttributes, size_t dwStackSize, uint32_t (AVIS_CALL *lpStartAddress)(void*), void* lpParameter, uint32_t dwCreationFlags, uint32_t* lpThreadId);
__declspec(dllimport) AVIS_BOOL   AVIS_CALL ReadFile(AVIS_HANDLE hFile, void* lpBuffer, uint32_t nNumberOfBytesToRead, uint32_t* lpNumberOfBytesRead, void* lpOverlapped);
__declspec(dllimport) AVIS_BOOL   AVIS_CALL WriteFile(AVIS_HANDLE hFile, const void* lpBuffer, uint32_t nNumberOfBytesToWrite, uint32_t* lpNumberOfBytesWritten, void* lpOverlapped);
__declspec(dllimport) AVIS_BOOL   AVIS_CALL TerminateProcess(AVIS_HANDLE hProcess, uint32_t uExitCode);
__declspec(dllimport) uint32_t    AVIS_CALL WaitForSingleObject(AVIS_HANDLE hHandle, uint32_t dwMilliseconds);
__declspec(dllimport) AVIS_BOOL   AVIS_CALL CloseHandle(AVIS_HANDLE hObject);
__declspec(dllimport) intptr_t    AVIS_CALL SendMessageW(AVIS_HANDLE hWnd, uint32_t Msg, uintptr_t wParam, intptr_t lParam);
__declspec(dllimport) int         AVIS_CALL GetWindowTextLengthW(AVIS_HANDLE hWnd);
__declspec(dllimport) AVIS_BOOL   AVIS_CALL IsWindow(AVIS_HANDLE hWnd);

typedef void (AVIS_CALL *PFN_FG_SetEx)(FG_NAMESPACE ns, uint64_t id, void* src, size_t size);
typedef int  (AVIS_CALL *PFN_FG_DelEx)(FG_NAMESPACE ns, uint64_t id);

AVIS_CON_API void AVIS_CALL AvisCon_FreeAll(void);

static AVIS_CONSOLE_INSTANCE g_consoles[MAX_CONSOLE_INSTANCES];
static uint64_t              g_nextConId = 0x1000ULL;

static void CopyWideSafe(AVIS_WCHAR* dst, const AVIS_WCHAR* src, size_t maxChars) {
    if (!dst || maxChars == 0) return;
    if (!src) { dst[0] = 0; return; }
    size_t i = 0;
    while (i < maxChars - 1 && src[i]) { dst[i] = src[i]; i++; }
    dst[i] = 0;
}

static void Dynamic_FG_SetEx(FG_NAMESPACE ns, uint64_t id, void* src, size_t size) {
    AVIS_HANDLE hTrk = GetModuleHandleW(L"avis_tracker.dll");
    if (!hTrk) hTrk = LoadLibraryW(L"avis_tracker.dll");
    if (hTrk) {
        PFN_FG_SetEx fn = (PFN_FG_SetEx)GetProcAddress(hTrk, "_FG_SetEx");
        if (fn) fn(ns, id, src, size);
    }
}

static void Dynamic_FG_DelEx(FG_NAMESPACE ns, uint64_t id) {
    AVIS_HANDLE hTrk = GetModuleHandleW(L"avis_tracker.dll");
    if (hTrk) {
        PFN_FG_DelEx fn = (PFN_FG_DelEx)GetProcAddress(hTrk, "_FG_DelEx");
        if (fn) fn(ns, id);
    }
}

static int Dynamic_Utf8ToWide(const char* utf8, AVIS_WCHAR* outWide, int maxChars) {
    return MultiByteToWideChar(65001, 0, utf8, -1, outWide, maxChars);
}

static int Dynamic_WideToUtf8(const AVIS_WCHAR* wide, char* outUtf8, int maxBytes) {
    return WideCharToMultiByte(65001, 0, wide, -1, outUtf8, maxBytes, NULL, NULL);
}

static AVIS_CONSOLE_INSTANCE* FindSlotByHandle(AVIS_CON_HANDLE hCon) {
    if (!hCon) return NULL;
    for (int i = 0; i < MAX_CONSOLE_INSTANCES; i++) {
        if (g_consoles[i].inUse && g_consoles[i].handleId == hCon) {
            return &g_consoles[i];
        }
    }
    return NULL;
}

static void SyncTracker(AVIS_CONSOLE_INSTANCE* inst) {
    if (!inst || !inst->handleId) return;
    Dynamic_FG_SetEx(FG_NS_KERNEL, inst->handleId, inst, sizeof(AVIS_CONSOLE_INSTANCE));
}

static void AppendToConsoleWnd(AVIS_HANDLE hWnd, const char* utf8Chunk, uint32_t len) {
    if (!hWnd || !utf8Chunk || len == 0 || !IsWindow((AVIS_HANDLE)(uintptr_t)hWnd)) return;

    char clean[4096];
    uint32_t outIdx = 0;
    for (uint32_t i = 0; i < len && outIdx + 2 < sizeof(clean); i++) {
        char c = utf8Chunk[i];
        if (c == '\n' && (i == 0 || utf8Chunk[i - 1] != '\r')) {
            clean[outIdx++] = '\r';
        }
        clean[outIdx++] = c;
    }
    clean[outIdx] = '\0';

    AVIS_WCHAR wBuf[4096];
    if (Dynamic_Utf8ToWide(clean, wBuf, 4096) > 0) {
        int endPos = GetWindowTextLengthW((AVIS_HANDLE)(uintptr_t)hWnd);
        SendMessageW((AVIS_HANDLE)(uintptr_t)hWnd, 0x00B1, (uintptr_t)endPos, (intptr_t)endPos);
        SendMessageW((AVIS_HANDLE)(uintptr_t)hWnd, 0x00C2, 0, (intptr_t)wBuf);
        SendMessageW((AVIS_HANDLE)(uintptr_t)hWnd, 0x00B7, 0, 0);
    }
}

static uint32_t AVIS_CALL ConsoleReaderThread(void* param) {
    AVIS_CON_HANDLE hCon = (AVIS_CON_HANDLE)(uintptr_t)param;
    char readBuf[2048];

    while (1) {
        AVIS_CONSOLE_INSTANCE* inst = FindSlotByHandle(hCon);
        if (!inst || !inst->inUse || !inst->hStdOutRead) break;

        AVIS_HANDLE hPipe = (AVIS_HANDLE)(uintptr_t)inst->hStdOutRead;
        AVIS_HANDLE hWnd  = (AVIS_HANDLE)(uintptr_t)inst->hConsoleWnd;
        uint32_t bytesRead = 0;

        if (!ReadFile(hPipe, readBuf, sizeof(readBuf) - 1, &bytesRead, NULL) || bytesRead == 0) {
            break;
        }
        readBuf[bytesRead] = '\0';
        AppendToConsoleWnd(hWnd, readBuf, bytesRead);
    }
    return 0;
}

AVIS_BOOL AVIS_CALL DllMain(AVIS_HANDLE hinstDLL, AVIS_DWORD fdwReason, void* lpvReserved) {
    (void)hinstDLL; (void)lpvReserved;
    if (fdwReason == 0) {
        AvisCon_FreeAll();
    }
    return 1;
}

AVIS_CON_API int AVIS_CALL AvisCon_IsReady(void) {
    return 1;
}

AVIS_CON_API AVIS_CON_HANDLE AVIS_CALL AvisCon_AllocInstanceW(
    AVIS_HANDLE hTabCtrl, int tabIndex, AVIS_HANDLE hConsoleWnd,
    const AVIS_WCHAR* wTitle, const AVIS_WCHAR* wWorkDir)
{
    int slot = -1;
    for (int i = 0; i < MAX_CONSOLE_INSTANCES; i++) {
        if (!g_consoles[i].inUse) { slot = i; break; }
    }
    if (slot < 0) return 0;

    AVIS_CONSOLE_INSTANCE* inst = &g_consoles[slot];
    for (size_t i = 0; i < sizeof(*inst); i++) ((uint8_t*)inst)[i] = 0;

    inst->inUse       = 1;
    inst->tabIndex    = tabIndex;
    inst->handleId    = ++g_nextConId;
    inst->hTabCtrl    = (uint64_t)(uintptr_t)hTabCtrl;
    inst->hConsoleWnd = (uint64_t)(uintptr_t)hConsoleWnd;
    CopyWideSafe(inst->title, wTitle ? wTitle : L"AVIS Console", 128);
    CopyWideSafe(inst->workDir, wWorkDir ? wWorkDir : L"", 260);

    SyncTracker(inst);
    return inst->handleId;
}

AVIS_CON_API int AVIS_CALL AvisCon_StartShellW(AVIS_CON_HANDLE hCon, const AVIS_WCHAR* wShellCmd) {
    AVIS_CONSOLE_INSTANCE* inst = FindSlotByHandle(hCon);
    if (!inst) return 0;

    AVIS_SECURITY_ATTRIBUTES sa;
    sa.nLength = sizeof(sa);
    sa.lpSecurityDescriptor = NULL;
    sa.bInheritHandle = 1;

    AVIS_HANDLE hInRd = NULL, hInWr = NULL, hOutRd = NULL, hOutWr = NULL;
    if (!CreatePipe(&hInRd, &hInWr, &sa, 0) || !CreatePipe(&hOutRd, &hOutWr, &sa, 0)) {
        return 0;
    }

    SetHandleInformation(hInWr, 1, 0);
    SetHandleInformation(hOutRd, 1, 0);

    AVIS_STARTUPINFOW si;
    for (size_t i = 0; i < sizeof(si); i++) ((uint8_t*)&si)[i] = 0;
    si.cb          = sizeof(si);
    si.dwFlags     = 0x00000101U;
    si.wShowWindow = 0;
    si.hStdInput   = hInRd;
    si.hStdOutput  = hOutWr;
    si.hStdError   = hOutWr;

    AVIS_WCHAR cmdBuf[512];
    CopyWideSafe(cmdBuf, (wShellCmd && wShellCmd[0]) ? wShellCmd : L"cmd.exe /Q", 512);

    AVIS_PROCESS_INFORMATION pi;
    for (size_t i = 0; i < sizeof(pi); i++) ((uint8_t*)&pi)[i] = 0;

    const AVIS_WCHAR* dirPtr = inst->workDir[0] ? inst->workDir : NULL;
    AVIS_BOOL ok = CreateProcessW(NULL, cmdBuf, NULL, NULL, 1, 0x08000000U, NULL, dirPtr, &si, &pi);

    CloseHandle(hInRd);
    CloseHandle(hOutWr);

    if (!ok) {
        CloseHandle(hInWr);
        CloseHandle(hOutRd);
        return 0;
    }

    CloseHandle(pi.hThread);
    inst->processId   = pi.dwProcessId;
    inst->hProcess    = (uint64_t)(uintptr_t)pi.hProcess;
    inst->hStdInWrite = (uint64_t)(uintptr_t)hInWr;
    inst->hStdOutRead = (uint64_t)(uintptr_t)hOutRd;

       if (inst->hConsoleWnd) {
        AVIS_HANDLE hThr = CreateThread(NULL, 0, ConsoleReaderThread, (void*)(uintptr_t)hCon, 0, NULL);
        inst->hReaderThread = (uint64_t)(uintptr_t)hThr;
    }



    SyncTracker(inst);
    return 1;
}

AVIS_CON_API int AVIS_CALL AvisCon_SendCommandW(AVIS_CON_HANDLE hCon, const AVIS_WCHAR* wCmdLine) {
    AVIS_CONSOLE_INSTANCE* inst = FindSlotByHandle(hCon);
    if (!inst || !inst->hStdInWrite || !wCmdLine) return 0;

    char utf8Cmd[2048];
    int bytes = Dynamic_WideToUtf8(wCmdLine, utf8Cmd, sizeof(utf8Cmd) - 4);
    if (bytes <= 0) return 0;

    uint32_t len = (uint32_t)(bytes - 1);
    utf8Cmd[len++] = '\r';
    utf8Cmd[len++] = '\n';
    utf8Cmd[len]   = '\0';

    uint32_t written = 0;
    return WriteFile((AVIS_HANDLE)(uintptr_t)inst->hStdInWrite, utf8Cmd, len, &written, NULL) ? 1 : 0;
}

AVIS_CON_API int AVIS_CALL AvisCon_GetInstance(AVIS_CON_HANDLE hCon, AVIS_CONSOLE_INSTANCE* outInst) {
    if (!outInst) return 0;
    AVIS_CONSOLE_INSTANCE* inst = FindSlotByHandle(hCon);
    if (!inst) return 0;
    *outInst = *inst;
    return 1;
}

AVIS_CON_API AVIS_CON_HANDLE AVIS_CALL AvisCon_GetByTabIndex(AVIS_HANDLE hTabCtrl, int tabIndex) {
    uint64_t targetTab = (uint64_t)(uintptr_t)hTabCtrl;
    for (int i = 0; i < MAX_CONSOLE_INSTANCES; i++) {
        if (g_consoles[i].inUse && g_consoles[i].hTabCtrl == targetTab && g_consoles[i].tabIndex == tabIndex) {
            return g_consoles[i].handleId;
        }
    }
    return 0;
}

AVIS_CON_API AVIS_HANDLE AVIS_CALL AvisCon_GetHwnd(AVIS_CON_HANDLE hCon) {
    AVIS_CONSOLE_INSTANCE* inst = FindSlotByHandle(hCon);
    return inst ? (AVIS_HANDLE)(uintptr_t)inst->hConsoleWnd : NULL;
}

AVIS_CON_API int AVIS_CALL AvisCon_Count(AVIS_HANDLE hTabCtrl) {
    uint64_t targetTab = (uint64_t)(uintptr_t)hTabCtrl;
    int cnt = 0;
    for (int i = 0; i < MAX_CONSOLE_INSTANCES; i++) {
        if (g_consoles[i].inUse && (targetTab == 0 || g_consoles[i].hTabCtrl == targetTab)) {
            cnt++;
        }
    }
    return cnt;
}

AVIS_CON_API int AVIS_CALL AvisCon_FreeInstance(AVIS_CON_HANDLE hCon) {
    AVIS_CONSOLE_INSTANCE* inst = FindSlotByHandle(hCon);
    if (!inst) return 0;

    inst->inUse = 0;
    if (inst->hStdInWrite) {
        uint32_t w = 0;
        WriteFile((AVIS_HANDLE)(uintptr_t)inst->hStdInWrite, "exit\r\n", 6, &w, NULL);
        CloseHandle((AVIS_HANDLE)(uintptr_t)inst->hStdInWrite);
        inst->hStdInWrite = 0;
    }
    if (inst->hStdOutRead) {
        CloseHandle((AVIS_HANDLE)(uintptr_t)inst->hStdOutRead);
        inst->hStdOutRead = 0;
    }
    if (inst->hProcess) {
        if (WaitForSingleObject((AVIS_HANDLE)(uintptr_t)inst->hProcess, 500) != 0) {
            TerminateProcess((AVIS_HANDLE)(uintptr_t)inst->hProcess, 0);
        }
        CloseHandle((AVIS_HANDLE)(uintptr_t)inst->hProcess);
        inst->hProcess = 0;
    }
    if (inst->hReaderThread) {
        WaitForSingleObject((AVIS_HANDLE)(uintptr_t)inst->hReaderThread, 500);
        CloseHandle((AVIS_HANDLE)(uintptr_t)inst->hReaderThread);
        inst->hReaderThread = 0;
    }

    Dynamic_FG_DelEx(FG_NS_KERNEL, inst->handleId);
    inst->handleId = 0;
    return 1;
}

AVIS_CON_API void AVIS_CALL AvisCon_FreeAll(void) {
    for (int i = 0; i < MAX_CONSOLE_INSTANCES; i++) {
        if (g_consoles[i].inUse) {
            AvisCon_FreeInstance(g_consoles[i].handleId);
        }
    }
}
