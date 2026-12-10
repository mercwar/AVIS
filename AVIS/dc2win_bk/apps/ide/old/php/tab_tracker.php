<?php
// tab_tracker.php - Parses file paths, resolves tab titles & lexers, and persists open tab state

class AvisTabTracker {
    public static function parseFileMeta(string $rawPath): array {
        $clean = trim(str_replace('/', '\\', $rawPath));
        $title = basename($clean);
        if ($title === '' || $title === '.' || $title === '..') {
            $title = 'Untitled';
        }
        $ext = strtolower(pathinfo($clean, PATHINFO_EXTENSION));
        $lex = match ($ext) {
            'php'              => 'php',
            'avis'             => 'avis',
            'json', 'avisproj' => 'json',
            'rc'               => 'rc',
            'ini'              => 'ini',
            default            => 'c',
        };
        return [
            'path'  => $clean,
            'title' => $title,
            'lex'   => $lex,
        ];
    }

    public static function formatMetaPipe(string $rawPath): string {
        $m = self::parseFileMeta($rawPath);
        return $m['title'] . '|' . $m['lex'] . '|' . $m['path'];
    }
}
