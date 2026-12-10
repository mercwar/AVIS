#include "avis.h"
#include "avis_include.h"


static LONG WINAPI AvisCrashFilter(EXCEPTION_POINTERS* ep) {
    wchar_t msg[256] = { 0 };
    _snwprintf_s(msg, _countof(msg), _TRUNCATE,
                 L"Exception 0x%08X at 0x%p (line %d)",
                 ep->ExceptionRecord->ExceptionCode,
                 ep->ExceptionRecord->ExceptionAddress,
                 g_curLineNum + 1);
    MessageBoxW(NULL, msg, L"AVIS Crash Diagnostic", MB_ICONERROR);
    return EXCEPTION_EXECUTE_HANDLER;
}

static void CleanWidePath(const wchar_t* rawCmd, wchar_t* outPath, size_t maxChars) {
    if (!outPath || maxChars == 0) return;
    outPath[0] = L'\0';
    if (!rawCmd || !rawCmd[0]) return;

    wcsncpy_s(outPath, maxChars, rawCmd, _TRUNCATE);
    wchar_t* p = outPath;
    while (*p == L' ' || *p == L'\t' || *p == L'"') p++;
    if (p != outPath) memmove(outPath, p, (wcslen(p) + 1) * sizeof(wchar_t));

    size_t len = wcslen(outPath);
    while (len > 0 && (outPath[len - 1] == L' ' || outPath[len - 1] == L'\t' ||
                       outPath[len - 1] == L'"' || outPath[len - 1] == L'\r' ||
                       outPath[len - 1] == L'\n')) {
        outPath[--len] = L'\0';
    }
}

AVIS_ENG_API int AvisInit(const wchar_t* rootDir) {
    return AvisLoader_FlashAll(rootDir);
}
AVIS_ENG_API int AvisRunFileW(const wchar_t* filePath) {
    if (!filePath || !filePath[0]) return 0;

    if (!AvisLoader_GetFlashObject()->flashed) {
        AvisLoader_FlashAll(NULL);
    }

    wchar_t fullPath[MAX_PATH] = { 0 };
    AvisLoader_ResolvePathW(filePath, fullPath, MAX_PATH);

    wcsncpy_s(g_curScriptDir, MAX_PATH, fullPath, _TRUNCATE);
    wchar_t* slash = wcsrchr(g_curScriptDir, L'\\');
    if (!slash) slash = wcsrchr(g_curScriptDir, L'/');
    if (slash) *slash = L'\0';

    if (!AvisInclude_LoadScriptW(fullPath)) {
        return 0;
    }

    __try {
        ExecuteBlock(0, g_lineCount - 1);
    } __except (AvisCrashFilter(GetExceptionInformation())) {
        return 0;
    }
    return 1;
}




AVIS_ENG_API int AvisRunLineA(const char* line) {
    if (!line || !line[0]) return 0;

    if (!AvisLoader_GetFlashObject()->flashed) {
        AvisLoader_FlashAll(NULL);
    }

    g_lineCount = 1;
    strncpy_s(g_lines[0], MAX_LINE_LEN, line, _TRUNCATE);
    ExecuteBlock(0, 0);
    return 1;
}

AVIS_ENG_API void AvisShutdown(void) {
    AvisLoader_UnloadAll();
    g_lineCount = 0;
}

AVIS_ENG_API void CALLBACK AvisRunDllW(HWND hwnd, HINSTANCE hinst, LPSTR lpszCmdLine, int nCmdShow) {
    (void)hwnd; (void)hinst; (void)nCmdShow;

    AvisInit(NULL);

    wchar_t rawW[MAX_PATH * 2] = { 0 };
    wchar_t wFile[MAX_PATH]    = { 0 };
    if (lpszCmdLine && lpszCmdLine[0]) {
        MultiByteToWideChar(CP_ACP, 0, lpszCmdLine, -1, rawW, _countof(rawW));
        CleanWidePath(rawW, wFile, MAX_PATH);
    }

    if (wFile[0]) {
        AvisRunFileW(wFile);
        AvisShutdown();
        return;
    }

    MessageBoxW(NULL, L"AVIS flashed and ready. No .avis file path was passed.", L"AVIS Ready", MB_ICONINFORMATION);
    AvisShutdown();
}



BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)lpvReserved;
    if (fdwReason == DLL_PROCESS_ATTACH) {
        g_hEngineDll = hinstDLL;
        DisableThreadLibraryCalls(hinstDLL);
    }
    return TRUE;
}
