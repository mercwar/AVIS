<?php
// Reusable OCX-style control module (compile via: -c "test_ctrl.avis" -o "test_ctrl.bin")
return new class {
    public int $hwnd = 0;
    public int $id   = 0;
    private int $clicks = 0;

    public function mount($u32, $k32, $toWide, $parentHwnd, int $x, int $y, int $w, int $h, int $id, string $label = 'AVIS .bin Control'): int {
        $this->id = $id;
        $hInst = $k32->GetModuleHandleW(null);

        // WS_CHILD (0x40000000) | WS_VISIBLE (0x10000000) | BS_PUSHBUTTON (0x0) = 0x50000000
        $this->hwnd = $u32->CreateWindowExW(
            0,
            $toWide('BUTTON'),
            $toWide($label),
            0x50000000,
            $x, $y, $w, $h,
            $parentHwnd,
            FFI::cast('void*', $id),
            $hInst,
            null
        );

        return $this->hwnd ? 1 : 0;
    }

    public function onCommand($u32, $toWide, int $notifyCode): void {
        if ($notifyCode === 0 && $this->hwnd) { // BN_CLICKED = 0
            $this->clicks++;
            $newText = "Clicked {$this->clicks}x (.bin OCX Active)";
            $u32->SetWindowTextW($this->hwnd, $toWide($newText));
            $u32->MessageBoxW(
                null,
                $toWide("Mounted .bin control (ID {$this->id}) handled click #{$this->clicks}!"),
                $toWide("AVIS .bin Control Event"),
                64
            );
        }
    }
};
