<?php
// ide_engine.php - Full Project, Incremental Object Tracker, Error Parser & Cyborg Signer
require_once __DIR__ . '/msvc_core.php';

class AvisIdeEngine {
    public string $rootDir;
    public string $stateFile;
    public array  $state = [];

    public function __construct(string $rootDir = 'C:/Mercwar-AI/dc2win/dc2win_bk/AVIS') {
        $this->rootDir = rtrim(str_replace('\\', '/', $rootDir), '/');
        $dir = $this->rootDir . '/app/ide/state';
        if (!is_dir($dir)) mkdir($dir, 0777, true);
        $this->stateFile = $dir . '/ide_state.json';
        if (file_exists($this->stateFile)) {
            $this->state = json_decode(file_get_contents($this->stateFile), true) ?: [];
        }
        if (empty($this->state['activeProject'])) {
            $this->state['activeProject'] = $this->rootDir . '/app/ide/projects/HelloAvis/HelloAvis.avisproj';
        }
        $this->state['buildLog']  = $this->state['buildLog']  ?? '';
        $this->state['problems']  = $this->state['problems']  ?? [];
        $this->state['buildPlan'] = $this->state['buildPlan'] ?? null;
        $this->state['stepIndex'] = $this->state['stepIndex'] ?? 0;
    }

    public function saveState(): void {
        file_put_contents($this->stateFile, json_encode($this->state, JSON_PRETTY_PRINT | JSON_UNESCAPED_SLASHES));
    }

    public function createTemplateProject(string $name, string $type = 'exe'): array {
        $projDir  = "{$this->rootDir}/app/ide/projects/{$name}";
        $projPath = "{$projDir}/{$name}.avisproj";
        if (!is_dir($projDir)) mkdir($projDir, 0777, true);

        $p = new AvisMsvcProject($projPath);
        $sub = ($type === 'console') ? 'CONSOLE' : 'WINDOWS';
        $binType = ($type === 'dll') ? 'dll' : 'exe';
        $p->initDefault($name, $binType, $sub);

        if ($type === 'dll') {
            $p->addFile("{$name}.c");
            $p->data['defFile'] = "{$name}.def";
            $p->save();
            if (!file_exists("{$projDir}/{$name}.c")) {
                file_put_contents("{$projDir}/{$name}.c", "#include <windows.h>\r\n__declspec(dllexport) int WINAPI AvisPluginInit(void) {\r\n    return 1;\r\n}\r\n");
            }
            if (!file_exists("{$projDir}/{$name}.def")) {
                file_put_contents("{$projDir}/{$name}.def", "LIBRARY {$name}\r\nEXPORTS\r\n    AvisPluginInit\r\n");
            }
        } else {
            $p->addFile('main.c');
            $p->data['rcFile'] = 'app.rc';
            $p->save();
            if (!file_exists("{$projDir}/main.c")) {
                $code = ($type === 'console')
                    ? "#include <stdio.h>\r\nint main(void) {\r\n    printf(\"Hello from AVIS Studio Console!\\n\");\r\n    return 0;\r\n}\r\n"
                    : "#include <windows.h>\r\nint WINAPI WinMain(HINSTANCE h, HINSTANCE p, LPSTR c, int s) {\r\n    MessageBoxW(NULL, L\"Built with AVIS Studio IDE!\", L\"{$name}\", 0x40);\r\n    return 0;\r\n}\r\n";
                file_put_contents("{$projDir}/main.c", $code);
            }
            if (!file_exists("{$projDir}/app.rc")) {
                file_put_contents("{$projDir}/app.rc", "#include <winver.h>\r\nVS_VERSION_INFO VERSIONINFO\r\nFILEVERSION 1,0,0,0\r\nPRODUCTVERSION 1,0,0,0\r\nBEGIN\r\n    BLOCK \"StringFileInfo\"\r\n    BEGIN\r\n        BLOCK \"040904B0\"\r\n        BEGIN\r\n            VALUE \"ProductName\", \"{$name}\"\r\n            VALUE \"FileVersion\", \"1.0.0.0\"\r\n        END\r\n    END\r\nEND\r\n");
            }
        }

        $this->state['activeProject'] = $projPath;
        $this->saveState();
        return $this->getProjectFileList();
    }

    public function getProjectFileList(): array {
        $projPath = $this->state['activeProject'];
        if (!file_exists($projPath)) {
            $this->createTemplateProject('HelloAvis', 'exe');
        }
        $p = new AvisMsvcProject($projPath);
        $list = [$projPath];
        if (!empty($p->data['rcFile']))  $list[] = $p->projDir . '/' . $p->data['rcFile'];
        if (!empty($p->data['defFile'])) $list[] = $p->projDir . '/' . $p->data['defFile'];
        foreach ($p->data['files'] as $f) {
            $list[] = $p->projDir . '/' . $f['path'];
        }
        return array_map(fn($x) => str_replace('/', '\\', $x), $list);
    }

    public function prepareBuild(bool $rebuild = false): array {
        $p = new AvisMsvcProject($this->state['activeProject']);
        if ($rebuild) {
            $objDir = $p->projDir . '/' . $p->data['objDir'];
            if (is_dir($objDir)) {
                foreach (glob($objDir . '/*') as $f) @unlink($f);
            }
        }
        $plan = $p->getBuildPlan($rebuild);
        $this->state['buildPlan'] = $plan;
        $this->state['stepIndex'] = 0;
        $this->state['buildLog']  = "=== BUILD STARTED: {$p->data['name']} (" . date('H:i:s') . ") ===\r\n";
        $this->state['problems']  = [];
        $this->saveState();
        return $plan;
    }

    public function popNextStep(): ?array {
        $plan = $this->state['buildPlan'] ?? null;
        $idx  = (int)($this->state['stepIndex'] ?? 0);
        if (!$plan || !isset($plan['steps'][$idx])) {
            return null;
        }
        return $plan['steps'][$idx];
    }

    public function recordStepResult(bool $ok, string $toolOut): void {
        $plan = $this->state['buildPlan'];
        $idx  = (int)$this->state['stepIndex'];
        $step = $plan['steps'][$idx] ?? ['type' => 'step', 'cmd' => ''];

        $this->state['buildLog'] .= "[" . strtoupper($step['type']) . "] " . $step['cmd'] . "\r\n";
        if (trim($toolOut) !== '') {
            $this->state['buildLog'] .= trim($toolOut) . "\r\n";
        }

        $diags = AvisMsvcProject::parseDiagnostics($toolOut);
        if (!empty($diags)) {
            $this->state['problems'] = array_merge($this->state['problems'], $diags);
        }

        if (!$ok) {
            $this->state['buildLog'] .= "=== BUILD FAILED AT STEP " . ($idx + 1) . " ===\r\n";
            $this->state['buildPlan'] = null;
            $this->saveState();
            return;
        }

        $this->state['stepIndex'] = $idx + 1;
        if ($this->state['stepIndex'] >= count($plan['steps'])) {
            AvisMsvcProject::commitManifest($plan['manifestFile'], $plan['manifestData']);
            $this->state['buildLog'] .= "=== BUILD SUCCEEDED -> {$plan['outBinary']} ===\r\n";
            $this->state['buildPlan'] = null;
        }
        $this->saveState();
    }

    public function getTargetBinary(): string {
        $p = new AvisMsvcProject($this->state['activeProject']);
        return str_replace('/', '\\', realpath($p->projDir) . '\\' . str_replace('/', '\\', $p->data['outDir']) . '\\' . $p->data['outName']);
    }

    public function getTargetWorkDir(): string {
        $p = new AvisMsvcProject($this->state['activeProject']);
        return str_replace('/', '\\', realpath($p->projDir) . '\\' . str_replace('/', '\\', $p->data['outDir']));
    }

    public function formatProblemsText(): string {
        if (empty($this->state['problems'])) {
            return "0 Errors, 0 Warnings — All checks clean.\r\n";
        }
        $out = "";
        foreach ($this->state['problems'] as $i => $d) {
            $num = $i + 1;
            $out .= "[{$num}] {$d['severity']} {$d['code']}: {$d['message']}\r\n    File: {$d['file']} (Line {$d['line']})\r\n\r\n";
        }
        return $out;
    }
}
