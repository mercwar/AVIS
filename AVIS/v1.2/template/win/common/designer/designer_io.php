<?php
class AvisDesignerIO {
    private AvisDesignerState $st;
    private AvisDesignerCanvas $canvas;

    public function __construct(AvisDesignerState $st, AvisDesignerCanvas $canvas) {
        $this->st     = $st;
        $this->canvas = $canvas;
    }

    public function saveDesign(): void {
        $items = [];
        foreach ($this->st->controlIds as $cid) {
            $rec = $this->st->getRecord($cid);
            if (!$rec) continue;
            $items[] = [
                'id'     => $rec['id'],
                'name'   => $rec['name'],
                'class'  => $rec['class'],
                'text'   => $rec['text'],
                'style'  => $rec['style'],
                'x'      => $rec['x'] - $this->st->canvasX,
                'y'      => $rec['y'] - $this->st->canvasY,
                'width'  => $rec['w'],
                'height' => $rec['h'],
            ];
        }

        $payload = json_encode([
            'formName' => $this->st->formName,
            'width'    => $this->st->canvasW,
            'height'   => $this->st->canvasH,
            'controls' => $items,
        ], JSON_PRETTY_PRINT);

        $savePath = $this->st->projectDir . '\\' . $this->st->formName . '.design.json';
        $this->writeUtf8($savePath, $payload);
        $this->st->setStatus("Saved via AvisFio -> {$savePath} (" . count($items) . " controls)");
    }

    public function loadDesign(): void {
        $loadPath = $this->st->projectDir . '\\' . $this->st->formName . '.design.json';
        $json     = $this->readUtf8($loadPath);
        if ($json === '') {
            $this->st->setStatus("No saved form found at {$loadPath}");
            return;
        }

        $data = json_decode($json, true);
        if (!is_array($data)) {
            $this->st->setStatus("Failed to parse {$loadPath}");
            return;
        }

        foreach (array_reverse($this->st->controlIds) as $cid) {
            $this->st->selectedId = $cid;
            $this->canvas->deleteSelected();
        }

        foreach ($data['controls'] ?? [] as $c) {
            $this->canvas->spawnControl(
                $c['class'] ?? 'BUTTON',
                $c['text'] ?? '',
                $this->st->canvasX + (int)($c['x'] ?? 10),
                $this->st->canvasY + (int)($c['y'] ?? 10),
                (int)($c['width'] ?? 100),
                (int)($c['height'] ?? 26),
                (int)($c['style'] ?? 0x50000000),
                $c['name'] ?? null
            );
        }
        $this->st->setStatus("Loaded via AvisFio <- {$loadPath} (" . count($this->st->controlIds) . " controls)");
    }

    public function exportRunnableApp(): void {
        $controlsOut = [];
        foreach ($this->st->controlIds as $cid) {
            $rec = $this->st->getRecord($cid);
            if (!$rec) continue;
            $controlsOut[] = [
                'id'     => $rec['id'],
                'name'   => $rec['name'],
                'class'  => $rec['class'],
                'text'   => $rec['text'],
                'style'  => [(int)$rec['style']],
                'x'      => $rec['x'] - $this->st->canvasX,
                'y'      => $rec['y'] - $this->st->canvasY,
                'width'  => $rec['w'],
                'height' => $rec['h'],
            ];
        }

        $appJson = json_encode([
            'dll'     => 'cbord.dll',
            'preload' => ['avis_root.dll', 'avis_tracker.dll', 'avis_fio.dll', 'comctl32.dll'],
            'class'   => [
                'name'       => 'AVIS_DESIGNED_' . strtoupper($this->st->formName),
                'style'      => ['CS_HREDRAW', 'CS_VREDRAW'],
                'wndProc'    => ['module' => 'user32.dll', 'symbol' => 'DefWindowProcA'],
                'cursor'     => 'IDC_ARROW',
                'background' => 'COLOR_WINDOW',
            ],
            'window'  => [
                'title'  => $this->st->formName,
                'style'  => ['WS_VISIBLE', 'WS_OVERLAPPEDWINDOW'],
                'x'      => 240,
                'y'      => 180,
                'width'  => $this->st->canvasW + 20,
                'height' => $this->st->canvasH + 42,
                'show'   => 'SW_SHOW',
            ],
            'controls' => $controlsOut,
            'procs'    => ['onInit' => [], 'onLoop' => [], 'onCleanup' => []],
            'loop'     => ['peekFlag' => 'PM_REMOVE', 'sleepMs' => 15],
        ], JSON_PRETTY_PRINT);

        $jsonOutPath = $this->st->projectDir . '\\' . $this->st->formName . '.json';
        $rcOutPath   = $this->st->projectDir . '\\' . $this->st->formName . '.rc';
        $avisOutPath = $this->st->projectDir . '\\' . $this->st->formName . '.avis';

        $rcText   = "101 RCDATA \"{$this->st->formName}.json\"\r\n";
        $avisText = "<?php\r\n"
                  . "\$runner = realpath(__DIR__ . '\\..\\..\\common\\runner.php');\r\n"
                  . "\$rcFile = __DIR__ . '\\{$this->st->formName}.rc';\r\n"
                  . "\$argv = [\$runner, \$rcFile];\r\n"
                  . "\$argc = 2;\r\n"
                  . "require \$runner;\r\n";

        $this->writeUtf8($jsonOutPath, $appJson);
        $this->writeUtf8($rcOutPath, $rcText);
        $this->writeUtf8($avisOutPath, $avisText);

        $this->st->setStatus("Exported runnable app -> {$avisOutPath}");
    }

    private function writeUtf8(string $path, string $content): void {
        if ($this->st->fioFfi !== null) {
            $this->st->fioFfi->AvisFio_WriteAllUtf8W($this->st->toWide($path), $content, strlen($content));
        } else {
            file_put_contents($path, $content);
        }
    }

    private function readUtf8(string $path): string {
        if ($this->st->fioFfi !== null) {
            $wPath = $this->st->toWide($path);
            if ($this->st->fioFfi->AvisFio_FileExistsW($wPath) == 0) {
                return '';
            }
            $outLen = $this->st->fioFfi->new("uint32_t");
            $ptr    = $this->st->fioFfi->AvisFio_ReadAllUtf8W($wPath, FFI::addr($outLen));
            if ($ptr !== null) {
                $str = FFI::string($ptr, (int)$outLen->cdata);
                $this->st->fioFfi->AvisFio_FreeBuffer($ptr);
                return $str;
            }
            return '';
        }
        return file_exists($path) ? (file_get_contents($path) ?: '') : '';
    }
}
