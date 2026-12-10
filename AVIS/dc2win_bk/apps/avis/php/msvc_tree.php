<?php
declare(strict_types=1);

$scanRoot = realpath(__DIR__ . '\\..') ?: 'C:\\Mercwar-AI\\dc2win\\dc2win_bk\\AVIS\\apps\\avis';
$subFile  = $scanRoot . '\\workspace\\.tree_sub.txt';

$relSub = '';
if (is_file($subFile)) {
    $relSub = trim((string)file_get_contents($subFile), "\\/ \t\r\n\0");
    @unlink($subFile);
}

$targetDir = $relSub !== '' ? $scanRoot . '\\' . $relSub : $scanRoot;
if (!is_dir($targetDir)) {
    exit(0);
}

$items = scandir($targetDir);
if ($items === false) {
    exit(0);
}

$dirs  = [];
$files = [];

foreach ($items as $name) {
    if ($name[0] === '.') {
        continue;
    }
    $full = $targetDir . '\\' . $name;
    if (is_dir($full)) {
        $dirs[] = $name;
    } else {
        $files[] = $name;
    }
}

natcasesort($dirs);
natcasesort($files);

$lines = [];
if ($relSub === '') {
    $lines[] = "0|Project1 (AVIS + MSVC)||1";
    $depth = 1;
} else {
    $depth = 0;
}

$childDepth = $depth + 1;

foreach ($dirs as $d) {
    $tag = $relSub !== '' ? $relSub . '\\' . $d : $d;
    $lines[] = "{$depth}|{$d}|{$tag}|1";
    $lines[] = "{$childDepth}|Loading...|__placeholder__|0";
}

foreach ($files as $f) {
    $tag = $relSub !== '' ? $relSub . '\\' . $f : $f;
    $lines[] = "{$depth}|{$f}|{$tag}|0";
}

echo implode("\n", $lines) . "\n";
