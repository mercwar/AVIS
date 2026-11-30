#include "avis.h"

wchar_t g_exeDir[MAX_PATH] = {0};
char g_lines[MAX_LINES][MAX_LINE_LEN];
int g_lineCount = 0;
int g_curLineNum = 0;
int g_windowCount = 0;

static PaintHandler g_paints[MAX_PAINTS];
static int g_paintCount = 0;

static LONG WINAPI AvisUnhandledFilter(EXCEPTION_POINTERS* ep) {
    DWORD code = (ep && ep->ExceptionRecord) ? ep->ExceptionRecord->ExceptionCode : 0;
    void* addr = (ep && ep->ExceptionRecord) ? ep->ExceptionRecord->ExceptionAddress : NULL;
    wchar_t wline[MAX_STR_LEN] = {0};
    if (g_curLineNum > 0 && g_curLineNum <= g_lineCount) {
        MultiByteToWideChar(CP_UTF8, 0, *(g_lines + g_curLineNum - 1), -1, wline, MAX_STR_LEN - 1);
    }
    wchar_t msg[MAX_LINE_LEN] = {0};
    swprintf_s(msg, MAX_LINE_LEN,
        L"AVIS Crash 0x%08lX at 0x%p\nLine %d: %s",
        code, addr, g_curLineNum, wline);
    MessageBoxW(NULL, msg, L"AVIS Error", MB_OK | MB_ICONERROR);
    return EXCEPTION_EXECUTE_HANDLER;
}

LRESULT CALLBACK AvisWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    if (uMsg == WM_PAINT) {
        for (int i = 0; i < g_paintCount; i++) {
            PaintHandler* ph = g_paints + i;
            if (ph->hwnd == hwnd) {
                ExecuteBlock(ph->startLine, ph->endLine);
                return 0;
            }
        }
    } else if (uMsg == WM_DESTROY) {
        g_windowCount--;
        if (g_windowCount <= 0) {
            PostQuitMessage(0);
        }
        return 0;
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

static int FindMatchingEnd(int startLine) {
    int depth = 1;
    for (int i = startLine + 1; i < g_lineCount; i++) {
        char line[MAX_LINE_LEN];
        strncpy_s(line, sizeof(line), *(g_lines + i), _TRUNCATE);
        Trim(line);
        if (strncmp(line, "while ", 6) == 0 || strncmp(line, "on_paint ", 9) == 0) depth++;
        else if (strcmp(line, "end") == 0) {
            depth--;
            if (depth == 0) return i;
        }
    }
    return g_lineCount - 1;
}

void ExecuteBlock(int startLine, int endLine) {
    for (int i = startLine; i <= endLine; i++) {
        g_curLineNum = i + 1;
        char line[MAX_LINE_LEN];
        strncpy_s(line, sizeof(line), *(g_lines + i), _TRUNCATE);
        Trim(line);

        if (*line == 0 || *line == '#' || strncmp(line, "//", 2) == 0) continue;

        if (strncmp(line, "use_header ", 11) == 0) {
            wchar_t wdll[MAX_STR_LEN] = {0};
            EvalExpr(line + 11, wdll, NULL);
            if (*wdll != 0) LoadHeaderDll(wdll);
            continue;
        }

        if (strncmp(line, "load_dll ", 9) == 0) {
            wchar_t wdll[MAX_STR_LEN] = {0};
            EvalExpr(line + 9, wdll, NULL);
            if (*wdll != 0) LoadCodeDll(wdll);
            continue;
        }

        if (strncmp(line, "on_paint ", 9) == 0) {
            char winVar[MAX_NAME_LEN];
            strncpy_s(winVar, sizeof(winVar), line + 9, _TRUNCATE);
            Trim(winVar);
            int blockEnd = FindMatchingEnd(i);
            HWND targetHwnd = (HWND)EvalExpr(winVar, NULL, NULL);
            if (targetHwnd && g_paintCount < MAX_PAINTS) {
                int updated = 0;
                for (int p = 0; p < g_paintCount; p++) {
                    PaintHandler* ph = g_paints + p;
                    if (ph->hwnd == targetHwnd) {
                        ph->startLine = i + 1;
                        ph->endLine = blockEnd - 1;
                        updated = 1;
                        break;
                    }
                }
                if (!updated) {
                    PaintHandler* ph = g_paints + g_paintCount;
                    ph->hwnd = targetHwnd;
                    ph->startLine = i + 1;
                    ph->endLine = blockEnd - 1;
                    g_paintCount++;
                }
            }
            i = blockEnd;
            continue;
        }

        if (strncmp(line, "while ", 6) == 0) {
            char cond[MAX_LINE_LEN];
            strncpy_s(cond, sizeof(cond), line + 6, _TRUNCATE);
            Trim(cond);
            int blockEnd = FindMatchingEnd(i);
            while (EvalStatementRHS(cond, NULL, NULL) > 0) {
                ExecuteBlock(i + 1, blockEnd - 1);
            }
            i = blockEnd;
            continue;
        }

        char* eq = strchr(line, '=');
        char* openParen = strchr(line, '(');

        if (eq && (!openParen || eq < openParen)) {
            *eq = 0;
            char lhs[MAX_NAME_LEN], rhs[MAX_LINE_LEN];
            strncpy_s(lhs, sizeof(lhs), line, _TRUNCATE);
            strncpy_s(rhs, sizeof(rhs), eq + 1, _TRUNCATE);
            Trim(lhs);
            Trim(rhs);

            char* dot = strchr(lhs, '.');
            if (dot) {
                *dot = 0;
                Var* v = FindVar(lhs);
                if (v && v->kind == VAR_STRUCT) {
                    wchar_t sRes[MAX_STR_LEN] = {0};
                    int isStr = 0;
                    INT_PTR val = EvalStatementRHS(rhs, sRes, &isStr);
                    WriteStructField(v, dot + 1, val, isStr, sRes);
                }
            } else {
                wchar_t sRes[MAX_STR_LEN] = {0};
                int isStr = 0;
                INT_PTR val = EvalStatementRHS(rhs, sRes, &isStr);
                Var* v = GetOrCreateVar(lhs, isStr ? VAR_STR : VAR_INT);
                if (v) {
                    if (isStr) {
                        v->kind = VAR_STR;
                        wcscpy_s(v->sVal, MAX_STR_LEN, sRes);
                    } else {
                        v->kind = VAR_INT;
                        v->iVal = val;
                    }
                }
            }
            continue;
        }

        char* space = strchr(line, ' ');
        if (space && !eq && !openParen) {
            char typeTok[MAX_NAME_LEN], varTok[MAX_NAME_LEN];
            size_t tlen = (size_t)(space - line);
            if (tlen < sizeof(typeTok)) {
                memcpy(typeTok, line, tlen);
                *(typeTok + tlen) = 0;
                Trim(typeTok);
                strncpy_s(varTok, sizeof(varTok), space + 1, _TRUNCATE);
                Trim(varTok);

                size_t structSz = QueryStructSize(typeTok);
                if (structSz > 0 && *varTok != 0) {
                    Var* v = GetOrCreateVar(varTok, VAR_STRUCT);
                    if (v) {
                        v->kind = VAR_STRUCT;
                        strncpy_s(v->structType, sizeof(v->structType), typeTok, _TRUNCATE);
                        if (v->structMem) free(v->structMem);
                        v->structSize = structSz;
                        v->structMem = (BYTE*)calloc(1, structSz);
                    }
                    continue;
                } else if (*varTok != 0) {
                    wchar_t wmsg[MAX_STR_LEN] = {0};
                    swprintf_s(wmsg, MAX_STR_LEN, L"Unknown struct '%hs' at line %d.", typeTok, g_curLineNum);
                    MessageBoxW(NULL, wmsg, L"AVIS Struct Error", MB_OK | MB_ICONERROR);
                    ExitProcess(1);
                }
            }
        }

        EvalStatementRHS(line, NULL, NULL);
    }
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    (void)hInstance;
    (void)hPrevInstance;
    (void)lpCmdLine;
    (void)nCmdShow;

    SetUnhandledExceptionFilter(AvisUnhandledFilter);

    GetModuleFileNameW(NULL, g_exeDir, MAX_PATH);
    wchar_t* lastSlash = wcsrchr(g_exeDir, 92);
    if (lastSlash) *lastSlash = 0;

    LoadCodeDll(L"kernel32.dll");
    LoadCodeDll(L"user32.dll");
    LoadCodeDll(L"gdi32.dll");
    LoadHeaderDll(L"windows_hdr.dll");

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv || argc < 2) {
        if (argv) LocalFree(argv);
        MessageBoxW(NULL, L"Double-click a .avis file or run: avis.exe <script.avis>", L"AVIS Runtime", MB_OK | MB_ICONINFORMATION);
        return 1;
    }

    FILE* fp = NULL;
    if (_wfopen_s(&fp, *(argv + 1), L"r") != 0 || !fp) {
        LocalFree(argv);
        MessageBoxW(NULL, L"Unable to open .avis file.", L"AVIS Runtime", MB_OK | MB_ICONERROR);
        return 1;
    }
    LocalFree(argv);

    while (g_lineCount < MAX_LINES && fgets(*(g_lines + g_lineCount), MAX_LINE_LEN, fp)) {
        g_lineCount++;
    }
    fclose(fp);

    ExecuteBlock(0, g_lineCount - 1);
    return 0;
}
