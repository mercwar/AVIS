#include "avis_internal.h"

void CleanPathArgumentW(wchar_t* str) {
    if (!str) return;
    wchar_t* p = str;
    while (*p == L' ' || *p == L'\t' || *p == L'"') p++;
    if (p != str) wmemmove(str, p, wcslen(p) + 1);

    size_t len = wcslen(str);
    while (len > 0 && (str[len - 1] == L' ' || str[len - 1] == L'\t' || str[len - 1] == L'"' || str[len - 1] == L'\r' || str[len - 1] == L'\n')) {
        str[--len] = L'\0';
    }
}

static BOOL HasNoPauseFlagW(LPWSTR cmdLine) {
    if (!cmdLine || cmdLine[0] == L'\0') return FALSE;
    int argc = 0;
    BOOL found = FALSE;
    LPWSTR* argv = CommandLineToArgvW(cmdLine, &argc);
    if (argv) {
        for (int i = 0; i < argc; i++) {
            if (_wcsicmp(argv[i], L"nopause") == 0 ||
                _wcsicmp(argv[i], L"-nopause") == 0 ||
                _wcsicmp(argv[i], L"--nopause") == 0 ||
                _wcsicmp(argv[i], L"--silent") == 0) {
                found = TRUE;
                break;
            }
        }
        LocalFree(argv);
    }
    return found;
}

void ParseCommandArgsW(LPWSTR cmdLine, int* outMode, wchar_t* outIn, wchar_t* outOut) {
    *outMode = 0;
    outIn[0]  = L'\0';
    outOut[0] = L'\0';

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(cmdLine ? cmdLine : L"", &argc);
    if (argv) {
        for (int i = 0; i < argc; i++) {
            if (_wcsicmp(argv[i], L"-c") == 0 && (i + 1) < argc) {
                *outMode = 1;
                wcsncpy_s(outIn, MAX_PATH, argv[++i], _TRUNCATE);
                CleanPathArgumentW(outIn);
            } else if (_wcsicmp(argv[i], L"-o") == 0 && (i + 1) < argc) {
                wcsncpy_s(outOut, MAX_PATH, argv[++i], _TRUNCATE);
                CleanPathArgumentW(outOut);
            } else if (_wcsicmp(argv[i], L"-e") == 0 && (i + 1) < argc) {
                *outMode = 2;
                wcsncpy_s(outIn, MAX_PATH, argv[++i], _TRUNCATE);
                CleanPathArgumentW(outIn);
            } else if (outIn[0] == L'\0') {
                wchar_t cand[MAX_PATH] = {0};
                wcsncpy_s(cand, MAX_PATH, argv[i], _TRUNCATE);
                CleanPathArgumentW(cand);
                size_t len = wcslen(cand);
                if (len > 4 && _wcsicmp(cand + len - 4, L".bin") == 0) {
                    *outMode = 2;
                    wcsncpy_s(outIn, MAX_PATH, cand, _TRUNCATE);
                } else if ((len > 5 && _wcsicmp(cand + len - 5, L".avis") == 0) ||
                           (len > 4 && _wcsicmp(cand + len - 4, L".php")  == 0)) {
                    wcsncpy_s(outIn, MAX_PATH, cand, _TRUNCATE);
                }
            }
        }
        LocalFree(argv);
    }

    if (outIn[0] == L'\0') {
        _snwprintf_s(outIn, MAX_PATH, _TRUNCATE, L"%s\\..\\main.avis", Avis_GetExtDir());
    }
    if (*outMode == 1 && outOut[0] == L'\0') {
        _snwprintf_s(outOut, MAX_PATH, _TRUNCATE, L"%s.bin", outIn);
    }
}

AVIS_EXPORT void CALLBACK Avis_EntryW(HWND hwnd, HINSTANCE hinst, LPWSTR lpszCmdLine, int nCmdShow) {
    (void)hwnd; (void)nCmdShow;

    Avis_InitExtDirFromModule(hinst);
    const wchar_t* extDir = Avis_GetExtDir();

    wchar_t logPath[MAX_PATH] = {0};
    _snwprintf_s(logPath, MAX_PATH, _TRUNCATE, L"%s\\dll_boot.log", extDir);
    DeleteFileW(logPath);

    WriteCLogW(L"[BOOT] Avis_EntryW started");
    WriteCLogW(extDir);

    Avis_InitDllSearchPaths();
    AvisPhp_StreamClear();

    BOOL didInitCom = FALSE;
    Avis_EnsureComSta(&didInitCom);

    int mode = 0;
    wchar_t inFileW[MAX_PATH]  = {0};
    wchar_t outFileW[MAX_PATH] = {0};

    LPWSTR rawCmd = (lpszCmdLine && lpszCmdLine[0] != L'\0') ? lpszCmdLine : GetCommandLineW();
    BOOL noPause  = HasNoPauseFlagW(rawCmd);
    ParseCommandArgsW(rawCmd, &mode, inFileW, outFileW);

    char inFileA[MAX_PATH] = {0};
    WideCharToMultiByte(CP_UTF8, 0, inFileW, -1, inFileA, MAX_PATH, NULL, NULL);

    WriteCLogW(mode == 1 ? L"[MODE 1] Compile (-c -> -o)" : (mode == 2 ? L"[MODE 2] Execute .bin (-e)" : L"[MODE 0] Execute Script"));
    WriteCLogW(inFileW);

    if (GetFileAttributesW(inFileW) == INVALID_FILE_ATTRIBUTES) {
        WriteCLogW(L"[ERR] Input file not found");
        Avis_ShowErrorReportW(
            L"AVIS Error: Input File Not Found",
            inFileW,
            0,
            L"The specified .avis or .bin input file does not exist on disk.",
            L"Check the path passed to avis / rundll32."
        );
        Avis_UnloadBoxModule();
        Avis_ReleaseComSta(didInitCom);
        return;
    }

    int ok = 0;
    __try {
        ok = Avis_RunEngine(mode, inFileW, outFileW);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        wchar_t fatalBuf[256] = {0};
        _snwprintf_s(fatalBuf, 256, _TRUNCATE, L"[FATAL] Unhandled SEH 0x%08X in Avis_EntryW", GetExceptionCode());
        WriteCLogW(fatalBuf);
        Avis_ShowErrorReportW(
            L"AVIS Fatal Engine Exception",
            inFileW,
            0,
            fatalBuf,
            L"Unhandled SEH crash inside Avis_RunEngine."
        );
        ok = 0;
    }

    if (mode == 1) {
        if (ok) {
            WriteCLogW(L"[OK] Compiled .bin module:");
            WriteCLogW(outFileW);
            if (!noPause) {
                MessageBoxW(NULL, outFileW, L"AVIS .bin Compiled Successfully", MB_ICONINFORMATION | MB_TOPMOST);
            }
        } else {
            WriteCLogW(L"[ERR] .bin compilation failed");
            size_t sLen = AvisPhp_StreamGetLength();
            const char* sBuf = AvisPhp_StreamGetBuffer();
            Avis_ShowErrorReportA(
                "AVIS .bin Compiler Error",
                inFileA,
                0,
                (sLen > 0 && sBuf) ? sBuf : "OPcache compilation failed.",
                "Triggered during .avis -> .bin compilation."
            );
        }
    } else if (!ok && !Avis_DidShowZendError() && AvisPhp_StreamGetLength() > 0) {
        Avis_ShowErrorReportA(
            "AVIS PHP Runtime Error",
            inFileA,
            0,
            AvisPhp_StreamGetBuffer(),
            "PHP engine reported a runtime or parse error."
        );
    }

    WriteCLogW(L"[EXIT] Avis_EntryW finished");
    Avis_UnloadBoxModule();
    Avis_ReleaseComSta(didInitCom);
}

AVIS_EXPORT void CALLBACK Avis_Entry(HWND hwnd, HINSTANCE hinst, LPSTR lpszCmdLine, int nCmdShow) {
    wchar_t cmdW[2048] = {0};
    if (lpszCmdLine && lpszCmdLine[0] != '\0') {
        MultiByteToWideChar(CP_ACP, 0, lpszCmdLine, -1, cmdW, 2048);
    }
    Avis_EntryW(hwnd, hinst, cmdW, nCmdShow);
}
