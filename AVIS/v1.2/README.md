<a target="_self" title="CLICK HERE to ENTER the GATEWAY FREE!" href="https://mercwar.github.io/Constellation/index.html">
<img 
    src="https://raw.githubusercontent.com/mercwar/Robo-Knight-Gallery/refs/heads/main/Version%207/image_d2a07390.png" 
    alt="Mercwar Constellation" 
    style="width:100%; height:auto;"
/>
</a>

### 🌈 AVIS — Native Windows Runtime & SDK Header Compiler

#####

*Zero-dependency Windows x64 runtime (`avis.exe`) & C header compiler (`avis_hc.exe`) for `.avis` scripts—calling Win32 APIs, allocating C structs, rendering 2D GDI & Direct3D 11 HLSL shaders, and binding UI events to external DLLs with zero VM.*



![avis](../../images/avis2.png)

---

##### ✨ Key Features

#####

* 🧬 **Header Precompiler (`avis_hc.exe` → `*_hdr.dll`):** Compiles `windows.h`, `winuser.h`, `wingdi.h`, or custom headers into reflection DLLs with exact struct sizes, nested field offsets, and constants.
* 💥 **Direct DLL Calls (`load_dll`):** Resolves and calls exported functions from `kernel32.dll`, `user32.dll`, `gdi32.dll`, or custom C DLLs via exact-arity x64 dispatch.
* 🎨 **2D GDI & Direct3D 11 Shaders:** Runs multi-window `on_paint` GDI blocks alongside real-time HLSL pixel shaders (`avis_shader.dll`).
* 🌌 **Holographic UI & Callbacks (`avis_menu.dll`):** Hit-tested menu overlays bound directly to external DLL exports (`Menu_BindCallback`).
* 🖥️ **First-Class Windows Integration:** Registers `.avis` double-click execution, `favi-con.ico`, global CLI (`avis`, `avis_hc`), and **Settings → Apps → Installed apps**.
  
![avis](../../images/avis3.png)

> *"I am CVBGOD, and I have given it to you!"* 


# AVIS v1.2 + CBORD Win32 Runtime — LLM System Reference


<div align="center" style="margin-bottom:25px;">
  <img src="https://raw.githubusercontent.com/mercwar/Robo-Knight-Demos/main/Direct%20X%20Standard%20C/Mercwar_Robo-Knight/Copilot_20260114_021941.png"
       alt="AVIS Greeting Image"
       style="max-width:85%; border-radius:14px; box-shadow:0 6px 20px rgba(0,0,0,0.45);">
</div>

---

#### *Now you can call Windows with a single line of AVIS code !*

```php
<?php
pclose(popen('start "" rundll32.exe cbord.dll,API MessageBox(0, "I am CVBGOD, and I have given it to you!", "CBORD", 0x00040040)', 'r'));
```


## 1. Architecture Overview
* **AVIS (`avis.dll`)**: A 64-bit (x64) embedded PHP 8 (ZTS) host DLL (`php8ts.dll` + `php8embed.lib`) executed via Windows `rundll32.exe` (`Avis_Entry` / `Avis_EntryW`) for `.avis` script files and compiled `.bin` OPcache modules.
* **CBORD (`cbord.dll`)**: A pure 64-bit Win32 runtime DLL (zero `.exe` required) containing **3,458 precompiled `<windows.h>` function pointers** (`g_cbordFuncs`) and **13,843 macro constants** (`g_cbordConsts`) bound statically at compile time (zero runtime `GetProcAddress` or `LoadLibrary`).
* **Deployment Directory**: Both `avis.dll` and `cbord.dll` reside together in `AVIS\v1.2\ext\`. When `avis.dll` runs a script, it sets the process current working directory (`SetCurrentDirectoryW`) to `AVIS\v1.2\ext\`.


---



## 2. Calling Win32 APIs from `.avis` Scripts via CBORD

<div align="center" style="margin-bottom:25px;">
  <img src="https://raw.githubusercontent.com/mercwar/Robo-Knight-Demos/main/Direct%20X%20Standard%20C/Mercwar_Robo-Knight/Copilot_20260114_021941.png"
       alt="AVIS Greeting Image"
       style="max-width:85%; border-radius:14px; box-shadow:0 6px 20px rgba(0,0,0,0.45);">
</div>

---

#### *Now you can call Windows with a single line of AVIS code !*

```php
<?php
pclose(popen('start "" rundll32.exe cbord.dll,API MessageBox(0, "I am CVBGOD, and I have given it to you!", "CBORD", 0x00040040)', 'r'));
```


### A. Proven Asynchronous `rundll32.exe` Pattern (Recommended for UI/Dialogs)
Because `avis.dll` sets the CWD to `ext\`, `cbord.dll` is invoked directly by filename. Always use `pclose(popen('start "" ...', 'r'))` so PHP spawns `rundll32.exe` detached and returns immediately without blocking the UI thread or leaving a busy hourglass cursor.

```php
<?php
// Proven non-blocking Win32 MessageBox via cbord.dll
pclose(popen('start "" rundll32.exe cbord.dll,API MessageBox(0, "I am CVBGOD, and I have given it to you!", "CBORD", 0x00040040)', 'r'));
```

### B. Command-Line Syntax Rules (`cmd.exe` / `popen` / `rundll32.exe`)
1. **Never pass unescaped `|` in `cmd.exe` commands**: `cmd.exe` interprets `|` as a pipe operator even inside outer single-quoted PHP strings.
   * **Use hex/integer masks** (e.g., `0x00040040` = `MB_OK | MB_ICONINFORMATION | MB_TOPMOST`), **OR**
   * **Use `+` instead of `|`** (e.g., `MB_OK+MB_ICONINFORMATION+MB_TOPMOST`), **OR**
   * **Quote the flag expression** (e.g., `"MB_OK|MB_ICONINFORMATION|MB_TOPMOST"`).
2. **Supported Call Formats in `cbord.dll,API`**:
   * Parentheses + commas: `MessageBox(0, "Text", "Caption", 0x00040040)`
   * Space-separated CLI: `MessageBox 0 "Text" "Caption" 0x00040040`
   * Wide (`W`) vs. ANSI (`A`) functions: `cbord_dll.c` automatically converts UTF-8 string arguments to UTF-16LE (`wchar_t*`) when calling `*W` Win32 functions (`entry->isWide == 1`).
3. **Taskbar Icon Handling**:
   * `cbord.dll` embeds `favi-con.ico` as resource `101` and installs a thread-local `WH_CBT` (`HCBT_ACTIVATE`) hook (`CbordCbtProc`) around Win32 calls.
   * When any top-level window or dialog activates, `ApplyTaskbarIcon()` sets `WM_SETICON` (`ICON_BIG` / `ICON_SMALL`) and overrides the Windows Shell property store (`PKEY_AppUserModel_ID` = `"Mercwar.CBORD.Win32"`, `PKEY_AppUserModel_RelaunchIconResource` = `"<path>\cbord.dll,-101"`) so Windows displays the custom icon instead of `rundll32.exe`'s blank document icon.

### C. Synchronous In-Process FFI Pattern (When Return Values Are Needed in PHP)
When a script needs the immediate integer return value from a Win32 function without spawning `rundll32.exe`:

```php
<?php
\$cbord = FFI::cdef("
    int      CbordGetConst(const char* name, intptr_t* outVal);
    intptr_t CbordExec(const char* expr);
", __DIR__ . '/../ext/cbord.dll'); // or 'cbord.dll' since CWD is ext\

\(ticks =\)cbord->CbordExec("GetTickCount64()");

```


## 3. Built-in AVIS PHP Extension Functions (`avis_php_ext.c`)
These native C functions are registered directly in the embedded PHP runtime:
* `avis_stream_write(string $data): int` — Appends UTF-8 output to the AVIS internal stream buffer.
* `avis_set_cdata(string $rawBytes): bool` — Stores binary CData payload in shared AVIS state.
* `avis_get_cdata(): string` — Retrieves stored binary CData payload.
* `avis_console_exec(string $mode, string $path, string $name, string $ext): int` — Executes console bridge operations.
* `avis_load_bin(string $binFilePath): mixed` — Unpacks an `AVISBIN1` `.bin` module to `ext\cache\` and executes its compiled OPcache bytecode.

---

## 4. Critical Rules & Constraints for Code Generation
1. **No `.exe` wrappers**: CBORD must remain a pure `.dll` (`cbord.dll`) invoked via `rundll32.exe` or PHP `FFI`. Never generate standalone `.exe` launchers.
2. **No runtime `GetProcAddress` / `LoadLibrary` in `cbord_dll.c`**: All Win32 APIs must resolve through the statically compiled `g_cbordFuncs` binary-search table (`cbord_table.h`).
3. **MSVC Compiler Requirements**:
   * Always target **x64** (`vcvars64.bat`, `/MACHINE:X64`).
   * Compile `avis.dll` and `cbord.dll` with **`/MD`** (Multi-threaded DLL CRT).
   * Compile `cbord_dll.c` with **`/Od`** and **`/bigobj`** (MSVC's optimizer crashes with `fatal error C1001` on the 13,843-element `g_cbordConsts` initializer if `/O1` or `/O2` is enabled).
   * Always emit a sentinel entry `{ "", NULL, 0, 0 }` / `{ "", 0 }` at the end of generated C arrays so MSVC never encounters a zero-length `{}` initializer.
4. **PHP FFI Rules**:
   * PHP `FFI::cdef()` does not define `wchar_t` by default; declare `typedef unsigned short wchar_t;` if binding wide-character signatures directly.
   * Keep `FFI\CData` string buffers assigned to local PHP variables for the duration of any Win32 call; returning an `FFI::cast()` pointer from a helper function after the underlying `FFI::new()` buffer goes out of scope causes a use-after-free (`SEH 0xC0000005`).
   * Do not hardcode `MessageBox` stubs or fake fallback text inside `cbord_dll.c` unless explicitly requested.
   
   
## 5. Directory Layout
```text
AVIS\v1.2\
├── avis_main.c            # DLL entry points (Avis_Entry / Avis_EntryW), CLI & path setup
├── avis_php_ext.c         # Embedded PHP 8 SAPI initialization, Zend error hooks, custom PHP functions
├── avis_box_bridge.c      # Native Win32 diagnostic crash/error dialog bridge
├── avis_cache.c           # .bin OPcache packaging & unpacking (AVISBIN1)
├── avis_state.c           # Shared runtime state & logging (dll_boot.log)
├── build_avis.bat         # Compiles 64-bit ext\avis.dll (/MD CRT)
├── install_avis.bat       # Registers .avis file association & Open With -> AVIS
├── favi-con.ico           # Application icon embedded in resources
├── ext\                   # Runtime directory (CWD during execution)
│   ├── avis.dll           # Main AVIS PHP 8 host DLL
│   ├── cbord.dll          # Precompiled Win32 API DLL
│   ├── php.ini            # Local PHP configuration (extension_dir, php_ffi.dll, php_opcache.dll)
│   ├── php8ts.dll         # PHP 8 Thread-Safe core
│   ├── php_ffi.dll        # PHP FFI extension
│   ├── libffi-8.dll       # Required dependency for php_ffi.dll
│   └── php_opcache.dll    # PHP OPcache extension for .bin compilation
└── dll\projects\cbord\    # CBORD Win32 DLL build project
    ├── cbord_gen.c        # Build-time generator parsing Windows SDK headers & DLL exports
    ├── cbord_dll.c        # Runtime parser, static lookup, WH_CBT icon hook, rundll32 API entry
    ├── cbord.rc           # Embeds favi-con.ico as resource ID 101
    ├── cbord_table.h      # Generated static table of 3,458 Win32 functions & 13,843 constants
    ├── cbord.def          # Export definitions (API, CbordGetConst, CbordExec, + Win32 forwarders)
    ├── build_cbord.bat    # Full build (regenerates SDK tables + compiles cbord.dll + deploys to ext\)
    └── build_cbord_fast.bat # Fast compile-only build (reuses existing cbord_table.h & win32_all.lib)
```

---

## © COPYRIGHT NOTICE

© 2026 MercWar. All Rights Reserved.
```
ai.avis.fvs.scroll.guid.{avis-002}.mercwar
```
