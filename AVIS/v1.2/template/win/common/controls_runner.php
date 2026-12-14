<?php
class AvisControlsRunner {
    private AvisWindowRunner $win;
    public array $handles = []; // Map: control name/id => HWND

    public function __construct(AvisWindowRunner $win) {
        $this->win = $win;
    }

    public function buildAll(array $controlsSpec): array {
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
