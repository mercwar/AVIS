<?php
$inputPath = $argv[1] ?? '';
if ($inputPath === '' || !file_exists($inputPath)) {
    exit(1);
}

$script = '';
$ext = strtolower(pathinfo($inputPath, PATHINFO_EXTENSION));

if ($ext === 'rc') {
    $rcText = file_get_contents($inputPath);
    if (preg_match('/^\s*\d+\s+RCDATA\s+"([^"]+)"/mi', $rcText, $rm)) {
        $target = str_replace('\\\\', '\\', $rm[1]);
        if (!preg_match('/^[a-zA-Z]:\\\\/', $target)) {
            $target = dirname($inputPath) . '\\' . $target;
        }
        if (file_exists($target)) {
            $script = file_get_contents($target);
        }
    }
} elseif ($ext === 'res') {
    $bin = file_get_contents($inputPath);
    if (preg_match('/(@DLL\s+[^\r\n]+[\s\S]*)/', $bin, $m)) {
        $script = rtrim($m[1], "\0");
    }
} else {
    $script = file_get_contents($inputPath);
}

if ($script === '') {
    exit(1);
}

$dllName    = 'cbord.dll';
$sections   = ['CONST' => [], 'INIT' => [], 'LOOP' => [], 'CLEANUP' => []];
$curSec     = '';
$loopTarget = '$hwnd';
$loopSleep  = 15;

foreach (explode("\n", str_replace("\r", "", $script)) as $rawLine) {
    $line = trim($rawLine);
    if ($line === '' || $line[0] === ';' || $line[0] === '#') continue;

    if (preg_match('/^@DLL\s+(\S+)/i', $line, $dm)) {
        $dllName = $dm[1];
        continue;
    }
    if (preg_match('/^@LOOP\s+(\$\w+)\s+(\d+)/i', $line, $lm)) {
        $curSec     = 'LOOP';
        $loopTarget = $lm[1];
        $loopSleep  = (int)$lm[2];
        continue;
    }
    if (preg_match('/^@(CONST|INIT|CLEANUP)\b/i', $line, $sm)) {
        $curSec = strtoupper($sm[1]);
        continue;
    }
    if ($curSec !== '') {
        $sections[$curSec][] = $line;
    }
}

$ffi = FFI::cdef("
    int      CbordGetConst(const char* name, intptr_t* outVal);
    intptr_t CbordExec(const char* expr);
", $dllName);

$vars       = [];
$bufMap     = [];
$tables     = [];
$dllNames   = [];
$lastSelIdx = -1;

$evalVal = function(string $expr) use (&$vars): int {
    $expr = trim($expr);
    if (strpos($expr, '|') !== false) {
        $acc = 0;
        foreach (explode('|', $expr) as $part) {
            $part = trim($part);
            $acc |= isset($vars[$part]) ? (int)$vars[$part] : intval($part, 0);
        }
        return $acc;
    }
    if (preg_match('/^(\$\w+)\s*\+\s*(\d+)$/', $expr, $pm)) {
        return (int)($vars[$pm[1]] ?? 0) + (int)$pm[2];
    }
    if (isset($vars[$expr])) {
        return (int)$vars[$expr];
    }
    return intval($expr, 0);
};

$substVars = function(string $call) use (&$vars): string {
    return preg_replace_callback('/\$\w+(?:\|\$\w+)*(?:\+\d+)?/', function($m) use (&$vars) {
        $tok = $m[0];
        if (strpos($tok, '|') !== false) {
            $acc = 0;
            foreach (explode('|', $tok) as $p) {
                $acc |= (int)($vars[$p] ?? intval($p, 0));
            }
            return (string)$acc;
        }
        if (preg_match('/^(\$\w+)\+(\d+)$/', $tok, $pm)) {
            return (string)((int)($vars[$pm[1]] ?? 0) + (int)$pm[2]);
        }
        return (string)($vars[$tok] ?? 0);
    }, $call);
};

foreach ($sections['CONST'] as $cline) {
    if (preg_match('/^(\w+)\s*=\s*(.+)$/', $cline, $cm)) {
        $cName = $cm[1];
        $fb    = intval(trim($cm[2]), 0);
        $out   = $ffi->new("intptr_t");
        $vars['$' . $cName] = $ffi->CbordGetConst($cName, FFI::addr($out)) ? (int)$out->cdata : $fb;
    }
}

$renderTable = function(int $hEdit, int $idx) use ($ffi, &$dllNames, &$tables) {
    $name = $dllNames[$idx] ?? 'ALL_DLLS';
    $list = $tables[$name] ?? ['(No entries found in RC)'];
    $text = "// TABLE: {$name} (" . count($list) . " items)\r\n\r\n" . implode("\r\n", $list);
    $esc  = str_replace(['\\', '"', "\r", "\n"], ['\\\\', '\"', '\r', '\n'], $text);
    $ffi->CbordExec("SetWindowTextA($hEdit, \"$esc\")");
};

$execStep = function(string $cmd) use ($ffi, &$vars, &$bufMap, &$tables, &$dllNames, &$lastSelIdx, $evalVal, $substVars, $renderTable) {
    $targetVar = null;
    if (preg_match('/^(\$\w+)\s*=\s*(.+)$/', $cmd, $am)) {
        $targetVar = $am[1];
        $cmd = trim($am[2]);
    }

    if (preg_match('/^EXEC\s+(.+)$/i', $cmd, $em)) {
        $res = (int)$ffi->CbordExec($substVars($em[1]));
        if ($targetVar !== null) $vars[$targetVar] = $res;
    } elseif (preg_match('/^ALLOC\s+(\d+)$/i', $cmd, $alm)) {
        $size = (int)$alm[1];
        $buf  = $ffi->new("uint8_t[$size]");
        $addr = (int)$ffi->cast("intptr_t", FFI::addr($buf))->cdata;
        $bufMap[$addr] = $buf;
        if ($targetVar !== null) $vars[$targetVar] = $addr;
    } elseif (preg_match('/^CSTR\s+(.+)$/i', $cmd, $csm)) {
        $str  = $csm[1] . "\0";
        $buf  = $ffi->new("char[" . strlen($str) . "]");
        FFI::memcpy($buf, $str, strlen($str));
        $addr = (int)$ffi->cast("intptr_t", FFI::addr($buf))->cdata;
        $bufMap[$addr] = $buf;
        if ($targetVar !== null) $vars[$targetVar] = $addr;
    } elseif (preg_match('/^POKE32\s+(\$\w+)\s+(\d+)\s+(.+)$/i', $cmd, $p32)) {
        $base = $evalVal($p32[1]);
        $off  = (int)$p32[2];
        $val  = $evalVal($p32[3]);
        if (isset($bufMap[$base])) {
            $ffi->cast("uint32_t*", FFI::addr($bufMap[$base][$off]))[0] = $val;
        }
    } elseif (preg_match('/^POKE64\s+(\$\w+)\s+(\d+)\s+(.+)$/i', $cmd, $p64)) {
        $base = $evalVal($p64[1]);
        $off  = (int)$p64[2];
        $val  = $evalVal($p64[3]);
        if (isset($bufMap[$base])) {
            $ffi->cast("intptr_t*", FFI::addr($bufMap[$base][$off]))[0] = $val;
        }
    } elseif (preg_match('/^PUMP\s+(\$\w+)\s+(\$\w+|\d+)$/i', $cmd, $pmp)) {
        $mPtr = $evalVal($pmp[1]);
        $flag = $evalVal($pmp[2]);
        while ($ffi->CbordExec("PeekMessageA($mPtr, 0, 0, 0, $flag)") > 0) {
            $ffi->CbordExec("TranslateMessage($mPtr)");
            $ffi->CbordExec("DispatchMessageA($mPtr)");
        }
    } elseif (preg_match('/^LOADTABLES\s+(\$\w+)\s+(\$\w+)\s+(.+)$/i', $cmd, $ltm)) {
        $hCombo  = $evalVal($ltm[1]);
        $hEdit   = $evalVal($ltm[2]);
        $resFile = trim($ltm[3]);
        $txtFile = dirname($resFile) . '\avis_exports.txt';

        $raw = '';
        if (file_exists($resFile)) {
            $bin = file_get_contents($resFile);
            if (preg_match('/([a-zA-Z0-9_.-]+\|(?:FUNC|VAR)\|[a-zA-Z0-9_@?]+[\s\S]*)/', $bin, $m)) {
                $raw = rtrim($m[1], "\0");
            }
        }
        if ($raw === '' && file_exists($txtFile)) {
            $raw = file_get_contents($txtFile);
        }

        $tables = ['ALL_DLLS' => []];
        foreach (explode("\n", str_replace("\r", "", $raw)) as $line) {
            $line = trim($line);
            if ($line === '' || strpos($line, '|') === false) continue;
            [$dll, $kind, $sym] = array_pad(explode('|', $line), 3, '');
            $entry = ($kind === 'VAR') ? "extern void* {$sym};" : "void* {$sym}(...);";
            $tables[$dll][] = $entry;
            $tables['ALL_DLLS'][] = "[{$dll}] {$entry}";
        }
        $dllNames = array_keys($tables);

        $cbAdd = (int)($vars['$CB_ADDSTRING'] ?? 0x0143);
        $cbSet = (int)($vars['$CB_SETCURSEL'] ?? 0x014E);
        foreach ($dllNames as $name) {
            $safe = str_replace(['\\', '"'], ['\\\\', '\"'], $name);
            $ffi->CbordExec("SendMessageA($hCombo, $cbAdd, 0, \"$safe\")");
        }
        $ffi->CbordExec("SendMessageA($hCombo, $cbSet, 0, 0)");
        $lastSelIdx = 0;
        $renderTable($hEdit, 0);
    } elseif (preg_match('/^SYNCTABLE\s+(\$\w+)\s+(\$\w+)$/i', $cmd, $stm)) {
        $hCombo = $evalVal($stm[1]);
        $hEdit  = $evalVal($stm[2]);
        $cbGet  = (int)($vars['$CB_GETCURSEL'] ?? 0x0147);
        $sel    = (int)$ffi->CbordExec("SendMessageA($hCombo, $cbGet, 0, 0)");
        if ($sel >= 0 && $sel !== $lastSelIdx) {
            $lastSelIdx = $sel;
            $renderTable($hEdit, $sel);
        }
    }
};

foreach ($sections['INIT'] as $step) {
    $execStep($step);
}

$hwndVal = $evalVal($loopTarget);
while ($hwndVal > 0 && $ffi->CbordExec("IsWindow($hwndVal)") > 0) {
    foreach ($sections['LOOP'] as $step) {
        $execStep($step);
    }
    $ffi->CbordExec("Sleep($loopSleep)");
}

foreach ($sections['CLEANUP'] as $step) {
    $execStep($step);
}

exit(0);
