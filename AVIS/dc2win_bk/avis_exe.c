#include "avis.h"

static void ExtractArgPath(wchar_t* dst, size_t maxChars, const wchar_t* src) {
    if (!dst || maxChars == 0) return;
    dst[0] = L'\0';
    if (!src) return;

    while (*src == L' ' || *src == L'\t' || *src == L'"') src++;
    wcsncpy_s(dst, maxChars, src, _TRUNCATE);

    size_t len = wcslen(dst);
    while (len > 0 && (dst[len - 1] == L' ' || dst[len - 1] == L'\t' || dst[len - 1] == L'"')) {
        dst[--len] = L'\0';
    }
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    (void)hInstance;
    (void)hPrevInstance;
    (void)lpCmdLine;
    (void)nCmdShow;

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv || argc < 2) {
        if (argv) LocalFree(argv);
        MessageBoxW(
            NULL,
            L"Double-click a .avis file or run:\navis.exe <script.avis>",
            L"AVIS Runtime",
            MB_OK | MB_ICONINFORMATION
        );
        return 1;
    }

    wchar_t scriptPath[MAX_PATH] = { 0 };
    ExtractArgPath(scriptPath, MAX_PATH, argv[1]);
    LocalFree(argv);

    if (!scriptPath[0]) {
        MessageBoxW(NULL, L"Invalid .avis script path.", L"AVIS Runtime", MB_OK | MB_ICONERROR);
        return 1;
    }

    int ok = AvisRunFileW(scriptPath);
    AvisShutdown();

    if (!ok) {
        wchar_t err[MAX_PATH + 64];
        _snwprintf_s(err, MAX_PATH + 64, _TRUNCATE, L"Unable to open or execute:\n%s", scriptPath);
        MessageBoxW(NULL, err, L"AVIS Runtime Error", MB_OK | MB_ICONERROR);
        return 1;
    }

    return 0;
}
