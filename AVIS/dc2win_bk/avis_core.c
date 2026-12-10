#include "avis.h"

HMODULE        g_hEngineDll               = NULL;
wchar_t        g_exeDir[MAX_PATH]         = { 0 };
wchar_t        g_curScriptDir[MAX_PATH]   = { 0 };
wchar_t        g_boundPhpScript[MAX_PATH] = { 0 };
wchar_t        g_macroList[MAX_STR_LEN]   = { 0 };
char           g_lines[MAX_LINES][MAX_LINE_LEN];
int            g_lineCount                = 0;
int            g_curLineNum               = 0;
ScriptFunc     g_funcs[MAX_FUNCS];
int            g_funcCount                = 0;
volatile LONG  g_inTeardown               = 0;

static Var g_vars[MAX_VARS];
static int g_varCount = 0;

extern uint64_t AvisLoader_RequestLoadDllW(const wchar_t* wDllPath, const wchar_t* wDefPath, int strictBind);

extern Var*            CreateStructVar(const char* varName, const char* structType);

typedef INT_PTR (__stdcall *PFN_DynCall)(
    INT_PTR, INT_PTR, INT_PTR, INT_PTR,
    INT_PTR, INT_PTR, INT_PTR, INT_PTR,
    INT_PTR, INT_PTR, INT_PTR, INT_PTR
);

void Trim(char* s) {
    if (!s) return;
    char* p = s;
    while (*p && isspace((unsigned char)*p)) p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) s[--len] = '\0';
}

void StripQuotes(char* s) {
    Trim(s);
    size_t len = strlen(s);
    if (len >= 2 && s[0] == '"' && s[len - 1] == '"') {
        memmove(s, s + 1, len - 2);
        s[len - 2] = '\0';
    }
}

void ToWide(const char* src, wchar_t* dst, size_t maxChars) {
    if (!dst || maxChars == 0) return;
    dst[0] = L'\0';
    if (src) MultiByteToWideChar(CP_UTF8, 0, src, -1, dst, (int)maxChars);
}

int QueryConst(const char* name, INT_PTR* outVal) {
    AvisLoader_EnsureDefaultHeaders();
    for (int i = g_headerCount - 1; i >= 0; i--) {
        if (g_headers[i].getConst && g_headers[i].getConst(name, outVal)) return 1;
    }
    return 0;
}

size_t QueryStructSize(const char* sname) {
    AvisLoader_EnsureDefaultHeaders();
    for (int i = g_headerCount - 1; i >= 0; i--) {
        if (g_headers[i].getStructSize) {
            size_t sz = g_headers[i].getStructSize(sname);
            if (sz > 0) return sz;
        }
    }
    return 0;
}

int QueryFieldInfo(const char* sname, const char* fname, const char** outType, size_t* outOffset, size_t* outSize) {
    AvisLoader_EnsureDefaultHeaders();
    for (int i = g_headerCount - 1; i >= 0; i--) {
        if (g_headers[i].getFieldInfo && g_headers[i].getFieldInfo(sname, fname, outType, outOffset, outSize)) return 1;
    }
    return 0;
}

Var* FindVar(const char* name) {
    for (int i = 0; i < g_varCount; i++) {
        if (_stricmp(g_vars[i].name, name) == 0) return &g_vars[i];
    }
    return NULL;
}

Var* GetOrCreateVar(const char* name, VarKind kind) {
    Var* v = FindVar(name);
    if (!v && g_varCount < MAX_VARS) {
        v = &g_vars[g_varCount++];
        ZeroMemory(v, sizeof(Var));
        strncpy_s(v->name, MAX_NAME_LEN, name, _TRUNCATE);
    }
    if (v) v->kind = kind;
    return v;
}

void ClearAllVars(void) {
    for (int i = 0; i < g_varCount; i++) {
        if (g_vars[i].structMem) {
            HeapFree(GetProcessHeap(), 0, g_vars[i].structMem);
            g_vars[i].structMem = NULL;
        }
    }
    g_varCount = 0;
}

INT_PTR ReadStructField(Var* v, const char* fieldPath, int addrOf) {
    if (!v || v->kind != VAR_STRUCT || !v->structMem) return 0;
    if (addrOf && (!fieldPath || !fieldPath[0])) return (INT_PTR)v->structMem;
    const char* fType = NULL;
    size_t offset = 0, fSize = 0;
    if (!QueryFieldInfo(v->structType, fieldPath, &fType, &offset, &fSize)) return 0;
    if (addrOf) return (INT_PTR)(v->structMem + offset);
    INT_PTR out = 0;
    memcpy(&out, v->structMem + offset, fSize <= sizeof(INT_PTR) ? fSize : sizeof(INT_PTR));
    return out;
}

static int SplitArgs(const char* raw, char out[MAX_ARGS][MAX_STR_LEN]) {
    int count = 0, inQ = 0, depth = 0;
    const char* start = raw;
    if (!raw || !raw[0]) return 0;
    for (const char* p = raw; ; p++) {
        if (*p == '"') inQ = !inQ;
        else if (!inQ && *p == '(') depth++;
        else if (!inQ && *p == ')') depth--;
        if ((*p == ',' && !inQ && depth == 0) || *p == '\0') {
            if (count < MAX_ARGS) {
                size_t n = (size_t)(p - start);
                if (n >= MAX_STR_LEN) n = MAX_STR_LEN - 1;
                memcpy(out[count], start, n);
                out[count][n] = '\0';
                Trim(out[count]);
                count++;
            }
            if (*p == '\0') break;
            start = p + 1;
        }
    }
    return count;
}

static INT_PTR InvokeCall(const char* name, const char* argList) {
    char (*rawArgs)[MAX_STR_LEN]  = (char (*)[MAX_STR_LEN])HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(char) * MAX_ARGS * MAX_STR_LEN);
    wchar_t (*wArgs)[MAX_STR_LEN] = (wchar_t (*)[MAX_STR_LEN])HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(wchar_t) * MAX_ARGS * MAX_STR_LEN);
    if (!rawArgs || !wArgs) {
        if (rawArgs) HeapFree(GetProcessHeap(), 0, rawArgs);
        if (wArgs)   HeapFree(GetProcessHeap(), 0, wArgs);
        return 0;
    }

    INT_PTR vals[MAX_ARGS]  = { 0 };
    int     isStr[MAX_ARGS] = { 0 };
    int     argc = SplitArgs(argList, rawArgs);

    for (int i = 0; i < argc; i++) {
        vals[i] = EvalExpr(rawArgs[i], wArgs[i], &isStr[i]);
        if (isStr[i]) vals[i] = (INT_PTR)wArgs[i];
    }

    for (int i = 0; i < g_funcCount; i++) {
        if (_stricmp(g_funcs[i].name, name) == 0) {
            for (int p = 0; p < g_funcs[i].paramCount && p < argc; p++) {
                if (isStr[p]) SetVarStr(g_funcs[i].params[p], wArgs[p]);
                else SetVarInt(g_funcs[i].params[p], vals[p]);
            }
            SetVarInt("_hasRet", 0);
            ExecuteBlock(g_funcs[i].startLine, g_funcs[i].endLine);
            Var* r = FindVar("_ret");
            INT_PTR retVal = r ? r->iVal : 0;
            SetVarInt("_hasRet", 0);
            HeapFree(GetProcessHeap(), 0, rawArgs);
            HeapFree(GetProcessHeap(), 0, wArgs);
            return retVal;
        }
    }

    INT_PTR res = 0;
    FARPROC fp = AvisLoader_ResolveExport(name);
    if (fp) {
        res = ((PFN_DynCall)fp)(
            vals[0], vals[1], vals[2], vals[3],
            vals[4], vals[5], vals[6], vals[7],
            vals[8], vals[9], vals[10], vals[11]
        );
    }

    HeapFree(GetProcessHeap(), 0, rawArgs);
    HeapFree(GetProcessHeap(), 0, wArgs);
    return res;
}


INT_PTR EvalStatementRHS(const char* rhs, wchar_t* outStr, int* isStr) {
    char buf[MAX_STR_LEN];
    strncpy_s(buf, MAX_STR_LEN, rhs, _TRUNCATE);
    Trim(buf);

    char* op = strchr(buf, '(');
    char* cp = op ? strrchr(op, ')') : NULL;
    if (op && cp && cp > op && _strnicmp(buf, "sizeof(", 7) != 0) {
        *op = '\0'; *cp = '\0';
        Trim(buf);
        if (isStr) *isStr = 0;
        return InvokeCall(buf, op + 1);
    }
    return EvalExpr(buf, outStr, isStr);
}

static int FindEndKeyword(int startLine, int maxLine, const char* openKw, const char* endKw) {
    int depth = 1;
    size_t openLen = openKw ? strlen(openKw) : 0;
    for (int i = startLine; i <= maxLine; i++) {
        char tmp[MAX_LINE_LEN];
        strncpy_s(tmp, MAX_LINE_LEN, g_lines[i], _TRUNCATE);
        Trim(tmp);
        if (openLen > 0 && _strnicmp(tmp, openKw, openLen) == 0) {
            depth++;
        } else if (_stricmp(tmp, endKw) == 0) {
            if (--depth == 0) return i;
        }
    }
    return maxLine;
}

void ExecuteBlock(int startLine, int endLine) {
    for (int i = startLine; i <= endLine && i < g_lineCount; i++) {
        g_curLineNum = i;
        char line[MAX_LINE_LEN];
        strncpy_s(line, MAX_LINE_LEN, g_lines[i], _TRUNCATE);
        Trim(line);
        if (!line[0] || line[0] == ';' || (line[0] == '/' && line[1] == '/')) continue;

        /* include "some.dll" [optional "some.def"] */
        if (_strnicmp(line, "include ", 8) == 0) {
            char spec[MAX_STR_LEN];
            strncpy_s(spec, sizeof(spec), line + 8, _TRUNCATE);
            Trim(spec);
            char dllA[MAX_PATH] = { 0 }, defA[MAX_PATH] = { 0 };
            char* q2 = strstr(spec + 1, "\"");
            if (spec[0] == '"' && q2) {
                size_t len = (size_t)(q2 - spec + 1);
                if (len >= MAX_PATH) len = MAX_PATH - 1;
                memcpy(dllA, spec, len);
                dllA[len] = '\0';
                strncpy_s(defA, sizeof(defA), q2 + 1, _TRUNCATE);
                StripQuotes(defA);
            } else {
                strncpy_s(dllA, sizeof(dllA), spec, _TRUNCATE);
            }
            StripQuotes(dllA);

            wchar_t wDll[MAX_PATH] = { 0 }, wDef[MAX_PATH] = { 0 };
            ToWide(dllA, wDll, MAX_PATH);
            if (defA[0]) ToWide(defA, wDef, MAX_PATH);

            size_t dlen = strlen(dllA);
            if (dlen >= 8 && _stricmp(dllA + dlen - 8, "_hdr.dll") == 0) {
                AvisLoader_LoadHeaderDll(wDll);
            } else {
uint64_t h = AvisLoader_RequestLoadDllW(wDll, defA[0] ? wDef : NULL, 0);
SetVarInt("_lastDll", (INT_PTR)h);

            }
            continue;
        }

        /* proc Name(a, b) ... endproc */
        if (_strnicmp(line, "proc ", 5) == 0 && g_funcCount < MAX_FUNCS) {
            ScriptFunc* sf = &g_funcs[g_funcCount++];
            ZeroMemory(sf, sizeof(ScriptFunc));
            char* op = strchr(line + 5, '(');
            char* cp = op ? strrchr(op, ')') : NULL;
            if (op && cp) {
                *op = '\0'; *cp = '\0';
                strncpy_s(sf->name, MAX_NAME_LEN, line + 5, _TRUNCATE);
                Trim(sf->name);
                char pList[MAX_ARGS][MAX_STR_LEN];
                sf->paramCount = SplitArgs(op + 1, pList);
                for (int p = 0; p < sf->paramCount; p++)
                    strncpy_s(sf->params[p], MAX_NAME_LEN, pList[p], _TRUNCATE);
            }
            int endIdx = FindEndKeyword(i + 1, endLine, NULL, "endproc");
            sf->startLine = i + 1;
            sf->endLine   = endIdx - 1;
            i = endIdx;
            continue;
        }

        /* wndproc Name(hwnd, uMsg, wParam, lParam) ... endwndproc */
        if (_strnicmp(line, "wndproc ", 8) == 0) {
            char* op = strchr(line + 8, '(');
            if (op) *op = '\0';
            char procName[MAX_NAME_LEN];
            strncpy_s(procName, MAX_NAME_LEN, line + 8, _TRUNCATE);
            Trim(procName);
            int endIdx = FindEndKeyword(i + 1, endLine, NULL, "endwndproc");
            AvisProc_CreateTracked(procName, i + 1, endIdx - 1, NULL);
            i = endIdx;
            continue;
        }

        /* struct varName = StructType */
        if (_strnicmp(line, "struct ", 7) == 0) {
            char* eq = strchr(line + 7, '=');
            if (eq) {
                *eq = '\0';
                Trim(line + 7); Trim(eq + 1);
                CreateStructVar(line + 7, eq + 1);
            }
            continue;
        }

        /* let varName = expr | Call(...) */
        if (_strnicmp(line, "let ", 4) == 0) {
            char* eq = strchr(line + 4, '=');
            if (eq) {
                *eq = '\0';
                Trim(line + 4); Trim(eq + 1);
                wchar_t sBuf[MAX_STR_LEN] = { 0 };
                int isStr = 0;
                INT_PTR val = EvalStatementRHS(eq + 1, sBuf, &isStr);
                if (isStr) SetVarStr(line + 4, sBuf);
                else SetVarInt(line + 4, val);
            }
            continue;
        }

        /* Struct field assignment: wc.field = expr */
        char* eq = strchr(line, '=');
        if (eq && eq[1] != '=' && strchr(line, '.') && strchr(line, '.') < eq) {
            *eq = '\0';
            char* dot = strchr(line, '.');
            *dot = '\0';
            Trim(line); Trim(dot + 1); Trim(eq + 1);
            Var* sv = FindVar(line);
            wchar_t sBuf[MAX_STR_LEN] = { 0 };
            int isStr = 0;
            INT_PTR val = EvalStatementRHS(eq + 1, sBuf, &isStr);
            WriteStructField(sv, dot + 1, val, isStr, sBuf);
            continue;
        }

        /* if lhs == rhs ... endif */
        if (_strnicmp(line, "if ", 3) == 0) {
            int endIdx = FindEndKeyword(i + 1, endLine, "if ", "endif");
            char* eq = strstr(line + 3, "==");
            if (eq) {
                *eq = '\0';
                INT_PTR lhs = EvalExpr(line + 3, NULL, NULL);
                INT_PTR rhs = EvalExpr(eq + 2, NULL, NULL);
                if (lhs == rhs) {
    ExecuteBlock(i + 1, endIdx - 1);
    Var* hasRet = FindVar("_hasRet");
    if (hasRet && hasRet->iVal) return;
}

            }
            i = endIdx;
            continue;
        }

        /* while expr > 0 ... endwhile */
        if (_strnicmp(line, "while ", 6) == 0) {
            int endIdx = FindEndKeyword(i + 1, endLine, "while ", "endwhile");
            char cond[MAX_LINE_LEN];
            strncpy_s(cond, MAX_LINE_LEN, line + 6, _TRUNCATE);
            Trim(cond);

            char* gt = strstr(cond, ">");
            if (gt) *gt = '\0';
            Trim(cond);

            while (EvalStatementRHS(cond, NULL, NULL) > 0) {
                ExecuteBlock(i + 1, endIdx - 1);
            }
            i = endIdx;
            continue;
        }

        /* return expr | Call(...) */
        if (_strnicmp(line, "return ", 7) == 0) {
            INT_PTR val = EvalStatementRHS(line + 7, NULL, NULL);
            SetVarInt("_ret", val);
            SetVarInt("_hasRet", 1);
            return;
        }

        /* Function / Procedure call */
        char* op = strchr(line, '(');
        char* cp = op ? strrchr(op, ')') : NULL;
        if (op && cp && cp > op) {
            *op = '\0'; *cp = '\0';
            Trim(line);
            InvokeCall(line, op + 1);
        }
    }
}
