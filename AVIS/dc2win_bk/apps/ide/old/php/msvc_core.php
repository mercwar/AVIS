<?php
// msvc_core.php - AVIS Studio Incremental Object Tracker, Build Engine & Diagnostic Parser

class AvisMsvcProject {
    public string $projFile;
    public string $projDir;
    public array  $data = [];

    public function __construct(string $projFile) {
        $this->projFile = str_replace('\\', '/', $projFile);
        $this->projDir  = dirname($this->projFile);
        if (file_exists($this->projFile)) {
            $decoded = json_decode(file_get_contents($this->projFile), true);
            if (is_array($decoded)) {
                $this->data = $decoded;
                return;
            }
        }
        $this->initDefault('AvisApp');
    }

    public function initDefault(string $name, string $type = 'exe', string $subsystem = 'WINDOWS'): void {
        $this->data = [
            'name'        => $name,
            'type'        => $type,
            'subsystem'   => $subsystem,
            'outDir'      => 'bin',
            'objDir'      => 'build/obj',
            'outName'     => $name . ($type === 'dll' ? '.dll' : '.exe'),
            'defFile'     => '',
            'rcFile'      => '',
            'cyborgCfg'   => '',
            'globalFlags' => '/nologo /O2 /W3 /MD /DUNICODE /D_UNICODE',
            'incDirs'     => ['.', '..'],
            'libDirs'     => [],
            'libs'        => ['kernel32.lib', 'user32.lib', 'gdi32.lib', 'advapi32.lib'],
            'files'       => []
        ];
    }

    public function addFile(string $relPath, string $customFlags = '', bool $enabled = true): void {
        $relPath = str_replace('\\', '/', $relPath);
        foreach ($this->data['files'] as &$f) {
            if ($f['path'] === $relPath) {
                $f['flags']   = $customFlags;
                $f['enabled'] = $enabled;
                return;
            }
        }
        $this->data['files'][] = [
            'path'    => $relPath,
            'flags'   => $customFlags,
            'enabled' => $enabled
        ];
    }

    public function save(): void {
        if (!is_dir($this->projDir)) {
            mkdir($this->projDir, 0777, true);
        }
        file_put_contents($this->projFile, json_encode($this->data, JSON_PRETTY_PRINT | JSON_UNESCAPED_SLASHES));
    }

    private function resolvePath(string $rel): string {
        if (preg_match('/^[A-Za-z]:[\/\\\\]/', $rel)) {
            return str_replace('/', '\\', $rel);
        }
        return str_replace('/', '\\', $this->projDir . '/' . $rel);
    }

    public function getBuildPlan(bool $forceRebuild = false): array {
        $objDirAbs = $this->resolvePath($this->data['objDir']);
        $outDirAbs = $this->resolvePath($this->data['outDir']);
        if (!is_dir($objDirAbs)) mkdir($objDirAbs, 0777, true);
        if (!is_dir($outDirAbs)) mkdir($outDirAbs, 0777, true);

        $manifestFile = $objDirAbs . '\\obj_manifest.json';
        $manifest = (!$forceRebuild && file_exists($manifestFile))
            ? (json_decode(file_get_contents($manifestFile), true) ?: [])
            : [];

        $incArgs = '';
        foreach ($this->data['incDirs'] as $inc) {
            $incArgs .= ' /I"' . $this->resolvePath($inc) . '"';
        }

        $steps = [];
        $linkInputs = [];
        $nextManifest = [];

        // 1. Resource file (.rc -> .res) if configured
        if (!empty($this->data['rcFile'])) {
            $rcAbs  = $this->resolvePath($this->data['rcFile']);
            $resAbs = $objDirAbs . '\\' . pathinfo($rcAbs, PATHINFO_FILENAME) . '.res';
            if (file_exists($rcAbs)) {
                $hash = hash_file('sha256', $rcAbs) . '|' . ($this->data['globalFlags'] ?? '');
                $needsBuild = $forceRebuild || !file_exists($resAbs) || (($manifest[$rcAbs] ?? '') !== $hash);
                $nextManifest[$rcAbs] = $hash;
                $linkInputs[] = '"' . $resAbs . '"';
                if ($needsBuild) {
                    $steps[] = [
                        'type' => 'rc',
                        'file' => $rcAbs,
                        'out'  => $resAbs,
                        'cmd'  => 'rc /nologo /fo "' . $resAbs . '" "' . $rcAbs . '"'
                    ];
                }
            }
        }

        // 2. Individual source files (.c / .cpp -> .obj) tracked one object at a time
        foreach ($this->data['files'] as $entry) {
            if (empty($entry['enabled'])) continue;
            $srcAbs = $this->resolvePath($entry['path']);
            if (!file_exists($srcAbs)) continue;

            $objAbs = $objDirAbs . '\\' . pathinfo($srcAbs, PATHINFO_FILENAME) . '.obj';
            $flags  = trim(($this->data['globalFlags'] ?? '') . ' ' . ($entry['flags'] ?? ''));
            $sig    = hash_file('sha256', $srcAbs) . '|' . $flags . '|' . $incArgs;

            $needsCompile = $forceRebuild || !file_exists($objAbs) || (($manifest[$srcAbs] ?? '') !== $sig);
            $nextManifest[$srcAbs] = $sig;
            $linkInputs[] = '"' . $objAbs . '"';

            if ($needsCompile) {
                $steps[] = [
                    'type' => 'cl',
                    'file' => $srcAbs,
                    'out'  => $objAbs,
                    'cmd'  => 'cl /c ' . $flags . $incArgs . ' /Fo"' . $objAbs . '" "' . $srcAbs . '"'
                ];
            }
        }

        // 3. Link step
        $outBinAbs = $outDirAbs . '\\' . $this->data['outName'];
        if (!empty($steps) || !file_exists($outBinAbs)) {
            $linkFlags = '/nologo /SUBSYSTEM:' . strtoupper($this->data['subsystem'] ?? 'WINDOWS');
            if (($this->data['type'] ?? 'exe') === 'dll') {
                $linkFlags .= ' /DLL';
                if (!empty($this->data['defFile'])) {
                    $linkFlags .= ' /DEF:"' . $this->resolvePath($this->data['defFile']) . '"';
                }
            }
            foreach ($this->data['libDirs'] as $ld) {
                $linkFlags .= ' /LIBPATH:"' . $this->resolvePath($ld) . '"';
            }
            $libStr = implode(' ', $this->data['libs'] ?? []);
            $steps[] = [
                'type' => 'link',
                'file' => $outBinAbs,
                'out'  => $outBinAbs,
                'cmd'  => 'link ' . $linkFlags . ' /OUT:"' . $outBinAbs . '" ' . implode(' ', $linkInputs) . ' ' . $libStr
            ];
        }

        // 4. Optional Cyborg signing step
        if (!empty($this->data['cyborgCfg']) && (!empty($steps) || file_exists($outBinAbs))) {
            $cfgAbs = $this->resolvePath($this->data['cyborgCfg']);
            $steps[] = [
                'type' => 'sign',
                'file' => $outBinAbs,
                'out'  => $outBinAbs,
                'cmd'  => 'cyborg --config "' . $cfgAbs . '" "' . $outBinAbs . '"'
            ];
        }

        return [
            'workDir'      => $this->resolvePath('.'),
            'manifestFile' => $manifestFile,
            'manifestData' => $nextManifest,
            'outBinary'    => $outBinAbs,
            'steps'        => $steps
        ];
    }

    public static function commitManifest(string $manifestFile, array $manifestData): void {
        file_put_contents($manifestFile, json_encode($manifestData, JSON_PRETTY_PRINT | JSON_UNESCAPED_SLASHES));
    }

    public static function parseDiagnostics(string $rawOutput): array {
        $diags = [];
        $lines = preg_split('/\r\n|\r|\n/', $rawOutput);
        foreach ($lines as $line) {
            if (preg_match('/^(.+?)\((\d+)\)\s*:\s*(fatal error|error|warning)\s+([A-Z]+\d+)\s*:\s*(.+)$/i', trim($line), $m)) {
                $diags[] = [
                    'file'     => $m[1],
                    'line'     => (int)$m[2],
                    'severity' => strtolower($m[3]),
                    'code'     => strtoupper($m[4]),
                    'message'  => trim($m[5])
                ];
            } elseif (preg_match('/^LINK\s*:\s*(fatal error|error|warning)\s+(LNK\d+)\s*:\s*(.+)$/i', trim($line), $m)) {
                $diags[] = [
                    'file'     => 'LINKER',
                    'line'     => 0,
                    'severity' => strtolower($m[1]),
                    'code'     => strtoupper($m[2]),
                    'message'  => trim($m[3])
                ];
            }
        }
        return $diags;
    }
}
