<?php
class AvisDesignerCodeWin {
    private AvisDesignerState $st;
    private AvisDesignerIO $io;

    private int $hCodeWin = 0;
    private int $hCodeEdit = 0;
    private int $hSaveBtn = 0;
    private int $hCloseBtn = 0;
    private bool $classRegistered = false;
    private bool $saveDown = false;
    private bool $closeDown = false;

    public function __construct(AvisDesignerState $st, AvisDesignerIO $io) {
        $this->st = $st;
        $this->io = $io;
    }

    public function openForControl(?array $rec = null): void {
        // Sync target project directory from toolbar text box
        $this->syncProjectFolder();

        // Ensure latest stubs exist in <formName>.code.php
        $codePath = $this->st->projectDir . '\\' . $this->st->formName . '.code.php';
        $existing = $this->io->readFile($codePath);
        $controls = $this->io->collectControlsSpec();
        $codeText = $this->io->buildCodeBehindStubs($existing, $controls);
        $this->io->writeFile($codePath, $codeText);

        // Determine target VB event function name for the double-clicked control
        $targetFunc = 'Form_Load';
        if ($rec !== null) {
            $name = preg_replace('/[^A-Za-z0-9_]/', '_', (string)$rec['name']);
            $cls  = strtoupper((string)$rec['class']);
            if ($cls === 'BUTTON') {
                $targetFunc = "{$name}_Click";
            } elseif ($cls === 'EDIT' || $cls === 'COMBOBOX' || $cls === 'LISTBOX') {
                $targetFunc = "{$name}_Change";
            }
        }

        if ($this->hCodeWin <= 0 || $this->st->win->ffi->CbordExec("IsWindow({$this->hCodeWin})") <= 0) {
            $this->createCodeWindow();
        }

        // Load full PHP code into editor (raise limit to ~2GB first)
        $this->st->win->ffi->CbordExec("SendMessageA({$this->hCodeEdit}, 0x00C5, 0x7FFFFFFE, 0)");
        $len = strlen($codeText) + 1;
        $buf = $this->st->win->ffi->new("char[$len]");
        FFI::memcpy($buf, $codeText . "\0", $len);
        $ptr = (int)$this->st->win->ffi->cast("intptr_t", FFI::addr($buf))->cdata;
        $this->st->win->ffi->CbordExec("SendMessageA({$this->hCodeEdit}, 0x000C, 0, $ptr)"); // WM_SETTEXT

        // Jump caret straight to "function <ControlName>_Click"
        $pos = strpos($codeText, "function {$targetFunc}(");
        if ($pos !== false) {
            $this->st->win->ffi->CbordExec("SendMessageA({$this->hCodeEdit}, 0x00B1, $pos, $pos)"); // EM_SETSEL
            $this->st->win->ffi->CbordExec("SendMessageA({$this->hCodeEdit}, 0x00B7, 0, 0)"); // EM_SCROLLCARET
        }

        $title = addslashes("{$this->st->formName}.code.php - [{$targetFunc}]");
        $this->st->win->ffi->CbordExec("SetWindowTextA({$this->hCodeWin}, \"$title\")");
        $this->st->win->ffi->CbordExec("ShowWindow({$this->hCodeWin}, 5)");
        $this->st->win->ffi->CbordExec("SetForegroundWindow({$this->hCodeWin})");
        $this->st->win->ffi->CbordExec("SetFocus({$this->hCodeEdit})");
        $this->st->setStatus("Editing {$targetFunc}() in {$codePath}");
    }

    public function tick(): void {
        if ($this->hCodeWin <= 0) return;
        if ($this->st->win->ffi->CbordExec("IsWindow({$this->hCodeWin})") <= 0) {
            $this->hCodeWin  = 0;
            $this->hCodeEdit = 0;
            return;
        }

        // Check "Save & Build App" button inside Code Window
        if ($this->hSaveBtn > 0) {
            $st     = (int)$this->st->win->ffi->CbordExec("SendMessageA({$this->hSaveBtn}, 0x00F2, 0, 0)");
            $isDown = (($st & 0x0004) !== 0);
            if ($this->saveDown && !$isDown) {
                $this->saveFromEditorAndBuild();
            }
            $this->saveDown = $isDown;
        }

        // Check "Close" button inside Code Window
        if ($this->hCloseBtn > 0) {
            $st     = (int)$this->st->win->ffi->CbordExec("SendMessageA({$this->hCloseBtn}, 0x00F2, 0, 0)");
            $isDown = (($st & 0x0004) !== 0);
            if ($this->closeDown && !$isDown) {
                $this->st->win->ffi->CbordExec("DestroyWindow({$this->hCodeWin})");
                $this->hCodeWin = 0;
            }
            $this->closeDown = $isDown;
        }
    }

    private function saveFromEditorAndBuild(): void {
        if ($this->hCodeEdit <= 0) return;
        $this->syncProjectFolder();

        $textLen = (int)$this->st->win->ffi->CbordExec("GetWindowTextLengthA({$this->hCodeEdit})");
        $alloc   = max(16, $textLen + 2);
        $buf     = $this->st->win->ffi->new("char[$alloc]");
        $ptr     = (int)$this->st->win->ffi->cast("intptr_t", FFI::addr($buf))->cdata;
        $this->st->win->ffi->CbordExec("GetWindowTextA({$this->hCodeEdit}, $ptr, $alloc)");
        $newCode = FFI::string($buf);

        // Export .json, .rc, .avis and write the edited .code.php into the selected directory
        $this->io->exportRunnableApp($newCode);
    }

    public function syncProjectFolder(): void {
        $rawDir = trim($this->st->getCtrlText('txtProjectDir'));
        $clean  = preg_replace('/[^A-Za-z0-9_-]/', '_', $rawDir);
        if ($clean === '') {
            $clean = 'UntitledApp';
        }

        $baseProjects = realpath(__DIR__ . '\..\..\designer') . '\projects';
        $targetDir    = $baseProjects . '\\' . $clean;

        if (!is_dir($targetDir)) {
            mkdir($targetDir, 0777, true);
        }
        if ($this->st->rootFfi !== null) {
            $this->st->rootFfi->AvisRoot_EnsureDirW($this->st->toWide($targetDir));
        }

        $this->st->projectDir = $targetDir;
        $this->st->formName   = $clean;
    }

    private function createCodeWindow(): void {
        $ffi   = $this->st->win->ffi;
        $hInst = $this->st->win->hInst;

        if (!$this->classRegistered) {
            $hArrow      = (int)$ffi->CbordExec('LoadCursorA(0, 32512)');
            $hUser32     = (int)$ffi->CbordExec('GetModuleHandleA("user32.dll")');
            $pDefWndProc = (int)$ffi->CbordExec("GetProcAddress($hUser32, \"DefWindowProcA\")");

            $cls = "AVIS_VB_CODE_WIN\0";
            $cBuf = $ffi->new("char[" . strlen($cls) . "]");
            FFI::memcpy($cBuf, $cls, strlen($cls));
            $cPtr = (int)$ffi->cast("intptr_t", FFI::addr($cBuf))->cdata;

            $wcx    = $ffi->new("uint8_t[80]");
            $wcxPtr = (int)$ffi->cast("intptr_t", FFI::addr($wcx))->cdata;
            $ffi->cast("uint32_t*", FFI::addr($wcx[0]))[0]  = 80;
            $ffi->cast("uint32_t*", FFI::addr($wcx[4]))[0]  = 3;
            $ffi->cast("intptr_t*", FFI::addr($wcx[8]))[0]  = $pDefWndProc;
            $ffi->cast("intptr_t*", FFI::addr($wcx[24]))[0] = $hInst;
            $ffi->cast("intptr_t*", FFI::addr($wcx[40]))[0] = $hArrow;
            $ffi->cast("intptr_t*", FFI::addr($wcx[48]))[0] = 6;
            $ffi->cast("intptr_t*", FFI::addr($wcx[64]))[0] = $cPtr;
            $ffi->CbordExec("RegisterClassExA($wcxPtr)");
            $this->classRegistered = true;
        }

        // WS_OVERLAPPEDWINDOW | WS_VISIBLE = 0x10CF0000
        $this->hCodeWin = (int)$ffi->CbordExec(
            "CreateWindowExA(0, \"AVIS_VB_CODE_WIN\", \"AVIS Code Editor\", 0x10CF0000, 220, 140, 740, 520, {$this->st->win->hwnd}, 0, $hInst, 0)"
        );

        // Save & Build button (ID 901) and Close button (ID 902)
        $this->hSaveBtn = (int)$ffi->CbordExec(
            "CreateWindowExA(0, \"BUTTON\", \"Save Code && Build App\", 0x50000000, 12, 10, 175, 28, {$this->hCodeWin}, 901, $hInst, 0)"
        );
        $this->hCloseBtn = (int)$ffi->CbordExec(
            "CreateWindowExA(0, \"BUTTON\", \"Close Code Window\", 0x50000000, 195, 10, 145, 28, {$this->hCodeWin}, 902, $hInst, 0)"
        );

        // Multi-line editable PHP code box (WS_CHILD|WS_VISIBLE|WS_VSCROLL|WS_HSCROLL|ES_MULTILINE|ES_AUTOVSCROLL|ES_AUTOHSCROLL|ES_WANTRETURN = 0x503010C4)
        $this->hCodeEdit = (int)$ffi->CbordExec(
            "CreateWindowExA(0x200, \"EDIT\", \"\", 0x503010C4, 12, 46, 700, 425, {$this->hCodeWin}, 903, $hInst, 0)"
        );
		        // Apply Robo Fire Gem Blackglass & Gold to the Code Window
        $theme = new AvisThemeRunner($this->st->win);
        $theme->applyBlackglassGold($this->hCodeWin, [$this->hSaveBtn, $this->hCloseBtn, $this->hCodeEdit]);

        // Set crisp 10pt Consolas font for PHP code editing
        $hCodeFont = (int)$ffi->CbordExec('CreateFontA(-16, 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 5, 0, "Consolas")');
        if ($hCodeFont > 0) {
            $ffi->CbordExec("SendMessageA({$this->hCodeEdit}, 0x0030, $hCodeFont, 1)");
        }
        if ($this->st->hUiFont > 0) {
            $ffi->CbordExec("SendMessageA({$this->hSaveBtn}, 0x0030, {$this->st->hUiFont}, 1)");
            $ffi->CbordExec("SendMessageA({$this->hCloseBtn}, 0x0030, {$this->st->hUiFont}, 1)");
        }

    }
}
