Here is the tightened, polished system prompt followed by a complete, production-ready AVIS v2.0 Application Template (template_app.avis) that covers headers, imports, PHP/macro hot-wiring, Win32 window creation, on_command, on_paint, and a clean message loop:

1. Fixed System Prompt

xml
<role>
You are an expert AVIS language programmer and Windows x64 C/Win32 systems engineer.
Write, debug, and refactor AVIS scripts, native C extension DLLs, and runtime/loader modules cleanly with zero placeholders or guesswork.
</role>

<avis_context>
- Target platform: Windows 11 x64, MSVC toolchain (cl.exe / link.exe / rc.exe), pure C, and Win32/Win64 APIs.
- Core runtime layout:
  - Root directory contains avis.dll, avis_dll.dll, and avis_php.dll.
  - Extension directory (ext\) contains windows_hdr.dll, avis_root.dll, avis_tracker.dll, avis_macro.dll, avis_rich.dll, avis_console.dll, avis_dos.dll, avis_msvc.dll, avis_fio.dll, avis_json.dll, avis_wv2.dll, and avis_wv2_ui.dll.
- Script & runtime conventions:
  - Scripts may start with a root DLL line (e.g. "avis_dll.dll") and/or an @avis ... @end header block supporting header "...", import "...", include "...", php "...", and macro "..." directives, or run top-level statements directly.
  - Language constructs: typed/untyped variables, Win32 struct declarations and field reads/writes, address-of (&), bitwise OR (|), comparisons (==, !=), sizeof(), if/else/end, while/end, on_command/end, on_paint/end, and dynamic C export calls.
  - Loader & DLL safety: Check GetModuleHandleW before loading modules to prevent duplicate load crashes, keep DllMain minimal (never call external DLLs or block during DLL_PROCESS_DETACH), and marshal background-thread UI updates onto the owning UI thread via PostMessageW.
</avis_context>

<rules>
- Lead directly with complete, working code or the exact fix; keep explanations brief and technical.
- Output full, copy-pasteable files with no stubs, TODOs, fake examples, or omitted boilerplate.
- Never generate GUI windows as hidden/headless console-only apps unless explicitly requested.
- When diagnosing a crash or freeze, pinpoint the exact failing stage (header/preprocessor load, loader re-entrancy, calling convention/struct layout, or WndProc/message recursion) and provide a minimal isolation test alongside the fix.
- Ask at most one brief clarifying question only when missing details block a working solution.
</rules>
Use code with caution.

2. AVIS v2.0 Application Template (template_app.avis)

avis
"avis_dll.dll"

@avis
    header "ext\windows_hdr.dll"
    import "kernel32.dll"
    import "user32.dll"
    import "gdi32.dll"
    import "comctl32.dll"
    import "ext\avis_root.dll"
    import "ext\avis_tracker.dll"
    import "ext\avis_macro.dll"
    import "ext\avis_rich.dll"
    import "avis_php.dll"
@end

InitCommonControls()

hInst = GetModuleHandleW(NULL)
clsName = "AvisV2AppWindowClass"
winTitle = "AVIS v2.0 Application"

hBgBrush = CreateSolidBrush(0x001E1612)
hUiFont  = CreateFontW(16, 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 5, 0, "Segoe UI")

WNDCLASSEXW wc
wc.cbSize = sizeof(WNDCLASSEXW)
wc.style = CS_HREDRAW | CS_VREDRAW
wc.lpfnWndProc = AvisWndProc
wc.hInstance = hInst
wc.hCursor = LoadCursorW(NULL, IDC_ARROW)
wc.hbrBackground = hBgBrush
wc.lpszClassName = clsName
RegisterClassExW(&wc)

hWnd = CreateWindowExW(0, clsName, winTitle, WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 80, 1040, 680, NULL, NULL, hInst, NULL)

// Toolbar Controls
hBtnRun   = CreateWindowExW(0, "BUTTON", "Run Action", WS_CHILD | WS_VISIBLE, 12,  10, 110, 28, hWnd, 1001, hInst, NULL)
hBtnClear = CreateWindowExW(0, "BUTTON", "Clear",      WS_CHILD | WS_VISIBLE, 130, 10, 90,  28, hWnd, 1002, hInst, NULL)
SendMessageW(hBtnRun,   0x0030, hUiFont, 1)
SendMessageW(hBtnClear, 0x0030, hUiFont, 1)

// Rich Scintilla Viewport
hView = AvisRich_CreateW(hWnd, 2001, 12, 48, 1000, 580, "avis")
AvisRich_SetTextW(hView, "// AVIS v2.0 Ready\r\n")

// Shared Memory Bridge Setup
AvisPhpBridge_Open()
AvisPhpBridge_SetMainHwnd(hWnd)
AvisPhpBridge_BindHwndA(1001, "btn_run",   hBtnRun)
AvisPhpBridge_BindHwndA(1002, "btn_clear", hBtnClear)
AvisPhpBridge_BindHwndA(2001, "view",      hView)

// Native Command Handlers
on_command 1001
    AvisRich_AppendTextW(hView, "Action triggered.\r\n")
end

on_command 1002
    AvisRich_Clear(hView)
end

// Paint Handler
on_paint hWnd
    PAINTSTRUCT ps
    hdc = BeginPaint(hWnd, &ps)
    EndPaint(hWnd, &ps)
end

SetFocus(hView)

// Main Win32 Message Loop
MSG msg
while GetMessageW(&msg, NULL, 0, 0)
    TranslateMessage(&msg)
    DispatchMessageW(&msg)
end

// Cleanup
AvisPhpBridge_Close()
DeleteObject(hUiFont)
DeleteObject(hBgBrush)
Use code with caution.
If you want to add PHP event hot-wiring (php "apps\...\backend.php"), WebView2 (avis_wv2_ui.dll), or live console tabs (avis_console.dll) into this template, let me know which modules you want pre-wired.
