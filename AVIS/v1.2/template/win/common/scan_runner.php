<?php
class AvisScanRunner {
    private AvisWindowRunner $win;
    private AvisControlsRunner $ctrls;
    private array $scan = [];

    public function __construct(AvisWindowRunner $win, AvisControlsRunner $ctrls) {
        $this->win   = $win;
        $this->ctrls = $ctrls;
    }

    public function init(array $step): void {
        $projectsRoot = $step['projectsRoot'] ?? 'C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.2\dll\projects';
        $outDir       = $step['outDir'] ?? 'C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.2\dll\master_out';
        $projects     = $step['projects'] ?? [];

        if (!is_dir($outDir)) {
            mkdir($outDir, 0777, true);
        }

        $workList = [];
        foreach ($projects as $proj) {
            $projDir = $projectsRoot . '\\' . $proj;
            if (!is_dir($projDir)) continue;

            $it = new RecursiveIteratorIterator(
                new RecursiveDirectoryIterator($projDir, FilesystemIterator::SKIP_DOTS)
            );
            foreach ($it as $file) {
                if ($file->isFile() && strtolower($file->getExtension()) === 'def') {
                    $fullDef = $file->getPathname();
                    $workList[] = [
                        'proj' => $proj,
                        'def'  => $fullDef,
                        'rel'  => substr($fullDef, strlen($projectsRoot) + 1),
                        'root' => $projDir,
                    ];
                }
            }
        }

        $this->scan = [
            'projectsRoot' => $projectsRoot,
            'outDir'       => $outDir,
            'workList'     => $workList,
            'totalWork'    => count($workList),
            'totalSteps'   => count($workList) + 3,
            'cursor'       => 0,
            'hdrCache'     => [],
            'csvRows'      => [],
            'manifestRows' => [],
            'funcCount'    => 0,
            'varCount'     => 0,
            'logText'      => "=== Discovered " . count($workList) . " nested .def files ===\r\n",
            'done'         => false,
            'progCtrl'     => $step['progress'] ?? 'progBar',
            'logCtrl'      => $step['log'] ?? 'logEdit',
        ];

        $hProg = $this->ctrls->get($this->scan['progCtrl']);
        if ($hProg > 0) {
            $max = $this->scan['totalSteps'];
            $this->win->ffi->CbordExec("SendMessageA($hProg, 0x0406, 0, $max)"); // PBM_SETRANGE32
        }

        $hLog = $this->ctrls->get($this->scan['logCtrl']);
        if ($hLog > 0) {
            $this->win->ffi->CbordExec("SendMessageA($hLog, 0x00C5, 0x7FFFFFFE, 0)"); // EM_SETLIMITTEXT
        }

        $this->updateUI(0, "");
    }

    public function step(): void {
        if (empty($this->scan) || $this->scan['done']) return;

        $cursor = $this->scan['cursor'];
        $total  = $this->scan['totalWork'];

        if ($cursor < $total) {
            $item    = $this->scan['workList'][$cursor];
            $proj    = $item['proj'];
            $defFile = $item['def'];
            $relPath = $item['rel'];
            $rootDir = $item['root'];
            $projMap = $this->getHeaderMap($rootDir);

            $libName  = pathinfo($defFile, PATHINFO_FILENAME);
            $lines    = file($defFile, FILE_IGNORE_NEW_LINES | FILE_SKIP_EMPTY_LINES) ?: [];
            $fileSyms = 0;

            foreach ($lines as $rawLine) {
                $line = trim(explode(';', $rawLine)[0]);
                if ($line === '') continue;

                if (preg_match('/^LIBRARY\s+"?([^"\s]+)"?/i', $line, $lm)) {
                    $libName = $lm[1];
                    continue;
                }
                if (preg_match('/^(EXPORTS|NAME|DESCRIPTION|SECTIONS|SEGMENTS|STUB|VERSION|HEAPSIZE|STACKSIZE)\b/i', $line)) {
                    continue;
                }

                $isData = (bool)preg_match('/\bDATA\b/i', $line);
                $parts  = preg_split('/\s+/', $line);
                $first  = $parts[0] ?? '';
                $noEq   = explode('=', $first)[0];
                $sym    = trim(explode('@', $noEq)[0]);

                if ($sym === '' || !preg_match('/^[A-Za-z_][A-Za-z0-9_]*$/', $sym)) continue;

                $kind  = $isData ? 'VAR' : 'FUNC';
                $proto = $projMap[$sym] ?? ($isData ? "extern void* {$sym};" : "void {$sym}(void);");

                if ($isData) $this->scan['varCount']++; else $this->scan['funcCount']++;
                $fileSyms++;

                $this->scan['csvRows'][]      = [$proj, $libName, $relPath, $kind, $sym, $proto];
                $this->scan['manifestRows'][] = "{$libName}|{$kind}|{$sym}|{$proto}";
            }

            $this->scan['cursor']++;
            $cur = $this->scan['cursor'];
            $this->updateUI($cur, "[DEF {$cur}/{$this->scan['totalSteps']}] {$relPath} ({$libName}) -> {$fileSyms} exports");
            return;
        }

        $outDir      = $this->scan['outDir'];
        $csvOut      = $outDir . '\avis_exports.csv';
        $manifestOut = $outDir . '\avis_exports.txt';
        $rcOut       = $outDir . '\avis_master.rc';
        $resOut      = $outDir . '\avis_master.res';

        if ($cursor === $total) {
            $fp = @fopen($csvOut, 'w');
            if ($fp === false) {
                $this->scan['done'] = true;
                $this->updateUI($this->scan['totalSteps'], "\r\n[ERROR] Cannot open {$csvOut} (close Excel or check lock).");
                return;
            }
            fputcsv($fp, ['project', 'dll', 'def_file', 'kind', 'symbol', 'prototype'], ',', '"', '\\');
            foreach ($this->scan['csvRows'] as $row) {
                fputcsv($fp, $row, ',', '"', '\\');
            }
            fclose($fp);
            $this->scan['cursor']++;
            $this->updateUI($this->scan['cursor'], "\r\n[CSV {$this->scan['cursor']}/{$this->scan['totalSteps']}] Wrote CSV: {$csvOut}");
            return;
        }

        if ($cursor === $total + 1) {
            file_put_contents($manifestOut, implode("\r\n", $this->scan['manifestRows']) . "\r\n");
            $this->scan['cursor']++;
            $this->updateUI($this->scan['cursor'], "[TXT {$this->scan['cursor']}/{$this->scan['totalSteps']}] Wrote Manifest: {$manifestOut}");
            return;
        }

        if ($cursor === $total + 2) {
            $escManifest = str_replace('\\', '\\\\', $manifestOut);
            $escCsv      = str_replace('\\', '\\\\', $csvOut);
            $rcContent   = "101 RCDATA \"" . $escManifest . "\"\r\n"
                         . "102 RCDATA \"" . $escCsv . "\"\r\n";
            file_put_contents($rcOut, $rcContent);

            $resBinary = $this->packWin32Res([
                101 => file_get_contents($manifestOut) ?: '',
                102 => file_get_contents($csvOut) ?: '',
            ]);
            file_put_contents($resOut, $resBinary);

            $this->scan['cursor']++;
            $this->scan['done'] = true;
            $tot   = $this->scan['funcCount'] + $this->scan['varCount'];
            $bytes = strlen($resBinary);
            $this->updateUI(
                $this->scan['cursor'],
                "\r\n=== COMPLETE [{$this->scan['cursor']}/{$this->scan['totalSteps']}] ===\r\nBuilt {$tot} exports ({$this->scan['funcCount']} functions, {$this->scan['varCount']} variables)\r\nRES: {$resOut} ({$bytes} bytes, OK)"
            );
        }
    }

    private function packWin32Res(array $rcDataMap): string {
        $out = pack('V8', 0, 32, 0xFFFF, 0xFFFF, 0, 0, 0, 0);
        foreach ($rcDataMap as $id => $payload) {
            $dataSize = strlen($payload);
            $hdr  = pack('VVvvvvVVVV', $dataSize, 32, 0xFFFF, 10, 0xFFFF, (int)$id, 0, 0, 0, 0);
            $pad  = (4 - ($dataSize % 4)) % 4;
            $out .= $hdr . $payload . str_repeat("\0", $pad);
        }
        return $out;
    }

    private function getHeaderMap(string $rootDir): array {
        if (isset($this->scan['hdrCache'][$rootDir])) {
            return $this->scan['hdrCache'][$rootDir];
        }

        $map = [
            'CbordGetConst' => 'int CbordGetConst(const char* name, INT_PTR* outVal);',
            'CbordExec'     => 'INT_PTR CbordExec(const char* expr);',
            'API'           => 'void API(HWND hwnd, HINSTANCE hinst, LPSTR lpszCmdLine, int nCmdShow);',
        ];

        $hdrText = '';
        $it = new RecursiveIteratorIterator(
            new RecursiveDirectoryIterator($rootDir, FilesystemIterator::SKIP_DOTS)
        );
        foreach ($it as $file) {
            if ($file->isFile() && strtolower($file->getExtension()) === 'h') {
                $base = strtolower($file->getFilename());
                if (str_ends_with($base, '_table.h') || $base === 'win_defs.h') {
                    continue;
                }
                $c = file_get_contents($file->getPathname());
                $c = preg_replace('#/\*[\s\S]*?\*/#', ' ', $c);
                $c = preg_replace('#//[^\r\n]*#', ' ', $c);
                $c = preg_replace('/\\\\\r?\n/', ' ', $c);
                $c = preg_replace('/^\s*#[^\r\n]*/m', ' ', $c);
                $hdrText .= "\n" . $c;
            }
        }

        $flat = preg_replace('/\s+/', ' ', $hdrText);
        $flat = str_replace(['{', '}'], ';', $flat);

        foreach (explode(';', $flat) as $stmt) {
            $stmt = trim($stmt);
            if ($stmt === '' || strlen($stmt) > 1024) continue;

            $clean = preg_replace('/\bextern\s+"C"\s*/i', '', $stmt);
            $clean = preg_replace('/\b__declspec\s*\(\s*(?:dllexport|dllimport)\s*\)\s*/i', '', $clean);
            $clean = preg_replace('/\b(?:AVIS_[A-Z0-9_]*API|AVIS_CALL|__stdcall|__cdecl|WINAPI|APIENTRY|WINGDIAPI|WINUSERAPI|WINBASEAPI|WINADVAPI|WINSHELLAPI|DECLSPEC_IMPORT)\b\s*/', '', $clean);
            $clean = preg_replace('/\s+/', ' ', trim($clean));

            if (preg_match('/^(.+?)\b([A-Za-z_][A-Za-z0-9_]*)\s*\(([^()]*)\)$/', $clean, $fm)) {
                $fn     = $fm[2];
$params = trim($fm[3]) === '' ? 'void' : trim($fm[3]);
if (!isset($map[$fn])) {
$map[$fn] = trim($fm[1]) . ' ' . $fn . '(' . $params . ');';
}
} elseif (preg_match('/^(.+?)\b([A-Za-z_][A-Za-z0-9_]*)$/', $clean, $vm)) {
$vn = $vm[2];
if (!isset($map[$vn])) {
$map[$vn] = trim($vm[1]) . ' ' . $vn . ';';
}
}
}
$this->scan['hdrCache'][$rootDir] = $map;
return $map;
}
private function updateUI(int $pos, string $line): void {
$hProg = $this->ctrls->get($this->scan['progCtrl']);
$hLog  = $this->ctrls->get($this->scan['logCtrl']);
if ($hProg > 0) {
$this->win->ffi->CbordExec("SendMessageA($hProg, 0x0402, $pos, 0)");
}
$pct   = (int)min(100, round(($pos / max(1, $this->scan['totalSteps'])) * 100));
$title = "AVIS Export & RC Builder [" . $pct . "%] (" . $pos . "/" . $this->scan['totalSteps'] . ")";
$this->win->ffi->CbordExec('SetWindowTextA(' . $this->win->hwnd . ', "' . $title . '")');
if ($line !== '') {
$this->scan['logText'] .= $line . "\r\n";
}
if ($hLog > 0) {
$text = $this->scan['logText'];
$len  = strlen($text) + 1;
$buf  = $this->win->ffi->new("char[$len]");
FFI::memcpy($buf, $text . "\0", $len);
$ptr  = (int)$this->win->ffi->cast("intptr_t", FFI::addr($buf))->cdata;
$this->win->ffi->CbordExec("SendMessageA($hLog, 0x000C, 0, $ptr)");
$this->win->ffi->CbordExec("SendMessageA($hLog, 0x00B1, $len, $len)");
$this->win->ffi->CbordExec("SendMessageA($hLog, 0x00B7, 0, 0)");
}
}
}