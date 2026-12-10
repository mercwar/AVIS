<?php
// rad_engine.php - AVIS Studio VB-Style RAD Form-to-C Compiler, INI/CSV Loader & Incremental Builder
require_once __DIR__ . '/ide_engine.php';

class AvisRadEngine extends AvisIdeEngine {
    public array $ini     = [];
    public array $toolbox = [];

    public function __construct(string $rootDir = 'C:/Mercwar-AI/dc2win/dc2win_bk/AVIS') {
        parent::__construct($rootDir);
        $this->loadIni();
        $this->loadToolbox();
    }

    public function loadIni(): void {
        $iniPath = $this->rootDir . '/app/ide/config/studio.ini';
        if (!is_dir(dirname($iniPath))) mkdir(dirname($iniPath), 0777, true);
        if (!file_exists($iniPath)) {
            file_put_contents($iniPath, "[Studio]\r\nTheme=DarkPlus\r\nFontSize=11\r\n[Compiler]\r\nDefaultFlags=/nologo /O2 /W3 /MD /DUNICODE /D_UNICODE\r\n");
        }
        $this->ini = parse_ini_file($iniPath, true) ?: [];
    }

    public function loadToolbox(): void {
        $csvPath = $this->rootDir . '/app/ide/config/toolbox.csv';
        if (!file_exists($csvPath)) return;
        $lines = file($csvPath, FILE_IGNORE_NEW_LINES | FILE_SKIP_EMPTY_LINES);
        array_shift($lines); // skip header
        foreach ($lines as $line) {
            $cols = explode('|', trim($line));
            if (count($cols) >= 7) {
                $this->toolbox[$cols[0]] = [
                    'name'   => $cols[0],
                    'class'  => $cols[1],
                    'style'  => $cols[2],
                    'w'      => (int)$cols[3],
                    'h'      => (int)$cols[4],
                    'text'   => $cols[5],
                    'prefix' => $cols[6]
                ];
            }
        }
    }

    public function getToolboxListText(): string {
        if (empty($this->toolbox)) {
            return "CommandButton\r\nTextBox\r\nLabel\r\nListBox\r\nCheckBox\r\nGroupBox\r\nProgressBar";
        }
        return implode("\r\n", array_keys($this->toolbox));
    }

    public function createRadProject(string $name): array {
        $projDir  = "{$this->rootDir}/app/ide/projects/{$name}";
        $projPath = "{$projDir}/{$name}.avisproj";
        if (!is_dir($projDir)) mkdir($projDir, 0777, true);

        $p = new AvisMsvcProject($projPath);
        $p->initDefault($name, 'exe', 'WINDOWS');
        $p->data['globalFlags'] = $this->ini['Compiler']['DefaultFlags'] ?? '/nologo /O2 /W3 /MD /DUNICODE /D_UNICODE';
        $p->data['libs'] = ['kernel32.lib', 'user32.lib', 'gdi32.lib', 'comctl32.lib', 'advapi32.lib'];
        $p->addFile('form_gen.c');
        $p->addFile('events.c');
        $p->data['rcFile'] = 'app.rc';
        $p->save();

        $formJson = "{$projDir}/form.json";
        if (!file_exists($formJson)) {
            $form = [
                'formName' => 'Form1',
                'caption'  => "{$name} - Built with AVIS RAD Studio",
                'width'    => 640,
                'height'   => 420,
                'controls' => [
                    ['id' => 101, 'type' => 'Label',         'name' => 'lblHeader', 'x' => 24, 'y' => 20,  'w' => 380, 'h' => 24,  'text' => "Welcome to {$name} (AVIS Visual Studio RAD)"],
                    ['id' => 102, 'type' => 'TextBox',       'name' => 'txtInput',  'x' => 24, 'y' => 54,  'w' => 320, 'h' => 28,  'text' => 'Type pilot callsign...'],
                    ['id' => 103, 'type' => 'CommandButton', 'name' => 'btnAction', 'x' => 356,'y' => 54,  'w' => 130, 'h' => 28,  'text' => 'Execute'],
                    ['id' => 104, 'type' => 'ListBox',       'name' => 'lstLog',    'x' => 24, 'y' => 96,  'w' => 462, 'h' => 220, 'text' => '']
                ]
            ];
            file_put_contents($formJson, json_encode($form, JSON_PRETTY_PRINT | JSON_UNESCAPED_SLASHES));
        }

        if (!file_exists("{$projDir}/events.c")) {
            file_put_contents("{$projDir}/events.c",
                "#include <windows.h>\r\n" .
                "extern HWND g_hCtrl_txtInput;\r\n" .
                "extern HWND g_hCtrl_lstLog;\r\n\r\n" .
                "void OnClick_btnAction(HWND hwndForm) {\r\n" .
                "    wchar_t buf[256] = {0};\r\n" .
                "    GetWindowTextW(g_hCtrl_txtInput, buf, 256);\r\n" .
                "    SendMessageW(g_hCtrl_lstLog, LB_ADDSTRING, 0, (LPARAM)buf);\r\n" .
                "    MessageBoxW(hwndForm, buf, L\"Event Fired\", 0x40);\r\n" .
                "}\r\n"
            );
        }

        if (!file_exists("{$projDir}/app.rc")) {
            file_put_contents("{$projDir}/app.rc",
                "#include <winver.h>\r\n" .
                "VS_VERSION_INFO VERSIONINFO\r\nFILEVERSION 1,0,0,0\r\nPRODUCTVERSION 1,0,0,0\r\nBEGIN\r\n" .
                "    BLOCK \"StringFileInfo\" BEGIN BLOCK \"040904B0\" BEGIN\r\n" .
                "        VALUE \"ProductName\", \"{$name}\"\r\n        VALUE \"FileVersion\", \"1.0.0.0\"\r\n" .
                "    END END\r\nEND\r\n"
            );
        }

        $this->state['activeProject'] = $projPath;
        $this->saveState();
        $this->compileFormJsonToC();
        return $this->getProjectFileList();
    }

    public function addControlToForm(string $controlType): string {
        $p = new AvisMsvcProject($this->state['activeProject']);
        $formPath = $p->projDir . '/form.json';
        if (!file_exists($formPath)) {
            $this->createRadProject($p->data['name'] ?? 'HelloAvis');
        }
        $form = json_decode(file_get_contents($formPath), true);
        $spec = $this->toolbox[$controlType] ?? $this->toolbox['CommandButton'];
        $nextId = 101 + count($form['controls']);
        $yPos = 24 + (count($form['controls']) * 36);
        $ctrlName = 'ctrl_' . $nextId;

        $form['controls'][] = [
            'id'   => $nextId,
            'type' => $spec['name'],
            'name' => $ctrlName,
            'x'    => 24,
            'y'    => $yPos,
            'w'    => $spec['w'],
            'h'    => $spec['h'],
            'text' => $spec['text'] ?: $ctrlName
        ];
        file_put_contents($formPath, json_encode($form, JSON_PRETTY_PRINT | JSON_UNESCAPED_SLASHES));
        $this->compileFormJsonToC();
        return "[RAD] Added {$spec['name']} (ID={$nextId}) to form.json and regenerated form_gen.c\r\n";
    }

    public function compileFormJsonToC(): void {
        $p = new AvisMsvcProject($this->state['activeProject']);
        $formPath = $p->projDir . '/form.json';
        if (!file_exists($formPath)) return;

        $form = json_decode(file_get_contents($formPath), true);
        $caption = addslashes($form['caption'] ?? 'AVIS Form');
        $w = (int)($form['width'] ?? 640);
        $h = (int)($form['height'] ?? 420);

        $globals = "";
        $creates = "";
        $switchCases = "";
        $externs = "";

        foreach ($form['controls'] as $c) {
            $id   = (int)$c['id'];
            $type = $c['type'];
            $name = preg_replace('/[^A-Za-z0-9_]/', '_', $c['name']);
            $spec = $this->toolbox[$type] ?? ['class' => 'BUTTON', 'style' => '0x50000000', 'prefix' => 'OnEvt_'];
            $cls  = addslashes($spec['class']);
            $sty  = $spec['style'];
            $txt  = addslashes($c['text'] ?? '');
            $cx   = (int)$c['x'];
            $cy   = (int)$c['y'];
            $cw   = (int)$c['w'];
            $ch   = (int)$c['h'];

            $globals .= "HWND g_hCtrl_{$name} = NULL;\r\n";
            $creates .= "        g_hCtrl_{$name} = CreateWindowExW(0, L\"{$cls}\", L\"{$txt}\", {$sty}, {$cx}, {$cy}, {$cw}, {$ch}, hwnd, (HMENU){$id}, hInst, NULL);\r\n";

            if ($type === 'CommandButton') {
                $fn = "OnClick_{$name}";
                $externs .= "extern void {$fn}(HWND hwndForm);\r\n";
                $switchCases .= "            case {$id}: {$fn}(hwnd); break;\r\n";
            }
        }

        $cSrc = "#define UNICODE\r\n#define _UNICODE\r\n#include <windows.h>\r\n#include <commctrl.h>\r\n\r\n"
              . $globals . "\r\n" . $externs . "\r\n"
              . "LRESULT CALLBACK FormWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {\r\n"
              . "    HINSTANCE hInst = (HINSTANCE)GetWindowLongPtrW(hwnd, GWLP_HINSTANCE);\r\n"
              . "    switch (msg) {\r\n"
              . "    case WM_CREATE:\r\n" . $creates . "        return 0;\r\n"
              . "    case WM_COMMAND:\r\n        switch (LOWORD(wParam)) {\r\n" . $switchCases . "        }\r\n        return 0;\r\n"
              . "    case WM_DESTROY:\r\n        PostQuitMessage(0);\r\n        return 0;\r\n"
              . "    }\r\n    return DefWindowProcW(hwnd, msg, wParam, lParam);\r\n}\r\n\r\n"
              . "int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmd, int nShow) {\r\n"
              . "    InitCommonControls();\r\n"
              . "    WNDCLASSEXW wc = { sizeof(wc), CS_HREDRAW | CS_VREDRAW, FormWndProc, 0, 0, hInst, NULL, LoadCursorW(NULL, IDC_ARROW), (HBRUSH)(COLOR_WINDOW + 1), NULL, L\"AvisRadFormClass\", NULL };\r\n"
              . "    RegisterClassExW(&wc);\r\n"
              . "    HWND hwnd = CreateWindowExW(0, L\"AvisRadFormClass\", L\"{$caption}\", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, {$w}, {$h}, NULL, NULL, hInst, NULL);\r\n"
              . "    ShowWindow(hwnd, nShow);\r\n    UpdateWindow(hwnd);\r\n"
              . "    MSG msg;\r\n    while (GetMessageW(&msg, NULL, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }\r\n"
              . "    return (int)msg.wParam;\r\n}\r\n";

        file_put_contents($p->projDir . '/form_gen.c', $cSrc);
    }

    public function getProjectFileList(): array {
        $list = parent::getProjectFileList();
        $p = new AvisMsvcProject($this->state['activeProject']);
        $formJson = str_replace('/', '\\', $p->projDir . '/form.json');
        if (file_exists($formJson) && !in_array($formJson, $list, true)) {
            array_splice($list, 1, 0, [$formJson]);
        }
        return $list;
    }
}
