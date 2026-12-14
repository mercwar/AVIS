#include "avis_box_internal.h"

static int CountNewlines(const wchar_t* s) {
    int count = 0;
    if (!s) return 0;
    for (size_t i = 0; s[i] != L'\0'; i++) {
        if (s[i] == L'\n') count++;
    }
    return count;
}

static void NormalizeToCrLf(const wchar_t* src, wchar_t* dst, size_t dstCap) {
    size_t j = 0;
    if (!dst || dstCap == 0) return;
    if (!src) {
        dst[0] = L'\0';
        return;
    }
    for (size_t i = 0; src[i] != L'\0' && j + 2 < dstCap; i++) {
        if (src[i] == L'\r') {
            dst[j++] = L'\r';
            if (src[i + 1] == L'\n') {
                dst[j++] = L'\n';
                i++;
            } else {
                dst[j++] = L'\n';
            }
        } else if (src[i] == L'\n') {
            dst[j++] = L'\r';
            dst[j++] = L'\n';
        } else {
            dst[j++] = src[i];
        }
    }
    dst[j] = L'\0';
}

static void FormatNumberedStack(const wchar_t* normTrace, wchar_t* dst, size_t dstCap) {
    size_t j = 0;
    int frame = 1;
    int atLineStart = 1;

    if (!dst || dstCap == 0) return;
    dst[0] = L'\0';
    if (!normTrace || normTrace[0] == L'\0') return;

    for (size_t i = 0; normTrace[i] != L'\0' && j + 24 < dstCap; i++) {
        if (atLineStart && normTrace[i] != L'\r' && normTrace[i] != L'\n') {
            int n = _snwprintf_s(dst + j, dstCap - j, _TRUNCATE, L"  #%02d  ", frame++);
            if (n > 0) j += (size_t)n;
            atLineStart = 0;
        }
        dst[j++] = normTrace[i];
        if (normTrace[i] == L'\n') {
            atLineStart = 1;
        }
    }
    dst[j] = L'\0';
}

void AvisBox_FormatPrettyReport(
    BOX_STATE* st,
    const wchar_t* title,
    const wchar_t* file,
    int lineNum,
    const wchar_t* msg,
    const wchar_t* trace
) {
    if (!st) return;

    wchar_t* normMsg   = (wchar_t*)HeapAlloc(GetProcessHeap(), 0, 8192 * sizeof(wchar_t));
    wchar_t* normTrace = (wchar_t*)HeapAlloc(GetProcessHeap(), 0, 16384 * sizeof(wchar_t));
    wchar_t* fmtTrace  = (wchar_t*)HeapAlloc(GetProcessHeap(), 0, 20480 * sizeof(wchar_t));

    NormalizeToCrLf(msg, normMsg, 8192);
    NormalizeToCrLf(trace, normTrace, 16384);
    FormatNumberedStack(normTrace, fmtTrace, 20480);

    const wchar_t* finalMsg   = (normMsg && normMsg[0]) ? normMsg : L"  (no error message)";
    const wchar_t* finalTrace = (fmtTrace && fmtTrace[0]) ? fmtTrace : L"  (no stack trace)";

    wchar_t lineStr[32];
    if (lineNum > 0) {
        _snwprintf_s(lineStr, _countof(lineStr), _TRUNCATE, L"%d", lineNum);
    } else {
        wcscpy_s(lineStr, _countof(lineStr), L"N/A");
    }

    wchar_t topBorder[82];
    wchar_t botBorder[82];
    wchar_t secLine[82];
    topBorder[0] = L'\u2554';
    botBorder[0] = L'\u255A';
    for (int i = 1; i <= 78; i++) {
        topBorder[i] = L'\u2550';
        botBorder[i] = L'\u2550';
    }
    topBorder[79] = L'\u2557';
    botBorder[79] = L'\u255D';
    topBorder[80] = L'\0';
    botBorder[80] = L'\0';

    for (int i = 0; i < 52; i++) {
        secLine[i] = L'\u2500';
    }
    secLine[52] = L'\0';

    /* Compute 0-based line ranges for the 3 selectable/foldable blocks */
    int msgLines   = CountNewlines(finalMsg) + 1;
    int traceLines = CountNewlines(finalTrace) + 1;

    /* Block 0: Header + File/Line (lines 0..4) */
    st->blocks[0].headerLine = 0;
    st->blocks[0].startLine  = 1;
    st->blocks[0].endLine    = 4;

    /* Block 1: Message (header at line 6, body starts at line 7) */
    st->blocks[1].headerLine = 6;
    st->blocks[1].startLine  = 7;
    st->blocks[1].endLine    = 7 + msgLines - 1;

    /* Block 2: Stack / Context (blank line after msg, header at endLine+2) */
    st->blocks[2].headerLine = st->blocks[1].endLine + 2;
    st->blocks[2].startLine  = st->blocks[2].headerLine + 1;
    st->blocks[2].endLine    = st->blocks[2].startLine + traceLines - 1;

    _snwprintf_s(
        st->fullReport,
        _countof(st->fullReport),
        _TRUNCATE,
        L"%s\r\n"
        L"\u2551  %-74.74s  \u2551\r\n"
        L"%s\r\n"
        L"  File : %s\r\n"
        L"  Line : %s\r\n"
        L"\r\n"
        L"\u2500\u2500 MESSAGE (Double-click header to select block) %s\r\n"
        L"%s\r\n"
        L"\r\n"
        L"\u2500\u2500 STACK / CONTEXT (Double-click header to select block) %s\r\n"
        L"%s\r\n",
        topBorder,
        title ? title : L"AVIS Diagnostic Report",
        botBorder,
        file  ? file  : L"[no active file]",
        lineStr,
        secLine,
        finalMsg,
        secLine,
        finalTrace
    );

    if (normMsg)   HeapFree(GetProcessHeap(), 0, normMsg);
    if (normTrace) HeapFree(GetProcessHeap(), 0, normTrace);
    if (fmtTrace)  HeapFree(GetProcessHeap(), 0, fmtTrace);
}

void AvisBox_CopyTextToClipboardW(HWND hwnd, const wchar_t* text) {
    if (!text) return;
    size_t len = wcslen(text);
    size_t bytes = (len + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!hMem) return;
    void* pDst = GlobalLock(hMem);
    if (pDst) {
        memcpy(pDst, text, bytes);
        GlobalUnlock(hMem);
        if (OpenClipboard(hwnd)) {
            EmptyClipboard();
            SetClipboardData(CF_UNICODETEXT, hMem);
            CloseClipboard();
            return;
        }
    }
    GlobalFree(hMem);
}
