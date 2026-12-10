<?php
function avis_cdata(): string {
    $f = getenv('AVIS_CDATA_FILE');
    return ($f && is_file($f)) ? (string)file_get_contents($f) : '';
}
function avis_user32() {
    static $u32 = null;
    if ($u32 === null && class_exists('FFI')) {
        $u32 = FFI::cdef("int MessageBoxA(void* hWnd, const char* lpText, const char* lpCaption, unsigned int uType);", "user32.dll");
    }
    return $u32;
}
function avis_kernel32() {
    static $k32 = null;
    if ($k32 === null && class_exists('FFI')) {
        $k32 = FFI::cdef("unsigned int GetCurrentProcessId(void); void Sleep(unsigned int dwMilliseconds);", "kernel32.dll");
    }
    return $k32;
}
