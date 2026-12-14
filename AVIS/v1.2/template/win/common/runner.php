<?php
require_once __DIR__ . '\window_runner.php';
require_once __DIR__ . '\controls_runner.php';
require_once __DIR__ . '\proc_runner.php';
require_once __DIR__ . '\events_runner.php';
require_once __DIR__ . '\theme_runner.php';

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

// 2. Validate JSON via avis_json.dll when available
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
            exit(1);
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

// 4. Preload all DLLs declared in JSON "preload" array
$preloadedModules = [];
foreach ($appSpec['preload'] ?? [] as $modEntry) {
    $modPath = is_array($modEntry) ? ($modEntry['dll'] ?? '') : (string)$modEntry;
    $modPath = trim($modPath);
    if ($modPath === '') continue;

    if ($extDir !== '' && strpos($modPath, '\\') === false && !file_exists($modPath) && file_exists($extDir . '\\' . $modPath)) {
        $modPath = $extDir . '\\' . $modPath;
    }

    $escMod = str_replace(['\\', '"'], ['\\\\', '\"'], $modPath);
    $hMod   = (int)$ffi->CbordExec("LoadLibraryA(\"$escMod\")");
    if ($hMod !== 0) {
        $preloadedModules[$modPath] = $hMod;
    }
}

// 5. Initialize Window & Controls Runners
$winRunner = new AvisWindowRunner($ffi);
$winRunner->registerClass($appSpec['class'] ?? []);
$hwnd = $winRunner->createWindow($appSpec['window'] ?? []);

if ($hwnd <= 0) {
    exit(1);
}

$ctrlsRunner = new AvisControlsRunner($winRunner);
$ctrlsRunner->buildAll($appSpec['controls'] ?? []);

// Apply Robo Fire Gem Blackglass & Gold theme when enabled
$themeRunner = null;
if (($appSpec['theme'] ?? '') === 'fire_gem_gold') {
    $themeRunner = new AvisThemeRunner($winRunner);
    $themeRunner->applyBlackglassGold($hwnd, $appSpec['controls'] ?? [], $ctrlsRunner->handles);
}

// 6. Initialize Proc Runner & run onInit
$procRunner = new AvisProcRunner($winRunner, $ctrlsRunner);
$procs      = $appSpec['procs'] ?? [];
$procRunner->runProcList($procs['onInit'] ?? []);

// 7. Load VB-style Code-Behind & fire Form_Load($ctx)
$eventsRunner = new AvisEventsRunner($winRunner, $ctrlsRunner);
$codeBehind   = $appSpec['codeBehind'] ?? '';
if ($codeBehind !== '' && !preg_match('/^[a-zA-Z]:\\\\/', $codeBehind) && $jsonFile !== '') {
    $codeBehind = dirname($jsonFile) . '\\' . str_replace('/', '\\', $codeBehind);
}
$eventsRunner->loadCodeBehind($codeBehind, $appSpec['controls'] ?? [], $appSpec['events'] ?? []);

// 8. Run Message Loop with onLoop procs, VB event polling & theme overlay repaint
$winRunner->runLoop($appSpec['loop'] ?? [], function() use ($procRunner, $procs, $eventsRunner, $themeRunner) {
    $procRunner->runProcList($procs['onLoop'] ?? []);
    $eventsRunner->pollEvents();
    if ($themeRunner !== null) {
        $themeRunner->paintOverlay();
    }
});

// 9. Fire Form_Unload($ctx), run onCleanup, unregister class, and free preloaded DLLs
$eventsRunner->unload();
$procRunner->runProcList($procs['onCleanup'] ?? []);
$winRunner->cleanup();

foreach ($preloadedModules as $hMod) {
    if ($hMod !== 0) {
        $ffi->CbordExec("FreeLibrary($hMod)");
    }
}

exit(0);
