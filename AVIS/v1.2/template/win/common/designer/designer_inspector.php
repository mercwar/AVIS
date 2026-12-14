<?php
class AvisDesignerInspector {
    private AvisDesignerState $st;

    public function __construct(AvisDesignerState $st) {
        $this->st = $st;
    }

    public function selectControl(int $id): void {
        $this->st->selectedId = $id;
        $rec = $this->st->getRecord($id);
        if (!$rec) return;

        $this->st->setCtrlText('propName', (string)$rec['name']);
        $this->st->setCtrlText('propText', (string)$rec['text']);
        $this->st->setCtrlText('propX',    (string)($rec['x'] - $this->st->canvasX));
        $this->st->setCtrlText('propY',    (string)($rec['y'] - $this->st->canvasY));
        $this->st->setCtrlText('propW',    (string)$rec['w']);
        $this->st->setCtrlText('propH',    (string)$rec['h']);

        $relX = $rec['x'] - $this->st->canvasX;
        $relY = $rec['y'] - $this->st->canvasY;
        $this->st->setStatus("Selected: {$rec['name']} ({$rec['class']}) @ ({$relX}, {$relY}) [{$rec['w']}x{$rec['h']}]");
    }

    public function applyProperties(): void {
        $id = $this->st->selectedId;
        if ($id <= 0) return;

        $rec = $this->st->getRecord($id);
        if (!$rec) return;

        $newName = trim($this->st->getCtrlText('propName')) ?: $rec['name'];
        $newText = $this->st->getCtrlText('propText');
        $relX    = max(0, (int)$this->st->getCtrlText('propX'));
        $relY    = max(0, (int)$this->st->getCtrlText('propY'));
        $newW    = max(16, (int)$this->st->getCtrlText('propW'));
        $newH    = max(16, (int)$this->st->getCtrlText('propH'));

        $absX = $this->st->canvasX + $relX;
        $absY = $this->st->canvasY + $relY;

        $rec['name'] = $newName;
        $rec['text'] = $newText;
        $rec['x']    = $absX;
        $rec['y']    = $absY;
        $rec['w']    = $newW;
        $rec['h']    = $newH;

        $hCtrl = (int)$rec['hwnd'];
        $esc   = str_replace(['\\', '"'], ['\\\\', '\"'], $newText);
        $this->st->win->ffi->CbordExec("SetWindowTextA($hCtrl, \"$esc\")");
        $this->st->win->ffi->CbordExec("MoveWindow($hCtrl, $absX, $absY, $newW, $newH, 1)");

        $this->st->putRecord($id, $rec);
        $this->st->setStatus("Updated {$newName} -> ({$relX}, {$relY}) [{$newW}x{$newH}]");
    }
}
