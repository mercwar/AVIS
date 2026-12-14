<?php
require_once __DIR__ . '\scan_runner.php';
require_once __DIR__ . '\designer_runner.php';

class AvisProcRunner {
    private AvisWindowRunner $win;
    private AvisControlsRunner $ctrls;
    private AvisScanRunner $scanner;
    private AvisDesignerRunner $designer;
    private array $state = [];
    private array $tables = [];
    private array $dllNames = [];

    public function __construct(AvisWindowRunner $win, AvisControlsRunner $ctrls) {
        $this->win      = $win;
        $this->ctrls    = $ctrls;
        $this->scanner  = new AvisScanRunner($win, $ctrls);
        $this->designer = new AvisDesignerRunner($win, $ctrls);
    }

    public function runProcList(array $steps): void {
        foreach ($steps as $step) {
            $op = strtolower($step['op'] ?? '');
            switch ($op) {
                case 'exec':
                    $expr = $this->interpolate($step['call'] ?? '');
                    $res  = (int)$this->win->ffi->CbordExec($expr);
                    if (!empty($step['out'])) {
                        $this->state[$step['out']] = $res;
                    }
                    break;

                case 'set_text':
                    $hCtrl = $this->ctrls->get($step['target'] ?? '');
                    $text  = $this->interpolate($step['text'] ?? '');
                    $esc   = str_replace(['\\', '"', "\r", "\n"], ['\\\\', '\"', '\r', '\n'], $text);
                    if ($hCtrl > 0) {
                        $this->win->ffi->CbordExec("SetWindowTextA($hCtrl, \"$esc\")");
                    }
                    break;

                case 'load_rc_tables':
                    $this->opLoadRcTables($step);
                    break;

                case 'sync_combo_table':
                    $this->opSyncComboTable($step);
                    break;

                case 'on_button_click':
                    $this->opOnButtonClick($step);
                    break;

                case 'copy_text':
                    $this->opCopyControlText($step);
                    break;

                case 'scan_exports_init':
                    $this->scanner->init($step);
                    break;

                case 'scan_exports_step':
                    $this->scanner->step();
                    break;

                case 'designer_init':
                    $this->designer->init($step);
                    break;

                case 'designer_tick':
                    $this->designer->tick();
                    break;

                case 'designer_cleanup':
                    $this->designer->cleanup();
                    break;
            }
        }
    }

    private function interpolate(string $str): string {
        return preg_replace_callback('/\{([a-zA-Z0-9_.-]+)\}/', function($m) {
            $k = $m[1];
            if ($k === 'hwnd') return (string)$this->win->hwnd;
            if (isset($this->state[$k])) return (string)$this->state[$k];
            $h = $this->ctrls->get($k);
            if ($h > 0) return (string)$h;
            return (string)$this->win->resolveConst($k, 0);
        }, $str);
    }

    private function opLoadRcTables(array $step): void {
        $hCombo  = $this->ctrls->get($step['combo'] ?? '');
        $hEdit   = $this->ctrls->get($step['edit'] ?? '');
        $resFile = $step['resFile'] ?? '';
        $txtFile = dirname($resFile) . '\avis_exports.txt';

        if ($hEdit > 0) {
            $this->win->ffi->CbordExec("SendMessageA($hEdit, 0x00C5, 0x7FFFFFFE, 0)");
        }

        $raw = '';
        if ($resFile !== '' && file_exists($resFile)) {
            $bin = file_get_contents($resFile);
            if (preg_match('/([a-zA-Z0-9_.-]+\|(?:FUNC|VAR)\|[\s\S]*)/', $bin, $m)) {
                $raw = rtrim($m[1], "\0");
            }
        }
        if ($raw === '' && file_exists($txtFile)) {
            $raw = file_get_contents($txtFile);
        }

        $this->tables = ['ALL_DLLS' => []];
        foreach (explode("\n", str_replace("\r", "", $raw)) as $line) {
            $line = trim($line);
            if ($line === '' || strpos($line, '|') === false) continue;

            [$dll, $kind, $sym, $proto] = array_pad(explode('|', $line, 4), 4, '');
            $dll   = trim($dll);
            $sym   = trim($sym);
            $proto = trim($proto);

            if ($sym === '' || preg_match('/^(LIBRARY|EXPORTS|NAME|DESCRIPTION|SECTIONS|SEGMENTS|STUB|VERSION|HEAPSIZE|STACKSIZE)\b/i', $sym)) {
                continue;
            }

            $sym = preg_replace('/\s+@\d+.*$/', '', $sym);
            $sym = trim(explode('=', $sym)[0]);
            if ($sym === '') continue;

            if ($proto !== '') {
                $proto = preg_replace('/^.*?\bextern\s+"C"\s*\{?\s*/i', '', $proto);
                $proto = preg_replace('/\b(?:AVIS_[A-Z0-9_]*API|AVIS_CALL|__stdcall|__cdecl|WINAPI)\b\s*/', '', $proto);
                $proto = preg_replace('/\s+/', ' ', trim($proto));
            }

            $entry = ($proto !== '') ? $proto : (($kind === 'VAR') ? "extern void* {$sym};" : "void {$sym}(void);");
            $this->tables[$dll][] = $entry;
            $this->tables['ALL_DLLS'][] = "[{$dll}] {$entry}";
        }
        $this->dllNames = array_keys($this->tables);

        $cbAdd = $this->win->resolveConst('CB_ADDSTRING', 0x0143);
        $cbSet = $this->win->resolveConst('CB_SETCURSEL', 0x014E);

        if ($hCombo > 0) {
            foreach ($this->dllNames as $name) {
                $safe = str_replace(['\\', '"'], ['\\\\', '\"'], $name);
                $this->win->ffi->CbordExec("SendMessageA($hCombo, $cbAdd, 0, \"$safe\")");
            }
            $this->win->ffi->CbordExec("SendMessageA($hCombo, $cbSet, 0, 0)");
        }

        $this->state['last_combo_idx'] = 0;
        $this->renderTableToEdit($hEdit, 0);
    }

    private function opSyncComboTable(array $step): void {
        $hCombo = $this->ctrls->get($step['combo'] ?? '');
        $hEdit  = $this->ctrls->get($step['edit'] ?? '');
        if ($hCombo <= 0 || $hEdit <= 0) return;

        $cbGet = $this->win->resolveConst('CB_GETCURSEL', 0x0147);
        $sel   = (int)$this->win->ffi->CbordExec("SendMessageA($hCombo, $cbGet, 0, 0)");
        $prev  = $this->state['last_combo_idx'] ?? -1;

        if ($sel >= 0 && $sel !== $prev) {
            $this->state['last_combo_idx'] = $sel;
            $this->renderTableToEdit($hEdit, $sel);
        }
    }

    private function renderTableToEdit(int $hEdit, int $idx): void {
        if ($hEdit <= 0) return;
        $name = $this->dllNames[$idx] ?? 'ALL_DLLS';
        $list = $this->tables[$name] ?? ['(No entries found in RC)'];
        $text = "// TABLE: {$name} (" . count($list) . " items)\r\n\r\n" . implode("\r\n", $list);
        $this->state['current_table_text'] = $text;

        $len = strlen($text) + 1;
        $buf = $this->win->ffi->new("char[$len]");
        FFI::memcpy($buf, $text . "\0", $len);
        $ptr = (int)$this->win->ffi->cast("intptr_t", FFI::addr($buf))->cdata;
        $this->win->ffi->CbordExec("SendMessageA($hEdit, 0x000C, 0, $ptr)");

        $hBtn = $this->ctrls->get('copyBtn');
        if ($hBtn > 0) {
            $this->win->ffi->CbordExec("SetWindowTextA($hBtn, \"Copy Table\")");
        }
    }

    private function opOnButtonClick(array $step): void {
        $btnName = $step['button'] ?? '';
        $hBtn = $this->ctrls->get($btnName);
        if ($hBtn <= 0) return;

        $bmGetState = $this->win->resolveConst('BM_GETSTATE', 0x00F2);
        $bstPushed  = $this->win->resolveConst('BST_PUSHED', 0x0004);
        $state      = (int)$this->win->ffi->CbordExec("SendMessageA($hBtn, $bmGetState, 0, 0)");
        $isDown     = (($state & $bstPushed) !== 0);
        $wasDown    = $this->state["btn_down_{$btnName}"] ?? false;

        $this->state["btn_down_{$btnName}"] = $isDown;

        if ($wasDown && !$isDown && !empty($step['do'])) {
            $this->runProcList($step['do']);
        }
    }

    private function opCopyControlText(array $step): void {
        $text = $this->state['current_table_text'] ?? '';
        if ($text === '') return;

        $len  = strlen($text) + 1;
        $hMem = (int)$this->win->ffi->CbordExec("GlobalAlloc(0x0042, $len)");
        if ($hMem <= 0) return;

        $pMem = (int)$this->win->ffi->CbordExec("GlobalLock($hMem)");
        if ($pMem <= 0) {
            $this->win->ffi->CbordExec("GlobalFree($hMem)");
            return;
        }

        $dstPtr = $this->win->ffi->cast("void*", $pMem);
        FFI::memcpy($dstPtr, $text . "\0", $len);
        $this->win->ffi->CbordExec("GlobalUnlock($hMem)");

        if ($this->win->ffi->CbordExec("OpenClipboard({$this->win->hwnd})") > 0) {
            $this->win->ffi->CbordExec("EmptyClipboard()");
            $this->win->ffi->CbordExec("SetClipboardData(1, $hMem)");
            $this->win->ffi->CbordExec("CloseClipboard()");
        } else {
            $this->win->ffi->CbordExec("GlobalFree($hMem)");
        }
    }
}
