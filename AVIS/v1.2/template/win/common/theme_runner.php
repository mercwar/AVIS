<?php
class AvisThemeRunner {
    private AvisWindowRunner $win;
    private ?FFI $u32 = null;
    private ?FFI $g32 = null;
    private ?FFI\CData $pHwnd = null;
    private array $ctrls = [];

    private ?FFI\CData $hFont = null;
    private ?FFI\CData $brObsidian = null;
    private ?FFI\CData $brCard = null;
    private ?FFI\CData $brHover = null;
    private ?FFI\CData $brGold = null;
    private ?FFI\CData $brRuby = null;

    private string $lastStatusText = '';
    private string $lastBtnSig = '';
    private string $lastWinRect = '';
    private int $tickCounter = 0;

    public function __construct(AvisWindowRunner $win) {
        $this->win = $win;

        $this->u32 = FFI::cdef("
            typedef struct { int32_t left; int32_t top; int32_t right; int32_t bottom; } AVIS_RECT;
            typedef struct { int32_t x; int32_t y; } AVIS_POINT;
            void*    GetDC(void* hWnd);
            int      ReleaseDC(void* hWnd, void* hDC);
            int      FillRect(void* hDC, const AVIS_RECT* lprc, void* hbr);
            int      FrameRect(void* hDC, const AVIS_RECT* lprc, void* hbr);
            int      DrawTextA(void* hdc, const char* lpchText, int cchText, AVIS_RECT* lprc, uint32_t format);
            int      ShowWindow(void* hWnd, int nCmdShow);
            int      InvalidateRect(void* hWnd, const void* lpRect, int bErase);
            int      SetWindowPos(void* hWnd, void* hWndInsertAfter, int X, int Y, int cx, int cy, uint32_t uFlags);
            int      GetWindowTextA(void* hWnd, char* lpString, int nMaxCount);
            int      GetClientRect(void* hWnd, AVIS_RECT* lpRect);
            int      GetCursorPos(AVIS_POINT* lpPoint);
            int      ScreenToClient(void* hWnd, AVIS_POINT* lpPoint);
            int16_t  GetAsyncKeyState(int vKey);
            intptr_t GetWindowLongPtrA(void* hWnd, int nIndex);
            intptr_t SetWindowLongPtrA(void* hWnd, int nIndex, intptr_t dwNewLong);
        ", 'C:\Windows\System32\user32.dll');

        $this->g32 = FFI::cdef("
            void*    CreateSolidBrush(uint32_t color);
            void*    GetStockObject(int i);
            void*    SelectObject(void* hdc, void* h);
            int      DeleteObject(void* ho);
            void*    CreateCompatibleDC(void* hdc);
            int      DeleteDC(void* hdc);
            void*    CreateCompatibleBitmap(void* hdc, int cx, int cy);
            int      BitBlt(void* hdc, int x, int y, int cx, int cy, void* hdcSrc, int x1, int y1, uint32_t rop);
            int      SetBkMode(void* hdc, int mode);
            uint32_t SetTextColor(void* hdc, uint32_t color);
        ", 'C:\Windows\System32\gdi32.dll');
    }

    public function applyBlackglassGold(int $hwnd, array $controlsSpec = [], array $handles = []): void {
        if ($hwnd <= 0) return;
        $this->pHwnd = $this->u32->cast("void*", $hwnd);
        $this->ctrls = [];

        foreach ($controlsSpec as $c) {
            $name = $c['name'] ?? '';
            $h    = (int)($handles[$name] ?? 0);
            if ($name !== '' && $h > 0) {
                $this->ctrls[] = [
                    'name'  => $name,
                    'hwnd'  => $h,
                    'pWnd'  => $this->u32->cast("void*", $h),
                    'class' => strtoupper($c['class'] ?? ''),
                    'text'  => (string)($c['text'] ?? ''),
                    'style' => $c['style'] ?? [],
                    'x'     => (int)($c['x'] ?? 0),
                    'y'     => (int)($c['y'] ?? 0),
                    'w'     => (int)($c['width'] ?? 100),
                    'h'     => (int)($c['height'] ?? 24),
                ];
            }
        }

        // 1. DWM Obsidian Blackglass Titlebar + 24K Gold Border + Gold Title Text
        if (file_exists('C:\Windows\System32\dwmapi.dll')) {
            $dwm = FFI::cdef("
                int DwmSetWindowAttribute(void* hwnd, uint32_t dwAttribute, const void* pvAttribute, uint32_t cbAttribute);
            ", 'C:\Windows\System32\dwmapi.dll');

            $this->dwmSetInt($dwm, $this->pHwnd, 20, 1);          // DWMWA_USE_IMMERSIVE_DARK_MODE
            $this->dwmSetInt($dwm, $this->pHwnd, 35, 0x000D0D12); // Obsidian Blackglass Caption (#120D0D)
            $this->dwmSetInt($dwm, $this->pHwnd, 34, 0x001AD7FF); // 24K Gold Border (#FFD71A)
            $this->dwmSetInt($dwm, $this->pHwnd, 36, 0x004CE6FF); // Fire Gem Gold Caption Text (#FFE64C)
        }

        // 2. Create true 64-bit void* GDI Brushes & Font
        $this->brObsidian = $this->g32->CreateSolidBrush(0x00181114); // Deep Obsidian (#141118)
        $this->brCard     = $this->g32->CreateSolidBrush(0x00261D22); // Smoked Blackglass (#221D26)
        $this->brHover    = $this->g32->CreateSolidBrush(0x00382832); // Warm Smoked Hover (#322838)
        $this->brGold     = $this->g32->CreateSolidBrush(0x001AD7FF); // 24K Gold (#FFD71A)
        $this->brRuby     = $this->g32->CreateSolidBrush(0x002818B8); // Fire Gem Ruby (#B81828)
        $this->hFont      = $this->g32->GetStockObject(17);           // DEFAULT_GUI_FONT

        // 3. Hide raw gray STATIC labels & switch push buttons to BS_OWNERDRAW (0x0B)
        foreach ($this->ctrls as $c) {
            $cls     = $c['class'];
            $isGroup = ($cls === 'BUTTON' && in_array(7, $c['style'], true));

            if (($cls === 'STATIC' && $c['name'] !== 'formCanvas') || $isGroup) {
                $this->u32->ShowWindow($c['pWnd'], 0);
            } elseif ($cls === 'BUTTON') {
                $curStyle = (int)$this->u32->GetWindowLongPtrA($c['pWnd'], -16);
                $newStyle = ($curStyle & ~0x0F) | 0x0B; // BS_OWNERDRAW
                $this->u32->SetWindowLongPtrA($c['pWnd'], -16, $newStyle);
            }
        }

        $this->u32->SetWindowPos($this->pHwnd, null, 0, 0, 0, 0, 0x0027);
        $this->u32->InvalidateRect($this->pHwnd, null, 1);
        $this->paintOverlay(true);
    }

    public function paintOverlay(bool $force = false): void {
        if ($this->pHwnd === null || $this->brObsidian === null) return;

        $pt = $this->u32->new("AVIS_POINT");
        $this->u32->GetCursorPos(FFI::addr($pt));
        $this->u32->ScreenToClient($this->pHwnd, FFI::addr($pt));
        $mx    = (int)$pt->x;
        $my    = (int)$pt->y;
        $lDown = (((int)$this->u32->GetAsyncKeyState(1) & 0x8000) !== 0);

        $rcWin = $this->u32->new("AVIS_RECT");
        $this->u32->GetClientRect($this->pHwnd, FFI::addr($rcWin));
        $winSig = "{$rcWin->right}x{$rcWin->bottom}";

        $btnStates = [];
        $btnSig    = '';
        $statusTxt = '';

        foreach ($this->ctrls as $c) {
            $name = $c['name'];
            if ($name === 'statusLabel') {
                $cBuf = $this->u32->new("char[512]");
                $this->u32->GetWindowTextA($c['pWnd'], $cBuf, 512);
                $statusTxt = FFI::string($cBuf);
            } elseif ($c['class'] === 'BUTTON' && !in_array(7, $c['style'], true)) {
                $hover  = ($mx >= $c['x'] && $mx <= ($c['x'] + $c['w']) && $my >= $c['y'] && $my <= ($c['y'] + $c['h']));
                $pushed = ($hover && $lDown);
                $stCode = $pushed ? 2 : ($hover ? 1 : 0);
                $btnStates[$name] = $stCode;
                $btnSig .= $stCode;
            }
        }

        $this->tickCounter++;
        $periodic = ($this->tickCounter % 45 === 0);

        $chromeDirty = $force || $periodic || ($winSig !== $this->lastWinRect);
        $statusDirty = $chromeDirty || ($statusTxt !== $this->lastStatusText);
        $btnsDirty   = $chromeDirty || ($btnSig !== $this->lastBtnSig);

        if (!$chromeDirty && !$statusDirty && !$btnsDirty) {
            return;
        }

        $this->lastWinRect    = $winSig;
        $this->lastStatusText = $statusTxt;
        $this->lastBtnSig     = $btnSig;

        $hdc = $this->u32->GetDC($this->pHwnd);
        if ($hdc === null) return;

        $this->g32->SetBkMode($hdc, 1);
        if ($this->hFont !== null) {
            $this->g32->SelectObject($hdc, $this->hFont);
        }

        if ($chromeDirty) {
            $winW = max(1020, (int)$rcWin->right);
            $this->fillRect($hdc, 0, 0, $winW, 2, $this->brRuby);
            $this->fillRect($hdc, 0, 2, $winW, 4, $this->brGold);

            foreach ($this->ctrls as $c) {
                $cls     = $c['class'];
                $name    = $c['name'];
                $x       = $c['x'];
                $y       = $c['y'];
                $w       = $c['w'];
                $h       = $c['h'];
                $isGroup = ($cls === 'BUTTON' && in_array(7, $c['style'], true));

                if ($cls === 'STATIC' && $name !== 'formCanvas' && $name !== 'statusLabel') {
                    $this->fillRect($hdc, $x, $y, $x + $w, $y + $h, $this->brObsidian);
                    $this->g32->SetTextColor($hdc, 0x001AD7FF); // 24K Gold
                    $this->drawText($hdc, $c['text'], $x, $y, $x + $w, $y + $h, 0x24);
                } elseif ($isGroup) {
                    $this->frameRect($hdc, $x, $y + 7, $x + $w, $y + $h, $this->brGold);
                    $badgeW = max(72, strlen($c['text']) * 8 + 10);
                    $this->fillRect($hdc, $x + 10, $y, $x + 10 + $badgeW, $y + 16, $this->brObsidian);
                    $this->g32->SetTextColor($hdc, 0x001AD7FF);
                    $this->drawText($hdc, $c['text'], $x + 12, $y, $x + 10 + $badgeW, $y + 16, 0x24);
                }
            }
        }

        if ($statusDirty) {
            foreach ($this->ctrls as $c) {
                if ($c['name'] === 'statusLabel') {
                    $this->blitBox(
                        $hdc, $c['x'], $c['y'], $c['w'], $c['h'],
                        $this->brCard, $this->brGold, 0x004CE6FF,
                        "  " . $statusTxt, 0x24
                    );
                    break;
                }
            }
        }

        if ($btnsDirty) {
            foreach ($this->ctrls as $c) {
if ($c['class'] === 'BUTTON' && !in_array(7, $c['style'], true)) {
$bHdc = $this->u32->GetDC($c['pWnd']);
if ($bHdc !== null) {
$stCode = $btnStates[$c['name']] ?? 0;
$fill   = ($stCode === 2) ? $this->brRuby : (($stCode === 1) ? $this->brHover : $this->brCard);
$this->blitBox(
$bHdc, 0, 0, $c['w'], $c['h'],
$fill, $this->brGold, 0x004CE6FF,
$c['text'], 0x25
);
$this->u32->ReleaseDC($c['pWnd'], $bHdc);
}
}
}
}
$this->u32->ReleaseDC($this->pHwnd, $hdc);
}
private function blitBox(
FFI\CData $dstHdc,
int $x,
int $y,
int $w,
int $h,
FFI\CData $fillBrush,
FFI\CData $borderBrush,
int $textColor,
string $text,
int $fmt
): void {
if ($w <= 0 || $h <= 0) return;
$memDc  = $this->g32->CreateCompatibleDC($dstHdc);
$memBmp = $this->g32->CreateCompatibleBitmap($dstHdc, $w, $h);
if ($memDc === null || $memBmp === null) return;
$oldBmp = $this->g32->SelectObject($memDc, $memBmp);
$this->fillRect($memDc, 0, 0, $w, $h, $fillBrush);
$this->frameRect($memDc, 0, 0, $w, $h, $borderBrush);
$this->g32->SetBkMode($memDc, 1);
if ($this->hFont !== null) {
$this->g32->SelectObject($memDc, $this->hFont);
}
$this->g32->SetTextColor($memDc, $textColor);
$this->drawText($memDc, $text, 0, 0, $w, $h, $fmt);
$this->g32->BitBlt($dstHdc, $x, $y, $w, $h, $memDc, 0, 0, 0x00CC0020);
$this->g32->SelectObject($memDc, $oldBmp);
$this->g32->DeleteObject($memBmp);
$this->g32->DeleteDC($memDc);
}
private function fillRect(FFI\CData $hdc, int $l, int $t, int $r, int $b, FFI\CData $hBrush): void {
$rc = $this->u32->new("AVIS_RECT");
$rc->left   = $l;
$rc->top    = $t;
$rc->right  = $r;
$rc->bottom = $b;
$this->u32->FillRect($hdc, FFI::addr($rc), $hBrush);
}
private function frameRect(FFI\CData $hdc, int $l, int $t, int $r, int $b, FFI\CData $hBrush): void {
$rc = $this->u32->new("AVIS_RECT");
$rc->left   = $l;
$rc->top    = $t;
$rc->right  = $r;
$rc->bottom = $b;
$this->u32->FrameRect($hdc, FFI::addr($rc), $hBrush);
}
private function drawText(FFI\CData $hdc, string $text, int $l, int $t, int $r, int $b, int $fmt): void {
$rc = $this->u32->new("AVIS_RECT");
$rc->left   = $l;
$rc->top    = $t;
$rc->right  = $r;
$rc->bottom = $b;
$this->u32->DrawTextA($hdc, $text, -1, FFI::addr($rc), $fmt);
}
private function dwmSetInt(FFI $dwm, FFI\CData $hwnd, int $attr, int $val): void {
$buf        = $dwm->new("int32_t");
$buf->cdata = $val;
$dwm->DwmSetWindowAttribute($hwnd, $attr, FFI::addr($buf), 4);
}
}