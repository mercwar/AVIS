<?php
class AvisDesignerCanvas {
    private AvisDesignerState $st;
    private AvisDesignerInspector $inspector;

    private bool $dragging = false;
    private bool $resizing = false;
    private int $dragOffsetX = 0;
    private int $dragOffsetY = 0;
    private float $lastClickTime = 0.0;
    private int $lastClickId = 0;

    public function __construct(AvisDesignerState $st, AvisDesignerInspector $inspector) {
        $this->st        = $st;
        $this->inspector = $inspector;
    }

    public function spawnControl(
        string $cls,
        string $text,
        int $x,
        int $y,
        int $w,
        int $h,
        int $style,
        ?string $customName = null
    ): int {
        $id   = $this->st->nextCtrlId++;
        $name = $customName ?? (strtolower($cls) . '_' . $id);
        $esc  = str_replace(['\\', '"'], ['\\\\', '\"'], $text);

        $hCtrl = (int)$this->st->win->ffi->CbordExec(
            "CreateWindowExA(0, \"$cls\", \"$esc\", $style, $x, $y, $w, $h, {$this->st->win->hwnd}, $id, {$this->st->win->hInst}, 0)"
        );
        if ($hCtrl <= 0) {
            return 0;
        }
if ($this->st->hUiFont > 0) {
    $this->st->win->ffi->CbordExec("SendMessageA($hCtrl, 0x0030, {$this->st->hUiFont}, 1)");
}

        $this->st->win->ffi->CbordExec("SetWindowPos($hCtrl, 0, $x, $y, $w, $h, 0x0040)");

        $record = [
            'id'    => $id,
            'hwnd'  => $hCtrl,
            'class' => $cls,
            'name'  => $name,
            'text'  => $text,
            'style' => $style,
            'x'     => $x,
            'y'     => $y,
            'w'     => $w,
            'h'     => $h,
        ];

        $this->st->putRecord($id, $record);
        $this->st->controlIds[] = $id;
        $this->inspector->selectControl($id);
        $this->st->setStatus("Added {$cls} ({$name}) [ID={$id}] — Double-click to edit code");
        return $id;
    }

    public function deleteSelected(): void {
        $id = $this->st->selectedId;
        if ($id <= 0) return;

        $rec = $this->st->getRecord($id);
        if ($rec) {
            $hCtrl = (int)$rec['hwnd'];
            if ($hCtrl > 0) {
                $this->st->win->ffi->CbordExec("DestroyWindow($hCtrl)");
            }
        }

        $this->st->removeRecord($id);
        $this->st->setStatus("Deleted control ID={$id}");
        $this->st->selectedId = 0;
    }

    public function pollMouse(?callable $onDoubleClick = null): void {
        $lDown = (((int)$this->st->win->ffi->CbordExec("GetAsyncKeyState(1)") & 0x8000) !== 0);
        $shift = (((int)$this->st->win->ffi->CbordExec("GetAsyncKeyState(16)") & 0x8000) !== 0);

        if (!$lDown) {
            if ($this->dragging || $this->resizing) {
                $this->dragging = false;
                $this->resizing = false;
                if ($this->st->selectedId > 0) {
                    $this->inspector->selectControl($this->st->selectedId);
                }
            }
            return;
        }

        $pt    = $this->st->win->ffi->new("int32_t[2]");
        $ptPtr = (int)$this->st->win->ffi->cast("intptr_t", FFI::addr($pt))->cdata;
        $this->st->win->ffi->CbordExec("GetCursorPos($ptPtr)");
        $this->st->win->ffi->CbordExec("ScreenToClient({$this->st->win->hwnd}, $ptPtr)");
        $mx = (int)$pt[0];
        $my = (int)$pt[1];

        if (($this->dragging || $this->resizing) && $this->st->selectedId > 0) {
            $rec = $this->st->getRecord($this->st->selectedId);
            if (!$rec) return;

            if ($this->resizing) {
                $rec['w'] = max(20, $mx - $rec['x']);
                $rec['h'] = max(18, $my - $rec['y']);
            } else {
                $nx = max($this->st->canvasX, min($this->st->canvasX + $this->st->canvasW - $rec['w'], $mx - $this->dragOffsetX));
                $ny = max($this->st->canvasY, min($this->st->canvasY + $this->st->canvasH - $rec['h'], $my - $this->dragOffsetY));
                $rec['x'] = (int)(round($nx / 4) * 4);
                $rec['y'] = (int)(round($ny / 4) * 4);
            }

            $this->st->win->ffi->CbordExec("MoveWindow({$rec['hwnd']}, {$rec['x']}, {$rec['y']}, {$rec['w']}, {$rec['h']}, 1)");
            $this->st->putRecord($this->st->selectedId, $rec);
            return;
        }

        if ($mx < $this->st->canvasX || $mx > ($this->st->canvasX + $this->st->canvasW) ||
            $my < $this->st->canvasY || $my > ($this->st->canvasY + $this->st->canvasH)) {
            return;
        }

        for ($i = count($this->st->controlIds) - 1; $i >= 0; $i--) {
            $cid = $this->st->controlIds[$i];
            $rec = $this->st->getRecord($cid);
            if (!$rec) continue;

            if ($mx >= $rec['x'] && $mx <= ($rec['x'] + $rec['w']) &&
                $my >= $rec['y'] && $my <= ($rec['y'] + $rec['h'])) {

                $now = microtime(true);
                if ($cid === $this->lastClickId && ($now - $this->lastClickTime) < 0.40) {
                    $this->lastClickTime = 0.0;
                    $this->dragging = false;
                    $this->resizing = false;
                    if ($onDoubleClick !== null) {
                        $onDoubleClick($rec);
                    }
                    return;
                }

                $this->lastClickId   = $cid;
                $this->lastClickTime = $now;
                $this->inspector->selectControl($cid);
                $this->dragOffsetX = $mx - $rec['x'];
                $this->dragOffsetY = $my - $rec['y'];
                $this->resizing    = $shift;
                $this->dragging    = !$shift;
                break;
            }
        }
    }
}
