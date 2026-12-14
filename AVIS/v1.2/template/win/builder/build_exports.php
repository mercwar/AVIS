<?php
function poll_progress_log(
    FFI $cbord,
    string $progFile,
    int $hMain,
    int $hProg,
    int &$readLines,
    callable $appendLog
): void {
    if (!file_exists($progFile)) {
        return;
    }

    $fp = @fopen($progFile, 'rb');
    if ($fp === false) {
        return;
    }

    if (!@flock($fp, LOCK_SH | LOCK_NB)) {
        fclose($fp);
        return;
    }

    $rawLog = stream_get_contents($fp);
    @flock($fp, LOCK_UN);
    fclose($fp);

    if ($rawLog === false || $rawLog === '') {
        return;
    }

    $lines = explode("\n", str_replace("\r", "", rtrim($rawLog, "\r\n")));
    $count = count($lines);

    if ($count <= $readLines) {
        return;
    }

    $batchText = "";
    for ($i = $readLines; $i < $count; $i++) {
        $ln = trim($lines[$i]);
        if ($ln === '') {
            continue;
        }

        [$type, $cur, $max, $msg] = array_pad(explode('|', $ln, 4), 4, '');
        $cur = (int)$cur;
        $max = max(1, (int)$max);

        if ($type === 'RANGE' && $hProg > 0) {
            $cbord->CbordExec("SendMessageA($hProg, 0x0406, 0, $max)");
        }
        if ($hProg > 0) {
            $cbord->CbordExec("SendMessageA($hProg, 0x0402, $cur, 0)");
        }

        $pct   = (int)min(100, round(($cur / $max) * 100));
        $title = "AVIS Export & RC Builder [{$pct}%] ({$cur}/{$max})";
        $cbord->CbordExec('SetWindowTextA(' . $hMain . ', "' . $title . '")');

        $batchText .= $msg . "\r\n";
    }

    $readLines = $count;

    if ($batchText !== "") {
        $appendLog(rtrim($batchText, "\r\n"));
    }
}

$avisRoot = 'C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.2';
if (is_dir(dirname(__DIR__) . '\dll\projects')) {
    $avisRoot = dirname(__DIR__);
} elseif (is_dir(__DIR__ . '\dll\projects')) {
    $avisRoot = __DIR__;
}

$extDir   = $avisRoot . '\ext';
$outDir   = $avisRoot . '\dll\master_out';
$progFile = $outDir . '\build_progress.log';
$worker   = __DIR__ . '\export_scanner.php';

if (!is_dir($outDir)) {
    mkdir($outDir, 0777, true);
}
file_put_contents($progFile, "");

$cbord = FFI::cdef("
    int      CbordGetConst(const char* name, intptr_t* outVal);
    intptr_t CbordExec(const char* expr);
", $extDir . '\cbord.dll');

// 1. Initialize Win32 Common Controls (ICC_PROGRESS_CLASS = 0x20)
$cbord->CbordExec('LoadLibraryA("comctl32.dll")');
$icc    = $cbord->new("uint32_t[2]");
$icc[0] = 8;
$icc[1] = 0x20;
$iccPtr = (int)$cbord->cast("intptr_t", FFI::addr($icc))->cdata;
$cbord->CbordExec("InitCommonControlsEx($iccPtr)");

// 2. Register native window class backed by DefWindowProcA
$hInst       = (int)$cbord->CbordExec('GetModuleHandleA(0)');
$hArrow      = (int)$cbord->CbordExec('LoadCursorA(0, 32512)');
$hUser32     = (int)$cbord->CbordExec('GetModuleHandleA("user32.dll")');
$pDefWndProc = (int)$cbord->CbordExec('GetProcAddress(' . $hUser32 . ', "DefWindowProcA")');

$clsName = "AVIS_EXPORT_BUILDER_WIN\0";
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

// 3. Create Window + Common Controls Progress Bar + Scrolling Log Edit
$hMain   = (int)$cbord->CbordExec('CreateWindowExA(0, "AVIS_EXPORT_BUILDER_WIN", "AVIS Export & RC Builder [0%]", 0x10CF0000, 220, 160, 720, 480, 0, 0, ' . $hInst . ', 0)');
$hProg   = (int)$cbord->CbordExec('CreateWindowExA(0, "msctls_progress32", "", 0x50000001, 15, 15, 675, 24, ' . $hMain . ', 201, ' . $hInst . ', 0)');
$hLogBox = (int)$cbord->CbordExec('CreateWindowExA(0x200, "EDIT", "", 0x50300844, 15, 48, 675, 380, ' . $hMain . ', 202, ' . $hInst . ', 0)');

$cbord->CbordExec("SendMessageA($hLogBox, 0x00C5, 0x7FFFFFFE, 0)"); // EM_SETLIMITTEXT
$cbord->CbordExec("ShowWindow($hMain, 5)");
$cbord->CbordExec("UpdateWindow($hMain)");

$msgBuf  = $cbord->new("uint8_t[48]");
$msgPtr  = (int)$cbord->cast("intptr_t", FFI::addr($msgBuf))->cdata;
$logText = "";

$appendLog = function(string $text) use ($cbord, $hLogBox, &$logText): void {
    $logText .= $text . "\r\n";
    $len = strlen($logText) + 1;
    $buf = $cbord->new("char[$len]");
    FFI::memcpy($buf, $logText . "\0", $len);
    $ptr = (int)$cbord->cast("intptr_t", FFI::addr($buf))->cdata;

    $cbord->CbordExec("SendMessageA($hLogBox, 0x000C, 0, $ptr)"); // WM_SETTEXT
    $cbord->CbordExec("SendMessageA($hLogBox, 0x00B1, $len, $len)"); // EM_SETSEL
    $cbord->CbordExec("SendMessageA($hLogBox, 0x00B7, 0, 0)"); // EM_SCROLLCARET
};

// 4. Launch background worker (export_scanner.php) asynchronously
$phpExe = '';
$candidates = [
    $extDir . '\php.exe',
    $avisRoot . '\php.exe',
    dirname(PHP_BINARY) . '\php.exe',
];
foreach ($candidates as $cand) {
    if (file_exists($cand)) {
        $phpExe = $cand;
        break;
    }
}
if ($phpExe === '') {
    exec('where php.exe 2>nul', $wherePhp, $whereRc);
    if ($whereRc === 0 && !empty($wherePhp[0])) {
        $phpExe = trim($wherePhp[0]);
    }
}

if ($phpExe === '' || !file_exists($worker)) {
    $appendLog("[ERROR] Cannot launch background worker.");
    $appendLog("  phpExe: " . ($phpExe ?: '(not found)'));
    $appendLog("  worker: " . $worker);
} else {
    $appendLog("Launching background scanner via: {$phpExe}");
    $appendLog("Worker script: {$worker}\r\n");

    $launchCmd = 'cmd /c start "" /B "' . $phpExe . '" -d extension=php_ffi.dll "' . $worker . '" "' . $avisRoot . '"';
    pclose(popen($launchCmd, 'r'));
}

$readLines = 0;

// 5. Smooth Win32 Message Loop polling live worker progress
while ($hMain > 0 && $cbord->CbordExec("IsWindow($hMain)") > 0) {
    while ($cbord->CbordExec("PeekMessageA($msgPtr, 0, 0, 0, 1)") > 0) {
        $cbord->CbordExec("TranslateMessage($msgPtr)");
        $cbord->CbordExec("DispatchMessageA($msgPtr)");
    }

    poll_progress_log($cbord, $progFile, $hMain, $hProg, $readLines, $appendLog);
    $cbord->CbordExec("Sleep(15)");
}

$cbord->CbordExec('UnregisterClassA("AVIS_EXPORT_BUILDER_WIN", ' . $hInst . ')');
exit(0);
