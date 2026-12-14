<?php
class AvisDesignerState {
    public AvisWindowRunner $win;
    public AvisControlsRunner $ctrls;

    public ?FFI $rootFfi = null;
    public ?FFI $trackFfi = null;
    public ?FFI $fioFfi = null;

    public int $nextCtrlId = 1001;
    public int $selectedId = 0;
    public array $controlIds = [];
    public array $localShadow = [];
    public string $projectDir = '';
    public string $formName = 'UntitledForm';

    public int $canvasX = 186;
    public int $canvasY = 53;
    public int $canvasW = 560;
    public int $canvasH = 513;
    public int $hUiFont = 0;

    public function __construct(AvisWindowRunner $win, AvisControlsRunner $ctrls) {
        $this->win   = $win;
        $this->ctrls = $ctrls;
    }

    public function initLibs(array $step): void {
        $extDir = realpath(__DIR__ . '\..\..\..\..\ext') ?: '';

        $rootDll = $extDir . '\avis_root.dll';
        if (file_exists($rootDll)) {
            $this->rootFfi = FFI::cdef("
                int AvisRoot_GetWorkDirW(uint16_t* outBuf, int maxChars);
                int AvisRoot_MakePathW(const uint16_t* wBase, const uint16_t* wSub, uint16_t* outBuf, int maxChars);
                int AvisRoot_EnsureDirW(const uint16_t* wDirPath);
                int AvisRoot_Utf8ToWide(const char* utf8, uint16_t* outWide, int maxChars);
                int AvisRoot_WideToUtf8(const uint16_t* wide, char* outUtf8, int maxBytes);
            ", $rootDll);
        }

        $trackDll = $extDir . '\avis_tracker.dll';
        if (file_exists($trackDll)) {
            $this->trackFfi = FFI::cdef("
                int      InitTrackerEngine(void);
                void     ShutdownTrackerEngine(void);
                int      AvisTrack_IsRootLinked(void);
                uint64_t _FG_LetEx(int ns, uint64_t id, size_t size);
                void*    _FG_GetEx(int ns, uint64_t id);
                void     _FG_SetEx(int ns, uint64_t id, void* src, size_t size);
                int      _FG_DelEx(int ns, uint64_t id);
            ", $trackDll);
            $this->trackFfi->InitTrackerEngine();
        }

        $fioDll = $extDir . '\avis_fio.dll';
        if (file_exists($fioDll)) {
            $this->fioFfi = FFI::cdef("
                char* AvisFio_ReadAllUtf8W(const uint16_t* wFilePath, uint32_t* outBytes);
                void  AvisFio_FreeBuffer(void* ptr);
                int   AvisFio_WriteAllUtf8W(const uint16_t* wFilePath, const char* utf8Data, uint32_t byteLen);
                int   AvisFio_FileExistsW(const uint16_t* wFilePath);
            ", $fioDll);
        }

        $this->projectDir = $step['projectsDir'] ?? (__DIR__ . '\..\..\designer\projects');
        if (!is_dir($this->projectDir)) {
            mkdir($this->projectDir, 0777, true);
        }
        if ($this->rootFfi !== null) {
            $this->rootFfi->AvisRoot_EnsureDirW($this->toWide($this->projectDir));
        }

        $this->canvasX = (int)($step['canvasX'] ?? 186);
        $this->canvasY = (int)($step['canvasY'] ?? 53);
        $this->canvasW = (int)($step['canvasW'] ?? 560);
        $this->canvasH = (int)($step['canvasH'] ?? 513);

        $this->applyStudioTheme();
    }

    public function applyStudioTheme(): void {
        $this->hUiFont = (int)$this->win->ffi->CbordExec(
            'CreateFontA(-15, 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 5, 0, "Segoe UI")'
        );
        if ($this->hUiFont <= 0) {
            $this->hUiFont = (int)$this->win->ffi->CbordExec('GetStockObject(17)'); // DEFAULT_GUI_FONT fallback
        }
        if ($this->hUiFont <= 0) return;

        $ctrlKeys = [
            'lblProjectDir', 'txtProjectDir', 'btnSaveForm', 'btnLoadForm',
            'btnViewCode', 'btnExportRc', 'btnRunApp', 'btnDeleteCtrl',
            'grpToolbox', 'lblToolbox', 'toolButton', 'toolTextBox', 'toolLabel',
            'toolCheckBox', 'toolComboBox', 'toolListBox', 'toolProgress',
            'grpProps', 'lblProps', 'lblName', 'propName', 'lblText', 'propText',
            'lblX', 'propX', 'lblY', 'propY', 'lblW', 'propW', 'lblH', 'propH',
            'btnApplyProps', 'statusLabel'
        ];

        foreach ($ctrlKeys as $key) {
            $h = $this->ctrls->get($key);
            if ($h > 0) {
                $this->win->ffi->CbordExec("SendMessageA($h, 0x0030, {$this->hUiFont}, 1)"); // WM_SETFONT
            }
        }
    }

    public function putRecord(int $id, array $rec): void {
        $json = json_encode($rec);
        $len  = strlen($json) + 1;

        if ($this->trackFfi !== null) {
            $this->trackFfi->_FG_LetEx(0, $id, $len);
            $buf = $this->trackFfi->new("char[$len]");
            FFI::memcpy($buf, $json . "\0", $len);
            $this->trackFfi->_FG_SetEx(0, $id, FFI::addr($buf), $len);
        }
        $this->localShadow[$id] = $rec;
    }

    public function getRecord(int $id): ?array {
        if ($this->trackFfi !== null) {
            $ptr = $this->trackFfi->_FG_GetEx(0, $id);
            if ($ptr !== null) {
                $str = FFI::string($this->trackFfi->cast("char*", $ptr));
                $dec = json_decode($str, true);
                if (is_array($dec)) {
                    return $dec;
                }
            }
        }
        return $this->localShadow[$id] ?? null;
    }

    public function removeRecord(int $id): void {
        if ($this->trackFfi !== null) {
            $this->trackFfi->_FG_DelEx(0, $id);
        }
        unset($this->localShadow[$id]);
        $this->controlIds = array_values(array_filter($this->controlIds, fn($v) => $v !== $id));
    }

    public function setCtrlText(string $ctrlKey, string $text): void {
        $hCtrl = $this->ctrls->get($ctrlKey);
        if ($hCtrl <= 0) return;
        $esc = str_replace(['\\', '"', "\r", "\n"], ['\\\\', '\"', '\r', '\n'], $text);
        $this->win->ffi->CbordExec("SetWindowTextA($hCtrl, \"$esc\")");
    }

    public function getCtrlText(string $ctrlKey): string {
        $hCtrl = $this->ctrls->get($ctrlKey);
        if ($hCtrl <= 0) return '';
        $buf = $this->win->ffi->new("char[512]");
        $ptr = (int)$this->win->ffi->cast("intptr_t", FFI::addr($buf))->cdata;
        $this->win->ffi->CbordExec("GetWindowTextA($hCtrl, $ptr, 512)");
        return FFI::string($buf);
    }

    public function setStatus(string $msg): void {
        $this->setCtrlText('statusLabel', $msg);
    }

    public function toWide(string $utf8): FFI\CData {
        $bytes = array_values(unpack('C*', $utf8 . "\0"));
        $len   = count($bytes);
        $wBuf  = $this->win->ffi->new("uint16_t[$len]");
        for ($i = 0; $i < $len; $i++) {
            $wBuf[$i] = $bytes[$i];
        }
        return $wBuf;
    }

    public function shutdown(): void {
        if ($this->trackFfi !== null) {
            $this->trackFfi->ShutdownTrackerEngine();
        }
    }
}
