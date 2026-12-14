<?php
class AvisFormContext {
    public AvisWindowRunner $win;
    public AvisControlsRunner $ctrls;
    public array $vars = [];
    private array $dllCache = [];

    public function __construct(AvisWindowRunner $win, AvisControlsRunner $ctrls) {
        $this->win   = $win;
        $this->ctrls = $ctrls;
    }

    // Read text from any designed control by Name or ID
    public function getText(string|int $ctrl): string {
        $h = $this->ctrls->get($ctrl);
        if ($h <= 0) return '';
        $buf = $this->win->ffi->new("char[4096]");
        $ptr = (int)$this->win->ffi->cast("intptr_t", FFI::addr($buf))->cdata;
        $this->win->ffi->CbordExec("GetWindowTextA($h, $ptr, 4096)");
        return FFI::string($buf);
    }

    // Write text to any designed control by Name or ID
    public function setText(string|int $ctrl, string $text): void {
        $h = $this->ctrls->get($ctrl);
        if ($h <= 0) return;
        $len = strlen($text) + 1;
        $buf = $this->win->ffi->new("char[$len]");
        FFI::memcpy($buf, $text . "\0", $len);
        $ptr = (int)$this->win->ffi->cast("intptr_t", FFI::addr($buf))->cdata;
        $this->win->ffi->CbordExec("SendMessageA($h, 0x000C, 0, $ptr)"); // WM_SETTEXT
    }

    // Execute any Win32 API expression through cbord.dll
    public function exec(string $win32Expr): int {
        return (int)$this->win->ffi->CbordExec($win32Expr);
    }

    // Call any function in your compiled C DLLs (avis_box.dll, avis_fio.dll, avis_json.dll, etc.)
    public function callDll(string $dllName, string $cProto, string $funcName, array $args = []): mixed {
        $extDir = realpath(__DIR__ . '\..\..\..\ext') ?: '';
        $path   = ($extDir !== '' && strpos($dllName, '\\') === false && file_exists($extDir . '\\' . $dllName))
            ? ($extDir . '\\' . $dllName)
            : $dllName;

        $key = $path . '|' . $cProto;
        if (!isset($this->dllCache[$key])) {
            $this->dllCache[$key] = FFI::cdef($cProto, $path);
        }
        return $this->dllCache[$key]->$funcName(...$args);
    }
}

class AvisEventsRunner {
    private AvisFormContext $ctx;
    private array $controlsSpec = [];
    private array $eventMap = [];
    private array $btnStates = [];
    private array $textCache = [];
    private array $comboCache = [];

    public function __construct(AvisWindowRunner $win, AvisControlsRunner $ctrls) {
        $this->ctx = new AvisFormContext($win, $ctrls);
    }

    public function loadCodeBehind(string $codeFile, array $controlsSpec, array $eventMap): void {
        $this->controlsSpec = $controlsSpec;
        $this->eventMap     = $eventMap;

        if ($codeFile !== '' && file_exists($codeFile)) {
            require_once $codeFile;
        }

        // Snapshot initial control states so Change events only fire on user edits
        foreach ($this->controlsSpec as $c) {
            $name = $c['name'] ?? '';
            if ($name === '') continue;
            $this->textCache[$name]  = $this->ctx->getText($name);
            $this->comboCache[$name] = -1;
        }

        // Fire VB-standard Form_Load($ctx)
        $this->invoke('Form_Load');
    }

    public function pollEvents(): void {
        foreach ($this->controlsSpec as $c) {
            $name = $c['name'] ?? '';
            $cls  = strtoupper($c['class'] ?? '');
            $h    = $this->ctx->ctrls->get($name);
            if ($name === '' || $h <= 0) continue;

            if ($cls === 'BUTTON') {
                $state   = (int)$this->ctx->win->ffi->CbordExec("SendMessageA($h, 0x00F2, 0, 0)"); // BM_GETSTATE
                $isDown  = (($state & 0x0004) !== 0); // BST_PUSHED
                $wasDown = $this->btnStates[$name] ?? false;
                $this->btnStates[$name] = $isDown;

                if ($wasDown && !$isDown) {
                    $this->invoke("{$name}_Click");
                }
            } elseif ($cls === 'EDIT') {
                $cur = $this->ctx->getText($name);
                if ($cur !== ($this->textCache[$name] ?? '')) {
                    $this->textCache[$name] = $cur;
                    $this->invoke("{$name}_Change");
                }
            } elseif ($cls === 'COMBOBOX' || $cls === 'LISTBOX') {
                $msg = ($cls === 'COMBOBOX') ? 0x0147 : 0x0188; // CB_GETCURSEL / LB_GETCURSEL
                $sel = (int)$this->ctx->win->ffi->CbordExec("SendMessageA($h, $msg, 0, 0)");
                if ($sel !== ($this->comboCache[$name] ?? -1)) {
                    $this->comboCache[$name] = $sel;
                    $this->invoke("{$name}_Change");
                }
            }
        }
    }

    public function unload(): void {
        $this->invoke('Form_Unload');
    }

    private function invoke(string $eventName): void {
        $fn = $this->eventMap[$eventName] ?? $eventName;
        if ($fn !== '' && function_exists($fn)) {
            $fn($this->ctx);
        }
    }
}
