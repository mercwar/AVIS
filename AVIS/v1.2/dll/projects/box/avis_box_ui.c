#include "avis_box_internal.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")

typedef struct _SCI_NOTIFY_HEADER {
    NMHDR       nmhdr;
    sptr_t      position;
    int         ch;
    int         modifiers;
    int         modificationType;
    const char* text;
    sptr_t      length;
    sptr_t      linesAdded;
    int         message;
    uptr_t      wParam;
    sptr_t      lParam;
    sptr_t      line;
    int         foldLevelNow;
    int         foldLevelPrev;
    int         margin;
    int         listType;
    int         x;
    int         y;
} SCI_NOTIFY_HEADER;

static HMODULE LoadScintillaModule(void) {
    wchar_t modPath[MAX_PATH] = {0};
    HMODULE hSelf = NULL;

    if (GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            (LPCWSTR)&LoadScintillaModule,
            &hSelf) && hSelf) {
        DWORD len = GetModuleFileNameW(hSelf, modPath, MAX_PATH);
        if (len > 0 && len < MAX_PATH) {
            wchar_t* slash = wcsrchr(modPath, L'\\');
            if (slash) {
                *(slash + 1) = L'\0';
                wcscat_s(modPath, MAX_PATH, L"Scintilla.dll");
                HMODULE hLocal = LoadLibraryW(modPath);
                if (hLocal) return hLocal;
            }
        }
    }
    return LoadLibraryW(L"Scintilla.dll");
}

static void SetupScintillaBlocks(HWND hSci, BOX_STATE* st) {
    st->activeBlock = -1;

    /* Full-line gray background marker for active/highlighted section */
    SendMessageW(hSci, SCI_MARKERDEFINE, MARKER_ACTIVE_BLOCK, SC_MARK_BACKGROUND);
    SendMessageW(hSci, SCI_MARKERSETBACK, MARKER_ACTIVE_BLOCK, RGB(38, 38, 44));

    /* Configure fold margin (margin 2) and exclude our background marker from symbol mask */
    SendMessageW(hSci, SCI_SETMARGINMASKN, 1, 0);
    SendMessageW(hSci, SCI_SETMARGINTYPEN, 2, SC_MARGIN_SYMBOL);
    SendMessageW(hSci, SCI_SETMARGINMASKN, 2, SC_MASK_FOLDERS);
    SendMessageW(hSci, SCI_SETMARGINWIDTHN, 2, 16);
    SendMessageW(hSci, SCI_SETMARGINSENSITIVEN, 2, 1);

    SendMessageW(hSci, SCI_SETFOLDMARGINCOLOUR, 1, RGB(24, 24, 29));
    SendMessageW(hSci, SCI_SETFOLDMARGINHICOLOUR, 1, RGB(24, 24, 29));

    SendMessageW(hSci, SCI_MARKERDEFINE, SC_MARKNUM_FOLDER, SC_MARK_BOXPLUS);
    SendMessageW(hSci, SCI_MARKERDEFINE, SC_MARKNUM_FOLDEROPEN, SC_MARK_BOXMINUS);
    SendMessageW(hSci, SCI_MARKERDEFINE, SC_MARKNUM_FOLDERSUB, SC_MARK_VLINE);
    SendMessageW(hSci, SCI_MARKERDEFINE, SC_MARKNUM_FOLDERTAIL, SC_MARK_LCORNER);
    SendMessageW(hSci, SCI_MARKERDEFINE, SC_MARKNUM_FOLDEREND, SC_MARK_BOXPLUSCONNECTED);
    SendMessageW(hSci, SCI_MARKERDEFINE, SC_MARKNUM_FOLDEROPENMID, SC_MARK_BOXMINUSCONNECTED);
    SendMessageW(hSci, SCI_MARKERDEFINE, SC_MARKNUM_FOLDERMIDTAIL, SC_MARK_TCORNER);

    int folderMarkers[] = {
        SC_MARKNUM_FOLDER, SC_MARKNUM_FOLDEROPEN, SC_MARKNUM_FOLDERSUB,
        SC_MARKNUM_FOLDERTAIL, SC_MARKNUM_FOLDEREND, SC_MARKNUM_FOLDEROPENMID,
        SC_MARKNUM_FOLDERMIDTAIL
    };
    for (int i = 0; i < 7; i++) {
        SendMessageW(hSci, SCI_MARKERSETFORE, folderMarkers[i], RGB(28, 28, 32));
        SendMessageW(hSci, SCI_MARKERSETBACK, folderMarkers[i], RGB(150, 150, 160));
    }

    /* Assign fold levels to each of the 3 blocks */
    for (int b = 0; b < 3; b++) {
        int hdr = st->blocks[b].headerLine;
        int start = st->blocks[b].startLine;
        int end = st->blocks[b].endLine;
        SendMessageW(hSci, SCI_SETFOLDLEVEL, hdr, SC_FOLDLEVELBASE | SC_FOLDLEVELHEADERFLAG);
        for (int ln = start; ln <= end; ln++) {
            SendMessageW(hSci, SCI_SETFOLDLEVEL, ln, SC_FOLDLEVELBASE + 1);
        }
    }
}

static void HighlightBlockBackground(HWND hSci, BOX_STATE* st, int blockIdx) {
    if (!hSci || !st || st->activeBlock == blockIdx) return;
    st->activeBlock = blockIdx;

    SendMessageW(hSci, SCI_MARKERDELETEALL, MARKER_ACTIVE_BLOCK, 0);
    if (blockIdx >= 0 && blockIdx < 3) {
        for (int ln = st->blocks[blockIdx].headerLine; ln <= st->blocks[blockIdx].endLine; ln++) {
            SendMessageW(hSci, SCI_MARKERADD, ln, MARKER_ACTIVE_BLOCK);
        }
    }
}

static int FindBlockForLine(const BOX_STATE* st, int line) {
    if (!st || line < 0) return -1;
    for (int b = 0; b < 3; b++) {
        if (line >= st->blocks[b].headerLine && line <= st->blocks[b].endLine) {
            return b;
        }
    }
    return -1;
}

static void SelectBlockLines(HWND hSci, BOX_STATE* st, int blockIdx) {
    if (!hSci || !st || blockIdx < 0 || blockIdx >= 3) return;
    int startLine = st->blocks[blockIdx].startLine;
    int endLine   = st->blocks[blockIdx].endLine;

    sptr_t startPos = SendMessageW(hSci, SCI_POSITIONFROMLINE, startLine, 0);
    sptr_t endPos   = SendMessageW(hSci, SCI_GETLINEENDPOSITION, endLine, 0);
    if (startPos >= 0 && endPos >= startPos) {
        HighlightBlockBackground(hSci, st, blockIdx);
        SendMessageW(hSci, SCI_SETSEL, (WPARAM)startPos, (LPARAM)endPos);
    }
}

static int CopyScintillaSelectionOrAll(HWND hwnd, BOX_STATE* st) {
    if (st->hSciMod && st->hView) {
        sptr_t cur = SendMessageW(st->hView, SCI_GETCURRENTPOS, 0, 0);
        sptr_t anc = SendMessageW(st->hView, SCI_GETANCHOR, 0, 0);
        if (cur != anc) {
            sptr_t len = SendMessageW(st->hView, SCI_GETSELTEXT, 0, 0);
            if (len > 1) {
                char* utf8Sel = (char*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (size_t)len + 2);
                if (utf8Sel) {
                    SendMessageW(st->hView, SCI_GETSELTEXT, 0, (LPARAM)utf8Sel);
                    int wLen = MultiByteToWideChar(CP_UTF8, 0, utf8Sel, -1, NULL, 0);
                    if (wLen > 0) {
                        wchar_t* wSel = (wchar_t*)HeapAlloc(GetProcessHeap(), 0, (size_t)wLen * sizeof(wchar_t));
                        if (wSel) {
                            MultiByteToWideChar(CP_UTF8, 0, utf8Sel, -1, wSel, wLen);
                            AvisBox_CopyTextToClipboardW(hwnd, wSel);
                            HeapFree(GetProcessHeap(), 0, wSel);
                        }
                    }
                    HeapFree(GetProcessHeap(), 0, utf8Sel);
                    return 1;
                }
            }
        }
    }
    AvisBox_CopyTextToClipboardW(hwnd, st->fullReport);
    return 0;
}

static HWND CreateReportView(HWND hwnd, HINSTANCE hInst, BOX_STATE* st) {
    st->hSciMod = LoadScintillaModule();
    if (st->hSciMod) {
        HWND hSci = CreateWindowExW(
            WS_EX_CLIENTEDGE, L"Scintilla", L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | WS_HSCROLL,
            12, 12, 760, 390, hwnd, (HMENU)IDC_BOX_EDIT, hInst, NULL
        );
        if (hSci) {
            SendMessageW(hSci, SCI_SETCODEPAGE, SC_CP_UTF8, 0);
            SendMessageW(hSci, SCI_STYLESETFONT, STYLE_DEFAULT, (LPARAM)"Consolas");
            SendMessageW(hSci, SCI_STYLESETSIZE, STYLE_DEFAULT, 10);
            SendMessageW(hSci, SCI_STYLESETFORE, STYLE_DEFAULT, RGB(240, 120, 120));
            SendMessageW(hSci, SCI_STYLESETBACK, STYLE_DEFAULT, RGB(18, 18, 22));
            SendMessageW(hSci, SCI_STYLECLEARALL, 0, 0);

            /* Neutral gray selection highlight instead of blue */
            SendMessageW(hSci, SCI_SETSELBACK, 1, RGB(68, 68, 76));
            SendMessageW(hSci, SCI_SETCARETFORE, RGB(220, 220, 225), 0);
            SendMessageW(hSci, SCI_SETMARGINWIDTHN, 0, 0);
            SendMessageW(hSci, SCI_SETMARGINWIDTHN, 1, 8);
            SendMessageW(hSci, SCI_SETWRAPMODE, 0, 0);

            int utf8Len = WideCharToMultiByte(CP_UTF8, 0, st->fullReport, -1, NULL, 0, NULL, NULL);
            if (utf8Len > 0) {
                char* utf8Buf = (char*)HeapAlloc(GetProcessHeap(), 0, (size_t)utf8Len);
                if (utf8Buf) {
                    WideCharToMultiByte(CP_UTF8, 0, st->fullReport, -1, utf8Buf, utf8Len, NULL, NULL);
                    SendMessageW(hSci, SCI_SETTEXT, 0, (LPARAM)utf8Buf);
                    HeapFree(GetProcessHeap(), 0, utf8Buf);
                }
            }
            SetupScintillaBlocks(hSci, st);
            SendMessageW(hSci, SCI_SETREADONLY, 1, 0);
            return hSci;
        }
        FreeLibrary(st->hSciMod);
        st->hSciMod = NULL;
    }

    HWND hEdit = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"EDIT", st->fullReport,
        WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_AUTOHSCROLL,
        12, 12, 760, 390, hwnd, (HMENU)IDC_BOX_EDIT, hInst, NULL
    );
    SendMessageW(hEdit, WM_SETFONT, (WPARAM)st->hMonoFont, TRUE);
    SendMessageW(hEdit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(10, 10));
    return hEdit;
}

LRESULT CALLBACK AvisBox_WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    BOX_STATE* st = (BOX_STATE*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
        case WM_NCCREATE: {
            CREATESTRUCTW* cs = (CREATESTRUCTW*)lParam;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams);
            return TRUE;
        }
        case WM_CREATE: {
            HINSTANCE hInst = ((CREATESTRUCTW*)lParam)->hInstance;
            st = (BOX_STATE*)((CREATESTRUCTW*)lParam)->lpCreateParams;

            st->hUiFont = CreateFontW(
                -14, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI"
            );
            st->hMonoFont = CreateFontW(
                -14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas"
            );
            st->hBgBrush   = CreateSolidBrush(RGB(28, 28, 32));
st->hEditBrush = CreateSolidBrush(RGB(18, 18, 22));
st->hView = CreateReportView(hwnd, hInst, st);
HWND hBtnCopy = CreateWindowExW(
0, L"BUTTON", L"Copy Report",
WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
12, 414, 130, 32, hwnd, (HMENU)IDC_BOX_COPY, hInst, NULL
);
SendMessageW(hBtnCopy, WM_SETFONT, (WPARAM)st->hUiFont, TRUE);
HWND hBtnOpen = CreateWindowExW(
0, L"BUTTON", L"Open File",
WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
152, 414, 110, 32, hwnd, (HMENU)IDC_BOX_OPEN, hInst, NULL
);
SendMessageW(hBtnOpen, WM_SETFONT, (WPARAM)st->hUiFont, TRUE);
if (st->filePath[0] == L'\0' || GetFileAttributesW(st->filePath) == INVALID_FILE_ATTRIBUTES) {
EnableWindow(hBtnOpen, FALSE);
}
HWND hBtnCont = CreateWindowExW(
0, L"BUTTON", L"Continue / Ignore",
WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
512, 414, 140, 32, hwnd, (HMENU)IDC_BOX_CONTINUE, hInst, NULL
);
SendMessageW(hBtnCont, WM_SETFONT, (WPARAM)st->hUiFont, TRUE);
HWND hBtnAbort = CreateWindowExW(
0, L"BUTTON", L"Abort",
WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
662, 414, 110, 32, hwnd, (HMENU)IDC_BOX_ABORT, hInst, NULL
);
SendMessageW(hBtnAbort, WM_SETFONT, (WPARAM)st->hUiFont, TRUE);
return 0;
}
case WM_NOTIFY: {
NMHDR* nm = (NMHDR*)lParam;
if (st && st->hSciMod && nm && nm->idFrom == IDC_BOX_EDIT) {
SCI_NOTIFY_HEADER* scn = (SCI_NOTIFY_HEADER*)lParam;
if (nm->code == SCN_MARGINCLICK && scn->margin == 2) {
int line = (int)SendMessageW(st->hView, SCI_LINEFROMPOSITION, scn->position, 0);
SendMessageW(st->hView, SCI_TOGGLEFOLD, line, 0);
return 0;
}
if (nm->code == SCN_DOUBLECLICK) {
sptr_t pos = SendMessageW(st->hView, SCI_GETCURRENTPOS, 0, 0);
int line = (int)SendMessageW(st->hView, SCI_LINEFROMPOSITION, pos, 0);
int blk = FindBlockForLine(st, line);
if (blk >= 0) {
SelectBlockLines(st->hView, st, blk);
SetWindowTextW(GetDlgItem(hwnd, IDC_BOX_COPY), L"Copy Selection");
return 0;
}
}
if (nm->code == SCN_UPDATEUI) {
sptr_t cur = SendMessageW(st->hView, SCI_GETCURRENTPOS, 0, 0);
sptr_t anc = SendMessageW(st->hView, SCI_GETANCHOR, 0, 0);
int curLine = (int)SendMessageW(st->hView, SCI_LINEFROMPOSITION, cur, 0);
int blk = FindBlockForLine(st, curLine);
HighlightBlockBackground(st->hView, st, blk);
SetWindowTextW(
GetDlgItem(hwnd, IDC_BOX_COPY),
(cur != anc) ? L"Copy Selection" : L"Copy Report"
);
}
}
break;
}
case WM_GETMINMAXINFO: {
MINMAXINFO* mmi = (MINMAXINFO*)lParam;
mmi->ptMinTrackSize.x = 560;
mmi->ptMinTrackSize.y = 300;
return 0;
}
case WM_CTLCOLORSTATIC:
case WM_CTLCOLOREDIT: {
if (st) {
HDC hdc = (HDC)wParam;
SetTextColor(hdc, RGB(240, 120, 120));
SetBkColor(hdc, RGB(18, 18, 22));
return (LRESULT)st->hEditBrush;
}
break;
}
case WM_ERASEBKGND: {
if (st && st->hBgBrush) {
RECT rc;
GetClientRect(hwnd, &rc);
FillRect((HDC)wParam, &rc, st->hBgBrush);
return 1;
}
break;
}
case WM_SIZE: {
RECT rc;
GetClientRect(hwnd, &rc);
int cw = rc.right - rc.left;
int ch = rc.bottom - rc.top;
if (cw > 200 && ch > 120) {
int btnY = ch - 44;
SetWindowPos(GetDlgItem(hwnd, IDC_BOX_EDIT), NULL, 12, 12, cw - 24, btnY - 22, SWP_NOZORDER);
SetWindowPos(GetDlgItem(hwnd, IDC_BOX_COPY), NULL, 12, btnY, 130, 32, SWP_NOZORDER);
SetWindowPos(GetDlgItem(hwnd, IDC_BOX_OPEN), NULL, 152, btnY, 110, 32, SWP_NOZORDER);
SetWindowPos(GetDlgItem(hwnd, IDC_BOX_CONTINUE), NULL, cw - 272, btnY, 140, 32, SWP_NOZORDER);
SetWindowPos(GetDlgItem(hwnd, IDC_BOX_ABORT), NULL, cw - 122, btnY, 110, 32, SWP_NOZORDER);
}
return 0;
}
case WM_COMMAND: {
int cid = LOWORD(wParam);
if (!st) break;
if (cid == IDC_BOX_COPY) {
int wasSel = CopyScintillaSelectionOrAll(hwnd, st);
SetWindowTextW(
GetDlgItem(hwnd, IDC_BOX_COPY),
wasSel ? L"Copied Selection!" : L"Copied!"
);
return 0;
}
if (cid == IDC_BOX_OPEN) {
if (st->filePath[0] != L'\0') {
ShellExecuteW(hwnd, L"open", st->filePath, NULL, NULL, SW_SHOWNORMAL);
}
return 0;
}
if (cid == IDC_BOX_CONTINUE) {
st->result = 1;
st->done = 1;
DestroyWindow(hwnd);
return 0;
}
if (cid == IDC_BOX_ABORT || cid == IDCANCEL) {
st->result = 0;
st->done = 1;
DestroyWindow(hwnd);
return 0;
}
break;
}
case WM_CLOSE: {
if (st) {
st->result = 0;
st->done = 1;
}
DestroyWindow(hwnd);
return 0;
}
case WM_DESTROY: {
if (st) {
if (st->hView) {
DestroyWindow(st->hView);
st->hView = NULL;
}
if (st->hSciMod) {
FreeLibrary(st->hSciMod);
st->hSciMod = NULL;
}
if (st->hUiFont)    DeleteObject(st->hUiFont);
if (st->hMonoFont)  DeleteObject(st->hMonoFont);
if (st->hBgBrush)   DeleteObject(st->hBgBrush);
if (st->hEditBrush) DeleteObject(st->hEditBrush);
st->done = 1;
}
return 0;
}
}
return DefWindowProcW(hwnd, msg, wParam, lParam);
}