<?php
declare(strict_types=1);

/**
 * Compiles a C / Win32 project using MSVC (cl.exe / rc.exe) configured in ide.ini
 * and returns compiler diagnostics + exit status to the AVIS IDE Output pane.
 */
function avis_run_msvc_build(string $iniPath, string $projectDir, string $targetName = 'app.exe'): string {
    $cfg = is_file($iniPath) ? parse_ini_file($iniPath, true) : [];
    $vcvars = $cfg['msvc']['vcvars64'] ?? 'C:\\Program Files\\Microsoft Visual Studio\\2022\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat';
    $cflags = $cfg['msvc']['cflags']   ?? '/nologo /O2 /W3 /MD';
    $libs   = $cfg['msvc']['libs']     ?? 'user32.lib kernel32.lib gdi32.lib shell32.lib advapi32.lib comctl32.lib';

    $dir = rtrim(str_replace('/', '\\', $projectDir), '\\');
    if (!is_dir($dir)) {
        return json_encode(['ok' => false, 'code' => -1, 'output' => 'Invalid project directory']);
    }

    $cFiles  = glob($dir . '\\*.c') ?: [];
    $rcFiles = glob($dir . '\\*.rc') ?: [];
    $defFile = glob($dir . '\\*.def')[0] ?? '';

    if (empty($cFiles)) {
        return json_encode(['ok' => false, 'code' => -1, 'output' => 'No .c source files found in ' . $dir]);
    }

    $resArg = '';
    $rcCmd  = '';
    if (!empty($rcFiles)) {
        $rcSrc  = escapeshellarg($rcFiles[0]);
        $resOut = escapeshellarg($dir . '\\app.res');
        $rcCmd  = "rc.exe /nologo /fo {$resOut} {$rcSrc} && ";
        $resArg = $resOut;
    }

    $defArg = $defFile !== '' ? '/DEF:' . escapeshellarg($defFile) : '';
    $isDll  = str_ends_with(strtolower($targetName), '.dll');
    $linkType = $isDll ? '/DLL ' . $defArg : '/SUBSYSTEM:WINDOWS';

    $srcList = implode(' ', array_map('escapeshellarg', $cFiles));
    $outPath = escapeshellarg($dir . '\\' . $targetName);

    $cmd = sprintf(
        'cmd /c ""%s" >nul 2>&1 && cd /d "%s" && %scl.exe %s %s %s /link %s /OUT:%s %s 2>&1"',
        $vcvars,
        $dir,
        $rcCmd,
        $cflags,
        $srcList,
        $resArg,
        $linkType,
        $outPath,
        $libs
    );

    $output = [];
    $code   = 0;
    exec($cmd, $output, $code);

    return json_encode([
        'ok'     => ($code === 0),
        'code'   => $code,
        'target' => $dir . '\\' . $targetName,
        'output' => implode("\r\n", $output),
    ], JSON_UNESCAPED_SLASHES);
}

if (PHP_SAPI === 'cli' && isset($argv[1], $argv[2])) {
    echo avis_run_msvc_build($argv[1], $argv[2], $argv[3] ?? 'app.exe');
}
