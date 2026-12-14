<?php
class AvisDesignerScintilla {
    private AvisDesignerState $st;
    private ?FFI $richFfi = null;
    private ?FFI $u32 = null;
    private ?FFI $u32Str = null;
    public int $hwnd = 0;

    public function __construct(AvisDesignerState $st) {
        $this->st = $st;

        $extDir  = realpath(__DIR__ . '\..\..\..\..\ext') ?: '';
        $richDll = ($extDir !== '' && file_exists($extDir . '\avis_rich.dll')) ? ($extDir . '\avis_rich.dll') : 'avis_rich.dll';
        $this->richFfi = FFI::cdef("
            int      AvisRich_IsReady(void);
            intptr_t AvisRich_CreateW(intptr_t parentHwnd, int controlId, int x, int y, int width, int height, const uint16_t* wLexerName);
            int      AvisRich_SetLexerW(intptr_t hSci, const uint16_t* wLexerName);
            int      AvisRich_ApplyDarkTheme(intptr_t hSci, int fontSizePt, int showLineNumbers);
            int      AvisRich_SetTextW(intptr_t hSci, const uint16_t* wText);
            int      AvisRich_AppendTextW(intptr_t hSci, const uint16_t* wText);
            int      AvisRich_GetTextW(intptr_t hSci, uint16_t* outBuf, int maxChars);
            int      AvisRich_Clear(intptr_t hSci);
            int      AvisRich_SetReadOnly(intptr_t hSci, int readOnly);
            int      AvisRich_Resize(intptr_t hSci, int x, int y, int width, int height);
        ", $richDll);

        $this->u32 = FFI::cdef("
            intptr_t FindWindowExA(intptr_t hWndParent, intptr_t hWndChildAfter, const char* lpszClass, const char* lpszWindow);
            intptr_t SendMessageA(intptr_t hWnd, uint32_t Msg, uintptr_t wParam, intptr_t lParam);
        ", 'C:\Windows\System32\user32.dll');

        $this->u32Str = FFI::cdef("
            intptr_t SendMessageA(intptr_t hWnd, uint32_t Msg, uintptr_t wParam, const char* lParam);
        ", 'C:\Windows\System32\user32.dll');
    }

    public function create(int $parentHwnd, int $x, int $y, int $w, int $h, int $ctrlId = 903): int {
        if ($this->richFfi === null || $this->richFfi->AvisRich_IsReady() == 0) {
            return 0;
        }

        $realParent = (int)$this->u32->FindWindowExA(0, 0, "AVIS_VB_CODE_WIN", null);
        if ($realParent === 0) {
            $realParent = $parentHwnd;
        }

        $wLexer     = $this->utf8ToWide("hypertext");
        $this->hwnd = (int)$this->richFfi->AvisRich_CreateW($realParent, $ctrlId, $x, $y, $w, $h, $wLexer);

        if ($this->hwnd !== 0) {
            $this->richFfi->AvisRich_SetLexerW($this->hwnd, $wLexer);
            $this->richFfi->AvisRich_ApplyDarkTheme($this->hwnd, 11, 1);
            $this->applyPhpSyntaxColors();
        }

        return $this->hwnd;
    }

    private function applyPhpSyntaxColors(): void {
        if ($this->hwnd === 0) return;
        $bg = 0x00181114; // Obsidian Blackglass (#141118)

        $this->u32->SendMessageA($this->hwnd, 2052, 32, $bg);
        $this->u32->SendMessageA($this->hwnd, 2051, 32, 0x00E8F2FF);
        $this->u32->SendMessageA($this->hwnd, 2052, 33, 0x00241B20);
        $this->u32->SendMessageA($this->hwnd, 2051, 33, 0x001AD7FF);
        $this->u32->SendMessageA($this->hwnd, 2096, 1, 0);
        $this->u32->SendMessageA($this->hwnd, 2098, 0x00261C22, 0);
        $this->u32->SendMessageA($this->hwnd, 2069, 0x001AD7FF, 0);
        $this->u32->SendMessageA($this->hwnd, 2068, 1, 0x002818B8);

        // Register PHP keywords (keyword set 4 in Lexilla hypertext lexer)
        $phpKeywords = "function return if else elseif while for foreach switch case default break continue class public private protected static void int string bool array float mixed object null true false echo print require require_once include include_once new use namespace try catch throw";
        $this->u32Str->SendMessageA($this->hwnd, 4005, 4, $phpKeywords); // SCI_SETKEYWORDS(4)

        $styles = [
            18  => [0x003C64FF, true],  // <?php tag
            118 => [0x00E8F2FF, false], // Default PHP code
            119 => [0x005CE8FF, false], // Double-quoted strings
            120 => [0x005CE8FF, false], // Single-quoted strings
            121 => [0x00485CFF, true],  // PHP Keywords (function, void, return)
            122 => [0x008CE68C, false], // Numbers
            123 => [0x001AD7FF, true],  // Variables ($ctx) in 24K Gold
            124 => [0x008E8088, false], // Block comments
            125 => [0x008E8088, false], // Line comments
            126 => [0x001AD7FF, true],  // Variables inside strings
            127 => [0x0038D4FF, false], // Operators (->, (), {}, ;)
        ];

        foreach ($styles as $id => [$fg, $bold]) {
            $this->u32->SendMessageA($this->hwnd, 2051, $id, $fg);
            $this->u32->SendMessageA($this->hwnd, 2052, $id, $bg);
            $this->u32->SendMessageA($this->hwnd, 2053, $id, $bold ? 1 : 0);
        }

        $this->u32->SendMessageA($this->hwnd, 4003, 0, -1); // SCI_COLOURISE(0, -1)
    }

    public function prettyPrintPhp(string $code): string {
        $code = str_replace(["\r\n", "\r"], "\n", trim($code));
        if ($code === '') {
            return "<?php\r\n";
        }
        if (!str_starts_with($code, '<?php')) {
            $code = "<?php\n" . $code;
        }

        $tokens  = token_get_all($code);
        $rebuilt = '';
        foreach ($tokens as $tok) {
            if (is_string($tok)) {
                if ($tok === '{') {
                    $rebuilt = rtrim($rebuilt) . " {\n";
                } elseif ($tok === '}') {
                    $rebuilt = rtrim($rebuilt) . "\n}\n";
                } elseif ($tok === ';') {
                    $rebuilt .= ";\n";
                } else {
                    $rebuilt .= $tok;
                }
            } else {
                [$id, $val] = $tok;
                if ($id === T_OPEN_TAG) {
                    $rebuilt .= "<?php\n\n";
                } elseif ($id === T_WHITESPACE) {
                    $rebuilt .= (strpos($val, "\n") !== false) ? "\n" : ' ';
                } else {
                    $rebuilt .= $val;
                }
            }
        }

        $rawLines = explode("\n", $rebuilt);
        $outLines = [];
        $indent   = 0;

        foreach ($rawLines as $raw) {
            $line = trim($raw);
            if ($line === '') {
                continue;
            }
            if ($line === '}') {
                $indent     = max(0, $indent - 1);
                $outLines[] = str_repeat('    ', $indent) . '}';
                if ($indent === 0) {
                    $outLines[] = '';
                }
                continue;
            }

            $line       = preg_replace('/\s+/', ' ', $line);
            $outLines[] = str_repeat('    ', $indent) . $line;

            if (str_ends_with($line, '{')) {
                $indent++;
            }
        }

        return rtrim(implode("\r\n", $outLines)) . "\r\n";
    }

    public function setText(string $text, bool $format = true): void {
        if ($this->hwnd === 0 || $this->richFfi === null) return;
        if ($format) {
            $text = $this->prettyPrintPhp($text);
        }

        $wText = $this->utf8ToWide($text);
        $this->richFfi->AvisRich_SetTextW($this->hwnd, $wText);
        $this->applyPhpSyntaxColors();
    }

    public function getText(): string {
        if ($this->hwnd === 0 || $this->richFfi === null) return '';

        $maxChars = 131072;
        $wBuf     = $this->richFfi->new("uint16_t[$maxChars]");
        $chars    = $this->richFfi->AvisRich_GetTextW($this->hwnd, $wBuf, $maxChars);
        if ($chars <= 0) return '';

        return $this->wideToUtf8($wBuf, $chars);
    }

    public function gotoPos(int $pos): void {
        if ($this->hwnd === 0 || $pos < 0) return;
        $this->u32->SendMessageA($this->hwnd, 2025, $pos, 0);
    }

    private function utf8ToWide(string $utf8): FFI\CData {
        if ($this->st->rootFfi !== null) {
            $maxChars = strlen($utf8) + 4;
            $wBuf     = $this->richFfi->new("uint16_t[$maxChars]");
            $this->st->rootFfi->AvisRoot_Utf8ToWide($utf8, $wBuf, $maxChars);
            return $wBuf;
        }

        $u16   = mb_convert_encoding($utf8 . "\0", 'UTF-16LE', 'UTF-8');
        $words = array_values(unpack('v*', $u16));
        $count = count($words);
        $wBuf  = $this->richFfi->new("uint16_t[$count]");
        for ($i = 0; $i < $count; $i++) {
            $wBuf[$i] = $words[$i];
        }
        return $wBuf;
    }

    private function wideToUtf8(FFI\CData $wBuf, int $charCount): string {
        if ($this->st->rootFfi !== null) {
            $maxBytes = ($charCount * 4) + 8;
            $cBuf     = $this->richFfi->new("char[$maxBytes]");
            $this->st->rootFfi->AvisRoot_WideToUtf8($wBuf, $cBuf, $maxBytes);
            return FFI::string($cBuf);
        }

        $raw = '';
        for ($i = 0; $i < $charCount; $i++) {
            $code = (int)$wBuf[$i];
            if ($code === 0) break;
            $raw .= pack('v', $code);
        }
        return mb_convert_encoding($raw, 'UTF-8', 'UTF-16LE');
    }
}
