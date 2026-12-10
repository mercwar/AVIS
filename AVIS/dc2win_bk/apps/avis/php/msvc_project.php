<?php
declare(strict_types=1);

/**
 * Scans a workspace directory for .c, .h, .def, .rc, .avis, and .ini files
 * and returns a structured manifest for the AVIS IDE TreeView & Property Inspector.
 */
function avis_scan_project(string $rootDir): string {
    $root = rtrim(str_replace('/', '\\', $rootDir), '\\');
    if (!is_dir($root)) {
        return json_encode(['ok' => false, 'error' => 'Directory not found: ' . $root]);
    }

    $allowed = ['c', 'h', 'def', 'rc', 'avis', 'php', 'ini', 'bat'];
    $files   = [];

    $it = new RecursiveIteratorIterator(
        new RecursiveDirectoryIterator($root, FilesystemIterator::SKIP_DOTS)
    );

    foreach ($it as $file) {
        if (!$file->isFile()) continue;
        $ext = strtolower($file->getExtension());
        if (!in_array($ext, $allowed, true)) continue;

        $full = $file->getPathname();
        $rel  = ltrim(substr($full, strlen($root)), '\\');
        $files[] = [
            'name' => $file->getFilename(),
            'rel'  => $rel,
            'ext'  => $ext,
            'size' => $file->getSize(),
        ];
    }

    return json_encode([
        'ok'    => true,
        'root'  => $root,
        'count' => count($files),
        'files' => $files,
    ], JSON_UNESCAPED_SLASHES);
}

if (PHP_SAPI === 'cli' && isset($argv[1])) {
    echo avis_scan_project($argv[1]);
}
