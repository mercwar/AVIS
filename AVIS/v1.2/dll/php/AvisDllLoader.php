<?php
declare(strict_types=1);

require_once dirname((new \ReflectionFunction(static function () {}))->getFileName()) . DIRECTORY_SEPARATOR . 'AvisHeaderParser.php';

class AvisDllLoader
{
    private static string $extDir = '..\\..\\ext';

    /** @var array<string, \FFI> */
    private static array $instances = array();

    public static function setExtDir(string $dir): void
    {
        self::$extDir = rtrim($dir, "\\/");
    }

    public static function getExtDir(): string
    {
        return self::resolvePath(self::$extDir);
    }

    public static function load(string $dllName, string $folderPath): \FFI
    {
        $key = self::normalizeName($dllName);
        if ($key === '') {
            throw new \InvalidArgumentException("You must pass a DLL name.");
        }

        $srcDir = self::resolvePath($folderPath);
        if (!is_dir($srcDir)) {
            throw new \RuntimeException("Folder not found: {$srcDir}");
        }

        $cacheKey = $key . '|' . strtolower($srcDir);
        if (isset(self::$instances[$cacheKey])) {
            return self::$instances[$cacheKey];
        }

        $extDir = self::getExtDir();
        $localDll = $extDir . DIRECTORY_SEPARATOR . $key . '.dll';
        $dllPath = is_file($localDll) ? $localDll : ($key . '.dll');

        $cdefCode = self::buildCdefFromFolder($key, $srcDir, $extDir);

        $defPath = $extDir . DIRECTORY_SEPARATOR . $key . '.def';
        if (!is_file($defPath)) {
            $defPath = $srcDir . DIRECTORY_SEPARATOR . $key . '.def';
        }
        $libPath = $extDir . DIRECTORY_SEPARATOR . $key . '.lib';

        $exports = array();
        if (is_file($defPath)) {
            $exports = AvisHeaderParser::parseDefExports($defPath);
        } elseif (is_file($libPath)) {
            $exports = AvisHeaderParser::parseLibExports($libPath, $key);
        }


        if (!empty($exports)) {
            $cdefCode = AvisHeaderParser::filterToDefExports($cdefCode, $exports);
        }

        $fullCdef = "typedef uint16_t wchar_t;\n" . $cdefCode;
        try {
            $ffi = \FFI::cdef($fullCdef, $dllPath);
        } catch (\FFI\ParserException $e) {
            throw new \RuntimeException("FFI parse failed for '{$key}': " . $e->getMessage());
        }

        self::$instances[$cacheKey] = $ffi;
        return $ffi;
    }

    private static function buildCdefFromFolder(string $dllKey, string $srcDir, string $extDir): string
    {
        // 1. If <dllKey>.def exports AvisGetFunc, it is a compiled *_hdr.dll metadata reflector
        $selfDef = $extDir . DIRECTORY_SEPARATOR . $dllKey . '.def';
        if (is_file($selfDef)) {
            $exports = AvisHeaderParser::parseDefExports($selfDef);
            if (in_array('AvisGetFunc', $exports, true)) {
                return self::metaCdef();
            }
        }

        // 2. Otherwise load <dllKey>.h (or *.h) from $srcDir
        $primaryHeader = $srcDir . DIRECTORY_SEPARATOR . $dllKey . '.h';
        $visitedHeaders = array();
        $rawHeader = '';

        if (is_file($primaryHeader)) {
            $rawHeader = AvisHeaderParser::expandIncludes($primaryHeader, $srcDir, $visitedHeaders);
        } else {
            $hFiles = glob($srcDir . DIRECTORY_SEPARATOR . '*.h');
            if ($hFiles !== false) {
                foreach ($hFiles as $hf) {
                    $rawHeader .= "\n" . AvisHeaderParser::expandIncludes($hf, $srcDir, $visitedHeaders);
                }
            }
        }

        if (trim($rawHeader) !== '') {
            return AvisHeaderParser::sanitizeHeader($rawHeader);
        }

        // 3. Fallback: query *_hdr.dll metadata in $srcDir or $extDir
        $hdrPath = $srcDir . DIRECTORY_SEPARATOR . $dllKey . '_hdr.dll';
        if (!is_file($hdrPath)) {
            $hdrPath = $srcDir . DIRECTORY_SEPARATOR . 'windows_hdr.dll';
        }
        if (!is_file($hdrPath)) {
            $hdrPath = $extDir . DIRECTORY_SEPARATOR . 'windows_hdr.dll';
        }

        if (is_file($hdrPath) && is_file($selfDef)) {
            return self::buildCdefFromHeaderDll($hdrPath, AvisHeaderParser::parseDefExports($selfDef));
        }

        throw new \RuntimeException("No .h header files or *_hdr.dll metadata found for '{$dllKey}' in {$srcDir}");
    }

    private static function metaCdef(): string
    {
        return "int AvisGetConst(const char* name, intptr_t* outVal);\n"
             . "const char* AvisGetType(const char* alias);\n"
             . "size_t AvisGetStructSize(const char* sname);\n"
             . "int AvisGetFieldInfo(const char* sname, const char* fname, const char** outType, size_t* outOffset, size_t* outSize);\n"
             . "int AvisGetFunc(const char* name, const char** outRetType, int* outParamCount, const char* const** outParamTypes);";
    }

    private static function buildCdefFromHeaderDll(string $hdrDllPath, array $funcNames): string
    {
        $hdr = \FFI::cdef(self::metaCdef(), $hdrDllPath);
        $funcDecls = array();
        $referencedTypes = array();
        $outRet    = $hdr->new('const char*');
        $outCount  = $hdr->new('int');
        $outParams = $hdr->new('const char* const*');

        foreach ($funcNames as $fn) {
            if ((int)$hdr->AvisGetFunc($fn, \FFI::addr($outRet), \FFI::addr($outCount), \FFI::addr($outParams)) !== 1) {
                continue;
            }
            $retRaw  = $outRet->cdata !== null ? \FFI::string($outRet->cdata) : 'void';
            $retType = AvisHeaderParser::normalizeCType($retRaw, $referencedTypes);

            $count  = (int)$outCount->cdata;
            $params = array();
            if ($count <= 0) {
                $params[] = 'void';
            } else {
                for ($i = 0; $i < $count; $i++) {
                    $pRaw = $outParams->cdata[$i] !== null ? \FFI::string($outParams->cdata[$i]) : 'void*';
                    $params[] = AvisHeaderParser::normalizeCType($pRaw, $referencedTypes);
                }
            }
            $funcDecls[] = "{$retType} {$fn}(" . implode(', ', $params) . ");";
        }

        $typeDecls = array();
        $seen = array();
        $queue = array_keys($referencedTypes);

        while (!empty($queue)) {
            $rawType = array_shift($queue);
            $base = AvisHeaderParser::stripTypeQualifiers($rawType);
            if ($base === '' || isset($seen[$base]) || AvisHeaderParser::isBuiltinCType($base)) {
                continue;
            }
            $seen[$base] = true;

            $targetPtr = $hdr->AvisGetType($base);
            if ($targetPtr !== null) {
                $target = trim(\FFI::string($targetPtr));
                if ($target !== '' && $target !== $base) {
                    $nested = array();
                    $cleanTarget = AvisHeaderParser::normalizeCType($target, $nested);
                    foreach (array_keys($nested) as $n) {
                        if (!isset($seen[$n])) {
                            $queue[] = $n;
                        }
                    }
                    $typeDecls[] = "typedef {$cleanTarget} {$base};";
                    continue;
                }
            }

            $sz = (int)$hdr->AvisGetStructSize($base);
            if ($sz > 0) {
                $typeDecls[] = "typedef struct {$base} { uint8_t _opaque[{$sz}]; } {$base};";
            }
        }

        return implode("\n", array_reverse($typeDecls)) . "\n" . implode("\n", $funcDecls);
    }

    private static function resolvePath(string $path): string
    {
        $base = $path;
        $isAbs = (strlen($base) >= 3 && ctype_alpha($base[0]) && $base[1] === ':' && ($base[2] === '\\' || $base[2] === '/'))
              || (strlen($base) >= 2 && ($base[0] === '\\' || $base[0] === '/') && ($base[1] === '\\' || $base[1] === '/'));

        if (!$isAbs) {
            $loaderDir = dirname((new \ReflectionClass(self::class))->getFileName());
            $base = $loaderDir . DIRECTORY_SEPARATOR . $base;
        }
        $resolved = realpath($base);
        return $resolved !== false ? $resolved : $base;
    }

    private static function normalizeName(string $dllName): string
    {
        $base = basename($dllName);
        return (string)preg_replace('/\.dll$/i', '', $base);
    }
}

function avis_dll(string $dllName, string $folderPath): \FFI
{
    return AvisDllLoader::load($dllName, $folderPath);
}
