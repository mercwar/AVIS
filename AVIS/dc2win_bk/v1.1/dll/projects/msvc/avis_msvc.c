#ifndef AVIS_MSVC_EXPORTS
#define AVIS_MSVC_EXPORTS
#endif

#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <wchar.h>
#include <stdlib.h>
#include <stdio.h>
#include "avis_msvc.h"

static int      g_envInitialized          = 0;
static wchar_t  g_vsInstallDir[MAX_PATH]  = { 0 };
static wchar_t  g_vcToolsDir[MAX_PATH]    = { 0 };
static wchar_t  g_winSdkDir[MAX_PATH]     = { 0 };
static wchar_t  g_winSdkVer[64]           = { 0 };
static wchar_t  g_vcvarsPath[MAX_PATH]    = { 0 };

static int FileExistsW(const wchar_t* path) {
    if (!path || !*path) return 0;
    DWORD attr = GetFileAttributesW(path);
    return (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) ? 1 : 0;
}

static int DirExistsW(const wchar_t* path) {
    if (!path || !*path) return 0;
    DWORD attr = GetFileAttributesW(path);
    return (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) ? 1 : 0;
}

static void StripTrailingSlashW(wchar_t* s) {
    if (!s) return;
    size_t len = wcslen(s);
    while (len > 0 && (s[len - 1] == L'\\' || s[len - 1] == L'/')) {
        s[--len] = 0;
    }
}

static int ReadRegStringW(HKEY hRoot, const wchar_t* subKey, const wchar_t* valName, wchar_t* outBuf, DWORD maxChars) {
    if (!outBuf || maxChars == 0) return 0;
    outBuf[0] = 0;

    HKEY hKey = NULL;
    if (RegOpenKeyExW(hRoot, subKey, 0, KEY_READ | KEY_WOW64_32KEY, &hKey) != ERROR_SUCCESS) {
        if (RegOpenKeyExW(hRoot, subKey, 0, KEY_READ | KEY_WOW64_64KEY, &hKey) != ERROR_SUCCESS) {
            return 0;
        }
    }

    DWORD type = 0;
    DWORD cbData = maxChars * sizeof(wchar_t);
    LONG rc = RegQueryValueExW(hKey, valName, NULL, &type, (LPBYTE)outBuf, &cbData);
    RegCloseKey(hKey);

    if (rc == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ)) {
        outBuf[maxChars - 1] = 0;
        return 1;
    }
    outBuf[0] = 0;
    return 0;
}

static int FindLatestSubdirW(const wchar_t* parentDir, wchar_t* outBestName, size_t maxChars) {
    if (!parentDir || !outBestName || maxChars == 0) return 0;
    outBestName[0] = 0;

    wchar_t pattern[MAX_PATH];
    _snwprintf_s(pattern, MAX_PATH, _TRUNCATE, L"%s\\*", parentDir);

    WIN32_FIND_DATAW fd;
    HANDLE hFind = FindFirstFileW(pattern, &fd);
    if (hFind == INVALID_HANDLE_VALUE) return 0;

    wchar_t best[MAX_PATH] = { 0 };
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != L'.') {
            if (best[0] == 0 || wcscmp(fd.cFileName, best) > 0) {
                wcsncpy_s(best, MAX_PATH, fd.cFileName, _TRUNCATE);
            }
        }
    } while (FindNextFileW(hFind, &fd));
    FindClose(hFind);

    if (best[0]) {
        wcsncpy_s(outBestName, maxChars, best, _TRUNCATE);
        return 1;
    }
    return 0;
}

static int ResolveWindowsSdkFromRegistry(void) {
    if (g_winSdkDir[0] && g_winSdkVer[0]) return 1;

    wchar_t kitsRoot[MAX_PATH] = { 0 };
    if (!ReadRegStringW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows Kits\\Installed Roots", L"KitsRoot10", kitsRoot, MAX_PATH)) {
        return 0;
    }
    StripTrailingSlashW(kitsRoot);
    if (!DirExistsW(kitsRoot)) return 0;

    wchar_t incBase[MAX_PATH];
    _snwprintf_s(incBase, MAX_PATH, _TRUNCATE, L"%s\\Include", kitsRoot);

    wchar_t bestVer[64] = { 0 };
    if (!FindLatestSubdirW(incBase, bestVer, 64)) return 0;

    wcsncpy_s(g_winSdkDir, MAX_PATH, kitsRoot, _TRUNCATE);
    wcsncpy_s(g_winSdkVer, 64, bestVer, _TRUNCATE);
    return 1;
}

static int RunDirectProcessW(const wchar_t* workDir, const wchar_t* cmdLine, wchar_t* outBuf, int maxChars, DWORD* outExitCode) {
    if (outExitCode) *outExitCode = 1;
    if (!cmdLine || !outBuf || maxChars <= 0) return 0;
    outBuf[0] = 0;

    SECURITY_ATTRIBUTES sa;
    SecureZeroMemory(&sa, sizeof(sa));
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE hRead = NULL, hWrite = NULL;
    if (!CreatePipe(&hRead, &hWrite, &sa, 0)) return 0;
    SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    SecureZeroMemory(&si, sizeof(si));
    SecureZeroMemory(&pi, sizeof(pi));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = hWrite;
    si.hStdError  = hWrite;

    wchar_t mutableCmd[8192];
    wcsncpy_s(mutableCmd, 8192, cmdLine, _TRUNCATE);

    const wchar_t* cwd = (workDir && workDir[0] && DirExistsW(workDir)) ? workDir : NULL;
    BOOL ok = CreateProcessW(NULL, mutableCmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, cwd, &si, &pi);
    CloseHandle(hWrite);

    if (!ok) {
        CloseHandle(hRead);
        return 0;
    }

    size_t cap = 65536;
    size_t total = 0;
    char* raw = (char*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, cap);
    if (raw) {
        DWORD bytesRead = 0;
        char chunk[4096];
        while (ReadFile(hRead, chunk, sizeof(chunk) - 1, &bytesRead, NULL) && bytesRead > 0) {
            if (total + bytesRead + 1 >= cap) {
                size_t nextCap = cap * 2;
                char* nextBuf = (char*)HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, raw, nextCap);
                if (!nextBuf) break;
                raw = nextBuf;
                cap = nextCap;
            }
            memcpy(raw + total, chunk, bytesRead);
            total += bytesRead;
        }
        raw[total] = '\0';
    }

    WaitForSingleObject(pi.hProcess, 60000);
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    if (outExitCode) *outExitCode = code;

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    CloseHandle(hRead);

    if (raw && total > 0) {
        int wLen = MultiByteToWideChar(CP_UTF8, 0, raw, -1, outBuf, maxChars);
        if (wLen <= 0) {
            wLen = MultiByteToWideChar(CP_ACP, 0, raw, -1, outBuf, maxChars);
        }
        HeapFree(GetProcessHeap(), 0, raw);
        return (wLen > 0) ? (wLen - 1) : 0;
    }

    if (raw) HeapFree(GetProcessHeap(), 0, raw);
    return 1;
}

AVIS_MSVC_API int AVIS_CALL AvisMsvc_FindVsInstallW(AVIS_WCHAR* outPathBuf, int maxChars) {
    if (!outPathBuf || maxChars <= 0) return 0;
    outPathBuf[0] = 0;

    if (g_vsInstallDir[0] && DirExistsW(g_vsInstallDir)) {
        wcsncpy_s(outPathBuf, (size_t)maxChars, g_vsInstallDir, _TRUNCATE);
        return (int)wcslen(outPathBuf);
    }

    const wchar_t* sxsKeys[2] = {
        L"SOFTWARE\\Microsoft\\VisualStudio\\SxS\\VS7",
        L"SOFTWARE\\WOW6432Node\\Microsoft\\VisualStudio\\SxS\\VS7"
    };
    const wchar_t* verNames[4] = { L"18.0", L"17.0", L"16.0", L"15.0" };

    for (int k = 0; k < 2; k++) {
        for (int v = 0; v < 4; v++) {
            wchar_t regPath[MAX_PATH] = { 0 };
            if (ReadRegStringW(HKEY_LOCAL_MACHINE, sxsKeys[k], verNames[v], regPath, MAX_PATH)) {
                StripTrailingSlashW(regPath);
                if (DirExistsW(regPath)) {
                    wcsncpy_s(g_vsInstallDir, MAX_PATH, regPath, _TRUNCATE);
                    wcsncpy_s(outPathBuf, (size_t)maxChars, g_vsInstallDir, _TRUNCATE);
                    return (int)wcslen(outPathBuf);
                }
            }
        }
    }

    const wchar_t* installedDirs[] = {
        L"C:\\Program Files\\Microsoft Visual Studio\\2026\\Community",
        L"C:\\Program Files\\Microsoft Visual Studio\\2026\\Professional",
        L"C:\\Program Files\\Microsoft Visual Studio\\2026\\Enterprise",
        L"C:\\Program Files\\Microsoft Visual Studio\\2026\\BuildTools",
        L"C:\\Program Files\\Microsoft Visual Studio\\2022\\Community",
        L"C:\\Program Files\\Microsoft Visual Studio\\2022\\Professional",
        L"C:\\Program Files\\Microsoft Visual Studio\\2022\\Enterprise",
        L"C:\\Program Files (x86)\\Microsoft Visual Studio\\2022\\BuildTools",
        L"C:\\Program Files (x86)\\Microsoft Visual Studio\\2019\\Community",
        L"C:\\Program Files (x86)\\Microsoft Visual Studio\\2019\\BuildTools"
    };

    for (size_t i = 0; i < sizeof(installedDirs) / sizeof(installedDirs[0]); i++) {
        if (DirExistsW(installedDirs[i])) {
            wcsncpy_s(g_vsInstallDir, MAX_PATH, installedDirs[i], _TRUNCATE);
            wcsncpy_s(outPathBuf, (size_t)maxChars, g_vsInstallDir, _TRUNCATE);
            return (int)wcslen(outPathBuf);
        }
    }

    return 0;
}

AVIS_MSVC_API int AVIS_CALL AvisMsvc_FindVcVarsW(AVIS_WCHAR* outPathBuf, int maxChars) {
    if (!outPathBuf || maxChars <= 0) return 0;
    outPathBuf[0] = 0;

    if (g_vcvarsPath[0] && FileExistsW(g_vcvarsPath)) {
        wcsncpy_s(outPathBuf, (size_t)maxChars, g_vcvarsPath, _TRUNCATE);
        return (int)wcslen(outPathBuf);
    }

    wchar_t vsDir[MAX_PATH] = { 0 };
    if (AvisMsvc_FindVsInstallW(vsDir, MAX_PATH) <= 0) return 0;

    wchar_t candidate[MAX_PATH];
    _snwprintf_s(candidate, MAX_PATH, _TRUNCATE, L"%s\\VC\\Auxiliary\\Build\\vcvarsall.bat", vsDir);
    if (FileExistsW(candidate)) {
        wcsncpy_s(g_vcvarsPath, MAX_PATH, candidate, _TRUNCATE);
        wcsncpy_s(outPathBuf, (size_t)maxChars, g_vcvarsPath, _TRUNCATE);
        return (int)wcslen(outPathBuf);
    }
    return 0;
}

AVIS_MSVC_API int AVIS_CALL AvisMsvc_IsReady(void) {
    wchar_t path[MAX_PATH] = { 0 };
    return (AvisMsvc_FindVcVarsW(path, MAX_PATH) > 0) ? 1 : 0;
}

AVIS_MSVC_API int AVIS_CALL AvisMsvc_InitX64(void) {
    if (g_envInitialized) return 1;

    wchar_t vsDir[MAX_PATH] = { 0 };
    if (AvisMsvc_FindVsInstallW(vsDir, MAX_PATH) <= 0) return 0;
    if (!ResolveWindowsSdkFromRegistry()) return 0;

    wchar_t msvcBase[MAX_PATH];
    _snwprintf_s(msvcBase, MAX_PATH, _TRUNCATE, L"%s\\VC\\Tools\\MSVC", vsDir);

    wchar_t toolsVer[64] = { 0 };
    if (!FindLatestSubdirW(msvcBase, toolsVer, 64)) return 0;

    _snwprintf_s(g_vcToolsDir, MAX_PATH, _TRUNCATE, L"%s\\%s", msvcBase, toolsVer);

    wchar_t oldPath[32768] = { 0 };
    GetEnvironmentVariableW(L"PATH", oldPath, 32768);

    wchar_t newPath[32768];
    _snwprintf_s(newPath, 32768, _TRUNCATE,
        L"%s\\bin\\Hostx64\\x64;%s\\bin\\%s\\x64;%s\\bin\\x64;%s",
        g_vcToolsDir, g_winSdkDir, g_winSdkVer, g_winSdkDir, oldPath);

    wchar_t newInc[16384];
    _snwprintf_s(newInc, 16384, _TRUNCATE,
        L"%s\\include;%s\\atlmfc\\include;%s\\Include\\%s\\ucrt;%s\\Include\\%s\\um;%s\\Include\\%s\\shared;%s\\Include\\%s\\winrt",
        g_vcToolsDir, g_vcToolsDir,
        g_winSdkDir, g_winSdkVer,
        g_winSdkDir, g_winSdkVer,
        g_winSdkDir, g_winSdkVer,
        g_winSdkDir, g_winSdkVer);

    wchar_t newLib[16384];
    _snwprintf_s(newLib, 16384, _TRUNCATE,
        L"%s\\lib\\x64;%s\\atlmfc\\lib\\x64;%s\\Lib\\%s\\ucrt\\x64;%s\\Lib\\%s\\um\\x64",
        g_vcToolsDir, g_vcToolsDir,
        g_winSdkDir, g_winSdkVer,
        g_winSdkDir, g_winSdkVer);

    SetEnvironmentVariableW(L"PATH", newPath);
    SetEnvironmentVariableW(L"INCLUDE", newInc);
    SetEnvironmentVariableW(L"LIB", newLib);
    SetEnvironmentVariableW(L"LIBPATH", newLib);
    SetEnvironmentVariableW(L"VCToolsInstallDir", g_vcToolsDir);
    SetEnvironmentVariableW(L"WindowsSdkDir", g_winSdkDir);
    SetEnvironmentVariableW(L"WindowsSDKVersion", g_winSdkVer);
    SetEnvironmentVariableW(L"Platform", L"x64");

    g_envInitialized = 1;
    return 1;
}

AVIS_MSVC_API int AVIS_CALL AvisMsvc_GetVarW(const AVIS_WCHAR* wVarName, AVIS_WCHAR* outValBuf, int maxChars) {
    if (!wVarName || !outValBuf || maxChars <= 0) return 0;
    outValBuf[0] = 0;
    DWORD n = GetEnvironmentVariableW(wVarName, outValBuf, (DWORD)maxChars);
    return (n > 0 && n < (DWORD)maxChars) ? (int)n : 0;
}

AVIS_MSVC_API int AVIS_CALL AvisMsvc_GetToolPathW(const AVIS_WCHAR* wToolCmd, AVIS_WCHAR* outFullPathBuf, int maxChars) {
    if (!wToolCmd || !*wToolCmd || !outFullPathBuf || maxChars <= 0) return 0;
    outFullPathBuf[0] = 0;
    if (!g_envInitialized) AvisMsvc_InitX64();
    DWORD n = SearchPathW(NULL, wToolCmd, L".exe", (DWORD)maxChars, outFullPathBuf, NULL);
    return (n > 0 && n < (DWORD)maxChars) ? (int)n : 0;
}

AVIS_MSVC_API int AVIS_CALL AvisMsvc_GetSummaryW(AVIS_WCHAR* outSummaryBuf, int maxChars) {
    if (!outSummaryBuf || maxChars <= 0) return 0;
    outSummaryBuf[0] = 0;
    if (!g_envInitialized) AvisMsvc_InitX64();

    wchar_t clPath[MAX_PATH]   = L"NOT FOUND";
    wchar_t linkPath[MAX_PATH] = L"NOT FOUND";
    wchar_t rcPath[MAX_PATH]   = L"NOT FOUND";

    AvisMsvc_GetToolPathW(L"cl", clPath, MAX_PATH);
    AvisMsvc_GetToolPathW(L"link", linkPath, MAX_PATH);
    AvisMsvc_GetToolPathW(L"rc", rcPath, MAX_PATH);

    _snwprintf_s(outSummaryBuf, (size_t)maxChars, _TRUNCATE,
        L"VS Install: %s\r\n"
        L"VC Tools:   %s\r\n"
        L"WindowsSDK: %s (%s)\r\n"
        L"cl:         %s\r\n"
        L"link:       %s\r\n"
        L"rc:         %s\r\n",
        g_vsInstallDir[0] ? g_vsInstallDir : L"NOT FOUND",
        g_vcToolsDir[0] ? g_vcToolsDir : L"NOT FOUND",
        g_winSdkDir[0] ? g_winSdkDir : L"NOT FOUND",
        g_winSdkVer[0] ? g_winSdkVer : L"UNKNOWN",
        clPath, linkPath, rcPath);

    return (int)wcslen(outSummaryBuf);
}

AVIS_MSVC_API int AVIS_CALL AvisMsvc_ExecToolW(const AVIS_WCHAR* wWorkDir, const AVIS_WCHAR* wCmdLine, AVIS_WCHAR* outLogBuf, int maxChars) {
    if (!wCmdLine || !*wCmdLine) return 0;
    if (!g_envInitialized) AvisMsvc_InitX64();

    wchar_t fallbackBuf[4096] = { 0 };
    wchar_t* targetBuf = (outLogBuf && maxChars > 0) ? outLogBuf : fallbackBuf;
    int targetCap = (outLogBuf && maxChars > 0) ? maxChars : 4096;

    /* Runs bare commands (cl ..., link ..., rc ..., lib ...) directly via CreateProcessW */
    DWORD exitCode = 1;
    RunDirectProcessW(wWorkDir, wCmdLine, targetBuf, targetCap, &exitCode);
    return (exitCode == 0) ? 1 : 0;
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)lpvReserved;
    if (fdwReason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinstDLL);
    }
    return TRUE;
}
