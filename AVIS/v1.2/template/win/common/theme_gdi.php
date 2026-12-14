<?php
class AvisThemeGdi {
    public ?FFI $u32 = null;
    public ?FFI $g32 = null;
    public ?FFI $dwm = null;

    public function __construct() {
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

        if (file_exists('C:\Windows\System32\dwmapi.dll')) {
            $this->dwm = FFI::cdef("
                int DwmSetWindowAttribute(void* hwnd, uint32_t dwAttribute, const void* pvAttribute, uint32_t cbAttribute);
            ", 'C:\Windows\System32\dwmapi.dll');
        }
    }

    public function setDwmInt(FFI\CData $pHwnd, int $attr, int $val): void {
        if ($this->dwm === null) return;
        $buf        = $this->dwm->new("int32_t");
        $buf->cdata = $val;
        $this->dwm->DwmSetWindowAttribute($pHwnd, $attr, FFI::addr($buf), 4);
    }

    public function fillRect(FFI\CData $hdc, int $l, int $t, int $r, int $b, FFI\CData $hBrush): void {
        $rc = $this->u32->new("AVIS_RECT");
        $rc->left   = $l;
        $rc->top    = $t;
        $rc->right  = $r;
        $rc->bottom = $b;
        $this->u32->FillRect($hdc, FFI::addr($rc), $hBrush);
    }

    public function frameRect(FFI\CData $hdc, int $l, int $t, int $r, int $b, FFI\CData $hBrush): void {
        $rc = $this->u32->new("AVIS_RECT");
        $rc->left   = $l;
        $rc->top    = $t;
        $rc->right  = $r;
        $rc->bottom = $b;
        $this->u32->FrameRect($hdc, FFI::addr($rc), $hBrush);
    }

    public function drawText(FFI\CData $hdc, string $text, int $l, int $t, int $r, int $b, int $fmt): void {
        $rc = $this->u32->new("AVIS_RECT");
        $rc->left   = $l;
        $rc->top    = $t;
        $rc->right  = $r;
        $rc->bottom = $b;
        $this->u32->DrawTextA($hdc, $text, -1, FFI::addr($rc), $fmt);
    }

    public function blitBox(
        FFI\CData $dstHdc,
        int $x,
        int $y,
        int $w,
        int $h,
        FFI\CData $fillBrush,
        FFI\CData $borderBrush,
        int $textColor,
        string $text,
        int $fmt,
        ?FFI\CData $hFont = null
    ): void {
        if ($w <= 0 || $h <= 0) return;

        $memDc  = $this->g32->CreateCompatibleDC($dstHdc);
        $memBmp = $this->g32->CreateCompatibleBitmap($dstHdc, $w, $h);
        if ($memDc === null || $memBmp === null) return;

        $oldBmp = $this->g32->SelectObject($memDc, $memBmp);

        $this->fillRect($memDc, 0, 0, $w, $h, $fillBrush);
        $this->frameRect($memDc, 0, 0, $w, $h, $borderBrush);

        $this->g32->SetBkMode($memDc, 1);
        if ($hFont !== null) {
            $this->g32->SelectObject($memDc, $hFont);
        }
        $this->g32->SetTextColor($memDc, $textColor);
        $this->drawText($memDc, $text, 0, 0, $w, $h, $fmt);

        $this->g32->BitBlt($dstHdc, $x, $y, $w, $h, $memDc, 0, 0, 0x00CC0020);

        $this->g32->SelectObject($memDc, $oldBmp);
        $this->g32->DeleteObject($memBmp);
        $this->g32->DeleteDC($memDc);
    }
}
