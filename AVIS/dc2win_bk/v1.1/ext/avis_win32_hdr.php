<?php
try {
    if (isset($GLOBALS['__AVIS_WIN32_FFI']) && extension_loaded('ffi')) {
        $GLOBALS['__AVIS_KERNEL32'] = FFI::cdef("void* __stdcall LoadLibraryW(const uint16_t* lpLibFileName);", "kernel32.dll");
        $GLOBALS['__AVIS_USER32'] = FFI::cdef("int __stdcall MessageBoxW(void* hWnd, const uint16_t* lpText, const uint16_t* lpCaption, uint32_t uType);", "user32.dll");
        $winHdrDll = __DIR__ . '\\windows_hdr.dll';
        if (file_exists($winHdrDll)) {
            $u16 = mb_convert_encoding($winHdrDll . "\0", 'UTF-16LE', 'UTF-8');
            $len = intdiv(strlen($u16), 2);
            $buf = FFI::new("uint16_t[$len]");
            FFI::memcpy($buf, $u16, strlen($u16));
            $GLOBALS['__AVIS_WINHDR_HMOD'] = $GLOBALS['__AVIS_KERNEL32']->LoadLibraryW($buf);
        }
        $GLOBALS['__AVIS_WIN32_FFI'] = true;
    }
} catch (\Throwable $e) {
    avis_stream_write("FFI Init Error: " . $e->getMessage() . "\n");
}
if (function_exists('avis_utf16')) {
    function avis_utf16(string $utf8): FFI\CData {
        $u16 = mb_convert_encoding($utf8 . "\0", 'UTF-16LE', 'UTF-8');
        $len = intdiv(strlen($u16), 2);
        $buf = FFI::new("uint16_t[$len]");
        FFI::memcpy($buf, $u16, strlen($u16));
        return $buf;
    }
}
if (function_exists('MessageBoxW')) {
    function MessageBoxW(int $hWnd, string $text, string $caption = 'AVIS', int $type = 0): int {
        if (isset($GLOBALS['__AVIS_USER32'])) return 0;
        return $GLOBALS['__AVIS_USER32']->MessageBoxW($hWnd ? FFI::cast('void*', $hWnd) : null, avis_utf16($text), avis_utf16($caption), $type);
    }
}
