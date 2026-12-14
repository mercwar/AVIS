#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <ole2.h>
#include <stdint.h>

typedef int       (__cdecl *PFN_AvisWv2_AttachW)(HWND parentHwnd, const wchar_t* wUserDataDir);
typedef int       (__cdecl *PFN_AvisWv2_Resize)(int x, int y, int width, int height);
typedef int       (__cdecl *PFN_AvisWv2_NavigateW)(const wchar_t* wUrl, uint32_t timeoutMs);
typedef void      (__cdecl *PFN_AvisWv2_Shutdown)(void);
typedef uintptr_t (__cdecl *PFN_AvisWv2_GetHostHwnd)(void);

static HMODULE               g_hRootDll  = NULL;
static HMODULE               g_hWv2Dll   = NULL;
static PFN_AvisWv2_AttachW   pfnAttachW  = NULL;
static PFN_AvisWv2_Resize    pfnResize   = NULL;
static PFN_AvisWv2_NavigateW pfnNavW     = NULL;
static PFN_AvisWv2_Shutdown  pfnShutdown = NULL;

static LRESULT CALLBACK TestHost_WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_SIZE:
            if (pfnResize) {
                pfnResize(0, 0, LOWORD(lParam), HIWORD(lParam));
            }
            return 0;

        case WM_DESTROY:
            if (pfnShutdown) {
                pfnShutdown();
            }
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmd, int nShow) {
    (void)hPrev;
    (void)lpCmd;

    OleInitialize(NULL);

    const wchar_t* extDir  = L"C:\\Mercwar-AI\\dc2win\\dc2win_bk\\AVIS\\v1.1\\ext";
    const wchar_t* rootDll = L"C:\\Mercwar-AI\\dc2win\\dc2win_bk\\AVIS\\v1.1\\ext\\avis_root.dll";
    const wchar_t* wv2Dll  = L"C:\\Mercwar-AI\\dc2win\\dc2win_bk\\AVIS\\v1.1\\ext\\avis_wv2.dll";
    const wchar_t* profDir = L"C:\\Mercwar-AI\\dc2win\\dc2win_bk\\AVIS\\v1.1\\ext\\cache\\wv2_test_profile";

    SetDllDirectoryW(extDir);

    if (GetFileAttributesW(rootDll) != INVALID_FILE_ATTRIBUTES) {
        g_hRootDll = LoadLibraryW(rootDll);
    }

    g_hWv2Dll = LoadLibraryW(wv2Dll);
    if (!g_hWv2Dll) {
        MessageBoxW(NULL, L"Failed to load avis_wv2.dll from v1.1\\ext", L"DLL Load Error", MB_ICONERROR);
        OleUninitialize();
        return 1;
    }

    pfnAttachW  = (PFN_AvisWv2_AttachW)GetProcAddress(g_hWv2Dll, "AvisWv2_AttachW");
    pfnResize   = (PFN_AvisWv2_Resize)GetProcAddress(g_hWv2Dll, "AvisWv2_Resize");
    pfnNavW     = (PFN_AvisWv2_NavigateW)GetProcAddress(g_hWv2Dll, "AvisWv2_NavigateW");
    pfnShutdown = (PFN_AvisWv2_Shutdown)GetProcAddress(g_hWv2Dll, "AvisWv2_Shutdown");

    if (!pfnAttachW || !pfnResize || !pfnNavW || !pfnShutdown) {
        MessageBoxW(NULL, L"Missing required exports in avis_wv2.dll", L"Export Error", MB_ICONERROR);
        FreeLibrary(g_hWv2Dll);
        OleUninitialize();
        return 1;
    }

    WNDCLASSEXW wc = { sizeof(WNDCLASSEXW) };
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = TestHost_WndProc;
    wc.hInstance     = hInst;
    wc.hCursor       = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"AvisWv2DllTestClass";
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(
        0,
        L"AvisWv2DllTestClass",
        L"avis_wv2.dll Test - iblogger.com",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, 1280, 820,
        NULL, NULL, hInst, NULL
    );
    if (!hwnd) {
        FreeLibrary(g_hWv2Dll);
        OleUninitialize();
        return 1;
    }

    ShowWindow(hwnd, nShow);
    UpdateWindow(hwnd);

    if (!pfnAttachW(hwnd, profDir)) {
        MessageBoxW(NULL, L"AvisWv2_AttachW returned 0", L"Attach Error", MB_ICONERROR);
        DestroyWindow(hwnd);
        FreeLibrary(g_hWv2Dll);
        OleUninitialize();
        return 1;
    }

    RECT rc = { 0 };
    GetClientRect(hwnd, &rc);
    pfnResize(0, 0, rc.right - rc.left, rc.bottom - rc.top);
    pfnNavW(L"http://cron.iblogger.org", 0);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    FreeLibrary(g_hWv2Dll);
    if (g_hRootDll) FreeLibrary(g_hRootDll);
    OleUninitialize();
    return (int)msg.wParam;
}
