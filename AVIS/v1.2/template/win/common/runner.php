<?php
require_once __DIR__ . '\window_runner.php';
require_once __DIR__ . '\controls_runner.php';
require_once __DIR__ . '\proc_runner.php';

$rcPath = $argv[1] ?? '';
if ($rcPath === '' || !file_exists($rcPath)) {
    exit(1);
}

$jsonText = '';
$ext = strtolower(pathinfo($rcPath, PATHINFO_EXTENSION));

if ($ext === 'rc') {
    $rcBody = file_get_contents($rcPath);
    if (preg_match('/^\s*\d+\s+RCDATA\s+"([^"]+)"/mi', $rcBody, $m)) {
        $target = str_replace(['\\\\', '/'], '\\', $m[1]);
        if (!preg_match('/^[a-zA-Z]:\\\\/', $target)) {
            $baseDir = dirname(realpath($rcPath));
            $resolved = realpath($baseDir . '\\' . $target);
            if ($resolved !== false) {
                $target = $resolved;
            }
        }
        if (file_exists($target)) {
            $jsonText = file_get_contents($target);
        }
    }
} elseif ($ext === 'json') {
    $jsonText = file_get_contents($rcPath);
}

$appSpec = json_decode($jsonText, true);
if (!is_array($appSpec)) {
    exit(1);
}

$dllName = $appSpec['dll'] ?? 'cbord.dll';
$ffi = FFI::cdef("
    int      CbordGetConst(const char* name, intptr_t* outVal);
    intptr_t CbordExec(const char* expr);
", $dllName);

// 1. Initialize Window Runner
$winRunner = new AvisWindowRunner($ffi);
$winRunner->registerClass($appSpec['class'] ?? []);
$hwnd = $winRunner->createWindow($appSpec['window'] ?? []);

if ($hwnd <= 0) {
    exit(1);
}

// 2. Initialize Controls Runner
$ctrlsRunner = new AvisControlsRunner($winRunner);
$ctrlsRunner->buildAll($appSpec['controls'] ?? []);

// 3. Initialize Proc Runner & run onInit
$procRunner = new AvisProcRunner($winRunner, $ctrlsRunner);
$procs      = $appSpec['procs'] ?? [];

$procRunner->runProcList($procs['onInit'] ?? []);

// 4. Run Message Loop with onLoop procs
$winRunner->runLoop($appSpec['loop'] ?? [], function() use ($procRunner, $procs) {
    $procRunner->runProcList($procs['onLoop'] ?? []);
});

// 5. Run onCleanup procs and unregister window class
$procRunner->runProcList($procs['onCleanup'] ?? []);
$winRunner->cleanup();

exit(0);
