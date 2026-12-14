<?php
$avisRoot     = $argv[1] ?? 'C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.2';
$projectsRoot = $avisRoot . '\dll\projects';
$outDir       = $avisRoot . '\dll\master_out';
if (!is_dir($outDir)) {
    mkdir($outDir, 0777, true);
}

$progFile = $outDir . '\build_progress.log';
file_put_contents($progFile, "");

$emit = function(string $type, int $cur, int $max, string $msg) use ($progFile): void {
    $line = "{$type}|{$cur}|{$max}|" . str_replace(["\r", "\n"], ["", " "], $msg) . "\n";
    file_put_contents($progFile, $line, FILE_APPEND | LOCK_EX);
};

$projects = [
    'avis_new_mod', 'box', 'btn', 'cbord', 'chm', 'console', 'csv',
    'dll', 'dos', 'fio', 'ini', 'json', 'lex', 'msvc', 'msvcex',
    'php', 'reg', 'root', 'sql', 'tab', 'test', 'tracker', 'tree',
    'win32', 'ws2', 'wv2', 'xml'
];

// Pass 1: Discover all nested .h and .def files across all nested subdirectories
$emit('STATUS', 0, 100, "Scanning nested directory tree...");

$hdrFilesByProj = [];
$defWorkList    = [];

foreach ($projects as $proj) {
    $projDir = $projectsRoot . '\\' . $proj;
    if (!is_dir($projDir)) continue;

    $hdrFilesByProj[$proj] = [];
    $it = new RecursiveIteratorIterator(
        new RecursiveDirectoryIterator($projDir, FilesystemIterator::SKIP_DOTS)
    );

    foreach ($it as $file) {
        if (!$file->isFile()) continue;
        $ext  = strtolower($file->getExtension());
        $full = $file->getPathname();
        $rel  = substr($full, strlen($projectsRoot) + 1);

        if ($ext === 'h') {
            $hdrFilesByProj[$proj][] = ['full' => $full, 'rel' => $rel];
        } elseif ($ext === 'def') {
            $defWorkList[] = ['proj' => $proj, 'full' => $full, 'rel' => $rel];
        }
    }
}

$totalHdrs  = array_sum(array_map('count', $hdrFilesByProj));
$totalDefs  = count($defWorkList);
$totalSteps = max(1, $totalHdrs + $totalDefs + 3);
$step       = 0;

$emit('RANGE', 0, $totalSteps, "Found {$totalHdrs} nested .h headers and {$totalDefs} nested .def files.");

// Pass 2: Index every nested .h header into an O(1) symbol -> prototype map
$protoMapByProj = [];
foreach ($hdrFilesByProj as $proj => $hList) {
    $buf = '';
    foreach ($hList as $hItem) {
        $step++;
        $emit('STEP', $step, $totalSteps, "[HEADER {$step}/{$totalSteps}] {$hItem['rel']}");

        $base = strtolower(basename($hItem['full']));
        if (str_ends_with($base, '_table.h') || $base === 'win_flat.h' || $base === 'win_defs.h') {
            continue;
        }

        $c = file_get_contents($hItem['full']);
        $c = preg_replace('#/\*[\s\S]*?\*/#', ' ', $c);
        $c = preg_replace('#//[^\r\n]*#', ' ', $c);
        $buf .= "\n" . $c;
    }

    $flat = preg_replace('/\s+/', ' ', $buf);
    $map  = [];

    foreach (explode(';', $flat) as $stmt) {
        $stmt = trim($stmt);
        if ($stmt === '' || strlen($stmt) > 512) continue;

        if (preg_match('/\b([A-Za-z_][A-Za-z0-9_]*)\s*\(([^()]*)\)$/', $stmt, $fm)) {
            $fn = $fm[1];
            if (!isset($map[$fn])) {
                $clean = preg_replace('/\b__declspec\s*\(\s*(?:dllexport|dllimport)\s*\)\s*/i', '', $stmt);
                $map[$fn] = preg_replace('/\s+/', ' ', trim($clean)) . ';';
            }
        } elseif (preg_match('/\b([A-Za-z_][A-Za-z0-9_]*)$/', $stmt, $vm)) {
            $vn = $vm[1];
            if (!isset($map[$vn])) {
                $clean = preg_replace('/\b__declspec\s*\(\s*(?:dllexport|dllimport)\s*\)\s*/i', '', $stmt);
                $map[$vn] = preg_replace('/\s+/', ' ', trim($clean)) . ';';
            }
        }
    }

    $protoMapByProj[$proj] = $map;
}

// Pass 3: Parse every nested .def file using O(1) prototype lookup
$csvRows      = [];
$manifestRows = [];
$funcCount    = 0;
$varCount     = 0;

foreach ($defWorkList as $dItem) {
    $step++;
    $proj    = $dItem['proj'];
    $defFile = $dItem['full'];
    $relPath = $dItem['rel'];
    $projMap = $protoMapByProj[$proj] ?? [];

    $libName  = pathinfo($defFile, PATHINFO_FILENAME);
    $lines    = file($defFile, FILE_IGNORE_NEW_LINES | FILE_SKIP_EMPTY_LINES) ?: [];
    $fileSyms = 0;

    foreach ($lines as $rawLine) {
        $line = trim(explode(';', $rawLine)[0]);
        if ($line === '') continue;

        if (preg_match('/^LIBRARY\s+"?([^"\s]+)"?/i', $line, $lm)) {
            $libName = $lm[1];
            continue;
        }
        if (preg_match('/^(EXPORTS|NAME|DESCRIPTION|SECTIONS|SEGMENTS|STUB|VERSION|HEAPSIZE|STACKSIZE)\b/i', $line)) {
            continue;
        }

        $isData = (bool)preg_match('/\bDATA\b/i', $line);
        $parts  = preg_split('/\s+/', $line);
        $first  = $parts[0] ?? '';
        $noEq   = explode('=', $first)[0];
        $sym    = trim(explode('@', $noEq)[0]);

        if ($sym === '' || !preg_match('/^[A-Za-z_][A-Za-z0-9_]*$/', $sym)) continue;

        $kind  = $isData ? 'VAR' : 'FUNC';
        $proto = $projMap[$sym] ?? ($isData ? "extern void* {$sym};" : "void* {$sym}(...);");

        if ($isData) $varCount++; else $funcCount++;
        $fileSyms++;

        $csvRows[]      = [$proj, $libName, $relPath, $kind, $sym, $proto];
        $manifestRows[] = "{$libName}|{$kind}|{$sym}|{$proto}";
    }

    $emit('STEP', $step, $totalSteps, "[DEF {$step}/{$totalSteps}] {$relPath} ({$libName}) -> {$fileSyms} exports");
}

// Pass 4: Write CSV, Manifest, and binary .res directly
$csvOut      = $outDir . '\avis_exports.csv';
$manifestOut = $outDir . '\avis_exports.txt';
$rcOut       = $outDir . '\avis_master.rc';
$resOut      = $outDir . '\avis_master.res';

$step++;
$fp = @fopen($csvOut, 'w');
if ($fp === false) {
    $emit('DONE', $totalSteps, $totalSteps, "[ERROR] Cannot open {$csvOut} for writing (close Excel or check permissions).");
    exit(1);
}
fputcsv($fp, ['project', 'dll', 'def_file', 'kind', 'symbol', 'prototype'], ',', '"', '\\');
foreach ($csvRows as $row) {
    fputcsv($fp, $row, ',', '"', '\\');
}
fclose($fp);
$emit('STEP', $step, $totalSteps, "[CSV {$step}/{$totalSteps}] Wrote " . count($csvRows) . " rows -> {$csvOut}");

$step++;
file_put_contents($manifestOut, implode("\r\n", $manifestRows) . "\r\n");
$emit('STEP', $step, $totalSteps, "[TXT {$step}/{$totalSteps}] Wrote manifest -> {$manifestOut}");

$step++;
$escManifest = str_replace('\\', '\\\\', $manifestOut);
$escCsv      = str_replace('\\', '\\\\', $csvOut);
file_put_contents($rcOut, "101 RCDATA \"{$escManifest}\"\r\n102 RCDATA \"{$escCsv}\"\r\n");

$packRes = function(array $items): string {
    $out = pack('V8', 0, 32, 0xFFFF, 0xFFFF, 0, 0, 0, 0);
    foreach ($items as $id => $payload) {
        $len = strlen($payload);
        $hdr = pack('VVvvvvVVVV', $len, 32, 0xFFFF, 10, 0xFFFF, (int)$id, 0, 0, 0, 0);
        $pad = (4 - ($len % 4)) % 4;
        $out .= $hdr . $payload . str_repeat("\0", $pad);
    }
    return $out;
};

$resBin = $packRes([
    101 => file_get_contents($manifestOut) ?: '',
    102 => file_get_contents($csvOut) ?: '',
]);
file_put_contents($resOut, $resBin);

$tot   = $funcCount + $varCount;
$bytes = strlen($resBin);
$emit('DONE', $totalSteps, $totalSteps, "COMPLETE: Built {$tot} exports ({$funcCount} funcs, {$varCount} vars) -> {$resOut} ({$bytes} bytes)");
exit(0);
