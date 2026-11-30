# 🌈 AVIS Runtime v1.0 — AI Context Block

<a target="_self" title="CLICK HERE to ENTER the GATEWAY FREE!" href="https://mercwar.github.io/Constellation/index.html">
<img 
    src="https://raw.githubusercontent.com/mercwar/Robo-Knight-Gallery/refs/heads/main/Version%207/image_d2a07390.png" 
    alt="Mercwar Constellation" 
    style="width:100%; height:auto;"
/>
</a>

##### 🔗 Previous uplink: *MAIN [README](../README.md)*

##### 🔗 This uplink: *SDK [README](README.md)*

![avis](../images/avis2.png)


> **How to Use:** Paste the blocks below into your AI assistant (such as Google AI or Gemini), or save them together in `AVIS_AI_PROMPT.md`, so the assistant can immediately generate working `.avis` scripts and x64 C extension DLLs.

This setup gives your AI assistant the exact rules and APIs needed to write AVIS programs right away—whether you are pasting into Google AI, Gemini, or another chat tool.

---

## Why This Is Split Into Two Blocks

* **Avoids Paste & Message Limits:** Large combined prompts that include full `.avis` scripts and C extension templates can get cut off or lag when pasted into browser chat boxes.
* **Clearer AI Focus:** **Part 1** sets up the strict coding rules, `.avis` syntax, struct/intrinsic rules, header reflection DLL contract, and built-in extension DLL signatures first.
* **Ready-to-Run Examples:** **Part 2** provides complete `.avis` templates (`template_gdi.avis`, `template_shader.avis`, `template_multiwin.avis`) plus a custom x64 C DLL (`my_ext.c` + `my_ext.def`) and MSVC compile command.

---
> *"I am CVBGOD, and I have given it to you!"*


### Part 1 — Core Rules, Language Spec & Extension DLL APIs

```text
# AVIS Runtime v1.0 — AI Assistant Context (Part 1 of 2: Rules, Language & DLL APIs)

You are writing native AVIS (.avis) scripts and x64 Windows C DLL extensions for AVIS Runtime v1.0 (avis.exe) and AVIS Header Compiler (avis_hc.exe).
Upstream repository reference: https://github.com/mercwar/AVIS/blob/main/AVIS/README.md

Included dll files will require the ext\ folder to be used in the avis files. Once installed from the clone root they will automatically use the files.


## 1. Strict Coding Rules (Never Violate These)
1. No Fake Syntax: AVIS is NOT JavaScript, Python, Lua, or C. Do not invent if/else, for, func, arrays [], or {} braces. Only use the exact directives, intrinsics, on_paint, and while blocks documented below.
2. One Statement Per Line: Every .avis statement must sit on its own single line. Comments start with # or //.
3. Never Spam InvalidateRect in while: Never put InvalidateRect inside a plain GetMessageW loop—it causes severe GDI screen blinking. Only call Menu_Poll(menu) in the message loop, and let on_paint handle WM_PAINT.
4. Scope PAINTSTRUCT Inside on_paint: Always declare PAINTSTRUCT ps inside each on_paint <hwndVar> block, never globally.
5. Respect avis_menu.dll Built-In Header Coordinates: Menu_DrawOverlay(menu) automatically draws its own built-in header (AVIS // HOLOGRAPHIC COMMAND INTERFACE + subtitle) at x = 50, y = 45..95.
   - Never draw custom TextOutW text above y = 105 when using Menu_DrawOverlay.
   - Align menu cards to x = 50 starting at y = 115 (w = 420, h = 64, 16px vertical gap), and place custom TextOutW status lines cleanly below at x = 50, y = 368+.
6. x64 ABI for Custom DLLs: All custom C DLLs must be compiled for x64 (AMD64) with WINAPI (__stdcall), .def unmangled exports, max 12 arguments, UTF-16LE strings (const wchar_t*), and zero float or double parameters in exported signatures (pass int / DWORD and cast inside C).

## 2. AVIS .avis Language Specification

### 2.1 Lexical Rules & Data Types
AVIS scripts are line-oriented UTF-8 text files. Each statement occupies one line.
- Integer / Handle / Pointer: INT_PTR (64-bit signed). Used for HWND, HDC, HBRUSH, DWORD, BOOL, and pointers. Supports decimal (0, -1, 800) and hex (0x00CF0000).
- Wide String: wchar_t[512] (UTF-16LE). String literals ("Window 1 - 2D GDI") automatically convert from UTF-8 to LPCWSTR when passed to APIs.
- C Structure: Heap-allocated BYTE* buffer. Zero-initialized (calloc) to the exact byte size reported by AvisGetStructSize.
- Comments & Blank Lines: Lines beginning with # or // are ignored. Leading and trailing whitespace on every line is stripped automatically.

### 2.2 Directives
For mercwar dll files:
use_header "ext\<dll_filename>"    # Loads precompiled struct/constant reflection DLL into active metadata stack (reverse load order precedence; auto-loads windows_hdr.dll from avis.exe dir at startup)
load_dll "ext\<dll_filename>"      # Loads native x64 DLL into runtime symbol table (kernel32.dll, user32.dll, and gdi32.dll are preloaded by default)

For other dll files:
use_header "<your_path>\<dll_filename>"    # Loads precompiled struct/constant reflection DLL into active metadata stack (reverse load order precedence; auto-loads windows_hdr.dll from avis.exe dir at startup)
load_dll "<your_path>\<dll_filename>"      # Loads native x64 DLL into runtime symbol table (kernel32.dll, user32.dll, and gdi32.dll are preloaded by default)

### 2.3 Variables, Structs & Operators
- Scalar Assignment:
  hInst = GetModuleHandleW(0)
  title = "AVIS Native Window"
- Struct Instantiation (allocates zero-initialized C struct from loaded *_hdr.dll; triggers AVIS Struct Error dialog and exits if missing):
  WNDCLASSEXW wc
  PAINTSTRUCT ps
  MSG msg
  wc.cbSize = sizeof(WNDCLASSEXW)
  wc.style = CS_HREDRAW | CS_VREDRAW
  wc.lpfnWndProc = AvisWndProc
- Member Access & Address-Of (&):
  - var.field — Reads or writes a struct member using its exact offsetof and byte width (e.g., wc.style = CS_HREDRAW | CS_VREDRAW).
  - var.nested.field — Traverses nested struct definitions recursively (e.g., ps.rcPaint.left).
  - &var — Evaluates to base memory address (void*) of a struct or INT_PTR* of a scalar (e.g., RegisterClassExW(&wc)).
  - &var.field — Evaluates to (BYTE*)var + offsetof(Struct, field) (e.g., FillRect(hdc, &ps.rcPaint, bg)).

### 2.4 Built-In Intrinsics
- sizeof(<StructName>) -> size_t: Queries AvisGetStructSize from loaded header DLLs.
- RGB(<r>, <g>, <b>) -> COLORREF: Evaluates Win32 ((r) | ((g) << 8) | ((b) << 16)).
- MAKEINTRESOURCE(<id>) -> LPWSTR: Casts a 16-bit integer resource ID (e.g., 32512 for IDC_ARROW) to a Win32 resource pointer.
- A | B | C -> INT_PTR: Bitwise OR combination of constants, hex values, or integers.
- AvisWndProc -> WNDPROC: Built-in window procedure routing WM_PAINT to on_paint blocks and WM_DESTROY to PostQuitMessage(0) when the final window closes.

### 2.5 Control Flow & Event Blocks
- on_paint <hwndVar> ... end: Binds statements to execute when AvisWndProc receives WM_PAINT for <hwndVar> (MAX_PAINTS = 64; re-declaring updates in place). For GDI windows, wrap with BeginPaint(hwnd, &ps) and EndPaint(hwnd, &ps). For Direct3D / GPU swap-chain windows, call your present routine and finish with ValidateRect(hwnd, 0).
- while <conditionExpr> ... end: Executes repeatedly while condition evaluates greater than 0.

Example skeleton:
on_paint <hwndVar>
    PAINTSTRUCT ps
    hdc = BeginPaint(<hwndVar>, &ps)
    # GDI drawing calls here
    EndPaint(<hwndVar>, &ps)
end

MSG msg
while GetMessageW(&msg, 0, 0, 0)
    TranslateMessage(&msg)
    DispatchMessageW(&msg)
end

## 3. Header Reflection DLL Specification (*_hdr.dll)

Generated by avis_hc.exe with 5 standard exports via .def:
LIBRARY windows_hdr
EXPORTS
    AvisGetConst      @1
    AvisGetType       @2
    AvisGetStructSize @3
    AvisGetFieldInfo  @4
    AvisGetFunc       @5

C Signatures:
- int AvisGetConst(const char* name, INT_PTR* outVal); // Returns 1 if found, 0 otherwise
- const char* AvisGetType(const char* alias); // Returns underlying C type string or NULL
- size_t AvisGetStructSize(const char* sname); // Returns sizeof(sname) in bytes or 0
- int AvisGetFieldInfo(const char* sname, const char* fname, const char** outType, size_t* outOffset, size_t* outSize); // Auto-retries "tag" + sname if needed; returns 1 if found, 0 otherwise
- int AvisGetFunc(const char* name, const char** outRetType, int* outParamCount, const char* const** outParamTypes); // Param count 0..16; returns 1 if found, 0 otherwise

## 4. Standard Extension DLL APIs

### 4.1 avis_shader.dll (Direct3D 11 HLSL Runtime)
- INT_PTR WINAPI Shader_Init(HWND hwnd, int width, int height) — Initializes D3D11 hardware device, DXGI swap chain, fullscreen triangle vertex shader, and constant buffer (b0). Returns opaque context handle.
- int WINAPI Shader_CompileHLSL(INT_PTR handle, const wchar_t* wSource) — Compiles UTF-16 HLSL pixel shader (main, ps_4_0) at runtime via D3DCompile. Displays MessageBoxA on failure.
- void WINAPI Shader_Render(INT_PTR handle, DWORD tickCount) — Updates cbuffer Params : register(b0) { float iTime; float2 iRes; float pad; }, draws fullscreen quad, and presents with VSync (Present(1, 0)).

### 4.2 avis_menu.dll (Holographic UI & External Callback Router)
- INT_PTR WINAPI Menu_Create(HWND hwnd) — Allocates holographic menu overlay state bound to hwnd.
- int WINAPI Menu_AddItem(INT_PTR handle, int id, const wchar_t* label, const wchar_t* sublabel, int x, int y, int w, int h) — Registers hit-tested rectangular menu item (MAX_MENU_ITEMS = 16).
- int WINAPI Menu_BindCallback(INT_PTR handle, int id, const wchar_t* dllName, const wchar_t* funcName) — Loads dllName (if needed), resolves funcName (void WINAPI fn(int itemId, HWND hwnd)), and binds to menu item id.
- int WINAPI Menu_Poll(INT_PTR handle) — Polls cursor hover and left-button click release; invokes bound callback on click and returns clicked id (or 0).
- int WINAPI Menu_GetHover(INT_PTR handle) — Returns 0-based index of currently hovered item, or -1.
- int WINAPI Menu_GetClicked(INT_PTR handle) — Returns id of item clicked during most recent Menu_Poll.
- void WINAPI Menu_DrawOverlay(INT_PTR handle) — Renders holographic border frames, corner ticks, and ClearType typography onto window HDC.
- void WINAPI Stub_LaunchApp(int itemId, HWND hwnd) — Built-in placeholder click handler #1.
- void WINAPI Stub_ToggleFx(int itemId, HWND hwnd) — Built-in placeholder click handler #2.
- void WINAPI Stub_OpenSettings(int itemId, HWND hwnd) — Built-in placeholder click handler #3.
- void WINAPI Stub_ExitApp(int itemId, HWND hwnd) — Built-in clean shutdown handler (PostMessageW(hwnd, WM_CLOSE, 0, 0)).

## 5. Runtime Diagnostics & Hard Limits
- Script Lines (MAX_LINES): 4,096 lines (1,024 chars/line) — Additional lines ignored at load time.
- Variables (MAX_VARS): 512 global variables — GetOrCreateVar returns NULL.
- Paint Handlers (MAX_PAINTS): 64 concurrent windows — Additional on_paint bindings ignored.
- Function Arguments (MAX_ARGS): 12 runtime args (16 split tokens) — Arguments beyond index 11 truncated.
- Loaded Modules (MAX_MODULES): 32 header DLLs + 32 code DLLs — Additional use_header / load_dll calls ignored.
- Unhandled Exceptions: SEH (SetUnhandledExceptionFilter) — Displays AVIS Error dialog showing exception code, instruction pointer, and exact .avis line number.

```

---

### Part 2 — Reference Templates & Custom x64 DLL

```text
# AVIS Runtime v1.0 — AI Assistant Context (Part 2 of 2: Templates & Custom x64 DLL)

## 6. Verified Reference Templates

### 6.1 Zero-Flicker 2D GDI + Holographic Menu (template_gdi.avis)
# template_gdi.avis — Verified Zero-Flicker Native Win32 2D GDI + Holographic Menu
use_header "windows_hdr.dll"
load_dll "avis_menu.dll"

hInst = GetModuleHandleW(0)
className = "AvisAppWnd"
windowTitle = "AVIS v1.0 — Native Application"

WNDCLASSEXW wc
wc.cbSize = sizeof(WNDCLASSEXW)
wc.style = CS_HREDRAW | CS_VREDRAW
wc.lpfnWndProc = AvisWndProc
wc.hInstance = hInst
wc.hCursor = LoadCursorW(0, MAKEINTRESOURCE(32512))
wc.hbrBackground = CreateSolidBrush(RGB(10, 14, 24))
wc.lpszClassName = className

RegisterClassExW(&wc)

hwnd = CreateWindowExW(0, className, windowTitle, WS_OVERLAPPEDWINDOW | WS_VISIBLE, 120, 120, 800, 500, 0, 0, hInst, 0)

menu = Menu_Create(hwnd)
Menu_AddItem(menu, 1, "LAUNCH GATEWAY", "Initialize Constellation Uplink", 50, 115, 420, 64)
Menu_AddItem(menu, 2, "TOGGLE FX", "Switch Visual Shader Pipeline", 50, 195, 420, 64)
Menu_AddItem(menu, 3, "EXIT GATEWAY", "Close AVIS Runtime Session", 50, 275, 420, 64)

Menu_BindCallback(menu, 1, "avis_menu.dll", "Stub_LaunchApp")
Menu_BindCallback(menu, 2, "avis_menu.dll", "Stub_ToggleFx")
Menu_BindCallback(menu, 3, "avis_menu.dll", "Stub_ExitApp")

on_paint hwnd
    PAINTSTRUCT ps
    hdc = BeginPaint(hwnd, &ps)

    bgBrush = CreateSolidBrush(RGB(10, 14, 24))
    FillRect(hdc, &ps.rcPaint, bgBrush)
    DeleteObject(bgBrush)

    Menu_DrawOverlay(menu)

    SetBkMode(hdc, 1)
    SetTextColor(hdc, RGB(0, 229, 255))
    TextOutW(hdc, 50, 368, "MERCWAR CONSTELLATION // AVIS NATIVE RUNTIME", 44)
    SetTextColor(hdc, RGB(140, 175, 200))
    TextOutW(hdc, 50, 392, "STATUS: READY  |  ABI: X64 WINAPI  |  HEADER: WINDOWS_HDR.DLL", 61)

    EndPaint(hwnd, &ps)
end

ShowWindow(hwnd, 5)
UpdateWindow(hwnd)

MSG msg
while GetMessageW(&msg, 0, 0, 0)
    TranslateMessage(&msg)
    DispatchMessageW(&msg)
    Menu_Poll(menu)
end

### 6.2 Direct3D 11 HLSL Pixel Shader (template_shader.avis)
# template_shader.avis — Native Direct3D 11 HLSL Pixel Shader (ps_4_0)
use_header "windows_hdr.dll"
load_dll "avis_shader.dll"

hInst = GetModuleHandleW(0)
className = "AvisD3D11Wnd"
windowTitle = "AVIS v1.0 — Direct3D 11 HLSL Shader"

WNDCLASSEXW wc
wc.cbSize = sizeof(WNDCLASSEXW)
wc.style = CS_HREDRAW | CS_VREDRAW
wc.lpfnWndProc = AvisWndProc
wc.hInstance = hInst
wc.hCursor = LoadCursorW(0, MAKEINTRESOURCE(32512))
wc.hbrBackground = 0
wc.lpszClassName = className

RegisterClassExW(&wc)

hwnd = CreateWindowExW(0, className, windowTitle, WS_OVERLAPPEDWINDOW | WS_VISIBLE, 140, 140, 800, 500, 0, 0, hInst, 0)

sh = Shader_Init(hwnd, 800, 500)
hlsl = "cbuffer Params : register(b0) { float iTime; float2 iRes; float pad; }; float4 main(float4 pos : SV_Position) : SV_Target { float2 uv = pos.xy / iRes; float3 col = 0.5 + 0.5 * cos(iTime + uv.xyx + float3(0, 2, 4)); return float4(col, 1.0); }"
Shader_CompileHLSL(sh, hlsl)

on_paint hwnd
    ticks = GetTickCount()
    Shader_Render(sh, ticks)
    ValidateRect(hwnd, 0)
end

ShowWindow(hwnd, 5)
UpdateWindow(hwnd)
SetTimer(hwnd, 1, 16, 0)

MSG msg
while GetMessageW(&msg, 0, 0, 0)
    TranslateMessage(&msg)
    DispatchMessageW(&msg)
    ticks = GetTickCount()
    Shader_Render(sh, ticks)
end

### 6.3 Multi-Window Independent on_paint Pipelines (template_multiwin.avis)
# template_multiwin.avis — Dual Independent Native Win32 2D GDI Windows
use_header "windows_hdr.dll"

hInst = GetModuleHandleW(0)
className = "AvisMultiWnd"

WNDCLASSEXW wc
wc.cbSize = sizeof(WNDCLASSEXW)
wc.style = CS_HREDRAW | CS_VREDRAW
wc.lpfnWndProc = AvisWndProc
wc.hInstance = hInst
wc.hCursor = LoadCursorW(0, MAKEINTRESOURCE(32512))
wc.hbrBackground = CreateSolidBrush(RGB(10, 14, 24))
wc.lpszClassName = className

RegisterClassExW(&wc)

win1 = CreateWindowExW(0, className, "AVIS Window 1 — Primary Telemetry", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 80, 140, 520, 360, 0, 0, hInst, 0)
win2 = CreateWindowExW(0, className, "AVIS Window 2 — Auxiliary Monitor", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 630, 140, 520, 360, 0, 0, hInst, 0)

on_paint win1
    PAINTSTRUCT ps1
    hdc1 = BeginPaint(win1, &ps1)

    bg1 = CreateSolidBrush(RGB(10, 14, 24))
    FillRect(hdc1, &ps1.rcPaint, bg1)
    DeleteObject(bg1)

    SetBkMode(hdc1, 1)
    SetTextColor(hdc1, RGB(0, 229, 255))
    TextOutW(hdc1, 36, 40, "WINDOW 1 // PRIMARY TELEMETRY PIPELINE", 38)
    SetTextColor(hdc1, RGB(160, 190, 215))
    TextOutW(hdc1, 36, 68, "Independent HWND paint handler active.", 38)
    EndPaint(win1, &ps1)
end

on_paint win2
    PAINTSTRUCT ps2
    hdc2 = BeginPaint(win2, &ps2)

    bg2 = CreateSolidBrush(RGB(18, 12, 28))
    FillRect(hdc2, &ps2.rcPaint, bg2)
    DeleteObject(bg2)

    SetBkMode(hdc2, 1)
    SetTextColor(hdc2, RGB(255, 110, 64))
    TextOutW(hdc2, 36, 40, "WINDOW 2 // AUXILIARY MONITOR PIPELINE", 38)
    SetTextColor(hdc2, RGB(210, 180, 200))
    TextOutW(hdc2, 36, 68, "Closes app only after last window exits.", 40)
    EndPaint(win2, &ps2)
end

ShowWindow(win1, 5)
UpdateWindow(win1)
ShowWindow(win2, 5)
UpdateWindow(win2)

MSG msg
while GetMessageW(&msg, 0, 0, 0)
    TranslateMessage(&msg)
    DispatchMessageW(&msg)
end

## 7. Custom x64 DLL Extension Template (my_ext.c + my_ext.def)

### 7.1 Module Definition (my_ext.def)
LIBRARY my_ext
EXPORTS
    Ext_CreateHandle @1
    Ext_DoWork       @2
    Ext_OnMenuClick  @3

### 7.2 C Implementation (my_ext.c)
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <stdlib.h>

typedef struct {
    HWND hwnd;
    int  counter;
} ExtContext;

INT_PTR WINAPI Ext_CreateHandle(HWND hwnd, int initialValue) {
    ExtContext* ctx = (ExtContext*)calloc(1, sizeof(ExtContext));
    if (!ctx) return 0;
    ctx->hwnd = hwnd;
    ctx->counter = initialValue;
    return (INT_PTR)ctx;
}

int WINAPI Ext_DoWork(INT_PTR handle, const wchar_t* label) {
    ExtContext* ctx = (ExtContext*)handle;
    if (!ctx) return 0;
    ctx->counter++;
    SetWindowTextW(ctx->hwnd, label);
    return ctx->counter;
}

// Compatible with avis_menu.dll Menu_BindCallback signature
void WINAPI Ext_OnMenuClick(int itemId, HWND hwnd) {
    (void)itemId;
    MessageBoxW(hwnd, L"Custom DLL callback executed!", L"my_ext.dll", MB_OK);
}

### 7.3 Compile & Call Commands
# Compile with MSVC x64:
cl.exe /nologo /LD /O2 my_ext.c /Fe:my_ext.dll user32.lib /link /DEF:my_ext.def

# Call from .avis:
use_header "windows_hdr.dll"
load_dll "my_ext.dll"
ctx = Ext_CreateHandle(win, 10)
count = Ext_DoWork(ctx, "Updated from my_ext.dll")

```
---

© 2026 MercWar. All Rights Reserved.

`ai.avis.fvs.scroll.guid.{avis-002}.mercwar`
