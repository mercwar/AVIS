<?php
declare(strict_types=1);

while (ob_get_level() > 0) { ob_end_flush(); }
ob_implicit_flush(true);

$root = 'C:\\Mercwar-AI\\dc2win\\dc2win_bk\\AVIS\\v1.2';
if (is_dir(__DIR__ . '\\ext')) {
    $root = __DIR__;
}
$outCsv = $root . '\\AVIS_EXPORTS.csv';

$box = null;
$boxDll = file_exists('avis_box.dll') ? 'avis_box.dll' : $root . '\\ext\\avis_box.dll';
try {
    $box = FFI::cdef("
        int AvisBox_IsReady(void);
        int AvisBox_ShowReportA(
            const char* title,
            const char* filePath,
            int lineNum,
            const char* message,
            const char* stackTrace
        );
    ", $boxDll);
} catch (Throwable $e) {
    echo "[WARN] avis_box.dll unavailable: " . $e->getMessage() . "\n";
}

function show_box(?FFI $box, string $title, int $line, string $msg, string $details): void {
    if ($box !== null) {
        $box->AvisBox_ShowReportA($title, __FILE__, $line, $msg, $details);
        return;
    }
    $u32 = FFI::cdef("int MessageBoxA(void* hWnd, const char* text, const char* caption, unsigned int type);", "user32.dll");
    $u32->MessageBoxA(null, $msg . "\r\n\r\n" . $details, $title, 0x00040040);
}

try {
    $t0 = microtime(true);

    $skipDirs  = ['\\x64\\', '\\Debug\\', '\\Release\\', '\\.vs\\', '\\cache\\', '\\projects\\php\\'];
    $skipFiles = ['cbord_table.h', 'avis_box_internal.h'];

    // 1. Build O(1) lookup map: $protoMap[symbol] = [headerFile, prototype]
    $protoMap = [];
    $headerCount = 0;

    $it = new RecursiveIteratorIterator(
        new RecursiveDirectoryIterator($root, FilesystemIterator::SKIP_DOTS)
    );

    echo "[1/3] Indexing .h prototypes...\n";
    foreach ($it as $file) {
        if (!$file->isFile()) continue;
        $path = $file->getPathname();
        if (strtolower($file->getExtension()) !== 'h') continue;

        $name = $file->getFilename();
        if (in_array(strtolower($name), $skipFiles, true)) continue;

        $skip = false;
        foreach ($skipDirs as $dir) {
            if (stripos($path, $dir) !== false) { $skip = true; break; }
        }
        if ($skip) continue;

        $headerCount++;
        $raw = file_get_contents($path);
        $raw = preg_replace('!/\*.*?\*/!s', '', $raw);
        $raw = preg_replace('!//.*$!m', '', $raw);

        // Single pass per header: extract all C function declarations
        if (preg_match_all('/([^\r\n;{}#]*?\b([A-Za-z_][A-Za-z0-9_]*)\s*\([^;{}]*\)\s*;)/s', $raw, $matches, PREG_SET_ORDER)) {
            foreach ($matches as $m) {
                $sym = $m[2];
                if (!isset($protoMap[$sym])) {
                    $proto = preg_replace('/\s+/', ' ', trim($m[1]));
                    $protoMap[$sym] = [$name, $proto];
                }
            }
        }
    }
    echo "      Indexed " . count($protoMap) . " prototypes across {$headerCount} headers.\n";

    // 2. Parse all .def files using instant hash lookup
    echo "[2/3] Parsing .def files...\n";
    $rows = [['def_file', 'export_name', 'ordinal', 'header_file', 'prototype']];
    $defCount = 0;
    $matchedCount = 0;
    $unmatched = [];

    $it->rewind();
    foreach ($it as $file) {
        if (!$file->isFile() || strtolower($file->getExtension()) !== 'def') continue;
        $path = $file->getPathname();

        $skip = false;
        foreach ($skipDirs as $dir) {
            if (stripos($path, $dir) !== false) { $skip = true; break; }
        }
        if ($skip) continue;

        $defCount++;
        $defName = $file->getFilename();
        $lines   = file($path, FILE_IGNORE_NEW_LINES | FILE_SKIP_EMPTY_LINES);
        $inExports = false;
        $fileExports = 0;

        foreach ($lines as $line) {
            $line = trim(preg_replace('/;.*$/', '', $line));
            if ($line === '') continue;

            if (preg_match('/^EXPORTS\b/i', $line)) {
                $inExports = true;
                continue;
            }
            if (preg_match('/^(LIBRARY|NAME|DESCRIPTION|SECTIONS|VERSION)\b/i', $line)) {
                $inExports = false;
                continue;
            }
            if (!$inExports) continue;

            if (preg_match('/^([A-Za-z_][A-Za-z0-9_]*)(?:\s*=\s*[A-Za-z0-9_@.]+)?(?:\s+@(\d+))?/i', $line, $m)) {
                $sym = $m[1];
                $ord = $m[2] ?? '';
                if (isset($protoMap[$sym])) {
                    [$hFile, $proto] = $protoMap[$sym];
                    $matchedCount++;
                } else {
                    $hFile = '';
                    $proto = '';
                    $unmatched[] = "{$defName} -> {$sym}";
                }
                $rows[] = [$defName, $sym, $ord, $hFile, $proto];
                $fileExports++;
            }
        }
        echo "      [DEF] {$defName} ({$fileExports} exports)\n";
    }

    // 3. Write CSV
    echo "[3/3] Writing CSV...\n";
    $fp = fopen($outCsv, 'w');
    if ($fp === false) {
        throw new RuntimeException("Failed to open output CSV for writing: {$outCsv}");
    }
    foreach ($rows as $row) {
        fputcsv($fp, $row);
    }
    fclose($fp);

    $totalExports = count($rows) - 1;
    $elapsedMs    = round((microtime(true) - $t0) * 1000, 1);
    $csvBytes     = filesize($outCsv);

    $summary = "Output: {$outCsv}\r\n"
             . "Headers Indexed: {$headerCount} (" . count($protoMap) . " prototypes) | .def Files: {$defCount}\r\n"
             . "Total Exports: {$totalExports} | Matched Prototypes: {$matchedCount} | Unmatched: " . count($unmatched) . "\r\n"
             . "CSV Size: {$csvBytes} bytes | Time: {$elapsedMs} ms";

    $details = "--- SAMPLE ROWS ---\r\n";
    foreach (array_slice($rows, 1, 15) as $r) {
        $details .= "[{$r[0]}] {$r[1]} -> " . ($r[4] !== '' ? $r[4] : '(NO PROTOTYPE FOUND)') . "\r\n";
    }
    if (!empty($unmatched)) {
        $details .= "\r\n--- UNMATCHED SYMBOLS (" . count($unmatched) . " total, showing first 30) ---\r\n"
                  . implode("\r\n", array_slice($unmatched, 0, 30));
    }

    show_box($box, 'AVIS Export CSV Builder - COMPLETE', __LINE__, $summary, $details);

} catch (Throwable $e) {
    show_box($box, 'AVIS Export CSV Builder - ERROR', $e->getLine(), $e->getMessage(), $e->getTraceAsString());
    exit(1);
}