#define AVIS_REG_EXPORTS
#include <windows.h>
#include <stdio.h>
#include "avis_reg.h"

AVIS_REG_API int AVIS_CALL AvisRegDos_ExecCmdW(const AVIS_WCHAR* wRegArgs) {
    if (!wRegArgs || !wRegArgs[0]) return 0;

    wchar_t cmdLine[4096] = { 0 };
    _snwprintf_s(cmdLine, _countof(cmdLine), _TRUNCATE, L"reg.exe %s", wRegArgs);

    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi = { 0 };
    si.dwFlags     = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;

    if (!CreateProcessW(NULL, cmdLine, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        return 0;
    }

    WaitForSingleObject(pi.hProcess, 10000);
    DWORD exitCode = 1;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return exitCode == 0 ? 1 : 0;
}

AVIS_REG_API int AVIS_CALL AvisRegDos_AddStrW(const AVIS_WCHAR* wKeyPath, const AVIS_WCHAR* wValName, const AVIS_WCHAR* wData) {
    if (!wKeyPath || !wKeyPath[0]) return 0;
    wchar_t args[4096] = { 0 };
    const AVIS_WCHAR* data = wData ? wData : L"";

    if (wValName && wValName[0]) {
        _snwprintf_s(args, _countof(args), _TRUNCATE, L"add \"%s\" /v \"%s\" /t REG_SZ /d \"%s\" /f", wKeyPath, wValName, data);
    } else {
        _snwprintf_s(args, _countof(args), _TRUNCATE, L"add \"%s\" /ve /t REG_SZ /d \"%s\" /f", wKeyPath, data);
    }
    return AvisRegDos_ExecCmdW(args);
}

AVIS_REG_API int AVIS_CALL AvisRegDos_AddDwordW(const AVIS_WCHAR* wKeyPath, const AVIS_WCHAR* wValName, uint32_t dwVal) {
    if (!wKeyPath || !wKeyPath[0]) return 0;
    wchar_t args[2048] = { 0 };
    if (wValName && wValName[0]) {
        _snwprintf_s(args, _countof(args), _TRUNCATE, L"add \"%s\" /v \"%s\" /t REG_DWORD /d %u /f", wKeyPath, wValName, (unsigned int)dwVal);
    } else {
        _snwprintf_s(args, _countof(args), _TRUNCATE, L"add \"%s\" /ve /t REG_DWORD /d %u /f", wKeyPath, (unsigned int)dwVal);
    }
    return AvisRegDos_ExecCmdW(args);
}

AVIS_REG_API int AVIS_CALL AvisRegDos_DeleteKeyW(const AVIS_WCHAR* wKeyPath) {
    if (!wKeyPath || !wKeyPath[0]) return 0;
    wchar_t args[2048] = { 0 };
    _snwprintf_s(args, _countof(args), _TRUNCATE, L"delete \"%s\" /f", wKeyPath);
    return AvisRegDos_ExecCmdW(args);
}

AVIS_REG_API int AVIS_CALL AvisRegDos_ImportRegFileW(const AVIS_WCHAR* wRegFilePath) {
    if (!wRegFilePath || !wRegFilePath[0]) return 0;
    wchar_t args[2048] = { 0 };
    _snwprintf_s(args, _countof(args), _TRUNCATE, L"import \"%s\"", wRegFilePath);
    return AvisRegDos_ExecCmdW(args);
}

AVIS_REG_API int AVIS_CALL AvisRegDos_ExportRegFileW(const AVIS_WCHAR* wKeyPath, const AVIS_WCHAR* wOutRegFile) {
    if (!wKeyPath || !wKeyPath[0] || !wOutRegFile || !wOutRegFile[0]) return 0;
    wchar_t args[2048] = { 0 };
    _snwprintf_s(args, _countof(args), _TRUNCATE, L"export \"%s\" \"%s\" /y", wKeyPath, wOutRegFile);
    return AvisRegDos_ExecCmdW(args);
}
