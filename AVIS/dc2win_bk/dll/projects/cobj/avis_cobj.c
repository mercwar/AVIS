#define PCRE2_STATIC
#define PCRE2_CODE_UNIT_WIDTH 8

#include "avis_cobj.h"
#include "avis_cobj_avis.h"
#include <commctrl.h>
#include <pcre2.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#pragma comment(lib, "comctl32.lib")

#define AVIS_EDITOR_CTRL_ID 2001
#define SCI_GOTOLINE        2024
#define SCI_SCROLLCARET     2169
#define SCI_SETTEXT         2181
#define SCI_ENSUREVISIBLE   2234
#define SCI_GRABFOCUS       2400

typedef struct {
    const char* kind;
    const char* pattern;
    int         captureGroup;
} SymbolRule;

static const SymbolRule g_cRules[] = {
    { "Type", "^(?:typedef[ \\t]+)?(?:struct|enum|union)[ \\t]+([A-Za-z_][A-Za-z0-9_]*)",                                              1 },
    { "Type", "^typedef[ \\t]+[^;\\r\\n]+?\\(\\*([A-Za-z_][A-Za-z0-9_]*)\\)[ \\t]*\\(",                                              1 },
    { "Var",  "^(?:static[ \\t]+|const[ \\t]+|extern[ \\t]+)*[A-Za-z_][A-Za-z0-9_* \\t]+[ \\t]+([A-Za-z_][A-Za-z0-9_]*)[ \\t]*(?:=|;)", 1 },
    { "Func", "^(?!if\\b|else\\b|while\\b|for\\b|switch\\b|return\\b)[A-Za-z_][A-Za-z0-9_* \\t]+[ \\t]+([A-Za-z_][A-Za-z0-9_]*[ \\t]*\\([^;\\r\\n]*\\))[ \\t]*\\{?", 1 }
};

static const SymbolRule g_phpRules[] = {
    { "Type", "^[ \\t]*(?:abstract[ \\t]+|final[ \\t]+)?(?:class|interface|trait|enum)[ \\t]+([A-Za-z_][A-Za-z0-9_]*)", 1 },
    { "Var",  "^[ \\t]*(\\$[A-Za-z_][A-Za-z0-9_]*)[ \\t]*=",                                                            1 },
    { "Func", "^[ \\t]*(?:public[ \\t]+|private[ \\t]+|protected[ \\t]+|static[ \\t]+)*function[ \\t]+([A-Za-z_][A-Za-z0-9_]*[ \\t]*\\([^\\r\\n]*\\))", 1 }
};

static const SymbolRule g_iniRules[] = {
    { "Type", "^[ \\t]*\\[([^\\r\\n\\]]+)\\]",                 1 },
    { "Var",  "^[ \\t]*([A-Za-z0-9_.-]+)[ \\t]*=",             1 }
};

static int CountLineNumber(const char* buf, PCRE2_SIZE offset) {
    int line = 1;
    PCRE2_SIZE i;
    for (i = 0; i < offset; i++) {
        if (buf[i] == '\n') line++;
    }
    return line;
}

static void AppendUtf8Line(char* dst, size_t dstCap, size_t* ioLen, const char* line) {
    size_t addLen = strlen(line);
    if (*ioLen + addLen + 3 >= dstCap) return;
    memcpy(dst + *ioLen, line, addLen);
    *ioLen += addLen;
    dst[(*ioLen)++] = '\r';
    dst[(*ioLen)++] = '\n';
    dst[*ioLen] = '\0';
}

static char* ReadFileAsUtf8(const wchar_t* wFilePath, size_t* outLen) {
    FILE* f = NULL;
    long fileSize = 0;
    char* rawBuf = NULL;
    char* utf8Buf = NULL;
    int isUtf16LE = 0;

    if (outLen) *outLen = 0;
    if (!wFilePath) return NULL;

    if (_wfopen_s(&f, wFilePath, L"rb") != 0 || !f) return NULL;

    fseek(f, 0, SEEK_END);
    fileSize = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (fileSize < 0 || fileSize > 8 * 1024 * 1024) {
        fclose(f);
        return NULL;
    }

    if (fileSize == 0) {
        fclose(f);
        return (char*)calloc(4, 1);
    }

    rawBuf = (char*)calloc((size_t)fileSize + 4, 1);
    if (!rawBuf) {
        fclose(f);
        return NULL;
    }
    fread(rawBuf, 1, (size_t)fileSize, f);
    fclose(f);

    if (fileSize >= 2 && (unsigned char)rawBuf[0] == 0xFF && (unsigned char)rawBuf[1] == 0xFE) {
        isUtf16LE = 1;
    } else if (fileSize >= 4 && rawBuf[0] != '\0' && rawBuf[1] == '\0' && rawBuf[3] == '\0') {
        isUtf16LE = 1;
    }

    if (isUtf16LE) {
        const wchar_t* wStart = (const wchar_t*)rawBuf;
        int wChars = (int)(fileSize / 2);
        if (wChars > 0 && wStart[0] == 0xFEFF) {
            wStart++;
            wChars--;
        }
        int needed = WideCharToMultiByte(CP_UTF8, 0, wStart, wChars, NULL, 0, NULL, NULL);
        if (needed > 0) {
            utf8Buf = (char*)calloc((size_t)needed + 4, 1);
            if (utf8Buf) {
                WideCharToMultiByte(CP_UTF8, 0, wStart, wChars, utf8Buf, needed, NULL, NULL);
                if (outLen) *outLen = (size_t)needed;
            }
        }
        free(rawBuf);
        return utf8Buf;
    }

    /* Strip UTF-8 BOM if present */
    if (fileSize >= 3 && (unsigned char)rawBuf[0] == 0xEF && (unsigned char)rawBuf[1] == 0xBB && (unsigned char)rawBuf[2] == 0xBF) {
        memmove(rawBuf, rawBuf + 3, (size_t)fileSize - 3);
        rawBuf[fileSize - 3] = '\0';
        if (outLen) *outLen = (size_t)fileSize - 3;
    } else {
        if (outLen) *outLen = (size_t)fileSize;
    }
    return rawBuf;
}

static int RunRuleSet(const char* src, size_t srcLen, const SymbolRule* rules, int ruleCount, char* outUtf8, size_t outCap, size_t* ioOutLen) {
    int totalMatches = 0;
    int r;
    pcre2_compile_context* cctx = pcre2_compile_context_create(NULL);
    if (cctx) {
        pcre2_set_newline(cctx, PCRE2_NEWLINE_ANYCRLF);
    }

    for (r = 0; r < ruleCount; r++) {
        int errCode = 0;
        PCRE2_SIZE errOffset = 0;
        pcre2_code* re = pcre2_compile(
            (PCRE2_SPTR)rules[r].pattern,
            PCRE2_ZERO_TERMINATED,
            PCRE2_MULTILINE | PCRE2_CASELESS,
            &errCode,
            &errOffset,
            cctx
        );
        if (!re) continue;

        pcre2_match_data* md = pcre2_match_data_create_from_pattern(re, NULL);
        if (!md) {
            pcre2_code_free(re);
            continue;
        }

        PCRE2_SIZE startOffset = 0;
        while (startOffset < srcLen) {
            int rc = pcre2_match(re, (PCRE2_SPTR)src, srcLen, startOffset, 0, md, NULL);
            if (rc < 0) break;

            PCRE2_SIZE* ovector = pcre2_get_ovector_pointer(md);
            int grp = rules[r].captureGroup;
            if (rc > grp && ovector[2 * grp] != PCRE2_UNSET) {
                PCRE2_SIZE s = ovector[2 * grp];
                PCRE2_SIZE e = ovector[2 * grp + 1];
                size_t capLen = (e > s) ? (size_t)(e - s) : 0;
                if (capLen > 0) {
                    char sym[256] = { 0 };
                    char entry[384] = { 0 };
                    int lineNum = CountLineNumber(src, s);
                    if (capLen >= sizeof(sym)) capLen = sizeof(sym) - 1;
                    memcpy(sym, src + s, capLen);
                    sym[capLen] = '\0';

                    _snprintf_s(entry, sizeof(entry), _TRUNCATE, "L%d [%s] %s", lineNum, rules[r].kind, sym);
                    AppendUtf8Line(outUtf8, outCap, ioOutLen, entry);
                    totalMatches++;
                }
            }

            if (ovector[1] <= startOffset) {
                startOffset++;
            } else {
                startOffset = ovector[1];
            }
        }

        pcre2_match_data_free(md);
        pcre2_code_free(re);
    }

    if (cctx) {
        pcre2_compile_context_free(cctx);
    }
    return totalMatches;
}

static HTREEITEM InsertSymNodeW(HWND hTv, HTREEITEM hParent, const wchar_t* textW, LPARAM lineParam) {
    TVINSERTSTRUCTW tvis;
    ZeroMemory(&tvis, sizeof(tvis));
    tvis.hParent      = hParent ? hParent : TVI_ROOT;
    tvis.hInsertAfter = TVI_LAST;
    tvis.item.mask    = TVIF_TEXT | TVIF_PARAM;
    tvis.item.pszText = (LPWSTR)textW;
    tvis.item.lParam  = lineParam;
    return (HTREEITEM)SendMessageW(hTv, TVM_INSERTITEMW, 0, (LPARAM)&tvis);
}

static void JumpActiveScintillaToLine(HWND hwndSymTv, int lineNum) {
    HWND hMain, hMdi, hChild, hSci;
    int zeroLine;

    if (lineNum <= 0) return;

    hMain = GetParent(hwndSymTv);
    if (!hMain) return;

    hMdi = FindWindowExW(hMain, NULL, L"MDIClient", NULL);
    if (!hMdi) return;

    hChild = (HWND)SendMessageW(hMdi, WM_MDIGETACTIVE, 0, 0);
    if (!hChild) return;

    hSci = GetDlgItem(hChild, AVIS_EDITOR_CTRL_ID);
    if (!hSci) return;

    SendMessageW(hMdi, WM_MDIACTIVATE, (WPARAM)hChild, 0);
    BringWindowToTop(hChild);
    SetFocus(hSci);
    SendMessageA(hSci, SCI_GRABFOCUS, 0, 0);

    zeroLine = lineNum - 1;
    SendMessageA(hSci, SCI_ENSUREVISIBLE, (WPARAM)zeroLine, 0);
    SendMessageA(hSci, SCI_GOTOLINE, (WPARAM)zeroLine, 0);
    SendMessageA(hSci, SCI_SCROLLCARET, 0, 0);
}

static LRESULT CALLBACK SymbolTreeSubclassProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData) {
    (void)uIdSubclass;
    (void)dwRefData;

    if (uMsg == WM_LBUTTONDBLCLK) {
        TVHITTESTINFO ht;
        ZeroMemory(&ht, sizeof(ht));
        ht.pt.x = (int)(short)LOWORD(lParam);
        ht.pt.y = (int)(short)HIWORD(lParam);
        if (SendMessageW(hwnd, TVM_HITTEST, 0, (LPARAM)&ht) && ht.hItem) {
            TVITEMW tvi;
            SendMessageW(hwnd, TVM_SELECTITEM, TVGN_CARET, (LPARAM)ht.hItem);
            ZeroMemory(&tvi, sizeof(tvi));
            tvi.mask  = TVIF_HANDLE | TVIF_PARAM;
            tvi.hItem = ht.hItem;
            if (SendMessageW(hwnd, TVM_GETITEMW, 0, (LPARAM)&tvi) && tvi.lParam > 0) {
                JumpActiveScintillaToLine(hwnd, (int)tvi.lParam);
                return 0;
            }
        }
    }

    if (uMsg == WM_NCDESTROY) {
        RemoveWindowSubclass(hwnd, SymbolTreeSubclassProc, uIdSubclass);
    }

    return DefSubclassProc(hwnd, uMsg, wParam, lParam);
}

AVIS_COBJ_API int __stdcall AvisCobj_IsReady(void) {
    return 1;
}

AVIS_COBJ_API int __stdcall AvisCobj_LoadFileToScintillaW(HWND hSci, const wchar_t* wFilePath) {
    size_t utf8Len = 0;
    char* utf8Buf;

    if (!hSci || !IsWindow(hSci) || !wFilePath) return 0;

    utf8Buf = ReadFileAsUtf8(wFilePath, &utf8Len);
    if (!utf8Buf) return 0;

    SendMessageA(hSci, SCI_SETTEXT, 0, (LPARAM)utf8Buf);
    free(utf8Buf);
    return 1;
}

AVIS_COBJ_API int __stdcall AvisCobj_ScanFileW(const wchar_t* wFilePath, wchar_t* outBuf, int maxChars) {
    char* scanBuf = NULL;
    size_t scanLen = 0;
    char* outUtf8 = NULL;
    size_t outLen = 0, outCap = 0;
    const wchar_t* extW = NULL;
    int count = 0;

    if (!wFilePath || !outBuf || maxChars <= 0) return 0;
    outBuf[0] = L'\0';

    scanBuf = ReadFileAsUtf8(wFilePath, &scanLen);
    if (!scanBuf) {
        _snwprintf_s(outBuf, (size_t)maxChars, _TRUNCATE, L"[pcre2] Cannot open: %s", wFilePath);
        return 0;
    }

    outCap = (size_t)maxChars * 3;
    outUtf8 = (char*)calloc(outCap, 1);
    if (!outUtf8) {
        free(scanBuf);
        return 0;
    }

    AppendUtf8Line(outUtf8, outCap, &outLen, "[PCRE2 Functions, Variables & Types]");

    extW = wcsrchr(wFilePath, L'.');
    if (extW && _wcsicmp(extW, L".avis") == 0) {
        count = AvisCobj_ScanAvisBuffer(scanBuf, scanLen, outUtf8, outCap, &outLen);
    } else if (extW && _wcsicmp(extW, L".php") == 0) {
        count = RunRuleSet(scanBuf, scanLen, g_phpRules, _countof(g_phpRules), outUtf8, outCap, &outLen);
    } else if (extW && _wcsicmp(extW, L".ini") == 0) {
        count = RunRuleSet(scanBuf, scanLen, g_iniRules, _countof(g_iniRules), outUtf8, outCap, &outLen);
    } else {
        count = RunRuleSet(scanBuf, scanLen, g_cRules, _countof(g_cRules), outUtf8, outCap, &outLen);
    }

    if (count == 0) {
        AppendUtf8Line(outUtf8, outCap, &outLen, "(No symbols matched)");
    }

    MultiByteToWideChar(CP_UTF8, 0, outUtf8, -1, outBuf, maxChars);
    free(outUtf8);
    free(scanBuf);
    return count;
}

AVIS_COBJ_API int __stdcall AvisCobj_FillListBoxW(HWND hListBox, const wchar_t* wFilePath) {
    wchar_t* wideBuf;
    wchar_t* ctx = NULL;
    wchar_t* line;
    int count;

    if (!hListBox || !IsWindow(hListBox) || !wFilePath) return 0;

    wideBuf = (wchar_t*)calloc(32768, sizeof(wchar_t));
    if (!wideBuf) return 0;

    count = AvisCobj_ScanFileW(wFilePath, wideBuf, 32767);

    SendMessageW(hListBox, LB_RESETCONTENT, 0, 0);
    line = wcstok_s(wideBuf, L"\r\n", &ctx);
    while (line) {
        if (line[0]) {
            SendMessageW(hListBox, LB_ADDSTRING, 0, (LPARAM)line);
        }
        line = wcstok_s(NULL, L"\r\n", &ctx);
    }

    free(wideBuf);
    return count;
}

AVIS_COBJ_API int __stdcall AvisCobj_FillSymbolTreeW(HWND hTreeView, const wchar_t* wFilePath) {
    wchar_t* wideBuf;
    wchar_t* ctx = NULL;
    wchar_t* line;
    HTREEITEM hTypes, hVars, hFuncs;
    int count;

    if (!hTreeView || !IsWindow(hTreeView) || !wFilePath) return 0;

    SetWindowSubclass(hTreeView, SymbolTreeSubclassProc, 1, 0);

    wideBuf = (wchar_t*)calloc(32768, sizeof(wchar_t));
    if (!wideBuf) return 0;

    count = AvisCobj_ScanFileW(wFilePath, wideBuf, 32767);

    SendMessageW(hTreeView, TVM_DELETEITEM, 0, (LPARAM)TVI_ROOT);

    hTypes = InsertSymNodeW(hTreeView, TVI_ROOT, L"Types & Structs", 0);
    hVars  = InsertSymNodeW(hTreeView, TVI_ROOT, L"Variables", 0);
    hFuncs = InsertSymNodeW(hTreeView, TVI_ROOT, L"Functions & Procs", 0);

    line = wcstok_s(wideBuf, L"\r\n", &ctx);
    while (line) {
        if (line[0] == L'L') {
            int lineNum = _wtoi(line + 1);
            wchar_t* pBrk1 = wcschr(line, L'[');
            wchar_t* pBrk2 = pBrk1 ? wcschr(pBrk1 + 1, L']') : NULL;
            if (pBrk1 && pBrk2 && lineNum > 0) {
                wchar_t label[320];
                const wchar_t* symText = pBrk2 + 1;
                while (*symText == L' ') symText++;

                _snwprintf_s(label, _countof(label), _TRUNCATE, L"%s  (L%d)", symText, lineNum);

                if (wcsncmp(pBrk1 + 1, L"Type", 4) == 0) {
                    InsertSymNodeW(hTreeView, hTypes, label, (LPARAM)lineNum);
                } else if (wcsncmp(pBrk1 + 1, L"Var", 3) == 0) {
                    InsertSymNodeW(hTreeView, hVars, label, (LPARAM)lineNum);
                } else if (wcsncmp(pBrk1 + 1, L"Func", 4) == 0 || wcsncmp(pBrk1 + 1, L"WndProc", 7) == 0) {
                    InsertSymNodeW(hTreeView, hFuncs, label, (LPARAM)lineNum);
                }
            }
        }
        line = wcstok_s(NULL, L"\r\n", &ctx);
    }

    SendMessageW(hTreeView, TVM_EXPAND, TVE_EXPAND, (LPARAM)hTypes);
    SendMessageW(hTreeView, TVM_EXPAND, TVE_EXPAND, (LPARAM)hVars);
    SendMessageW(hTreeView, TVM_EXPAND, TVE_EXPAND, (LPARAM)hFuncs);

    free(wideBuf);
    return count;
}

AVIS_COBJ_API int __stdcall AvisCobj_GetSelectedSymbolLineW(HWND hTreeView) {
    HTREEITEM hSel;
    TVITEMW tvi;

    if (!hTreeView || !IsWindow(hTreeView)) return 0;

    hSel = (HTREEITEM)SendMessageW(hTreeView, TVM_GETNEXTITEM, TVGN_CARET, 0);
    if (!hSel) return 0;

    ZeroMemory(&tvi, sizeof(tvi));
    tvi.mask  = TVIF_HANDLE | TVIF_PARAM;
    tvi.hItem = hSel;
    if (SendMessageW(hTreeView, TVM_GETITEMW, 0, (LPARAM)&tvi)) {
        return (int)tvi.lParam;
    }
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)hinstDLL; (void)fdwReason; (void)lpvReserved;
    return TRUE;
}
