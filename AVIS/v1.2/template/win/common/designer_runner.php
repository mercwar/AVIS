<?php
require_once __DIR__ . '\designer\designer_state.php';
require_once __DIR__ . '\designer\designer_inspector.php';
require_once __DIR__ . '\designer\designer_canvas.php';
require_once __DIR__ . '\designer\designer_io.php';
require_once __DIR__ . '\designer\designer_codewin.php';

class AvisDesignerRunner {
    private AvisDesignerState $st;
    private AvisDesignerInspector $inspector;
    private AvisDesignerCanvas $canvas;
    private AvisDesignerIO $io;
    private AvisDesignerCodeWin $codeWin;
    private array $btnStates = [];

    public function __construct(AvisWindowRunner $win, AvisControlsRunner $ctrls) {
        $this->st        = new AvisDesignerState($win, $ctrls);
        $this->inspector = new AvisDesignerInspector($this->st);
        $this->canvas    = new AvisDesignerCanvas($this->st, $this->inspector);
        $this->io        = new AvisDesignerIO($this->st, $this->canvas);
        $this->codeWin   = new AvisDesignerCodeWin($this->st, $this->io);
    }

    public function init(array $step): void {
        $this->st->initLibs($step);
        $this->codeWin->syncProjectFolder();
        $trk = $this->st->trackFfi ? 'ONLINE' : 'OFFLINE';
        $fio = $this->st->fioFfi ? 'ONLINE' : 'OFFLINE';
        $this->st->setStatus("VB Form Designer Ready | Tracker: {$trk} | FIO: {$fio} | Double-click any control for Code Window");
    }

    public function tick(): void {
        $toolbox = [
            'toolButton'   => ['class' => 'BUTTON',            'text' => 'Command1', 'w' => 110, 'h' => 30,  'style' => 0x50000000],
            'toolTextBox'  => ['class' => 'EDIT',              'text' => 'Text1',    'w' => 150, 'h' => 26,  'style' => 0x50800080],
            'toolLabel'    => ['class' => 'STATIC',            'text' => 'Label1',   'w' => 120, 'h' => 22,  'style' => 0x50000100],
            'toolCheckBox' => ['class' => 'BUTTON',            'text' => 'Check1',   'w' => 120, 'h' => 24,  'style' => 0x50000003],
            'toolComboBox' => ['class' => 'COMBOBOX',          'text' => '',         'w' => 150, 'h' => 140, 'style' => 0x50200003],
            'toolListBox'  => ['class' => 'LISTBOX',           'text' => '',         'w' => 150, 'h' => 90,  'style' => 0x50A00001],
            'toolProgress' => ['class' => 'msctls_progress32', 'text' => '',         'w' => 180, 'h' => 22,  'style' => 0x50000001],
        ];

        foreach ($toolbox as $btnKey => $tpl) {
            if ($this->isButtonClicked($btnKey)) {
                $offset = (count($this->st->controlIds) % 8) * 18;
                $this->canvas->spawnControl(
                    $tpl['class'],
                    $tpl['text'],
                    $this->st->canvasX + 24 + $offset,
                    $this->st->canvasY + 24 + $offset,
                    $tpl['w'],
                    $tpl['h'],
                    $tpl['style']
                );
            }
        }

        if ($this->isButtonClicked('btnApplyProps')) {
            $this->inspector->applyProperties();
        }
        if ($this->isButtonClicked('btnDeleteCtrl')) {
            $this->canvas->deleteSelected();
        }
        if ($this->isButtonClicked('btnSaveForm')) {
            $this->codeWin->syncProjectFolder();
            $this->io->saveDesign();
        }
        if ($this->isButtonClicked('btnLoadForm')) {
            $this->codeWin->syncProjectFolder();
            $this->io->loadDesign();
        }
        if ($this->isButtonClicked('btnViewCode')) {
            $rec = $this->st->selectedId > 0 ? $this->st->getRecord($this->st->selectedId) : null;
            $this->codeWin->openForControl($rec);
        }
        if ($this->isButtonClicked('btnExportRc')) {
            $this->codeWin->syncProjectFolder();
            $this->io->exportRunnableApp();
        }
        if ($this->isButtonClicked('btnRunApp')) {
            $this->codeWin->syncProjectFolder();
            $avisFile = $this->st->projectDir . '\\' . $this->st->formName . '.avis';
            if (!file_exists($avisFile)) {
                $this->io->exportRunnableApp();
            }
            $escFile = str_replace(['\\', '"'], ['\\\\', '\"'], $avisFile);
            $this->st->win->ffi->CbordExec("ShellExecuteA(0, \"open\", \"$escFile\", \"\", \"\", 1)");
            $this->st->setStatus("Launched {$avisFile}");
        }

        $this->canvas->pollMouse(function(array $rec) {
            $this->codeWin->openForControl($rec);
        });

        $this->codeWin->tick();
    }

    public function cleanup(): void {
        $this->st->shutdown();
    }

    private function isButtonClicked(string $ctrlKey): bool {
        $hBtn = $this->st->ctrls->get($ctrlKey);
        if ($hBtn <= 0) return false;

        $state   = (int)$this->st->win->ffi->CbordExec("SendMessageA($hBtn, 0x00F2, 0, 0)");
        $isDown  = (($state & 0x0004) !== 0);
        $wasDown = $this->btnStates[$ctrlKey] ?? false;
        $this->btnStates[$ctrlKey] = $isDown;

        return ($wasDown && !$isDown);
    }
}
