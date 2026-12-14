#include "avis_internal.h"

static HINSTANCE    g_hAvisInst = NULL;
static wchar_t      g_ExtDir[MAX_PATH] = {0};
static int          g_sapiStarted = 0;
static char         g_sessionPathUtf8[260] = {0};

static char         g_streamBuf[AVIS_PHP_STREAM_CAP] = {0};
static size_t       g_streamLen = 0;
static uint8_t      g_cdataBuf[AVIS_PHP_CDATA_CAP] = {0};
static unsigned int g_cdataLen = 0;

#define AVIS_EVT_RING_CAP 256
static AVIS_WIN_EVENT g_evtRing[AVIS_EVT_RING_CAP] = {0};
static volatile LONG  g_evtHead = 0;
static volatile LONG  g_evtTail = 0;

HINSTANCE Avis_GetInstance(void) {
    return g_hAvisInst;
}

void Avis_SetInstance(HINSTANCE hInst) {
    g_hAvisInst = hInst;
}

void Avis_InitExtDirFromModule(HINSTANCE hInst) {
    (void)hInst;
    g_ExtDir[0] = L'\0';
    HMODULE hSelf = NULL;
    if (GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            (LPCWSTR)&Avis_InitExtDirFromModule,
            &hSelf) && hSelf) {
        GetModuleFileNameW(hSelf, g_ExtDir, MAX_PATH);
        wchar_t* slash = wcsrchr(g_ExtDir, L'\\');
        if (slash) *slash = L'\0';
    }
}

const wchar_t* Avis_GetExtDir(void) {
    if (g_ExtDir[0] == L'\0') {
        Avis_InitExtDirFromModule(NULL);
    }
    return g_ExtDir;
}

int Avis_IsSapiStarted(void) {
    return g_sapiStarted;
}

void Avis_SetSapiStarted(int started) {
    g_sapiStarted = started;
}

const char* Avis_GetSessionPathUtf8(void) {
    return g_sessionPathUtf8;
}

void Avis_SetSessionPathUtf8(const char* pathUtf8) {
    if (!pathUtf8) {
        g_sessionPathUtf8[0] = '\0';
        return;
    }
    strncpy_s(g_sessionPathUtf8, sizeof(g_sessionPathUtf8), pathUtf8, _TRUNCATE);
}

void WriteCLogW(const wchar_t* text) {
    if (!text) return;
    const wchar_t* extDir = Avis_GetExtDir();
    if (!extDir || extDir[0] == L'\0') return;

    wchar_t logPath[MAX_PATH] = {0};
    _snwprintf_s(logPath, MAX_PATH, _TRUNCATE, L"%s\\dll_boot.log", extDir);

    HANDLE hFile = CreateFileW(
        logPath,
        FILE_APPEND_DATA,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        NULL,
        OPEN_ALWAYS,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH,
        NULL
    );
    if (hFile != INVALID_HANDLE_VALUE) {
        char buf[2048] = {0};
        int len = WideCharToMultiByte(CP_UTF8, 0, text, -1, buf, sizeof(buf) - 3, NULL, NULL);
        if (len > 1) {
            buf[len - 1] = '\r';
            buf[len]     = '\n';
            DWORD wr = 0;
            WriteFile(hFile, buf, (DWORD)(len + 1), &wr, NULL);
            FlushFileBuffers(hFile);
        }
        CloseHandle(hFile);
    }
}

void Avis_InitDllSearchPaths(void) {
    const wchar_t* extDir = Avis_GetExtDir();
    if (!extDir || extDir[0] == L'\0') return;
    SetDllDirectoryW(extDir);

    HMODULE hKernel32 = GetModuleHandleW(L"kernel32.dll");
    if (hKernel32) {
        typedef DLL_DIRECTORY_COOKIE (WINAPI *PFN_AddDllDirectory)(PCWSTR);
        PFN_AddDllDirectory pAddDllDir =
            (PFN_AddDllDirectory)GetProcAddress(hKernel32, "AddDllDirectory");
        if (pAddDllDir) {
            pAddDllDir(extDir);
        }
    }
}

HRESULT Avis_EnsureComSta(BOOL* pDidInitCom) {
    if (pDidInitCom) *pDidInitCom = FALSE;
    HRESULT hr = OleInitialize(NULL);
    if (SUCCEEDED(hr)) {
        if (pDidInitCom) *pDidInitCom = (hr == S_OK || hr == S_FALSE);
        return S_OK;
    }
    if (hr == RPC_E_CHANGED_MODE) {
        WriteCLogW(L"[WARN] OleInitialize returned RPC_E_CHANGED_MODE");
        return S_OK;
    }
    return hr;
}

void Avis_ReleaseComSta(BOOL didInitCom) {
    if (didInitCom) {
        OleUninitialize();
    }
}

void AvisPhp_StreamClear(void) {
    g_streamLen = 0;
    g_streamBuf[0] = '\0';
}

void AvisPhp_StreamAppendUtf8(const char* str, size_t len) {
    if (!str || len == 0) return;
    OutputDebugStringA(str);
    size_t avail = (AVIS_PHP_STREAM_CAP - 1) - g_streamLen;
    if (avail == 0) return;
    size_t copyLen = (len < avail) ? len : avail;
    memcpy(g_streamBuf + g_streamLen, str, copyLen);
    g_streamLen += copyLen;
    g_streamBuf[g_streamLen] = '\0';
}

size_t AvisPhp_StreamGetLength(void) {
    return g_streamLen;
}

const char* AvisPhp_StreamGetBuffer(void) {
    return g_streamBuf;
}

int AvisPhp_SetCData(const void* pData, unsigned int byteSize) {
    if (!pData || byteSize == 0) {
        g_cdataLen = 0;
        return 1;
    }
    if (byteSize > AVIS_PHP_CDATA_CAP) byteSize = AVIS_PHP_CDATA_CAP;
    memcpy(g_cdataBuf, pData, byteSize);
    g_cdataLen = byteSize;
    return 1;
}

unsigned int AvisPhp_GetCData(void* outBuf, unsigned int maxBytes) {
    if (!outBuf || maxBytes == 0) return g_cdataLen;
    unsigned int copyBytes = (g_cdataLen < maxBytes) ? g_cdataLen : maxBytes;
    memcpy(outBuf, g_cdataBuf, copyBytes);
    return copyBytes;
}

typedef int (__stdcall *PFN_ConDcExecute)(const char* mode, const char* path, const char* name, const char* extension);

int AvisPhp_CallConsoleExecute(const char* mode, const char* path, const char* name, const char* extension) {
    BOOL didCom = FALSE;
    Avis_EnsureComSta(&didCom);

    const wchar_t* extDir = Avis_GetExtDir();
    HMODULE hCon = GetModuleHandleW(L"avis_console.dll");
    if (!hCon) {
        wchar_t conPath[MAX_PATH] = {0};
        _snwprintf_s(conPath, MAX_PATH, _TRUNCATE, L"%s\\avis_console.dll", extDir);
        hCon = LoadLibraryExW(conPath, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (!hCon) {
            hCon = LoadLibraryW(conPath);
        }
    }

    int rc = 0;
    if (hCon) {
        PFN_ConDcExecute fn = (PFN_ConDcExecute)GetProcAddress(hCon, "DC_Execute");
        if (fn) {
            __try {
                rc = fn(mode, path, name, extension);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                wchar_t errBuf[256] = {0};
                _snwprintf_s(errBuf, 256, _TRUNCATE, L"[CRASH] SEH 0x%08X inside avis_console.dll DC_Execute", GetExceptionCode());
                WriteCLogW(errBuf);
                Avis_ShowErrorReportW(L"AVIS Console Exception", L"avis_console.dll", 0, errBuf, L"DC_Execute() crashed.");
                rc = 0;
            }
        }
    } else {
        WriteCLogW(L"[WARN] avis_console.dll not found");
    }

    Avis_ReleaseComSta(didCom);
    return rc;
}

static void Avis_PushWindowEvent(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    LONG head = g_evtHead;
    LONG next = (head + 1) % AVIS_EVT_RING_CAP;
    if (next == g_evtTail) return;
    g_evtRing[head].hwnd   = (uintptr_t)hwnd;
    g_evtRing[head].msg    = (uint32_t)uMsg;
    g_evtRing[head].wParam = (uintptr_t)wParam;
    g_evtRing[head].lParam = (intptr_t)lParam;
    g_evtHead = next;
}

static LRESULT CALLBACK Avis_NativeWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
        case WM_COMMAND:
        case WM_TIMER:
        case WM_HSCROLL:
        case WM_VSCROLL:
        case WM_SIZE:
            Avis_PushWindowEvent(hwnd, uMsg, wParam, lParam);
            return 0;

        case WM_CLOSE:
            Avis_PushWindowEvent(hwnd, uMsg, wParam, lParam);
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            Avis_PushWindowEvent(hwnd, uMsg, wParam, lParam);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

AVIS_EXPORT uintptr_t CALLBACK Avis_GetNativeWndProc(void) {
    return (uintptr_t)Avis_NativeWndProc;
}

AVIS_EXPORT int CALLBACK Avis_PopWindowEvent(AVIS_WIN_EVENT* outEvt) {
    if (!outEvt) return 0;
    LONG tail = g_evtTail;
    if (tail == g_evtHead) return 0;
    *outEvt = g_evtRing[tail];
    g_evtTail = (tail + 1) % AVIS_EVT_RING_CAP;
    return 1;
}

AVIS_EXPORT int CALLBACK Avis_FilterWndProc(HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd)) return 0;
    SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)Avis_NativeWndProc);
    return 1;
}

AVIS_EXPORT int CALLBACK Avis_PumpEvents(uint32_t waitMs) {
    MSG msg;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            return 0;
        }
        __try {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            WriteCLogW(L"[WARN] Caught SEH inside DispatchMessageW");
        }
    }
    if (g_evtTail == g_evtHead && waitMs > 0) {
        MsgWaitForMultipleObjects(0, NULL, FALSE, waitMs, QS_ALLINPUT);
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                return 0;
            }
            __try {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                WriteCLogW(L"[WARN] Caught SEH inside DispatchMessageW");
            }
        }
    }
    return 1;
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    if (fdwReason == DLL_PROCESS_ATTACH) {
        Avis_SetInstance(hinstDLL);
        DisableThreadLibraryCalls(hinstDLL);
        Avis_InitExtDirFromModule(hinstDLL);
    } else if (fdwReason == DLL_PROCESS_DETACH && lpvReserved == NULL) {
        Avis_UnloadBoxModule();
    }
    return TRUE;
}
