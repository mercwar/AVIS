<?php
declare(strict_types=1);

$scanRoot = realpath(__DIR__ . '\\..') ?: 'C:\\Mercwar-AI\\dc2win\\dc2win_bk\\AVIS\\apps\\avis_v2';
$mode     = $_GET['format'] ?? ($argv[1] ?? 'pipe');

function scanProjectTree(string $baseDir, string $relPrefix = '', int $depth = 1): array {
    $rows  = [];
    $items = scandir($baseDir);
    if ($items === false) {
        return $rows;
    }

    $dirs  = [];
    $files = [];
    foreach ($items as $name) {
        if ($name[0] === '.') {
            continue;
        }
        $full = $baseDir . '\\' . $name;
        if (is_dir($full)) {
            $dirs[] = $name;
        } else {
            $files[] = $name;
        }
    }

    natcasesort($dirs);
    natcasesort($files);

    foreach ($dirs as $d) {
        $tag    = $relPrefix !== '' ? $relPrefix . '\\' . $d : $d;
        $rows[] = ['depth' => $depth, 'label' => $d, 'tag' => $tag, 'isFolder' => 1];
        $rows   = array_merge($rows, scanProjectTree($baseDir . '\\' . $d, $tag, $depth + 1));
    }

    foreach ($files as $f) {
        $tag    = $relPrefix !== '' ? $relPrefix . '\\' . $f : $f;
        $rows[] = ['depth' => $depth, 'label' => $f, 'tag' => $tag, 'isFolder' => 0];
    }

    return $rows;
}

$tree = array_merge(
    [['depth' => 0, 'label' => 'AVIS Studio v2', 'tag' => '.', 'isFolder' => 1]],
    scanProjectTree($scanRoot)
);

if ($mode === 'json') {
    header('Content-Type: application/json; charset=utf-8');
    echo json_encode(['root' => $scanRoot, 'items' => $tree], JSON_PRETTY_PRINT | JSON_UNESCAPED_SLASHES) . "\n";
    exit(0);
}

foreach ($tree as $node) {
    echo "{$node['depth']}|{$node['label']}|{$node['tag']}|{$node['isFolder']}\n";
}
