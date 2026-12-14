<?php
require_once __DIR__ . '\theme_gdi.php';

class AvisThemeRunner {
    private AvisWindowRunner $win;
    private AvisThemeGdi $gdi;
    private ?FFI\CData $pHwnd = null;
    private array $ctrls = [];

    private ?FFI\CData $hFont = null;
    private ?FFI\CData $brObsidian = null;
    private ?FFI\CData $brCard = null;
    private ?FFI\CData $brHover = null;
    private ?FFI\CData $brGold = null;
    private ?FFI\CData $brRuby = null;
    private ?FFI\CData $brLightGray = null;

    private string $lastStatusText = '';
    private string $lastBtnSig = '';
    private string $lastWinRect = '';
    private int $tickCounter = 0;

    public function __construct(AvisWindowRunner $win) {
        $this->win = $win;
        $this->gdi = new AvisThemeGdi();
    }

    public function applyBlackglassGold(int $hwnd, array $controlsSpec = [], array $handles = []): void {
        if ($hwnd <= 0) return;
        $u32 = $this->gdi->u32;
        $g32 = $this->gdi->g32;

        $this->pHwnd = $u32->cast("void*", $hwnd);
        $this->ctrls = [];

        foreach ($controlsSpec as $c) {
            $name = $c['name'] ?? '';
            $h    = (int)($handles[$name] ?? 0);
            if ($name !== '' && $h > 0) {
                $this->ctrls[] = [
                    'name'  => $name,
                    'hwnd'  => $h,
                    'pWnd'  => $u32->cast("void*", $h),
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
        $this->gdi->setDwmInt($this->pHwnd, 20, 1);          // DWMWA_USE_IMMERSIVE_DARK_MODE
        $this->gdi->setDwmInt($this->pHwnd, 35, 0x000D0D12); // Obsidian Blackglass Caption (#120D0D)
        $this->gdi->setDwmInt($this->pHwnd, 34, 0x001AD7FF); // 24K Gold Border (#FFD71A)
        $this->gdi->setDwmInt($this->pHwnd, 36, 0x004CE6FF); // Fire Gem Gold Caption Text (#FFE64C)

        // 2. Create 64-bit GDI Brushes & Font
        $this->brObsidian  = $g32->CreateSolidBrush(0x00181114); // Deep Obsidian (#141118)
        $this->brCard      = $g32->CreateSolidBrush(0x00261D22); // Smoked Blackglass (#221D26)
        $this->brHover     = $g32->CreateSolidBrush(0x00382832); // Warm Smoked Hover (#322838)
        $this->brGold      = $g32->CreateSolidBrush(0x001AD7FF); // 24K Gold (#FFD71A)
        $this->brRuby      = $g32->CreateSolidBrush(0x002818B8); // Fire Gem Ruby (#B81828)
        $this->brLightGray = $g32->CreateSolidBrush(0x00EAE4E2); // Light Gray (#E2E4EA)
        $this->hFont       = $g32->GetStockObject(17);           // DEFAULT_GUI_FONT

        // 3. Hide raw gray STATIC labels & switch push buttons to BS_OWNERDRAW (0x0B)
        foreach ($this->ctrls as $c) {
            $cls     = $c['class'];
            $isGroup = ($cls === 'BUTTON' && in_array(7, $c['style'], true));

            if (($cls === 'STATIC' && $c['name'] !== 'formCanvas') || $isGroup) {
                $u32->ShowWindow($c['pWnd'], 0);
            } elseif ($cls === 'BUTTON') {
                $curStyle = (int)$u32->GetWindowLongPtrA($c['pWnd'], -16);
                $newStyle = ($curStyle & ~0x0F) | 0x0B; // BS_OWNERDRAW
                $u32->SetWindowLongPtrA($c['pWnd'], -16, $newStyle);
            }
        }

        $u32->SetWindowPos($this->pHwnd, null, 0, 0, 0, 0, 0x0027);
        $u32->InvalidateRect($this->pHwnd, null, 1);
        $this->paintOverlay(true);
    }

    public function paintOverlay(bool $force = false): void {
        if ($this->pHwnd === null || $this->brObsidian === null) return;
        $u32 = $this->gdi->u32;
        $g32 = $this->gdi->g32;

        $pt = $u32->new("AVIS_POINT");
        $u32->GetCursorPos(FFI::addr($pt));
        $u32->ScreenToClient($this->pHwnd, FFI::addr($pt));
        $mx    = (int)$pt->x;
        $my    = (int)$pt->y;
        $lDown = (((int)$u32->GetAsyncKeyState(1) & 0x8000) !== 0);

        $rcWin = $u32->new("AVIS_RECT");
        $u32->GetClientRect($this->pHwnd, FFI::addr($rcWin));
        $winSig = "{$rcWin->right}x{$rcWin->bottom}";

        $btnStates = [];
        $btnSig    = '';
        $statusTxt = '';

        foreach ($this->ctrls as $c) {
            $name = $c['name'];
            if ($name === 'statusLabel') {
                $cBuf = $u32->new("char[512]");
                $u32->GetWindowTextA($c['pWnd'], $cBuf, 512);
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

        $hdc = $u32->GetDC($this->pHwnd);
        if ($hdc === null) return;

        $g32->SetBkMode($hdc, 1);
        if ($this->hFont !== null) {
            $g32->SelectObject($hdc, $this->hFont);
        }

        if ($chromeDirty) {
            $winW = max(1020, (int)$rcWin->right);
            $this->gdi->fillRect($hdc, 0, 0, $winW, 2, $this->brRuby);
            $this->gdi->fillRect($hdc, 0, 2, $winW, 4, $this->brGold);

            foreach ($this->ctrls as $c) {
                $cls     = $c['class'];
                $name    = $c['name'];
                $x       = $c['x'];
                $y       = $c['y'];
                $w       = $c['w'];
                $h       = $c['h'];
                $isGroup = ($cls === 'BUTTON' && in_array(7, $c['style'], true));

                if ($cls === 'STATIC' && $name !== 'formCanvas' && $name !== 'statusLabel') {
                    $this->gdi->fillRect($hdc, $x, $y, $x + $w, $y + $h, $this->brObsidian);
                    $g32->SetTextColor($hdc, 0x001AD7FF);
                    $this->gdi->drawText($hdc, $c['text'], $x, $y, $x + $w, $y + $h, 0x24);
                } elseif ($isGroup) {
                    $this->gdi->frameRect($hdc, $x, $y + 7, $x + $w, $y + $h, $this->brGold);
                    $badgeW = max(72, strlen($c['text']) * 8 + 10);
                    $this->gdi->fillRect($hdc, $x + 10, $y, $x + 10 + $badgeW, $y + 16, $this->brObsidian);
                    $g32->SetTextColor($hdc, 0x001AD7FF);
                    $this->gdi->drawText($hdc, $c['text'], $x + 12, $y, $x + 10 + $badgeW, $y + 16, 0x24);
                } elseif ($cls === 'EDIT') {
                    $this->gdi->frameRect($hdc, $x - 1, $y - 1, $x + $w + 1, $y + $h + 1, $this->brGold);
                    $eHdc = $u32->GetDC($c['pWnd']);
                    if ($eHdc !== null) {
                        $this->gdi->frameRect($eHdc, 0, 0, $w, $h, $this->brLightGray);
                        $u32->ReleaseDC($c['pWnd'], $eHdc);
                    }
                }
            }
        }

        if ($statusDirty) {
            foreach ($this->ctrls as $c) {
                if ($c['name'] === 'statusLabel') {
                    $this->gdi->blitBox(
                        $hdc, $c['x'], $c['y'], $c['w'], $c['h'],
                        $this->brCard, $this->brGold, 0x004CE6FF,
                        "  " . $statusTxt, 0x24, $this->hFont
                    );
                    break;
                }
            }
        }

        if ($btnsDirty) {
            foreach ($this->ctrls as $c) {
                if ($c['class'] === 'BUTTON' && !in_array(7, $c['style'], true)) {
                    $bHdc = $u32->GetDC($c['pWnd']);
                    if ($bHdc !== null) {
                        $stCode = $btnStates[$c['name']] ?? 0;
                        $fill   = ($stCode === 2) ? $this->brRuby : (($stCode === 1) ? $this->brHover : $this->brCard);
                        $this->gdi->blitBox(
                            $bHdc, 0, 0, $c['w'], $c['h'],
                            $fill, $this->brGold, 0x004CE6FF,
                            $c['text'], 0x25, $this->hFont
                        );
                        $u32->ReleaseDC($c['pWnd'], $bHdc);
                    }
                }
            }
        }

        $u32->ReleaseDC($this->pHwnd, $hdc);
    }
}
