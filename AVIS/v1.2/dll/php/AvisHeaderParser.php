<?php
declare(strict_types=1);

class AvisHeaderParser
{
    public static function expandIncludes(string $headerFile, string $projDir, array &$visited): string
    {
        $real = realpath($headerFile) ?: $headerFile;
        if (isset($visited[$real]) || !is_file($real)) {
            return '';
        }
        $visited[$real] = true;

        $content = file_get_contents($real);
        if ($content === false) {
            return '';
        }

        $baseDir = dirname($real);
        $projectsRoot = dirname($projDir);

        return (string)preg_replace_callback(
            '/^\s*#\s*include\s*"([^"]+)"/m',
            function (array $m) use ($baseDir, $projDir, $projectsRoot, &$visited): string {
                $incName = $m[1];
                $incBase = basename($incName);
                $shortFolder = (string)preg_replace('/^avis_|\.h$/i', '', $incBase);

                $candidates = array(
                    $baseDir . DIRECTORY_SEPARATOR . $incName,
                    $projDir . DIRECTORY_SEPARATOR . $incBase,
                    $projectsRoot . DIRECTORY_SEPARATOR . $shortFolder . DIRECTORY_SEPARATOR . $incBase,
                    $projectsRoot . DIRECTORY_SEPARATOR . pathinfo($incBase, PATHINFO_FILENAME) . DIRECTORY_SEPARATOR . $incBase,
                );

                foreach ($candidates as $cand) {
                    if (is_file($cand)) {
                        return self::expandIncludes($cand, $projDir, $visited);
                    }
                }
                return '';
            },
            $content
        );
    }

    public static function sanitizeHeader(string $headerContent): string
    {
        $clean = (string)preg_replace('/\/\*.*?\*\//s', '', $headerContent);
        $clean = (string)preg_replace('/\/\/.*$/m', '', $clean);
        $clean = (string)preg_replace('/\\\\\r?\n/', ' ', $clean);
        $clean = (string)preg_replace('/^\s*#.*$/m', '', $clean);
        $clean = (string)preg_replace('/extern\s+"C"\s*\{/', '', $clean);
        $clean = (string)preg_replace('/^\s*\}\s*;?\s*$/m', '', $clean);
        $clean = (string)preg_replace(
            '/\b(AVIS_EXPORT|AVIS_[A-Z0-9_]*_API|AVIS_CALL|__declspec\s*\([^)]*\)|CALLBACK|WINAPI|__stdcall|__cdecl|__fastcall|__inline|inline|static)\b/',
            '',
            $clean
        );
        $clean = self::stripFunctionBodies($clean);

        $dummy = array();
        return self::normalizeCType($clean, $dummy);
    }

    private static function stripFunctionBodies(string $code): string
    {
        $out = '';
        $len = strlen($code);
        $depth = 0;
        $inFuncBody = false;

        for ($i = 0; $i < $len; $i++) {
            $ch = $code[$i];
            if ($ch === '{') {
                if ($depth === 0) {
                    $lookback = trim(substr($out, max(0, strlen($out) - 160)));
                    if (preg_match('/\)\s*$/', $lookback)) {
                        $inFuncBody = true;
                    }
                }
                $depth++;
                if (!$inFuncBody) {
                    $out .= $ch;
                }
            } elseif ($ch === '}') {
                if ($depth > 0) {
                    $depth--;
                }
                if ($inFuncBody) {
                    if ($depth === 0) {
                        $inFuncBody = false;
                        $out .= ';';
                    }
                } else {
                    $out .= $ch;
                }
            } else {
                if (!$inFuncBody) {
                    $out .= $ch;
                }
            }
        }
        return $out;
    }

    public static function normalizeCType(string $cType, array &$referencedTypes): string
    {
        $t = trim((string)preg_replace('/\b(AVIS_[A-Z0-9_]*_API|AVIS_EXPORT|AVIS_CALL|WINAPI|CALLBACK|__stdcall|__cdecl)\b/', '', $cType));

        $map = array(
            '/\bAVIS_WCHAR\b/'  => 'wchar_t',
            '/\bAVIS_HANDLE\b/' => 'void*',
            '/\bHWND\b/'        => 'void*',
            '/\bHINSTANCE\b/'   => 'void*',
            '/\bHMODULE\b/'     => 'void*',
            '/\bHDC\b/'         => 'void*',
            '/\bHANDLE\b/'      => 'void*',
            '/\bLPVOID\b/'      => 'void*',
            '/\bLPCVOID\b/'     => 'const void*',
            '/\bLPWSTR\b/'      => 'wchar_t*',
            '/\bLPCWSTR\b/'     => 'const wchar_t*',
            '/\bLPSTR\b/'       => 'char*',
            '/\bLPCSTR\b/'      => 'const char*',
            '/\bBOOL\b/'        => 'int',
            '/\bDWORD\b/'       => 'uint32_t',
            '/\bUINT\b/'        => 'uint32_t',
            '/\bWPARAM\b/'      => 'uintptr_t',
            '/\bLPARAM\b/'      => 'intptr_t',
            '/\bLRESULT\b/'     => 'intptr_t',
            '/\bHRESULT\b/'     => 'long',
            '/\bINT_PTR\b/'     => 'intptr_t',
            '/\bUINT_PTR\b/'    => 'uintptr_t',
            '/\bULONG_PTR\b/'   => 'uintptr_t',
            '/\bLONG_PTR\b/'    => 'intptr_t',
            '/\bSIZE_T\b/'      => 'size_t',
        );
        $t = trim((string)preg_replace(array_keys($map), array_values($map), $t));

        $base = self::stripTypeQualifiers($t);
        if ($base !== '' && !self::isBuiltinCType($base)) {
            $referencedTypes[$base] = true;
        }

        return $t;
    }

    public static function stripTypeQualifiers(string $type): string
    {
        $clean = (string)preg_replace('/\b(const|volatile|struct|enum|union)\b/', '', $type);
        $clean = str_replace('*', '', $clean);
        $bracketPos = strpos($clean, '[');
        if ($bracketPos !== false) {
            $clean = substr($clean, 0, $bracketPos);
        }
        return trim($clean);
    }

    public static function isBuiltinCType(string $name): bool
    {
        static $builtins = array(
            'void' => 1, 'char' => 1, 'short' => 1, 'int' => 1, 'long' => 1,
            'float' => 1, 'double' => 1, 'signed' => 1, 'unsigned' => 1,
            'int8_t' => 1, 'uint8_t' => 1, 'int16_t' => 1, 'uint16_t' => 1,
            'int32_t' => 1, 'uint32_t' => 1, 'int64_t' => 1, 'uint64_t' => 1,
            'size_t' => 1, 'ssize_t' => 1, 'intptr_t' => 1, 'uintptr_t' => 1,
            'wchar_t' => 1, 'bool' => 1, '_Bool' => 1,
        );
        return isset($builtins[$name]);
    }

    public static function parseDefExports(string $defPath): array
    {
        $lines = file($defPath, FILE_IGNORE_NEW_LINES | FILE_SKIP_EMPTY_LINES);
        if ($lines === false) {
            return array();
        }

        $inExports = false;
        $symbols = array();

        foreach ($lines as $line) {
            $line = preg_replace('/;.*$/', '', $line);
            $line = trim((string)$line);
            if ($line === '' || stripos($line, 'LIBRARY') === 0 || stripos($line, 'DESCRIPTION') === 0) {
                continue;
            }
            if (strcasecmp($line, 'EXPORTS') === 0) {
                $inExports = true;
                continue;
            }
            if ($inExports) {
                $tokens = preg_split('/\s+/', $line);
                if (!empty($tokens[0])) {
                    $parts = explode('=', $tokens[0]);
                    $symbols[] = trim($parts[0]);
                }
            }
        }

        return $symbols;
    }

    public static function parseLibExports(string $libPath, string $dllKey): array
    {
        $bin = file_get_contents($libPath);
        if ($bin === false) {
            return array();
        }

        $pattern = '/([A-Za-z_][A-Za-z0-9_@?]*)\x00' . preg_quote($dllKey . '.dll', '/') . '\x00/i';
        if (!preg_match_all($pattern, $bin, $matches)) {
            return array();
        }

        $symbols = array();
        foreach ($matches[1] as $rawSym) {
            $clean = preg_replace('/@\d+$/', '', $rawSym);
            $clean = ltrim((string)$clean, '_');
            if ($clean !== '') {
                $symbols[$clean] = true;
            }
        }

        return array_keys($symbols);
    }

    public static function filterToDefExports(string $cdef, array $exports): string
    {
        $exportMap = array_flip($exports);
        $statements = array();
        $current = '';
        $depth = 0;
        $len = strlen($cdef);

        for ($i = 0; $i < $len; $i++) {
            $ch = $cdef[$i];
            if ($ch === '{') {
                $depth++;
            } elseif ($ch === '}' && $depth > 0) {
                $depth--;
            }

            if ($ch === ';' && $depth === 0) {
                $statements[] = $current;
                $current = '';
            } else {
                $current .= $ch;
            }
        }
        if (trim($current) !== '') {
            $statements[] = $current;
        }

        $kept = array();
        foreach ($statements as $stmt) {
            $trimmed = trim($stmt);
            if ($trimmed === '') {
                continue;
            }
            if (preg_match('/^(typedef|struct|enum|union)\b/', $trimmed)) {
                if (preg_match('/^typedef\s+([A-Za-z0-9_*\s]+?)\s+([A-Za-z_][A-Za-z0-9_*]*)\s*$/', $trimmed, $tm)) {
                    $lhs = preg_replace('/\s+/', '', $tm[1]);
                    $rhs = preg_replace('/\s+/', '', $tm[2]);
                    if ($lhs === $rhs) {
                        continue;
                    }
                }
                $kept[] = $trimmed . ';';
                continue;
            }
            $openParen = strrpos($trimmed, '(');
            if ($openParen !== false) {
                $beforeParen = trim(substr($trimmed, 0, $openParen));
                if (preg_match('/([A-Za-z_][A-Za-z0-9_]*)$/', $beforeParen, $m)) {
                    if (isset($exportMap[$m[1]])) {
                        $kept[] = $trimmed . ';';
                    }
                }
            }
        }

        return implode("\n", $kept);
    }
}
