<?php
// tree_loader.php - Builds Nested Solution & Folder Tree Specs for avis_tree.dll

class AvisTreeBuilder {
    public static function scanDirectory(string $rootDir, string $relSub = 'apps/ide', int $depth = 0, int $maxDepth = 3): string {
        $rootNorm = rtrim(str_replace('\\', '/', $rootDir), '/');
        $target   = ($relSub !== '') ? ($rootNorm . '/' . trim(str_replace('\\', '/', $relSub), '/')) : $rootNorm;
        if (!is_dir($target)) return '';

        $out = [];
        if ($depth === 0) {
            $winRoot = str_replace('/', '\\', $target);
            $out[] = "0|1|" . basename($target) . "|" . $winRoot;
            $depth = 1;
        }

        $entries = scandir($target);
        $dirs  = [];
        $files = [];
        foreach ($entries as $item) {
            if ($item === '.' || $item === '..') continue;
            $full = $target . '/' . $item;
            if (is_dir($full)) {
                $dirs[] = $item;
            } else {
                $files[] = $item;
            }
        }

        foreach ($dirs as $d) {
            $winPath = str_replace('/', '\\', $target . '/' . $d);
            $out[] = "{$depth}|1|{$d}|{$winPath}";
            if ($depth < $maxDepth) {
                $subRel = ($relSub !== '') ? ($relSub . '/' . $d) : $d;
                $childSpec = self::scanDirectory($rootNorm, $subRel, $depth + 1, $maxDepth);
                if ($childSpec !== '') $out[] = $childSpec;
            }
        }

        foreach ($files as $f) {
            $winPath = str_replace('/', '\\', $target . '/' . $f);
            $out[] = "{$depth}|0|{$f}|{$winPath}";
        }

        return implode("\n", $out);
    }
}
