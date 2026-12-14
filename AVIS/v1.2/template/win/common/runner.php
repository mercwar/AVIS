<?php
require_once __DIR__ . '\window_runner.php';
require_once __DIR__ . '\controls_runner.php';
require_once __DIR__ . '\proc_runner.php';

$rcPath = $argv[1] ?? '';
if ($rcPath === '' || !file_exists($rcPath)) {
    exit(1);
}

// 1. Resolve JSON payload from .rc (101 RCDATA "...") or direct .json path
$jsonFile = '';
$jsonText = '';
$ext      = strtolower(pathinfo($rcPath, PATHINFO_EXTENSION));

if ($ext === 'rc') {
    $rcBody = file_get_contents($rcPath);
    if (preg_match('/^\s*\d+\s+RCDATA\s+"([^"]+)"/mi', $rcBody, $m)) {
        $target = str_replace(['\\\\', '/'], '\\', $m[1]);
        if (!preg_match('/^[a-zA-Z]:\\\\/', $target)) {
            $baseDir  = dirname(realpath($rcPath));
            $resolved = realpath($baseDir . '\\' . $target);
            if ($resolved !== false) {
                $target = $resolved;
            }
        }
        if (file_exists($target)) {
            $jsonFile = $target;
            $jsonText = file_get_contents($target);
        }
    }
} elseif ($ext === 'json') {
    $jsonFile = realpath($rcPath) ?: $rcPath;
    $jsonText = file_get_contents($jsonFile);
}

if ($jsonText === '') {
    exit(1);
}

// 2. Validate JSON via avis_json.dll when available, then decode structure
$extDir = realpath(__DIR__ . '\..\..\..\ext') ?: '';
$jsonDllPath = ($extDir !== '' && file_exists($extDir . '\avis_json.dll'))
    ? ($extDir . '\avis_json.dll')
    : 'avis_json.dll';

if (file_exists($jsonDllPath) && $jsonFile !== '') {
    $jFfi = FFI::cdef("
        int      AvisJson_IsReady(void);
        intptr_t AvisJson_ParseFileW(const uint16_t* pathW);
        void     AvisJson_Free(intptr_t doc);
    ", $jsonDllPath);

    if ($jFfi->AvisJson_IsReady() != 0) {
        $bytes = array_values(unpack('C*', $jsonFile . "\0"));
        $wLen  = count($bytes);
        $wBuf  = $jFfi->new("uint16_t[$wLen]");
        for ($i = 0; $i < $wLen; $i++) {
            $wBuf[$i] = $bytes[$i];
        }
        $doc = $jFfi->AvisJson_ParseFileW($wBuf);

        if ($doc === 0) {
            exit(1); // Invalid JSON according to avis_json.dll
        }
        $jFfi->AvisJson_Free($doc);
    }
}

$appSpec = json_decode($jsonText, true);
if (!is_array($appSpec)) {
    exit(1);
}

// 3. Bind primary dispatcher DLL (cbord.dll)
$dllName = $appSpec['dll'] ?? 'cbord.dll';
$ffi = FFI::cdef("
    int      CbordGetConst(const char* name, intptr_t* outVal);
    intptr_t CbordExec(const char* expr);
", $dllName);

// 4. Preload all DLLs declared in JSON "preload" array via LoadLibraryA
$preloadedModules = [];
foreach ($appSpec['preload'] ?? [] as $modEntry) {
    $modPath = is_array($modEntry) ? ($modEntry['dll'] ?? '') : (string)$modEntry;
    $modPath = trim($modPath);
    if ($modPath === '') continue;

    // Resolve relative to ext\ if bare filename isn't in CWD
    if ($extDir !== '' && strpos($modPath, '\\') === false && !file_exists($modPath) && file_exists($extDir . '\\' . $modPath)) {
        $modPath = $extDir . '\\' . $modPath;
    }

    $escMod = str_replace(['\\', '"'], ['\\\\', '\"'], $modPath);
    $hMod   = (int)$ffi->CbordExec("LoadLibraryA(\"$escMod\")");
    if ($hMod !== 0) {
        $preloadedModules[$modPath] = $hMod;
    }
}

// 5. Initialize Window Runner
$winRunner = new AvisWindowRunner($ffi);
$winRunner->registerClass($appSpec['class'] ?? []);
$hwnd = $winRunner->createWindow($appSpec['window'] ?? []);

if ($hwnd <= 0) {
    exit(1);
}

// 6. Initialize Controls Runner
$ctrlsRunner = new AvisControlsRunner($winRunner);
$ctrlsRunner->buildAll($appSpec['controls'] ?? []);

// 7. Initialize Proc Runner & run onInit
$procRunner = new AvisProcRunner($winRunner, $ctrlsRunner);
$procs      = $appSpec['procs'] ?? [];

$procRunner->runProcList($procs['onInit'] ?? []);

// 8. Run Message Loop with onLoop procs
$winRunner->runLoop($appSpec['loop'] ?? [], function() use ($procRunner, $procs) {
    $procRunner->runProcList($procs['onLoop'] ?? []);
});

// 9. Run onCleanup procs, unregister class, and free preloaded DLLs
$procRunner->runProcList($procs['onCleanup'] ?? []);
$winRunner->cleanup();

foreach ($preloadedModules as $hMod) {
    if ($hMod !== 0) {
        $ffi->CbordExec("FreeLibrary($hMod)");
    }
}

exit(0);
