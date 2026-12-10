<?php
declare(strict_types=1);

require_once __DIR__ . '/msvc_tree.php';
require_once __DIR__ . '/msvc_codegen.php';

$action   = $argv[1] ?? 'refresh';
$target   = $argv[2] ?? '';
$rootDir  = 'apps\\avis';
$manifest = 'apps\\avis\\workspace\\.tree_manifest.txt';

if ($action === 'new_c') {
    $ws = $rootDir . '\\workspace';
    if (!is_dir($ws)) mkdir($ws, 0777, true);
    $idx = 2;
    while (file_exists($ws . "\\Form{$idx}.c")) {
        $idx++;
    }
    $name = "Form{$idx}";
    file_put_contents($ws . "\\{$name}.c", avis_gen_c_form($name));
} elseif ($action === 'new_rc') {
    $ws = $rootDir . '\\workspace';
    if (!is_dir($ws)) mkdir($ws, 0777, true);
    file_put_contents($ws . '\\resource.rc', avis_gen_rc_template('AvisApp'));
} elseif ($action === 'delete' && $target !== '') {
    $clean = ltrim(str_replace(['/', '..'], ['\\', ''], $target), '\\');
    $full  = $rootDir . '\\' . $clean;
    if (is_file($full) && basename($full) !== 'main.avis') {
        unlink($full);
    }
}

avis_build_msvc_tree($rootDir, $manifest);
