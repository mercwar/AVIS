#include "avis_internal.h"

typedef int (__stdcall *PFN_AvisBox_IsReady)(void);
typedef int (__stdcall *PFN_AvisBox_ShowReportW)(
    const wchar_t* wTitle,
    const wchar_t* wFilePath,
    int lineNum,
    const wchar_t* wMessage,
    const wchar_t* wStackTrace
);
typedef int (__stdcall *PFN_AvisBox_ShowReportA)(
    const char* title,
    const char* filePath,
    int lineNum,
    const char* message,
    const char* stackTrace
);

static HMODULE                 g_hBoxMod    = NULL;
static PFN_AvisBox_IsReady     g_pfnIsReady = NULL;
static PFN_AvisBox_ShowReportW g_pfnShowW   = NULL;
static PFN_AvisBox_ShowReportA g_pfnShowA   = NULL;

static int EnsureAvisBoxLoaded(void) {
    if (g_hBoxMod && g_pfnShowW && g_pfnShowA) {
        return 1;
    }

    const wchar_t* extDir = Avis_GetExtDir();
    if (extDir && extDir[0] != L'\0') {
        wchar_t boxPath[MAX_PATH] = {0};
        _snwprintf_s(boxPath, MAX_PATH, _TRUNCATE, L"%s\\avis_box.dll", extDir);
        g_hBoxMod = LoadLibraryExW(boxPath, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (!g_hBoxMod) {
            g_hBoxMod = LoadLibraryW(boxPath);
        }
    }
    if (!g_hBoxMod) {
        g_hBoxMod = LoadLibraryW(L"avis_box.dll");
    }
    if (!g_hBoxMod) {
        WriteCLogW(L"[WARN] avis_box.dll failed to load; using MessageBoxW fallback.");
        return 0;
    }

    g_pfnIsReady = (PFN_AvisBox_IsReady)GetProcAddress(g_hBoxMod, "AvisBox_IsReady");
    g_pfnShowW   = (PFN_AvisBox_ShowReportW)GetProcAddress(g_hBoxMod, "AvisBox_ShowReportW");
    g_pfnShowA   = (PFN_AvisBox_ShowReportA)GetProcAddress(g_hBoxMod, "AvisBox_ShowReportA");

    if (!g_pfnShowW || !g_pfnShowA) {
        FreeLibrary(g_hBoxMod);
        g_hBoxMod    = NULL;
        g_pfnIsReady = NULL;
        g_pfnShowW   = NULL;
        g_pfnShowA   = NULL;
        WriteCLogW(L"[ERR] avis_box.dll missing required exports.");
        return 0;
    }

    return 1;
}

int Avis_ShowErrorReportW(
    const wchar_t* wTitle,
    const wchar_t* wFilePath,
    int lineNum,
    const wchar_t* wMessage,
    const wchar_t* wStackTrace
) {
    if (EnsureAvisBoxLoaded() && g_pfnShowW) {
        __try {
            return g_pfnShowW(wTitle, wFilePath, lineNum, wMessage, wStackTrace);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            WriteCLogW(L"[CRASH] SEH inside AvisBox_ShowReportW");
        }
    }

    wchar_t fallback[4096];
    _snwprintf_s(
        fallback, _countof(fallback), _TRUNCATE,
        L"File: %s (Line %d)\r\n\r\n%s\r\n\r\n%s",
        wFilePath ? wFilePath : L"[unknown]",
        lineNum,
        wMessage ? wMessage : L"",
        wStackTrace ? wStackTrace : L""
    );
    int mb = MessageBoxW(
        NULL,
        fallback,
        wTitle ? wTitle : L"AVIS Error",
        MB_ABORTRETRYIGNORE | MB_ICONERROR | MB_TOPMOST
    );
    return (mb == IDABORT) ? 0 : 1;
}

int Avis_ShowErrorReportA(
    const char* title,
    const char* filePath,
    int lineNum,
    const char* message,
    const char* stackTrace
) {
    if (EnsureAvisBoxLoaded() && g_pfnShowA) {
        __try {
            return g_pfnShowA(title, filePath, lineNum, message, stackTrace);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            WriteCLogW(L"[CRASH] SEH inside AvisBox_ShowReportA");
        }
    }

    wchar_t wTitle[256]    = {0};
    wchar_t wFile[MAX_PATH]= {0};
    wchar_t wMsg[2048]     = {0};
    wchar_t wStack[2048]   = {0};

    if (title)      MultiByteToWideChar(CP_UTF8, 0, title, -1, wTitle, _countof(wTitle));
    if (filePath)   MultiByteToWideChar(CP_UTF8, 0, filePath, -1, wFile, _countof(wFile));
    if (message)    MultiByteToWideChar(CP_UTF8, 0, message, -1, wMsg, _countof(wMsg));
    if (stackTrace) MultiByteToWideChar(CP_UTF8, 0, stackTrace, -1, wStack, _countof(wStack));

    return Avis_ShowErrorReportW(wTitle, wFile, lineNum, wMsg, wStack);
}

void Avis_UnloadBoxModule(void) {
    if (g_hBoxMod) {
        FreeLibrary(g_hBoxMod);
        g_hBoxMod    = NULL;
        g_pfnIsReady = NULL;
        g_pfnShowW   = NULL;
        g_pfnShowA   = NULL;
    }
}
