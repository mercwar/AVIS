<?php
declare(strict_types=1);

function avis_extract_symbols(string $filePath, string $outManifest): int {
    $path = str_replace('/', '\\', $filePath);
    if (!is_file($path)) {
        return 0;
    }

    $raw = file_get_contents($path);
    if ($raw === false) {
        return 0;
    }

    // Handle UTF-16LE BOM or null-padded wide text gracefully
    if (str_starts_with($raw, "\xFF\xFE")) {
        $raw = mb_convert_encoding(substr($raw, 2), 'UTF-8', 'UTF-16LE');
    }

    $ext   = strtolower(pathinfo($path, PATHINFO_EXTENSION));
    $lines = preg_split('/\r\n|\r|\n/', $raw) ?: [];

    $types = [];
    $vars  = [];
    $funcs = [];

    foreach ($lines as $line) {
        $t = trim($line);
        if ($t === '' || str_starts_with($t, ';') || str_starts_with($t, '//')) {
            continue;
        }

        if ($ext === 'avis') {
            if (preg_match('/^struct\s+([A-Za-z0-9_]+)\s*=\s*([A-Za-z0-9_]+)/i', $t, $m)) {
                $types[] = "[Type] {$m[1]} : {$m[2]}";
            } elseif (preg_match('/^let\s+([A-Za-z0-9_]+)\s*=/i', $t, $m)) {
                $vars[] = "[Var] {$m[1]}";
            } elseif (preg_match('/^(wndproc|proc)\s+([A-Za-z0-9_]+\s*\([^)]*\))/i', $t, $m)) {
                $funcs[] = "[Func] {$m[2]}";
            }
        } elseif ($ext === 'c' || $ext === 'h') {
            if (preg_match('/^(typedef\s+struct|struct)\s+([A-Za-z0-9_]+)/', $t, $m)) {
                $types[] = "[Type] {$m[2]}";
            } elseif (preg_match('/^(?:static\s+|const\s+|extern\s+)*[A-Za-z_][A-Za-z0-9_*\s]+\s+([A-Za-z_][A-Za-z0-9_]*)\s*(?:=|;)/', $t, $m)) {
                if (!in_array($m[1], ['return', 'if', 'while', 'for', 'switch'], true)) {
                    $vars[] = "[Var] {$m[1]}";
                }
            } elseif (preg_match('/^[A-Za-z_][A-Za-z0-9_*\s]+\s+([A-Za-z_][A-Za-z0-9_]*\s*\([^;]*\))\s*\{?$/', $t, $m)) {
                if (!preg_match('/^(if|while|for|switch)\b/', $m[1])) {
                    $funcs[] = "[Func] {$m[1]}";
                }
            }
        } elseif ($ext === 'php') {
            if (preg_match('/^(?:class|interface|trait|enum)\s+([A-Za-z0-9_]+)/', $t, $m)) {
                $types[] = "[Type] {$m[1]}";
            } elseif (preg_match('/^\$([A-Za-z0-9_]+)\s*=/', $t, $m)) {
                $vars[] = "[Var] \${$m[1]}";
            } elseif (preg_match('/^function\s+([A-Za-z0-9_]+\s*\([^)]*\))/', $t, $m)) {
                $funcs[] = "[Func] {$m[1]}";
            }
        }
    }

    $out   = [];
    $out[] = '=== ' . basename($path) . ' ===';
    $out[] = '-- TYPES (' . count($types) . ') --';
    foreach (array_unique($types) as $item) {
        $out[] = $item;
    }
    $out[] = '-- VARIABLES (' . count($vars) . ') --';
    foreach (array_slice(array_unique($vars), 0, 60) as $item) {
        $out[] = $item;
    }
    $out[] = '-- FUNCTIONS (' . count($funcs) . ') --';
    foreach (array_unique($funcs) as $item) {
        $out[] = $item;
    }

    $outDir = dirname($outManifest);
    if (!is_dir($outDir)) {
        mkdir($outDir, 0777, true);
    }

    file_put_contents($outManifest, implode("\n", $out));
    return count($out);
}

$targetFile = $argv[1] ?? '';
$manifest   = $argv[2] ?? 'apps\\avis\\workspace\\.symbols_manifest.txt';
if ($targetFile !== '') {
    avis_extract_symbols($targetFile, $manifest);
}
