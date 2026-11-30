<a target="_self" title="CLICK HERE to ENTER the GATEWAY FREE!" href="https://mercwar.github.io/Constellation/index.html">
<img 
    src="https://raw.githubusercontent.com/mercwar/Robo-Knight-Gallery/refs/heads/main/Version%207/image_d2a07390.png" 
    alt="Mercwar Constellation" 
    style="width:100%; height:auto;"
/>
</a>

### 🌈 AVIS — Native Windows Runtime & SDK Header Compiler

#####


### 🗝️ Extension Reference Manual

![avis](../images/avis3.png)

#####

**Applies to:** AVIS Runtime v1.0 (`avis.exe`), AVIS Header Compiler (`avis_hc.exe`), Windows x64  
**Calling Convention:** `__stdcall` (`WINAPI`)  
**Default String Encoding:** UTF-16LE (`wchar_t*`)  

---

## 1. Overview & Execution Model

#####

AVIS is a native x64 Win32 script interpreter and C header reflection runtime. Rather than embedding hardcoded Windows SDK tables inside the interpreter, AVIS separates **type/constant metadata** (`*_hdr.dll`) from **executable machine code** (`*.dll`), resolving both dynamically at runtime:

1. **Header Metadata Modules (`use_header`)** expose reflection tables compiled directly from C headers via `avis_hc.exe`, providing `sizeof()`, `offsetof()`, `#define` bitmasks, and `enum` values.
2. **Code Modules (`load_dll`)** expose standard `WINAPI` C functions resolved via `GetProcAddress` and invoked using exact-arity x64 stack frames (`0` to `12` `INT_PTR`-sized arguments).

---
📸 AVIS — Visual Showcase & Live Demos

#####

- This demo will function by double clicking an avis file after you have ran install.bat
- This demo was constructed on and supports Microsoft Windows 11 

Native .avis Windows integration, dual-window 2D GDI rendering, and hardware-accelerated Direct3D 11 HLSL shaders in action.

 🖥️ Windows File Explorer Integration
   
![AVIS](../images/ss-avis1.png)

#####

Native .avis Association (AvisScriptFile): Double-click any .avis script directly in File Explorer to launch it immediately via avis.exe.

Custom Iconography (favi-con.ico): Distinct desktop and Explorer file icons plus context-menu Run and Edit actions.

Global CLI Access: Registered in App Paths and PATH so scripts and avis_hc run from any folder without .exe.


## 2. AVIS Script Language Reference (`.avis`)

### 2.1 Lexical Rules & Data Types

AVIS scripts are line-oriented UTF-8 text files. Each statement occupies one line.

#####

| Type | Internal Representation | Syntax Examples | Notes |
| :--- | :--- | :--- | :--- |
| **Integer / Handle / Pointer** | `INT_PTR` (64-bit signed) | `0`, `-1`, `800`, `0x00CF0000` | Used for `HWND`, `HDC`, `HBRUSH`, `DWORD`, `BOOL`, and pointers. |
| **Wide String** | `wchar_t[512]` (UTF-16LE) | `"Window 1 - 2D GDI"` | Automatically converted from UTF-8 literals to `LPCWSTR` when passed to APIs. |
| **C Structure** | Heap-allocated `BYTE*` buffer | `WNDCLASSEXW wc` | Zero-initialized (`calloc`) to the exact byte size reported by `AvisGetStructSize`. |

**Comments & Blank Lines:**
* Lines beginning with `#` or `//` are ignored.
* Leading and trailing whitespace on every line is stripped automatically.

#####

---

### 2.2 Directives

#####

#### `use_header`
Loads a precompiled header reflection DLL into the active metadata stack. Multiple header DLLs may be loaded; lookups search in reverse load order (most recently loaded takes precedence).

```text
use_header "<dll_filename>"
```

#####

* **Parameters:**
  * `<dll_filename>` *(String Literal)*: Relative or full path to a `*_hdr.dll` compiled by `avis_hc.exe` (e.g., `"windows_hdr.dll"`).
* **Remarks:** `avis.exe` automatically attempts to load `windows_hdr.dll` from its own executable directory at startup.

---

#### `load_dll`
Loads a native x64 DLL into the runtime symbol table so its exported C functions can be invoked directly by name.

#####

```text
load_dll "<dll_filename>"
```

#####

* **Parameters:**
  * `<dll_filename>` *(String Literal)*: Name or path of any Windows system DLL (`"user32.dll"`, `"gdi32.dll"`) or custom C extension DLL (`"avis_shader.dll"`).
* **Remarks:** `kernel32.dll`, `user32.dll`, and `gdi32.dll` are preloaded by default.

---

### 2.3 Variables, Structs & Operators

#### Scalar Assignment

#####

Creates or updates an integer or wide-string variable in the global script symbol table.

#####

```text
hInst = GetModuleHandleW(0)
title = "AVIS Native Window"
```

#### Struct Instantiation

#####

Allocates a zero-initialized C struct matching a `typedef struct` registered in a loaded header DLL.

```text
<StructTypeName> <variableName>
```

* **Example:**
  ```text
  WNDCLASSEXW wc
  PAINTSTRUCT ps
  MSG msg
  ```
* **Errors:** If `<StructTypeName>` is not found in any loaded `*_hdr.dll`, AVIS displays an `AVIS Struct Error` dialog reporting the type name and line number, then terminates.

#### Member Access & Address-Of (`&`)

#####

| Expression | Semantics | Example |
| :--- | :--- | :--- |
| `var.field` | Reads or writes a struct member using its exact `offsetof` and byte width. | `wc.style = CS_HREDRAW \| CS_VREDRAW` |
| `var.nested.field` | Traverses nested struct definitions recursively. | `ps.rcPaint.left` |
| `&var` | Evaluates to the base memory address (`void*`) of a struct or `INT_PTR*` of a scalar. | `RegisterClassExW(&wc)` |
| `&var.field` | Evaluates to `(BYTE*)var + offsetof(Struct, field)`. | `FillRect(hdc, &ps.rcPaint, bg)` |

#### Built-In Intrinsic Expressions

#####

| Intrinsic | Return Type | Description |
| :--- | :--- | :--- |
| `sizeof(<StructName>)` | `size_t` | Queries `AvisGetStructSize` from loaded header DLLs. |
| `RGB(<r>, <g>, <b>)` | `COLORREF` | Evaluates Win32 `((r) \| ((g) << 8) \| ((b) << 16))`. |
| `MAKEINTRESOURCE(<id>)` | `LPWSTR` | Casts a 16-bit integer resource ID to a Win32 resource pointer. |
| `A \| B \| C` | `INT_PTR` | Bitwise OR combination of constants, hex values, or integers. |
| `AvisWndProc` | `WNDPROC` | Built-in window procedure that routes `WM_PAINT` to `on_paint` blocks and `WM_DESTROY` to `PostQuitMessage(0)` when the final window closes. |

---

### 2.4 Control Flow & Event Blocks

🎨 Dual-Window 2D GDI Demo (demo.avis)
   
![AVIS](../images/ss-avis3.png)

Header-Driven Win32 Structs: Allocates WNDCLASSEXW, PAINTSTRUCT, and MSG directly from windows_hdr.dll metadata.

Independent on_paint Pipelines: Drives multiple native Win32 windows simultaneously using BeginPaint, gdi32.dll primitives, and RGB() color macros.

avis demo.avis




#### `on_paint`
Binds a block of AVIS statements to execute whenever `AvisWndProc` receives `WM_PAINT` for the specified `HWND`.

```text
on_paint <hwndVar>
    <statements...>
end
```

* **Parameters:**
  * `<hwndVar>`: Variable holding a valid `HWND` returned by `CreateWindowExW` or `CreateWindowExA`.
* **Remarks:**
  * Each window maintains an independent paint handler entry (`MAX_PAINTS = 64`).
  * Re-declaring `on_paint` for an existing `HWND` updates its line range in place.
  * For GDI windows, begin the block with `BeginPaint(hwnd, &ps)` and end with `EndPaint(hwnd, &ps)`.
  * For Direct3D / GPU swap-chain windows, call your present routine and finish with `ValidateRect(hwnd, 0)` so Windows marks the client region clean.

#### `while`
Executes a block repeatedly while the condition expression evaluates to a value greater than `0`.

```text
while <conditionExpr>
    <statements...>
end
```

* **Standard Win32 Message Loop Example:**
  ```text
  MSG msg
  while GetMessageW(&msg, 0, 0, 0)
      TranslateMessage(&msg)
      DispatchMessageW(&msg)
  end
  ```

---

## 3. Header Reflection DLL Specification (`*_hdr.dll`)

Header DLLs are generated by `avis_hc.exe` and expose **five standard C exports** defined via a `.def` module definition file.

### 3.1 Module Definition Template (`<name>_hdr.def`)

```def
LIBRARY windows_hdr
EXPORTS
    AvisGetConst      @1
    AvisGetType       @2
    AvisGetStructSize @3
    AvisGetFieldInfo  @4
    AvisGetFunc       @5
```

### 3.2 Exported Reflection Functions

#### `AvisGetConst`
```c
int AvisGetConst(const char* name, INT_PTR* outVal);
```
* **Parameters:**
  * `name`: Null-terminated ANSI identifier of a `#define` macro or `enum` member (e.g., `"WS_OVERLAPPEDWINDOW"`).
  * `outVal`: Pointer receiving the resolved 64-bit integer value.
* **Return Value:** `1` if found; `0` otherwise.

#### `AvisGetType`
```c
const char* AvisGetType(const char* alias);
```
* **Parameters:**
  * `alias`: Typedef alias name (e.g., `"DWORD"`, `"HWND"`).
* **Return Value:** Underlying C type string if found; `NULL` otherwise.

#### `AvisGetStructSize`
```c
size_t AvisGetStructSize(const char* sname);
```
* **Parameters:**
  * `sname`: Struct typedef name (e.g., `"WNDCLASSEXW"`, `"PAINTSTRUCT"`).
* **Return Value:** `sizeof(sname)` in bytes, or `0` if not found.

#### `AvisGetFieldInfo`
```c
int AvisGetFieldInfo(
    const char*  sname,
    const char*  fname,
    const char** outType,
    size_t*      outOffset,
    size_t*      outSize
);
```
* **Parameters:**
  * `sname`: Struct name (if not found directly, AVIS automatically retries with `"tag" + sname`).
  * `fname`: Member field name (e.g., `"rcPaint"`).
  * `outType`: Receives the field's C type string (used for nested member traversal).
  * `outOffset`: Receives `offsetof(sname, fname)`.
  * `outSize`: Receives `sizeof(((sname*)0)->fname)`.
* **Return Value:** `1` if found; `0` otherwise.

#### `AvisGetFunc`
```c
int AvisGetFunc(
    const char*         name,
    const char**        outRetType,
    int*                outParamCount,
    const char* const** outParamTypes
);
```
* **Parameters:**
  * `name`: Exported API function name.
  * `outRetType`: Receives return type string.
  * `outParamCount`: Receives formal parameter count (`0`–`16`).
  * `outParamTypes`: Receives pointer to array of parameter type strings.
* **Return Value:** `1` if found; `0` otherwise.

---

## 4. Authoring Custom Runtime Extension DLLs

Any custom C/C++ DLL can be loaded into `.avis` via `load_dll` provided it adheres to the AVIS ABI rules below.

### 4.1 ABI & Calling Convention Requirements

1. **Architecture:** Must be compiled for **x64 (`AMD64`)**.
2. **Calling Convention:** Declare all exported functions with **`WINAPI`** (`__stdcall`).
3. **Parameter & Return Types:**
   * All arguments passed from `.avis` arrive in integer/pointer registers (`RCX`, `RDX`, `R8`, `R9`, and stack slots `5..12`) as **`INT_PTR`-compatible values** (`int`, `DWORD`, `HWND`, `HANDLE`, `void*`, `const wchar_t*`).
   * **Do not** use `float` or `double` directly in exported function signatures (AVIS passes scalar values via general-purpose registers rather than `XMM0`–`XMM3`). Pass integer milliseconds/coordinates and convert inside the DLL.
   * Maximum parameter count per exported function: **12 arguments**.
4. **String Parameters:**
   * String literals in `.avis` (`"Hello"`) are passed as **`const wchar_t*`** (UTF-16LE).
5. **Unmangled Exports:**
Use code with caution.
• Always provide a .def file with EXPORTS so GetProcAddress resolves exact function names without C++ name decoration.

4.2 Minimal Custom DLL Skeleton

 🔥 Direct3D 11 HLSL Shader Demo (shader.avis)

![AVIS](../images/ss-avis2.png)

Real-Time GPU Rendering (avis_shader.dll): Initializes a native D3D11 swap chain and compiles HLSL pixel shaders at runtime via D3DCompile.

Zero-VM Native Dispatch: Streams live frame uniforms directly from .avis script calls to the GPU with zero intermediate transpilation.

avis shader_demo.avis

my_ext.def

def LIBRARY my_ext EXPORTS Ext_CreateHandle @1 Ext_DoWork       @2 Ext_OnMenuClick  @3 

my_ext.c

```c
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
```

Compiling with MSVC x64

cmd cl.exe /nologo /LD /O2 my_ext.c /Fe:my_ext.dll user32.lib /link /DEF:my_ext.def 

Calling from .avis

```text
use_header "windows_hdr.dll"
load_dll "my_ext.dll"
ctx = Ext_CreateHandle(win, 10)
count = Ext_DoWork(ctx, "Updated from my_ext.dll")
```

5. Standard Extension DLL APIs


5.1 avis_shader.dll (Direct3D 11 HLSL Runtime)


Export	Signature	Description
Shader_Init	INT_PTR WINAPI Shader_Init(HWND hwnd, int width, int height)	Initializes a D3D11 hardware device, DXGI swap chain, fullscreen triangle vertex shader, and constant buffer (b0). Returns opaque context handle.
Shader_CompileHLSL	int WINAPI Shader_CompileHLSL(INT_PTR handle, const wchar_t* wSource)	Compiles a UTF-16 HLSL pixel shader (main, ps_4_0) at runtime via D3DCompile. Displays a MessageBoxA with compiler diagnostics on failure.
Shader_Render	void WINAPI Shader_Render(INT_PTR handle, DWORD tickCount)	Updates cbuffer Params : register(b0) { float iTime; float2 iRes; float pad; }, draws the fullscreen quad, and presents with VSync (Present(1, 0)).


5.2 avis_menu.dll (Holographic UI & External Callback Router)


Export	Signature	Description
Menu_Create	INT_PTR WINAPI Menu_Create(HWND hwnd)	Allocates a holographic menu overlay state bound to hwnd.
Menu_AddItem	int WINAPI Menu_AddItem(INT_PTR handle, int id, const wchar_t* label, const wchar_t* sublabel, int x, int y, int w, int h)	Registers a hit-tested rectangular menu item (MAX_MENU_ITEMS = 16).
Menu_BindCallback	int WINAPI Menu_BindCallback(INT_PTR handle, int id, const wchar_t* dllName, const wchar_t* funcName)	Loads dllName (if not already loaded), resolves funcName (void WINAPI fn(int itemId, HWND hwnd)), and binds it to menu item id.
Menu_Poll	int WINAPI Menu_Poll(INT_PTR handle)	Polls cursor hover and left-button click release; invokes bound callback on click and returns clicked id (or 0).
Menu_GetHover	int WINAPI Menu_GetHover(INT_PTR handle)	Returns the 0-based index of the currently hovered item, or -1.
Menu_GetClicked	int WINAPI Menu_GetClicked(INT_PTR handle)	Returns the id of the item clicked during the most recent Menu_Poll.
Menu_DrawOverlay	void WINAPI Menu_DrawOverlay(INT_PTR handle)	Renders the holographic border frames, corner ticks, and ClearType typography onto the window HDC.
Stub_LaunchApp	void WINAPI Stub_LaunchApp(int itemId, HWND hwnd)	Built-in placeholder click handler #1.
Stub_ToggleFx	void WINAPI Stub_ToggleFx(int itemId, HWND hwnd)	Built-in placeholder click handler #2.
Stub_OpenSettings	void WINAPI Stub_OpenSettings(int itemId, HWND hwnd)	Built-in placeholder click handler #3.
Stub_ExitApp	void WINAPI Stub_ExitApp(int itemId, HWND hwnd)	Built-in clean shutdown handler (PostMessageW(hwnd, WM_CLOSE, 0, 0)).


6. Runtime Diagnostics & Limits


Resource	Hard Limit	Behavior on Exceeding / Fault
Script Lines (MAX_LINES)	4,096 lines (1,024 chars/line)	Additional lines are ignored at load time.
Variables (MAX_VARS)	512 global variables	GetOrCreateVar returns NULL.
Paint Handlers (MAX_PAINTS)	64 concurrent windows	Additional on_paint bindings are ignored.
Function Arguments (MAX_ARGS)	12 runtime args (16 split tokens)	Arguments beyond index 11 are truncated.
Loaded Modules (MAX_MODULES)	32 header DLLs + 32 code DLLs	Additional use_header / load_dll calls are ignored.
Unhandled Exceptions	SEH (SetUnhandledExceptionFilter)	Displays AVIS Error dialog showing exception code, instruction pointer, and exact .avis line number.



---

## © COPYRIGHT NOTICE

© 2026 MercWar. All Rights Reserved.
```
ai.avis.fvs.scroll.guid.{avis-001}.mercwar
```
