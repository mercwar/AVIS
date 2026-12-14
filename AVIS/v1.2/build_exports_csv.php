<?php
$avisRoot = 'C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.2';
if (is_dir(dirname(__DIR__) . '\dll\projects')) {
    $avisRoot = dirname(__DIR__);
} elseif (is_dir(__DIR__ . '\dll\projects')) {
    $avisRoot = __DIR__;
}

$extDir       = $avisRoot . '\ext';
$projectsRoot = $avisRoot . '\dll\projects';
$outDir       = $avisRoot . '\dll\master_out';
if (!is_dir($outDir)) {
    mkdir($outDir, 0777, true);
}

$cbord = FFI::cdef("
    int      CbordGetConst(const char* name, intptr_t* outVal);
    intptr_t CbordExec(const char* expr);
", $extDir . '\cbord.dll');

// 1. Initialize Win32 Common Controls (ICC_PROGRESS_CLASS = 0x00000020)
$cbord->CbordExec('LoadLibraryA("comctl32.dll")');
$iccBuf    = $cbord->new("uint32_t[2]");
$iccBuf[0] = 8;
$iccBuf[1] = 0x20;
$iccPtr    = (int)$cbord->cast("intptr_t", FFI::addr($iccBuf))->cdata;
$cbord->CbordExec("InitCommonControlsEx($iccPtr)");

// 2. Register host window class
$hInst       = (int)$cbord->CbordExec('GetModuleHandleA(0)');
$hArrow      = (int)$cbord->CbordExec('LoadCursorA(0, 32512)');
$hUser32     = (int)$cbord->CbordExec('GetModuleHandleA("user32.dll")');
$pDefWndProc = (int)$cbord->CbordExec("GetProcAddress($hUser32, \"DefWindowProcA\")");

$clsName = "AVIS_BUILD_PROG\0";
$clsBuf  = $cbord->new("char[" . strlen($clsName) . "]");
FFI::memcpy($clsBuf, $clsName, strlen($clsName));
$clsPtr  = (int)$cbord->cast("intptr_t", FFI::addr($clsBuf))->cdata;

$wcx    = $cbord->new("uint8_t[80]");
$wcxPtr = (int)$cbord->cast("intptr_t", FFI::addr($wcx))->cdata;
$cbord->cast("uint32_t*", FFI::addr($wcx[0]))[0]  = 80;
$cbord->cast("uint32_t*", FFI::addr($wcx[4]))[0]  = 3;
$cbord->cast("intptr_t*", FFI::addr($wcx[8]))[0]  = $pDefWndProc;
$cbord->cast("intptr_t*", FFI::addr($wcx[24]))[0] = $hInst;
$cbord->cast("intptr_t*", FFI::addr($wcx[40]))[0] = $hArrow;
$cbord->cast("intptr_t*", FFI::addr($wcx[48]))[0] = 6;
$cbord->cast("intptr_t*", FFI::addr($wcx[64]))[0] = $clsPtr;
$cbord->CbordExec("RegisterClassExA($wcxPtr)");

// 3. Create Main Progress Window + Progress Bar + Scrolling Log Box
$hMain   = (int)$cbord->CbordExec('CreateWindowExA(0, "AVIS_BUILD_PROG", "AVIS Export & RC Builder - Scanning...", 0x10CF0000, 220, 160, 700, 480, 0, 0, ' . $hInst . ', 0)');
$hProg   = (int)$cbord->CbordExec('CreateWindowExA(0, "msctls_progress32", "", 0x50000001, 15, 15, 655, 24, ' . $hMain . ', 101, ' . $hInst . ', 0)');
$hLogBox = (int)$cbord->CbordExec('CreateWindowExA(0x200, "EDIT", "", 0x50300844, 15, 48, 655, 380, ' . $hMain . ', 102, ' . $hInst . ', 0)');

$cbord->CbordExec("ShowWindow($hMain, 5)");
$cbord->CbordExec("UpdateWindow($hMain)");

$msgBuf  = $cbord->new("uint8_t[48]");
$msgPtr  = (int)$cbord->cast("intptr_t", FFI::addr($msgBuf))->cdata;
$logText = "";

$pumpUI = function() use ($cbord, $msgPtr) {
    while ($cbord->CbordExec("PeekMessageA($msgPtr, 0, 0, 0, 1)") > 0) {
        $cbord->CbordExec("TranslateMessage($msgPtr)");
        $cbord->CbordExec("DispatchMessageA($msgPtr)");
    }
};

// 4. Recursively discover all nested .def and .h files per top-level project
$projects = [
    'avis_new_mod', 'box', 'btn', 'cbord', 'chm', 'console', 'csv',
    'dll', 'dos', 'fio', 'ini', 'json', 'lex', 'msvc', 'msvcex',
    'php', 'reg', 'root', 'sql', 'tab', 'test', 'tracker', 'tree',
    'win32', 'ws2', 'wv2', 'xml'
];

$defWorkList  = []; // Each item: ['proj' => ..., 'def' => ..., 'rel' => ..., 'dir' => ...]
$hdrCache     = []; // Cache flattened headers per folder + project root
$totalDefWork = 0;

foreach ($projects as $proj) {
    $projDir = $projectsRoot . '\\' . $proj;
    if (!is_dir($projDir)) continue;

    $it = new RecursiveIteratorIterator(
        new RecursiveDirectoryIterator($projDir, FilesystemIterator::SKIP_DOTS)
    );

    foreach ($it as $file) {
        if (!$file->isFile()) continue;
        if (strtolower($file->getExtension()) === 'def') {
            $fullDef = $file->getPathname();
            $relPath = substr($fullDef, strlen($projectsRoot) + 1);
            $defWorkList[] = [
                'proj' => $proj,
                'def'  => $fullDef,
                'rel'  => $relPath,
                'dir'  => $file->getPath(),
                'root' => $projDir,
            ];
            $totalDefWork++;
        }
    }
}

$totalSteps = max(1, $totalDefWork + 3); // Every nested .def file + CSV + Manifest + rc.exe
$cbord->CbordExec("SendMessageA($hProg, 0x0406, 0, $totalSteps)"); // PBM_SETRANGE32

$updateProgress = function(int $pos, string $line) use ($cbord, $hMain, $hProg, $hLogBox, $totalSteps, $pumpUI, &$logText) {
    $cbord->CbordExec("SendMessageA($hProg, 0x0402, $pos, 0)"); // PBM_SETPOS

    $pct   = (int)min(100, round(($pos / $totalSteps) * 100));
    $title = "AVIS Export & RC Builder [{$pct}%] ({$pos}/{$totalSteps})";
    $cbord->CbordExec('SetWindowTextA(' . $hMain . ', "' . $title . '")');

    $logText .= $line . "\r\n";
    $len = strlen($logText) + 1;
    $buf = $cbord->new("char[$len]");
    FFI::memcpy($buf, $logText . "\0", $len);
    $ptr = (int)$cbord->cast("intptr_t", FFI::addr($buf))->cdata;

    $cbord->CbordExec("SendMessageA($hLogBox, 0x000C, 0, $ptr)"); // WM_SETTEXT
    $cbord->CbordExec("SendMessageA($hLogBox, 0x00B1, $len, $len)"); // EM_SETSEL
    $cbord->CbordExec("SendMessageA($hLogBox, 0x00B7, 0, 0)"); // EM_SCROLLCARET

    $pumpUI();
};

// Helper to recursively collect and flatten all .h files under a project folder (cached)
$getFlattenedHeaders = function(string $projRoot) use (&$hdrCache): string {
    if (isset($hdrCache[$projRoot])) {
        return $hdrCache[$projRoot];
    }

    $hdrText = '';
    $it = new RecursiveIteratorIterator(
        new RecursiveDirectoryIterator($projRoot, FilesystemIterator::SKIP_DOTS)
    );
    foreach ($it as $file) {
        if ($file->isFile() && strtolower($file->getExtension()) === 'h') {
            $content = file_get_contents($file->getPathname());
            $content = preg_replace('#/\*[\s\S]*?\*/#', ' ', $content);
            $content = preg_replace('#//[^\r\n]*#', ' ', $content);
            $hdrText .= "\n" . $content;
        }
    }
    $hdrCache[$projRoot] = preg_replace('/\s+/', ' ', $hdrText);
    return $hdrCache[$projRoot];
};

$csvOut      = $outDir . '\avis_exports.csv';
$manifestOut = $outDir . '\avis_exports.txt';
$rcOut       = $outDir . '\avis_master.rc';
$resOut      = $outDir . '\avis_master.res';

$csvRows      = [];
$manifestRows = [];
$funcCount    = 0;
$varCount     = 0;

$updateProgress(0, "=== Discovered {$totalDefWork} nested .def files across " . count($projects) . " projects ===");

// 5. Parse every nested .def file and update progress bar on each one
foreach ($defWorkList as $idx => $item) {
    $stepNum     = $idx + 1;
    $proj        = $item['proj'];
    $defFile     = $item['def'];
    $relPath     = $item['rel'];
    $flatHeaders = $getFlattenedHeaders($item['root']);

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
        $sym    = $parts[0] ?? '';
        $sym    = explode('=', $sym)[0];
        $sym    = explode('@', $sym)[0];
        $sym    = trim($sym);

        if ($sym === '' || !preg_match('/^[A-Za-z_][A-Za-z0-9_]*$/', $sym)) {
            continue;
        }

        $kind  = $isData ? 'VAR' : 'FUNC';
        $proto = '';
        $qSym  = preg_quote($sym, '/');

        if (!$isData) {
            if (preg_match('/([^;{}()]*\b' . $qSym . '\s*\([^;{}]*\))\s*;/', $flatHeaders, $pm)) {
                $proto = trim($pm[1]) . ';';
            }
        } else {
            if (preg_match('/([^;{}()]*\b' . $qSym . '\b[^;{}()]*);/', $flatHeaders, $pm)) {
                $proto = trim($pm[1]) . ';';
            }
        }

        if ($proto !== '') {
            $proto = preg_replace('/\b__declspec\s*\(\s*(?:dllexport|dllimport)\s*\)\s*/i', '', $proto);
            $proto = preg_replace('/\s+/', ' ', trim($proto));
        } else {
            $proto = $isData ? "extern void* {$sym};" : "void* {$sym}(...);";
        }

        if ($isData) $varCount++; else $funcCount++;
        $fileSyms++;

        $csvRows[]      = [$proj, $libName, $relPath, $kind, $sym, $proto];
        $manifestRows[] = "{$libName}|{$kind}|{$sym}|{$proto}";
    }

    $updateProgress($stepNum, "[{$stepNum}/{$totalDefWork}] {$relPath} ({$libName}) -> {$fileSyms} exports");
}

$updateProgress($totalDefWork + 1, "\r\nWriting CSV: {$csvOut}...");
$fp = fopen($csvOut, 'w');
fputcsv($fp, ['project', 'dll', 'def_file', 'kind', 'symbol', 'prototype']);
foreach ($csvRows as $row) {
    fputcsv($fp, $row);
}
fclose($fp);

$updateProgress($totalDefWork + 2, "Writing Manifest: {$manifestOut}...");
file_put_contents($manifestOut, implode("\r\n", $manifestRows) . "\r\n");

$updateProgress($totalDefWork + 3, "Compiling RC: {$resOut}...");
$rcContent = "101 RCDATA \"" . str_replace('\\', '\\\\', $manifestOut) . "\"\r\n"
           . "102 RCDATA \"" . str_replace('\\', '\\\\', $csvOut) . "\"\r\n";
file_put_contents($rcOut, $rcContent);

$rcBin = 'rc.exe';
exec('where rc.exe 2>nul', $whereOut, $whereRc);
if ($whereRc !== 0) {
    $kits = glob('C:\Program Files (x86)\Windows Kits\10\bin\*\x64\rc.exe') ?: [];
    if (!empty($kits)) {
        rsort($kits);
        $rcBin = '"' . $kits[0] . '"';
    }
}

exec("{$rcBin} /nologo /fo \"{$resOut}\" \"{$rcOut}\" 2>&1", $rcOutLines, $rcExit);
$total   = $funcCount + $varCount;
$summary = "Built {$total} exports ({$funcCount} functions, {$varCount} variables)\r\n"
. "CSV: {$csvOut}\r\n"
. "RES: {$resOut}" . ($rcExit === 0 ? " (Compiled OK)" : " (rc.exe code {$rcExit})");
$updateProgress($totalSteps, "\r\n=== COMPLETE ===\r\n" . $summary);
if ($hMain > 0) {
$cbord->CbordExec("DestroyWindow($hMain)");
}
$cbord->CbordExec("UnregisterClassA("AVIS_BUILD_PROG", $hInst)");
if (file_exists($extDir . '\avis_box.dll')) {
$box = FFI::cdef("int AvisBox_ShowReportA(const char* title, const char* body);", $extDir . '\avis_box.dll');
$box->AvisBox_ShowReportA("AVIS Export & RC Builder", str_replace("\r\n", "\n", $summary));
} else {
$cbord->CbordExec('MessageBoxA(0, "' . addslashes(str_replace("\r\n", '\n', $summary)) . '", "AVIS Export & RC Builder", 64)');
}
exit($rcExit === 0 ? 0 : 1);
