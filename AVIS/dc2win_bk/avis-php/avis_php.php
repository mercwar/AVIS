<?php
$pid = getmypid();
$ffiStatus = class_exists('FFI') ? 'ENABLED' : 'DISABLED';

if (class_exists('FFI')) {
    $k32 = FFI::cdef("unsigned int GetCurrentProcessId(void);", "kernel32.dll");
    $pid = $k32->GetCurrentProcessId();
}

$cdataFile = getenv('AVIS_CDATA_FILE');
$cdata = ($cdataFile && is_file($cdataFile)) ? (string)file_get_contents($cdataFile) : '(none)';

echo "AVIS PHP 1.0 // Double-Click Bridge Online\n";
echo "PHP Version: " . PHP_VERSION . " (" . PHP_OS_FAMILY . ")\n";
echo "Loaded INI: " . (php_ini_loaded_file() ?: 'default') . "\n";
echo "Win32 FFI: " . $ffiStatus . "\n";
echo "Win32 PID: " . $pid . "\n";
echo "AVIS CDATA: " . $cdata . "\n";
