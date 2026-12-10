#define AVIS_PHP_EXPORTS
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "avis_php.h"

/* Dynamic SDK Imports (Tracker, FIO, Rich) */
typedef void (AVIS_CALL *PFN_FG_SetEx)(FG_NAMESPACE ns, uint64_t id, void* src, size_t size);
typedef int  (AVIS_CALL *PFN_FG_DelEx)(FG_NAMESPACE ns, uint64_t id);
typedef int  (AVIS_CALL *PFN_AvisFio_WriteTextW)(const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wText);
typedef int  (AVIS_CALL *PFN_AvisRich_SetTextW)(AVIS_HANDLE hSci, const AVIS_WCHAR* wText);

static HMODULE               g_hSelfDll     = NULL;
static PFN_FG_SetEx          pfnFgSetEx     = NULL;
static PFN_FG_DelEx          pfnFgDelEx     = NULL;
static PFN_AvisFio_WriteTextW pfnFioWriteW  = NULL;
static PFN_AvisRich_SetTextW  pfnRichSetW   = NULL;

static AVIS_PHP_INSTANCE     g_state        = { 0 };
static char*                 g_streamUtf8   = NULL;
static uint8_t*              g_cdataBuf     = NULL;
static uint32_t              g_cdataCap     = 0;
static uint32_t              g_seq          = 1;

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

static void BindOptionalExports(void) {
    if (!pfnFgSetEx) {
        HMODULE hTrack = LoadSiblingDll(L"avis_tracker.dll");
        if (hTrack) {
            pfnFgSetEx = (PFN_FG_SetEx)GetProcAddress(hTrack, "_FG_SetEx");
            pfnFgDelEx = (PFN_FG_DelEx)GetProcAddress(hTrack, "_FG_DelEx");
        }
    }
    if (!pfnFioWriteW) {
        HMODULE hFio = LoadSiblingDll(L"avis_fio.dll");
        if (hFio) {
            pfnFioWriteW = (PFN_AvisFio_WriteTextW)GetProcAddress(hFio, "AvisFio_WriteTextW");
        }
    }
    if (!pfnRichSetW) {
        HMODULE hRich = LoadSiblingDll(L"avis_rich.dll");
        if (hRich) {
            pfnRichSetW = (PFN_AvisRich_SetTextW)GetProcAddress(hRich, "AvisRich_SetTextW");
        }
    }
}

static void SyncStateToTracker(void) {
    BindOptionalExports();
    if (pfnFgSetEx) {
        pfnFgSetEx(FG_NS_USER, AVIS_PHP_INSTANCE_KEY, &g_state, sizeof(g_state));
    }
}

static void EnsureStreamBuffer(void) {
    if (!g_streamUtf8) {
        g_streamUtf8 = (char*)calloc(AVIS_PHP_STREAM_CAP, 1);
    }
}

static void StreamAppend(const char* data, size_t len) {
    if (!data || len == 0) return;
    EnsureStreamBuffer();
    if (!g_streamUtf8) return;

    if (g_state.streamWritePos + len >= AVIS_PHP_STREAM_CAP - 1) {
        size_t avail = (AVIS_PHP_STREAM_CAP - 1 > g_state.streamWritePos)
                     ? (AVIS_PHP_STREAM_CAP - 1 - g_state.streamWritePos) : 0;
        len = avail;
    }
    if (len > 0) {
        memcpy(g_streamUtf8 + g_state.streamWritePos, data, len);
        g_state.streamWritePos += (uint32_t)len;
        g_streamUtf8[g_state.streamWritePos] = '\0';
    }
}

static int FileExistsW(const wchar_t* path) {
    if (!path || !*path) return 0;
    DWORD attr = GetFileAttributesW(path);
    return (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) ? 1 : 0;
}

/* Auto-discovers php.exe next to AVIS, in php-ext, C:\php, or PATH */
static int ResolvePhpExecutable(void) {
    if (FileExistsW(g_state.phpExePath)) return 1;

    wchar_t baseDir[MAX_PATH] = { 0 };
    if (g_hSelfDll && GetModuleFileNameW(g_hSelfDll, baseDir, MAX_PATH)) {
        wchar_t* slash = wcsrchr(baseDir, L'\\');
        if (slash) *slash = 0;
    }

    const wchar_t* candidates[] = {
        L"php.exe",
        L"php-ext\\php.exe",
        L"..\\php-ext\\php.exe",
        L"..\\php\\php.exe",
        L"C:\\php\\php.exe",
        L"C:\\Mercwar-AI\\php\\php.exe",
        L"C:\\Mercwar-AI\\dc2win\\dc2win_bk\\AVIS\\php-ext\\php.exe"
    };

    for (int i = 0; i < (int)(sizeof(candidates) / sizeof(candidates[0])); i++) {
        if (FileExistsW(candidates[i])) {
            GetFullPathNameW(candidates[i], 260, g_state.phpExePath, NULL);
            return 1;
        }
        if (baseDir[0]) {
            wchar_t probe[MAX_PATH] = { 0 };
            swprintf_s(probe, MAX_PATH, L"%ls\\%ls", baseDir, candidates[i]);
            if (FileExistsW(probe)) {
                GetFullPathNameW(probe, 260, g_state.phpExePath, NULL);
                return 1;
            }
        }
    }

    /* Search system PATH via SearchPathW */
    wchar_t found[MAX_PATH] = { 0 };
    if (SearchPathW(NULL, L"php.exe", NULL, MAX_PATH, found, NULL) > 0) {
        wcsncpy_s(g_state.phpExePath, 260, found, _TRUNCATE);
        return 1;
    }

    /* Fallback to php.exe on PATH */
    wcscpy_s(g_state.phpExePath, 260, L"php.exe");
    return 1;
}

static int ExecutePhpProcessW(const wchar_t* wScriptFile, const wchar_t* wWorkDir) {
    if (!wScriptFile || !*wScriptFile) return 0;
    if (!g_state.isInitialized) {
        AvisPhp_InitAppW(NULL, NULL);
    }
    ResolvePhpExecutable();

    wchar_t iniArg[512] = { 0 };
    if (g_state.iniPath[0] && FileExistsW(g_state.iniPath)) {
        swprintf_s(iniArg, 512, L"-c \"%ls\" ", g_state.iniPath);
    }

    wchar_t cmdLine[2048] = { 0 };
    swprintf_s(cmdLine, 2048, L"\"%ls\" %ls-f \"%ls\"",
        g_state.phpExePath, iniArg, wScriptFile);

    SECURITY_ATTRIBUTES sa;
    ZeroMemory(&sa, sizeof(sa));
    sa.nLength        = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE hOutRead = NULL, hOutWrite = NULL;
    if (!CreatePipe(&hOutRead, &hOutWrite, &sa, 0)) return 0;
    SetHandleInformation(hOutRead, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si;
    ZeroMemory(&si, sizeof(si));
    si.cb          = sizeof(si);
    si.dwFlags     = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdInput   = GetStdHandle(STD_INPUT_HANDLE);
    si.hStdOutput  = hOutWrite;
    si.hStdError   = hOutWrite;

    /* Pass optional CDATA payload via temporary file + environment variable AVIS_CDATA_FILE */
    wchar_t cdataFile[MAX_PATH] = { 0 };
    if (g_cdataBuf && g_state.cdataPayloadSize > 0) {
        wchar_t tempDir[MAX_PATH] = { 0 };
        GetTempPathW(MAX_PATH, tempDir);
        uint32_t seq = InterlockedIncrement((volatile LONG*)&g_seq);
        swprintf_s(cdataFile, MAX_PATH, L"%savis_php_cdata_%lu_%u.bin", tempDir, GetCurrentProcessId(), seq);

        FILE* fp = NULL;
        if (_wfopen_s(&fp, cdataFile, L"wb") == 0 && fp) {
            fwrite(g_cdataBuf, 1, g_state.cdataPayloadSize, fp);
            fclose(fp);
            SetEnvironmentVariableW(L"AVIS_CDATA_FILE", cdataFile);
        }
    }
    if (g_state.sessionFilePath[0]) {
        SetEnvironmentVariableW(L"AVIS_SESSION_FILE", g_state.sessionFilePath);
    }

    g_state.isRequestActive = 1;
    g_state.requestCount++;
    wcsncpy_s(g_state.activeScriptPath, 260, wScriptFile, _TRUNCATE);
    SyncStateToTracker();

    PROCESS_INFORMATION pi;
    ZeroMemory(&pi, sizeof(pi));

    BOOL ok = CreateProcessW(
        NULL,
        cmdLine,
        NULL,
        NULL,
        TRUE,
        CREATE_NO_WINDOW,
        NULL,
        (wWorkDir && *wWorkDir) ? wWorkDir : NULL,
        &si,
        &pi
    );

    CloseHandle(hOutWrite);

    if (!ok) {
        CloseHandle(hOutRead);
        if (cdataFile[0]) {
            DeleteFileW(cdataFile);
            SetEnvironmentVariableW(L"AVIS_CDATA_FILE", NULL);
        }
        g_state.isRequestActive = 0;
        g_state.lastExitStatus  = -1;
        SyncStateToTracker();
        StreamAppend("ERROR: Failed to launch php.exe\r\n", 33);
        return 0;
    }

    char chunk[4096];
    DWORD bytesRead = 0;
    while (ReadFile(hOutRead, chunk, sizeof(chunk) - 1, &bytesRead, NULL) && bytesRead > 0) {
        chunk[bytesRead] = '\0';
        StreamAppend(chunk, bytesRead);
    }

    WaitForSingleObject(pi.hProcess, 30000);
    DWORD exitCode = 0;
    GetExitCodeProcess(pi.hProcess, &exitCode);

    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    CloseHandle(hOutRead);

    if (cdataFile[0]) {
        DeleteFileW(cdataFile);
        SetEnvironmentVariableW(L"AVIS_CDATA_FILE", NULL);
    }

    g_state.isRequestActive = 0;
    g_state.lastExitStatus  = (int32_t)exitCode;
    SyncStateToTracker();

    return (exitCode == 0) ? 1 : 0;
}

/* ============================================================================
 * Public AVIS PHP Exports
 * ============================================================================ */

AVIS_PHP_API int AVIS_CALL AvisPhp_IsReady(void) {
    BindOptionalExports();
    EnsureStreamBuffer();
    return ResolvePhpExecutable();
}

AVIS_PHP_API int AVIS_CALL AvisPhp_SetPhpExeW(const AVIS_WCHAR* wPhpExePath) {
    if (!wPhpExePath || !*wPhpExePath) return 0;
    wcsncpy_s(g_state.phpExePath, 260, wPhpExePath, _TRUNCATE);
    SyncStateToTracker();
    return FileExistsW(g_state.phpExePath);
}

AVIS_PHP_API int AVIS_CALL AvisPhp_InitAppW(const AVIS_WCHAR* wIniPath, const AVIS_WCHAR* wSessionFilePath) {
    BindOptionalExports();
    EnsureStreamBuffer();

    if (wIniPath && *wIniPath) {
        wcsncpy_s(g_state.iniPath, 260, wIniPath, _TRUNCATE);
    }
    if (wSessionFilePath && *wSessionFilePath) {
        wcsncpy_s(g_state.sessionFilePath, 260, wSessionFilePath, _TRUNCATE);
    }

    ResolvePhpExecutable();
    g_state.isInitialized = 1;
    SyncStateToTracker();
    return 1;
}

AVIS_PHP_API void AVIS_CALL AvisPhp_ShutdownApp(void) {
    g_state.isInitialized   = 0;
    g_state.isRequestActive = 0;
    if (pfnFgDelEx) {
        pfnFgDelEx(FG_NS_USER, AVIS_PHP_INSTANCE_KEY);
    }
}

AVIS_PHP_API int AVIS_CALL AvisPhp_SetIniFileW(const AVIS_WCHAR* wIniPath) {
    if (!wIniPath) return 0;
    wcsncpy_s(g_state.iniPath, 260, wIniPath, _TRUNCATE);
    SyncStateToTracker();
    return 1;
}

AVIS_PHP_API int AVIS_CALL AvisPhp_SetSessionFileW(const AVIS_WCHAR* wSessionFilePath) {
    if (!wSessionFilePath) return 0;
    wcsncpy_s(g_state.sessionFilePath, 260, wSessionFilePath, _TRUNCATE);
    SyncStateToTracker();
    return 1;
}

AVIS_PHP_API int AVIS_CALL AvisPhp_RunFileW(const AVIS_WCHAR* wScriptPath) {
    if (!wScriptPath || !*wScriptPath) return 0;
    AvisPhp_StreamClear();

    wchar_t workDir[MAX_PATH] = { 0 };
    GetFullPathNameW(wScriptPath, MAX_PATH, workDir, NULL);
    wchar_t* slash = wcsrchr(workDir, L'\\');
    if (slash) *slash = 0;

    return ExecutePhpProcessW(wScriptPath, workDir[0] ? workDir : NULL);
}

AVIS_PHP_API int AVIS_CALL AvisPhp_EvalW(const AVIS_WCHAR* wPhpCode) {
    if (!wPhpCode || !*wPhpCode) return 0;
    AvisPhp_StreamClear();

    wchar_t tempDir[MAX_PATH] = { 0 };
    wchar_t tempPhp[MAX_PATH] = { 0 };
    GetTempPathW(MAX_PATH, tempDir);
    uint32_t seq = InterlockedIncrement((volatile LONG*)&g_seq);
    swprintf_s(tempPhp, MAX_PATH, L"%savis_php_eval_%lu_%u.php", tempDir, GetCurrentProcessId(), seq);

    FILE* fp = NULL;
    if (_wfopen_s(&fp, tempPhp, L"wb") != 0 || !fp) return 0;

    /* Automatically prepend <?php if user passed raw PHP statements */
    const wchar_t* p = wPhpCode;
    while (*p == L' ' || *p == L'\t' || *p == L'\r' || *p == L'\n') p++;
    if (wcsncmp(p, L"<?", 2) != 0) {
        fwrite("<?php\r\n", 1, 7, fp);
    }

    int utf8Len = WideCharToMultiByte(CP_UTF8, 0, wPhpCode, -1, NULL, 0, NULL, NULL);
    if (utf8Len > 1) {
        char* utf8 = (char*)calloc((size_t)utf8Len, 1);
        if (utf8) {
            WideCharToMultiByte(CP_UTF8, 0, wPhpCode, -1, utf8, utf8Len, NULL, NULL);
            fwrite(utf8, 1, (size_t)(utf8Len - 1), fp);
            free(utf8);
        }
    }
    fclose(fp);

    int ok = ExecutePhpProcessW(tempPhp, NULL);
    DeleteFileW(tempPhp);
    return ok;
}

AVIS_PHP_API int AVIS_CALL AvisPhp_CommandW(const AVIS_WCHAR* wCmd, const AVIS_WCHAR* wArg1, const AVIS_WCHAR* wArg2) {
    (void)wArg2;
    if (!wCmd || !*wCmd) return 0;

    if (_wcsicmp(wCmd, L"eval") == 0 && wArg1) {
        return AvisPhp_EvalW(wArg1);
    }
    if (_wcsicmp(wCmd, L"run") == 0 && wArg1) {
        return AvisPhp_RunFileW(wArg1);
    }
    if (_wcsicmp(wCmd, L"php_exe") == 0 && wArg1) {
        return AvisPhp_SetPhpExeW(wArg1);
    }
    if (_wcsicmp(wCmd, L"ini") == 0 && wArg1) {
        return AvisPhp_SetIniFileW(wArg1);
    }
    if (_wcsicmp(wCmd, L"session") == 0 && wArg1) {
        return AvisPhp_SetSessionFileW(wArg1);
    }
    if (_wcsicmp(wCmd, L"clear") == 0) {
        AvisPhp_StreamClear();
        return 1;
    }
    if (_wcsicmp(wCmd, L"version") == 0) {
        return AvisPhp_EvalW(L"echo 'PHP ' . PHP_VERSION . ' (' . PHP_OS_FAMILY . ')' . PHP_EOL;");
    }
    return 0;
}

AVIS_PHP_API void AVIS_CALL AvisPhp_StreamClear(void) {
    EnsureStreamBuffer();
    if (g_streamUtf8) g_streamUtf8[0] = '\0';
    g_state.streamWritePos = 0;
    SyncStateToTracker();
}

AVIS_PHP_API uint32_t AVIS_CALL AvisPhp_StreamReadW(AVIS_WCHAR* outWideBuf, int maxChars) {
    if (!outWideBuf || maxChars <= 0) return 0;
    outWideBuf[0] = 0;
    if (!g_streamUtf8 || g_state.streamWritePos == 0) return 0;

    int wChars = MultiByteToWideChar(CP_UTF8, 0, g_streamUtf8, -1, outWideBuf, maxChars);
    if (wChars <= 0) {
        wChars = MultiByteToWideChar(CP_OEMCP, 0, g_streamUtf8, -1, outWideBuf, maxChars);
    }
    return (wChars > 0) ? (uint32_t)(wChars - 1) : 0;
}

AVIS_PHP_API int AVIS_CALL AvisPhp_StreamFlushToFileW(const AVIS_WCHAR* wOutFilePath) {
    if (!wOutFilePath || !*wOutFilePath) return 0;
    EnsureStreamBuffer();
    if (!g_streamUtf8) return 0;

    FILE* fp = NULL;
    if (_wfopen_s(&fp, wOutFilePath, L"wb") != 0 || !fp) return 0;
    if (g_state.streamWritePos > 0) {
        fwrite(g_streamUtf8, 1, g_state.streamWritePos, fp);
    }
    fclose(fp);
    return 1;
}

AVIS_PHP_API int AVIS_CALL AvisPhp_StreamPushToHwnd(AVIS_HANDLE targetHwnd) {
    if (!targetHwnd || !IsWindow((HWND)targetHwnd)) return 0;
    g_state.targetHwnd = (uint64_t)(uintptr_t)targetHwnd;
    SyncStateToTracker();

    AVIS_WCHAR* wide = (AVIS_WCHAR*)calloc(AVIS_PHP_STREAM_CAP, sizeof(AVIS_WCHAR));
    if (!wide) return 0;
    AvisPhp_StreamReadW(wide, AVIS_PHP_STREAM_CAP);

    wchar_t cls[64] = { 0 };
    GetClassNameW((HWND)targetHwnd, cls, 64);
    if (_wcsicmp(cls, L"Scintilla") == 0 && pfnRichSetW) {
        pfnRichSetW(targetHwnd, wide);
    } else {
        SetWindowTextW((HWND)targetHwnd, wide);
    }

    free(wide);
    return 1;
}

AVIS_PHP_API int AVIS_CALL AvisPhp_SetCData(const void* pData, uint32_t byteSize) {
    if (!pData || byteSize == 0) {
        g_state.cdataPayloadSize = 0;
        SyncStateToTracker();
        return 1;
    }
    if (byteSize > g_cdataCap) {
        uint8_t* next = (uint8_t*)realloc(g_cdataBuf, byteSize);
        if (!next) return 0;
        g_cdataBuf = next;
        g_cdataCap = byteSize;
    }
    memcpy(g_cdataBuf, pData, byteSize);
    g_state.cdataPayloadSize = byteSize;
    SyncStateToTracker();
    return 1;
}

AVIS_PHP_API uint32_t AVIS_CALL AvisPhp_GetCData(void* outBuf, uint32_t maxBytes) {
    if (!outBuf || maxBytes == 0 || !g_cdataBuf || g_state.cdataPayloadSize == 0) return 0;
    uint32_t toCopy = (g_state.cdataPayloadSize < maxBytes) ? g_state.cdataPayloadSize : maxBytes;
    memcpy(outBuf, g_cdataBuf, toCopy);
    return toCopy;
}

static void RunPhpDoubleClickInternalW(const wchar_t* rawCmdLineW)
{
    if (!rawCmdLineW || !*rawCmdLineW) return;

    wchar_t scriptPath[MAX_PATH] = { 0 };
    const wchar_t* p = rawCmdLineW;
    while (*p == L' ' || *p == L'"') p++;
    wcsncpy_s(scriptPath, MAX_PATH, p, _TRUNCATE);
    size_t len = wcslen(scriptPath);
    while (len > 0 && (scriptPath[len - 1] == L' ' || scriptPath[len - 1] == L'"')) {
        scriptPath[--len] = 0;
    }
    if (!scriptPath[0]) return;

    wchar_t iniPath[MAX_PATH] = { 0 };
    if (g_hSelfDll && GetModuleFileNameW(g_hSelfDll, iniPath, MAX_PATH)) {
        wchar_t* slash = wcsrchr(iniPath, L'\\');
        if (slash) {
            *slash = 0;
            wchar_t* parentSlash = wcsrchr(iniPath, L'\\');
            if (parentSlash) {
                wcscpy_s(parentSlash + 1, MAX_PATH - (parentSlash + 1 - iniPath), L"php-ext\\php.ini");
            }
        }
    }

    AvisPhp_InitAppW(FileExistsW(iniPath) ? iniPath : NULL, NULL);
    int ok = AvisPhp_RunFileW(scriptPath);

    AVIS_WCHAR* outBuf = (AVIS_WCHAR*)calloc(AVIS_PHP_STREAM_CAP, sizeof(AVIS_WCHAR));
    if (outBuf) {
        uint32_t chars = AvisPhp_StreamReadW(outBuf, AVIS_PHP_STREAM_CAP);
        if (chars > 0) {
            MessageBoxW(NULL, outBuf, scriptPath, ok ? MB_ICONINFORMATION : MB_ICONERROR);
        }
        free(outBuf);
    }

    AvisPhp_ShutdownApp();
}

AVIS_PHP_API void CALLBACK AvisPhp_RunDoubleClickW(
    HWND hwnd, HINSTANCE hinst, LPSTR lpszCmdLine, int nCmdShow)
{
    (void)hwnd;
    (void)hinst;
    (void)nCmdShow;
    if (!lpszCmdLine || !*lpszCmdLine) return;

    wchar_t widePath[MAX_PATH] = { 0 };
    MultiByteToWideChar(CP_ACP, 0, lpszCmdLine, -1, widePath, MAX_PATH);
    RunPhpDoubleClickInternalW(widePath);
}

AVIS_PHP_API void CALLBACK AvisPhp_RunDoubleClickWW(
    HWND hwnd, HINSTANCE hinst, LPWSTR lpszCmdLine, int nCmdShow)
{
    (void)hwnd;
    (void)hinst;
    (void)nCmdShow;
    RunPhpDoubleClickInternalW(lpszCmdLine);
}

AVIS_PHP_API void CALLBACK AvisPHPRunDllW(
    HWND hwnd, HINSTANCE hinst, LPSTR lpszCmdLine, int nCmdShow)
{
    AvisPhp_RunDoubleClickW(hwnd, hinst, lpszCmdLine, nCmdShow);
}

AVIS_PHP_API void CALLBACK AvisPHPRunDllWW(
    HWND hwnd, HINSTANCE hinst, LPWSTR lpszCmdLine, int nCmdShow)
{
    RunPhpDoubleClickInternalW(lpszCmdLine);
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)lpvReserved;
    if (fdwReason == DLL_PROCESS_ATTACH) {
        g_hSelfDll = hinstDLL;
        DisableThreadLibraryCalls(hinstDLL);
    } else if (fdwReason == DLL_PROCESS_DETACH) {
        if (g_streamUtf8) { free(g_streamUtf8); g_streamUtf8 = NULL; }
        if (g_cdataBuf)   { free(g_cdataBuf);   g_cdataBuf   = NULL; }
    }
    return TRUE;
}
