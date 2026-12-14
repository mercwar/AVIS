<?php
class AvisControlsRunner {
    private AvisWindowRunner $win;
    public array $handles = []; // Map: control name/id => HWND
    public int $hUiFont = 0;

    public function __construct(AvisWindowRunner $win) {
        $this->win = $win;
    }

    public function buildAll(array $controlsSpec): array {
        if ($this->hUiFont <= 0) {
            $this->hUiFont = (int)$this->win->ffi->CbordExec(
                'CreateFontA(-15, 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 5, 0, "Segoe UI")'
            );
            if ($this->hUiFont <= 0) {
                $this->hUiFont = (int)$this->win->ffi->CbordExec('GetStockObject(17)'); // DEFAULT_GUI_FONT
            }
        }

        foreach ($controlsSpec as $ctrl) {
            $id      = (int)($ctrl['id'] ?? 0);
            $name    = $ctrl['name'] ?? ("ctrl_" . $id);
            $cls     = addslashes($ctrl['class'] ?? 'STATIC');
            $text    = addslashes($ctrl['text'] ?? '');
            $exStyle = $this->win->resolveConst($ctrl['exStyle'] ?? []);
            $style   = $this->win->resolveConst($ctrl['style'] ?? ['WS_CHILD', 'WS_VISIBLE']);
            $x       = (int)($ctrl['x'] ?? 0);
            $y       = (int)($ctrl['y'] ?? 0);
            $w       = (int)($ctrl['width'] ?? 100);
            $h       = (int)($ctrl['height'] ?? 24);

            $hCtrl = (int)$this->win->ffi->CbordExec(
                "CreateWindowExA($exStyle, \"$cls\", \"$text\", $style, $x, $y, $w, $h, {$this->win->hwnd}, $id, {$this->win->hInst}, 0)"
            );

            if ($hCtrl > 0 && $this->hUiFont > 0) {
                $this->win->ffi->CbordExec("SendMessageA($hCtrl, 0x0030, {$this->hUiFont}, 1)"); // WM_SETFONT
            }

            $this->handles[$name] = $hCtrl;
            if ($id > 0) {
                $this->handles[(string)$id] = $hCtrl;
            }
        }
        return $this->handles;
    }

    public function get(string|int $key): int {
        return $this->handles[(string)$key] ?? 0;
    }
}
