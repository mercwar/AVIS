<?php
class AvisWindowRunner {
    public FFI $ffi;
    public int $hInst = 0;
    public int $hwnd = 0;
    public string $className = '';
    private array $buffers = [];

    public function __construct(FFI $ffi) {
        $this->ffi = $ffi;
        $this->hInst = (int)$ffi->CbordExec('GetModuleHandleA(0)');

        // Initialize Win32 Common Controls (ICC_PROGRESS_CLASS = 0x20)
        $this->ffi->CbordExec('LoadLibraryA("comctl32.dll")');
        $icc    = $this->ffi->new("uint32_t[2]");
        $icc[0] = 8;
        $icc[1] = 0x20;
        $iccPtr = (int)$this->ffi->cast("intptr_t", FFI::addr($icc))->cdata;
        $this->ffi->CbordExec("InitCommonControlsEx($iccPtr)");
    }


    public function resolveConst(string|array|int $names, int $fallback = 0): int {
        static $fallbacks = [
            'WS_VISIBLE'          => 0x10000000,
            'WS_OVERLAPPEDWINDOW' => 0x00CF0000,
            'WS_CHILD'            => 0x40000000,
            'WS_VSCROLL'          => 0x00200000,
            'WS_HSCROLL'          => 0x00100000,
            'WS_EX_CLIENTEDGE'    => 0x00000200,
            'CBS_DROPDOWNLIST'    => 0x00000003,
            'ES_MULTILINE'        => 0x00000004,
            'ES_READONLY'         => 0x00000800,
            'BS_PUSHBUTTON'       => 0x00000000,
            'CS_HREDRAW'          => 0x0002,
            'CS_VREDRAW'          => 0x0001,
            'COLOR_WINDOW'        => 5,
            'SW_SHOW'             => 5,
            'PM_REMOVE'           => 1,
            'IDC_ARROW'           => 32512,
            'CB_ADDSTRING'        => 0x0143,
            'CB_SETCURSEL'        => 0x014E,
            'CB_GETCURSEL'        => 0x0147,
            'BM_GETSTATE'         => 0x00F2,
            'BST_PUSHED'          => 0x0004,
        ];

        if (is_int($names)) return $names;
        $list = is_array($names) ? $names : [$names];
        $mask = 0;

        foreach ($list as $n) {
            if (is_int($n)) { $mask |= $n; continue; }
            if (is_numeric($n)) { $mask |= intval($n, 0); continue; }
            $out = $this->ffi->new("intptr_t");
            $fb  = $fallbacks[$n] ?? $fallback;
            $val = $this->ffi->CbordGetConst($n, FFI::addr($out)) ? (int)$out->cdata : $fb;
            $mask |= $val;
        }
        return $mask;
    }
    public function registerClass(array $clsSpec): void {
        $this->className = $clsSpec['name'] ?? 'AVIS_COMMON_WIN';
        $style   = $this->resolveConst($clsSpec['style'] ?? ['CS_HREDRAW', 'CS_VREDRAW']);
        $idc     = $this->resolveConst($clsSpec['cursor'] ?? 'IDC_ARROW', 32512);

        $bgSpec = $clsSpec['background'] ?? 'COLOR_WINDOW';
        if (is_string($bgSpec) && str_starts_with(strtolower($bgSpec), '0x')) {
            $hBrush = (int)$this->ffi->CbordExec("CreateSolidBrush($bgSpec)");
        } else {
            $bgColor = $this->resolveConst($bgSpec, 5);
            $hBrush  = $bgColor + 1;
        }

        $procMod  = $clsSpec['wndProc']['module'] ?? 'user32.dll';
        $procSym  = $clsSpec['wndProc']['symbol'] ?? 'DefWindowProcA';
        $hMod     = (int)$this->ffi->CbordExec('GetModuleHandleA("' . addslashes($procMod) . '")');
        $pWndProc = (int)$this->ffi->CbordExec('GetProcAddress(' . $hMod . ', "' . addslashes($procSym) . '")');
        $hCursor  = (int)$this->ffi->CbordExec("LoadCursorA(0, $idc)");

        $raw = $this->className . "\0";
        $clsBuf = $this->ffi->new("char[" . strlen($raw) . "]");
        FFI::memcpy($clsBuf, $raw, strlen($raw));
        $this->buffers[] = $clsBuf;
        $clsPtr = (int)$this->ffi->cast("intptr_t", FFI::addr($clsBuf))->cdata;

        $wcx = $this->ffi->new("uint8_t[80]");
        $this->buffers[] = $wcx;
        $wcxPtr = (int)$this->ffi->cast("intptr_t", FFI::addr($wcx))->cdata;

        $this->ffi->cast("uint32_t*", FFI::addr($wcx[0]))[0]  = 80;
        $this->ffi->cast("uint32_t*", FFI::addr($wcx[4]))[0]  = $style;
        $this->ffi->cast("intptr_t*", FFI::addr($wcx[8]))[0]  = $pWndProc;
        $this->ffi->cast("intptr_t*", FFI::addr($wcx[24]))[0] = $this->hInst;
        $this->ffi->cast("intptr_t*", FFI::addr($wcx[40]))[0] = $hCursor;
        $this->ffi->cast("intptr_t*", FFI::addr($wcx[48]))[0] = $hBrush;
        $this->ffi->cast("intptr_t*", FFI::addr($wcx[64]))[0] = $clsPtr;

        $this->ffi->CbordExec("RegisterClassExA($wcxPtr)");
    }

    public function createWindow(array $winSpec): int {
        $exStyle = $this->resolveConst($winSpec['exStyle'] ?? []);
        $style   = $this->resolveConst($winSpec['style'] ?? ['WS_VISIBLE', 'WS_OVERLAPPEDWINDOW']);
        $title   = addslashes($winSpec['title'] ?? 'AVIS Common Window');
        $x       = (int)($winSpec['x'] ?? 200);
        $y       = (int)($winSpec['y'] ?? 150);
        $w       = (int)($winSpec['width'] ?? 680);
        $h       = (int)($winSpec['height'] ?? 520);
        $swShow  = $this->resolveConst($winSpec['show'] ?? 'SW_SHOW', 5);

        $this->hwnd = (int)$this->ffi->CbordExec(
            "CreateWindowExA($exStyle, \"{$this->className}\", \"$title\", $style, $x, $y, $w, $h, 0, 0, {$this->hInst}, 0)"
        );

        if ($this->hwnd > 0) {
            $this->ffi->CbordExec("ShowWindow({$this->hwnd}, $swShow)");
            $this->ffi->CbordExec("UpdateWindow({$this->hwnd})");
        }
        return $this->hwnd;
    }

    public function runLoop(array $loopSpec, callable $onTick): void {
        $pmRemove = $this->resolveConst($loopSpec['peekFlag'] ?? 'PM_REMOVE', 1);
        $sleepMs  = (int)($loopSpec['sleepMs'] ?? 15);

        $msgBuf = $this->ffi->new("uint8_t[48]");
        $msgPtr = (int)$this->ffi->cast("intptr_t", FFI::addr($msgBuf))->cdata;

        while ($this->hwnd > 0 && $this->ffi->CbordExec("IsWindow({$this->hwnd})") > 0) {
            while ($this->ffi->CbordExec("PeekMessageA($msgPtr, 0, 0, 0, $pmRemove)") > 0) {
                $this->ffi->CbordExec("TranslateMessage($msgPtr)");
                $this->ffi->CbordExec("DispatchMessageA($msgPtr)");
            }
            $onTick();
            $this->ffi->CbordExec("Sleep($sleepMs)");
        }
    }

    public function cleanup(): void {
        if ($this->className !== '') {
            $this->ffi->CbordExec("UnregisterClassA(\"{$this->className}\", {$this->hInst})");
        }
    }
}
