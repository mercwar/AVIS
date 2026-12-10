To write `.avis` script files, create any plain-text file saved with the `.avis` extension (for example, `my_app.avis`).

### 1. Basic Structure & Hello World

Every `.avis` file runs top-to-bottom. You can optionally wrap setup directives in `@avis ... @end`, load external DLLs or headers, and call any Win32 or extension DLL function directly.

```avis
@avis
    header "ext\windows_hdr.dll"
    import "user32.dll"
    import "kernel32.dll"
@end

MessageBoxW(NULL, "Hello from AVIS!", "My First Script", 0x40)

```

---

### 2. Core Syntax Rules for Writing `.avis` Files

* **Comments:** Start a line with `#` or `//`.
```avis
# This is a comment
// This is also a comment

```


* **Directives:**
* `import "some.dll"` — Loads a code DLL so you can call its exported functions (e.g., `"user32.dll"`, `"gdi32.dll"`, `"ext\avis_fio.dll"`).
* `header "ext\windows_hdr.dll"` — Loads struct layouts and Win32 constants (auto-loaded if `ext\windows_hdr.dll` exists, or specify explicitly).
* `include "helper.avis"` — Pastes another `.avis` file inline at load time (up to 8 levels deep).
* `php "backend.php"` — Binds a PHP script to `avis_macro.dll` if present.


* **Variables & Literals:**
* Strings are double-quoted and automatically passed as wide strings (`LPCWSTR`) to Win32 APIs:
```avis
title = "AVIS Window"
msg = "Operation complete."
MessageBoxW(NULL, msg, title, 0)

```


* Numbers can be decimal or hex (`0x...`):
```avis
flags = 0x40
count = 10

```




* **Structs & Pointers (`struct` and `&`):**
* Declare a C struct using `struct <TypeName> <varName>`, set fields with dot notation, and pass its address with `&`:
```avis
struct RECT rc
rc.left = 0
rc.top = 0
rc.right = 800
rc.bottom = 600

# Pass pointer to struct (&rc) or pointer to a specific field (&rc.left)
AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE)

```




* **Conditionals (`if` / `else` / `end`):**
* Supports `==`, `!=`, `>=`, `<=`, `>`, `<`, or truthy expressions:
```avis
hFile = CreateFileW("C:\\temp\\test.txt", 0x80000000, 1, NULL, 3, 0x80, NULL)
if hFile == INVALID_HANDLE_VALUE
    MessageBoxW(NULL, "Could not open file", "Error", 0x10)
else
    CloseHandle(hFile)
    MessageBoxW(NULL, "File opened and closed!", "Success", 0x40)
end

```




* **Loops (`while` / `end`):**
```avis
i = 0
while i < 3
    Beep(750, 150)
    i = i + 1
end

```


*(Note: AVIS expressions do not do inline math like `i + 1` unless resolved by an extension/macro; keep `while` conditions focused on function return values such as `while GetMessageW(&msg, NULL, 0, 0) > 0`.)*

---

### 3. Complete Example: Creating a Native Win32 Window (`.avis`)

Save this as `window_demo.avis` to create a real Win32 GUI window, handle painting, and run a message loop:

```avis
@avis
    header "ext\windows_hdr.dll"
    import "kernel32.dll"
    import "user32.dll"
    import "gdi32.dll"
@end

hInst = GetModuleHandleW(NULL)
className = "AvisDemoWindowClass"
winTitle = "AVIS Native Window"

# 1. Allocate and fill WNDCLASSEXW
struct WNDCLASSEXW wc
wc.cbSize = 80
wc.style = 3
wc.lpfnWndProc = 0
wc.hInstance = hInst
wc.hCursor = LoadCursorW(NULL, IDC_ARROW)
wc.hbrBackground = COLOR_WINDOW
wc.lpszClassName = className

RegisterClassExW(&wc)

# 2. Create and show the window
hwnd = CreateWindowExW(0, className, winTitle, WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 640, 480, NULL, NULL, hInst, NULL)
ShowWindow(hwnd, SW_SHOW)
UpdateWindow(hwnd)

# 3. Optional WM_PAINT handler block
on_paint hwnd
    struct PAINTSTRUCT ps
    hdc = BeginPaint(hwnd, &ps)
    TextOutW(hdc, 20, 20, "Running inside an .avis script!", 31)
    EndPaint(hwnd, &ps)
end

# 4. Standard Win32 message loop
struct MSG msg
while GetMessageW(&msg, NULL, 0, 0) > 0
    TranslateMessage(&msg)
    DispatchMessageW(&msg)
end

```

---

### 4. Calling Your Custom `ext\avis_*.dll` Extensions

Any DLL in `ext\` (like `avis_fio.dll`, `avis_json.dll`, `avis_ws2.dll`, `avis_wv2.dll`) can be loaded with `import` and called by its exported C function names:

```avis
import "ext\avis_fio.dll"
import "user32.dll"

# Call any exported C function from avis_fio.dll directly
# MyFioExport("arg1", 123)

```

---

### 5. Running Your `.avis` File

* **Double-click** the `.avis` file in Explorer (once `reg.bat` is run).
* **Or run from Command Prompt / `.bat`:**
```bat
rundll32.exe "C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\avis.dll",AvisRunDllW "C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\my_app.avis"

```