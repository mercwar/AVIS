<?php
if (!class_exists('AvisDllLoader', false)) {
    require_once __DIR__ . DIRECTORY_SEPARATOR . 'AvisDllLoader.php';
}

class AvisControlLoader
{
    private static int $nextControlId = 1001;
    private static array $mounted = array();

    public static function placeFromJsonNode($jsonNode, $parentHwnd): array
    {
        if (is_string($jsonNode)) {
            $node = json_decode($jsonNode, true);
            if (!is_array($node)) {
                throw new \RuntimeException("Invalid control JSON node: " . json_last_error_msg());
            }
        } elseif (is_array($jsonNode)) {
            $node = $jsonNode;
        } else {
            throw new \InvalidArgumentException("Control JSON node must be a JSON string or array.");
        }

        $name   = (string)($node['name'] ?? ($node['dll'] ?? ($node['control'] ?? '')));
        $folder = (string)($node['folder'] ?? ($node['path'] ?? ''));

        if ($name === '' || $folder === '') {
            throw new \InvalidArgumentException("Control JSON node requires 'name' and 'folder'.");
        }

        $id = isset($node['id']) ? (int)$node['id'] : self::$nextControlId++;
        if ($id >= self::$nextControlId) {
            self::$nextControlId = $id + 1;
        }

        $x      = (int)($node['x'] ?? 0);
        $y      = (int)($node['y'] ?? 0);
        $width  = (int)($node['width'] ?? ($node['w'] ?? 100));
        $height = (int)($node['height'] ?? ($node['h'] ?? 28));
        $text   = (string)($node['text'] ?? ($node['caption'] ?? ''));

        $options = array(
            'style'   => (int)($node['style'] ?? 0),
            'exStyle' => (int)($node['exStyle'] ?? 0),
            'onClick' => $node['onClick'] ?? null,
            'meta'    => $node,
        );

        $resolvedFolder = self::resolvePath($folder);
        $ext = strtolower(pathinfo($name, PATHINFO_EXTENSION));

        if ($ext === 'avis' || is_file($resolvedFolder . DIRECTORY_SEPARATOR . $name)) {
            $scriptPath = $resolvedFolder . DIRECTORY_SEPARATOR . $name;
            return self::placeAvisControl($name, $scriptPath, $parentHwnd, $x, $y, $width, $height, $text, $id, $options);
        }

        return self::placeDllControl($name, $resolvedFolder, $parentHwnd, $x, $y, $width, $height, $text, $id, $options);
    }

    private static function placeDllControl(
        string $dllName,
        string $projectFolder,
        $parentHwnd,
        int $x,
        int $y,
        int $width,
        int $height,
        string $text,
        int $id,
        array $options
    ): array {
        $ffi = avis_dll($dllName, $projectFolder);
        $ctrlHwnd = self::invokeCreateEntryPoint($ffi, $dllName, $parentHwnd, $x, $y, $width, $height, $text, $id);

        $entry = array(
            'id'      => $id,
            'name'    => $dllName,
            'kind'    => 'dll',
            'handle'  => $ffi,
            'hwnd'    => $ctrlHwnd,
            'parent'  => $parentHwnd,
            'rect'    => array('x' => $x, 'y' => $y, 'width' => $width, 'height' => $height),
            'onClick' => $options['onClick'],
        );

        self::$mounted[$id] = $entry;
        return $entry;
    }

    private static function placeAvisControl(
        string $controlName,
        string $scriptPath,
        $parentHwnd,
        int $x,
        int $y,
        int $width,
        int $height,
        string $text,
        int $id,
        array $options
    ): array {
        if (!is_file($scriptPath)) {
            throw new \RuntimeException("Control .avis file not found: {$scriptPath}");
        }

        $module = require $scriptPath;
        $ctrlHwnd = null;

        if (is_array($module) && isset($module['create']) && is_callable($module['create'])) {
            $fn = $module['create'];
            $ctrlHwnd = $fn($parentHwnd, $x, $y, $width, $height, $text, $id, $options);
        } elseif (is_object($module) && method_exists($module, 'create')) {
            $ctrlHwnd = $module->create($parentHwnd, $x, $y, $width, $height, $text, $id, $options);
        } else {
            $ctrlHwnd = $module;
        }

        $entry = array(
            'id'      => $id,
            'name'    => $controlName,
            'kind'    => 'avis',
            'handle'  => $module,
            'hwnd'    => $ctrlHwnd,
            'parent'  => $parentHwnd,
            'rect'    => array('x' => $x, 'y' => $y, 'width' => $width, 'height' => $height),
            'onClick' => $options['onClick'],
        );

        self::$mounted[$id] = $entry;
        return $entry;
    }

    private static function invokeCreateEntryPoint(
        \FFI $ffi,
        string $dllName,
        $parentHwnd,
        int $x,
        int $y,
        int $width,
        int $height,
        string $text,
        int $id
    ) {
        $short = ucfirst((string)preg_replace('/^avis_|\.dll$/i', '', basename($dllName)));
        $wText = self::utf8ToWide($text, $ffi);
        $aText = self::utf8ToAnsi($text, $ffi);

        $candidates = array(
            "Avis{$short}_CreateW",
            "Avis{$short}_Create",
            "Create{$short}W",
            "Create{$short}",
            "AvisCtrl_CreateW",
            "AvisCtrl_Create",
        );

        foreach ($candidates as $fn) {
            try {
                if (substr($fn, -1) === 'W') {
                    return $ffi->$fn($parentHwnd, $x, $y, $width, $height, $wText, $id);
                }
                return $ffi->$fn($parentHwnd, $x, $y, $width, $height, $aText, $id);
            } catch (\FFI\Exception $e) {
                continue;
            }
        }

        return null;
    }

    public static function dispatchCommand(int $wParam, int $lParam = 0): bool
    {
        $ctrlId = $wParam & 0xFFFF;
        $notifyCode = ($wParam >> 16) & 0xFFFF;

        if (!isset(self::$mounted[$ctrlId])) {
            return false;
        }

        $ctrl = self::$mounted[$ctrlId];
        $handler = $ctrl['onClick'] ?? null;
        if (is_callable($handler)) {
            $handler($ctrl, $notifyCode, $lParam);
            return true;
        }

        return false;
    }

    public static function get(int $controlId): ?array
    {
        return self::$mounted[$controlId] ?? null;
    }

    public static function all(): array
    {
        return self::$mounted;
    }

    public static function utf8ToWide(string $utf8, \FFI $ffi): \FFI\CData
    {
        $u16 = mb_convert_encoding($utf8 . "\0", 'UTF-16LE', 'UTF-8');
        $len = strlen($u16);
        $buf = $ffi->new("uint16_t[" . ($len / 2) . "]");
        $ffi->memcpy($buf, $u16, $len);
        return $buf;
    }

    public static function utf8ToAnsi(string $utf8, \FFI $ffi): \FFI\CData
    {
        $bytes = $utf8 . "\0";
        $len = strlen($bytes);
        $buf = $ffi->new("char[" . $len . "]");
        $ffi->memcpy($buf, $bytes, $len);
        return $buf;
    }

    private static function resolvePath(string $path): string
    {
        $base = $path;
        $isAbs = (strlen($base) >= 3 && ctype_alpha($base[0]) && $base[1] === ':' && ($base[2] === '\\' || $base[2] === '/'))
              || (strlen($base) >= 2 && ($base[0] === '\\' || $base[0] === '/') && ($base[1] === '\\' || $base[1] === '/'));

        if (!$isAbs) {
            $base = __DIR__ . DIRECTORY_SEPARATOR . $base;
        }
        $resolved = realpath($base);
        return $resolved !== false ? $resolved : $base;
    }
}

function avis_control_from_json($jsonNode, $parentHwnd): array
{
    return AvisControlLoader::placeFromJsonNode($jsonNode, $parentHwnd);
}
