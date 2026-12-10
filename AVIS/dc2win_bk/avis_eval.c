#include "avis.h"

typedef INT_PTR (__cdecl *PFN_Call0)(void);
typedef INT_PTR (__cdecl *PFN_Call1)(INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call2)(INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call3)(INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call4)(INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call5)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call6)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call7)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call8)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call9)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call10)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call11)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call12)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call13)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call14)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call15)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call16)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);

static wchar_t g_strPool[64][MAX_STR_LEN];
static int     g_strPoolIdx = 0;

static wchar_t* AllocTempWide(const wchar_t* src) {
    wchar_t* slot = g_strPool[g_strPoolIdx++ & 63];
    wcsncpy_s(slot, MAX_STR_LEN, src ? src : L"", _TRUNCATE);
    return slot;
}

static void UnescapeToWide(const char* raw, wchar_t* outWide, size_t maxChars) {
    char temp[MAX_STR_LEN] = { 0 };
    size_t j = 0;
    for (size_t i = 0; raw[i] && j + 1 < MAX_STR_LEN; i++) {
        if (raw[i] == '\\' && raw[i + 1]) {
            i++;
            if (raw[i] == 'n') temp[j++] = '\n';
            else if (raw[i] == 'r') temp[j++] = '\r';
            else if (raw[i] == 't') temp[j++] = '\t';
            else if (raw[i] == '\\') temp[j++] = '\\';
            else if (raw[i] == '"') temp[j++] = '"';
            else temp[j++] = raw[i];
        } else {
            temp[j++] = raw[i];
        }
    }
    temp[j] = '\0';
    ToWide(temp, outWide, maxChars);
}

static int SplitArgs(const char* argStr, char args[MAX_ARGS][MAX_LINE_LEN]) {
    if (!argStr) return 0;
    char buf[MAX_LINE_LEN];
    strncpy_s(buf, MAX_LINE_LEN, argStr, _TRUNCATE);
    Trim(buf);
    if (!buf[0]) return 0;

    int count = 0;
    int depth = 0;
    int inStr = 0;
    char* start = buf;

    for (char* p = buf; *p; p++) {
        if (*p == '"' && (p == buf || *(p - 1) != '\\')) {
            inStr = !inStr;
        } else if (!inStr) {
            if (*p == '(') depth++;
            else if (*p == ')') depth--;
            else if (*p == ',' && depth == 0 && count < MAX_ARGS - 1) {
                *p = '\0';
                strncpy_s(args[count], MAX_LINE_LEN, start, _TRUNCATE);
                Trim(args[count]);
                count++;
                start = p + 1;
            }
        }
    }
    if (count < MAX_ARGS) {
        strncpy_s(args[count], MAX_LINE_LEN, start, _TRUNCATE);
        Trim(args[count]);
        count++;
    }
    return count;
}

static INT_PTR InvokeDynamicCall(const char* funcName, int argc, INT_PTR argv[MAX_ARGS]) {
    FARPROC fp = AvisLoader_ResolveExport(funcName);
    if (!fp) return 0;

    INT_PTR ret = 0;
    switch (argc) {
    case 0:  ret = ((PFN_Call0)fp)(); break;
    case 1:  ret = ((PFN_Call1)fp)(argv[0]); break;
    case 2:  ret = ((PFN_Call2)fp)(argv[0], argv[1]); break;
    case 3:  ret = ((PFN_Call3)fp)(argv[0], argv[1], argv[2]); break;
    case 4:  ret = ((PFN_Call4)fp)(argv[0], argv[1], argv[2], argv[3]); break;
    case 5:  ret = ((PFN_Call5)fp)(argv[0], argv[1], argv[2], argv[3], argv[4]); break;
    case 6:  ret = ((PFN_Call6)fp)(argv[0], argv[1], argv[2], argv[3], argv[4], argv[5]); break;
    case 7:  ret = ((PFN_Call7)fp)(argv[0], argv[1], argv[2], argv[3], argv[4], argv[5], argv[6]); break;
    case 8:  ret = ((PFN_Call8)fp)(argv[0], argv[1], argv[2], argv[3], argv[4], argv[5], argv[6], argv[7]); break;
    case 9:  ret = ((PFN_Call9)fp)(argv[0], argv[1], argv[2], argv[3], argv[4], argv[5], argv[6], argv[7], argv[8]); break;
    case 10: ret = ((PFN_Call10)fp)(argv[0], argv[1], argv[2], argv[3], argv[4], argv[5], argv[6], argv[7], argv[8], argv[9]); break;
    case 11: ret = ((PFN_Call11)fp)(argv[0], argv[1], argv[2], argv[3], argv[4], argv[5], argv[6], argv[7], argv[8], argv[9], argv[10]); break;
    case 12: ret = ((PFN_Call12)fp)(argv[0], argv[1], argv[2], argv[3], argv[4], argv[5], argv[6], argv[7], argv[8], argv[9], argv[10], argv[11]); break;
    case 13: ret = ((PFN_Call13)fp)(argv[0], argv[1], argv[2], argv[3], argv[4], argv[5], argv[6], argv[7], argv[8], argv[9], argv[10], argv[11], argv[12]); break;
    case 14: ret = ((PFN_Call14)fp)(argv[0], argv[1], argv[2], argv[3], argv[4], argv[5], argv[6], argv[7], argv[8], argv[9], argv[10], argv[11], argv[12], argv[13]); break;
    case 15: ret = ((PFN_Call15)fp)(argv[0], argv[1], argv[2], argv[3], argv[4], argv[5], argv[6], argv[7], argv[8], argv[9], argv[10], argv[11], argv[12], argv[13], argv[14]); break;
    case 16: ret = ((PFN_Call16)fp)(argv[0], argv[1], argv[2], argv[3], argv[4], argv[5], argv[6], argv[7], argv[8], argv[9], argv[10], argv[11], argv[12], argv[13], argv[14], argv[15]); break;
    default: return 0;
    }

    if (ret != 0 && (strcmp(funcName, "CreateWindowExW") == 0 || strcmp(funcName, "CreateWindowExA") == 0)) {
        g_windowCount++;
    }
    return ret;
}

INT_PTR EvalExpr(const char* expr, wchar_t* outStr, int* isStr) {
    if (isStr) *isStr = 0;
    if (outStr) outStr[0] = 0;
    if (!expr) return 0;

    char buf[MAX_LINE_LEN];
    strncpy_s(buf, MAX_LINE_LEN, expr, _TRUNCATE);
    Trim(buf);
    if (!buf[0]) return 0;

    size_t len = strlen(buf);

    /* String Literal "..." */
    if (len >= 2 && buf[0] == '"' && buf[len - 1] == '"') {
        buf[len - 1] = '\0';
        wchar_t wTemp[MAX_STR_LEN] = { 0 };
        UnescapeToWide(buf + 1, wTemp, MAX_STR_LEN);
        wchar_t* pooled = AllocTempWide(wTemp);
        if (isStr) *isStr = 1;
        if (outStr) wcsncpy_s(outStr, MAX_STR_LEN, pooled, _TRUNCATE);
        return (INT_PTR)pooled;
    }

    /* Comparison operators (==, !=, >=, <=, >, <) outside quotes/parens */
    int depth = 0, inStr = 0;
    for (size_t i = 0; buf[i]; i++) {
        if (buf[i] == '"' && (i == 0 || buf[i - 1] != '\\')) inStr = !inStr;
        else if (!inStr) {
            if (buf[i] == '(') depth++;
            else if (buf[i] == ')') depth--;
            else if (depth == 0) {
                if (buf[i] == '=' && buf[i + 1] == '=') {
                    buf[i] = '\0';
                    return (EvalExpr(buf, NULL, NULL) == EvalExpr(buf + i + 2, NULL, NULL)) ? 1 : 0;
                }
                if (buf[i] == '!' && buf[i + 1] == '=') {
                    buf[i] = '\0';
                    return (EvalExpr(buf, NULL, NULL) != EvalExpr(buf + i + 2, NULL, NULL)) ? 1 : 0;
                }
                if (buf[i] == '>' && buf[i + 1] == '=') {
                    buf[i] = '\0';
                    return (EvalExpr(buf, NULL, NULL) >= EvalExpr(buf + i + 2, NULL, NULL)) ? 1 : 0;
                }
                if (buf[i] == '<' && buf[i + 1] == '=') {
                    buf[i] = '\0';
                    return (EvalExpr(buf, NULL, NULL) <= EvalExpr(buf + i + 2, NULL, NULL)) ? 1 : 0;
                }
                if (buf[i] == '>' && buf[i + 1] != '>') {
                    buf[i] = '\0';
                    return (EvalExpr(buf, NULL, NULL) > EvalExpr(buf + i + 1, NULL, NULL)) ? 1 : 0;
                }
                if (buf[i] == '<' && buf[i + 1] != '<') {
                    buf[i] = '\0';
                    return (EvalExpr(buf, NULL, NULL) < EvalExpr(buf + i + 1, NULL, NULL)) ? 1 : 0;
                }
            }
        }
    }

    /* Bitwise OR '|' outside quotes/parens */
    depth = 0; inStr = 0;
    for (size_t i = 0; buf[i]; i++) {
        if (buf[i] == '"' && (i == 0 || buf[i - 1] != '\\')) inStr = !inStr;
        else if (!inStr) {
            if (buf[i] == '(') depth++;
            else if (buf[i] == ')') depth--;
            else if (depth == 0 && buf[i] == '|' && buf[i + 1] != '|') {
                buf[i] = '\0';
                return EvalExpr(buf, NULL, NULL) | EvalExpr(buf + i + 1, NULL, NULL);
            }
        }
    }

    /* sizeof(TypeName) */
    if (_strnicmp(buf, "sizeof(", 7) == 0 && buf[len - 1] == ')') {
        buf[len - 1] = '\0';
        char* typeName = buf + 7;
        Trim(typeName);
        size_t sz = QueryStructSize(typeName);
        if (sz > 0) return (INT_PTR)sz;
        Var* v = FindVar(typeName);
        return (v && v->kind == VAR_STRUCT) ? (INT_PTR)v->structSize : 0;
    }

    /* MAKEINTRESOURCE(n) */
    if (_strnicmp(buf, "MAKEINTRESOURCE(", 16) == 0 && buf[len - 1] == ')') {
        buf[len - 1] = '\0';
        char* inner = buf + 16;
        Trim(inner);
        return (INT_PTR)MAKEINTRESOURCEW((WORD)EvalExpr(inner, NULL, NULL));
    }

    /* RGB(r, g, b) */
    if (_strnicmp(buf, "RGB(", 4) == 0 && buf[len - 1] == ')') {
        buf[len - 1] = '\0';
        char rawArgs[MAX_ARGS][MAX_LINE_LEN];
        if (SplitArgs(buf + 4, rawArgs) == 3) {
            BYTE r = (BYTE)EvalExpr(rawArgs[0], NULL, NULL);
            BYTE g = (BYTE)EvalExpr(rawArgs[1], NULL, NULL);
            BYTE b = (BYTE)EvalExpr(rawArgs[2], NULL, NULL);
            return (INT_PTR)RGB(r, g, b);
        }
        return 0;
    }

    /* Function Call: FuncName(arg1, arg2, ...) */
    char* openParen = strchr(buf, '(');
    if (openParen && buf[len - 1] == ')') {
        *openParen = '\0';
        buf[len - 1] = '\0';
        char* funcName = buf;
        Trim(funcName);

        char rawArgs[MAX_ARGS][MAX_LINE_LEN];
        int argc = SplitArgs(openParen + 1, rawArgs);
        INT_PTR argv[MAX_ARGS] = { 0 };
        for (int i = 0; i < argc; i++) {
            argv[i] = EvalExpr(rawArgs[i], NULL, NULL);
        }
        return InvokeDynamicCall(funcName, argc, argv);
    }

    /* Address-of &var or &var.field */
    if (buf[0] == '&') {
        char* target = buf + 1;
        Trim(target);
        char* dot = strchr(target, '.');
        if (dot) {
            *dot = '\0';
            Var* v = FindVar(target);
            return ReadStructField(v, dot + 1, 1);
        }
        Var* v = FindVar(target);
        if (!v) return 0;
        if (v->kind == VAR_STRUCT) return (INT_PTR)v->structMem;
        if (v->kind == VAR_STR)    return (INT_PTR)v->sVal;
        return (INT_PTR)&v->iVal;
    }

    /* Struct field read: var.field */
    char* dot = strchr(buf, '.');
    if (dot) {
        *dot = '\0';
        Var* v = FindVar(buf);
        if (v && v->kind == VAR_STRUCT) {
            return ReadStructField(v, dot + 1, 0);
        }
        *dot = '.';
    }

    /* Numeric Literal (Hex or Decimal) */
    if (isdigit((unsigned char)buf[0]) || (buf[0] == '-' && isdigit((unsigned char)buf[1]))) {
        return (INT_PTR)_strtoi64(buf, NULL, 0);
    }

    /* Built-in Constants & Engine Callbacks */
    if (strcmp(buf, "AvisWndProc") == 0)    return (INT_PTR)AvisWndProc;
    if (strcmp(buf, "DefWindowProcW") == 0) return (INT_PTR)DefWindowProcW;

    /* Script Variable */
    Var* v = FindVar(buf);
    if (v) {
        if (v->kind == VAR_STR) {
            if (isStr) *isStr = 1;
            if (outStr) wcsncpy_s(outStr, MAX_STR_LEN, v->sVal, _TRUNCATE);
            return (INT_PTR)v->sVal;
        }
        if (v->kind == VAR_STRUCT) return (INT_PTR)v->structMem;
        return v->iVal;
    }

    /* Built-in & Header Constants */
    INT_PTR cVal = 0;
    if (QueryConst(buf, &cVal)) return cVal;

    return 0;
}

INT_PTR EvalStatementRHS(const char* rhs, wchar_t* outStr, int* isStr) {
    return EvalExpr(rhs, outStr, isStr);
}


INT_PTR EvalExpr(const char* expr, wchar_t* outStr, int* isStr) {
    if (isStr) *isStr = 0;
    if (outStr) outStr[0] = 0;
    if (!expr) return 0;

    char buf[MAX_LINE_LEN];
    strncpy_s(buf, MAX_LINE_LEN, expr, _TRUNCATE);
    Trim(buf);
    if (!buf[0]) return 0;

    size_t len = strlen(buf);

    /* String Literal "..." */
    if (len >= 2 && buf[0] == '"' && buf[len - 1] == '"') {
        buf[len - 1] = '\0';
        wchar_t wTemp[MAX_STR_LEN] = { 0 };
        UnescapeToWide(buf + 1, wTemp, MAX_STR_LEN);
        wchar_t* pooled = AllocTempWide(wTemp);
        if (isStr) *isStr = 1;
        if (outStr) wcsncpy_s(outStr, MAX_STR_LEN, pooled, _TRUNCATE);
        return (INT_PTR)pooled;
    }

    /* Comparison operators (==, !=, >=, <=, >, <) outside quotes/parens */
    int depth = 0, inStr = 0;
    for (size_t i = 0; buf[i]; i++) {
        if (buf[i] == '"' && (i == 0 || buf[i - 1] != '\\')) inStr = !inStr;
        else if (!inStr) {
            if (buf[i] == '(') depth++;
            else if (buf[i] == ')') depth--;
            else if (depth == 0) {
                if (buf[i] == '=' && buf[i + 1] == '=') {
                    buf[i] = '\0';
                    return (EvalExpr(buf, NULL, NULL) == EvalExpr(buf + i + 2, NULL, NULL)) ? 1 : 0;
                }
                if (buf[i] == '!' && buf[i + 1] == '=') {
                    buf[i] = '\0';
                    return (EvalExpr(buf, NULL, NULL) != EvalExpr(buf + i + 2, NULL, NULL)) ? 1 : 0;
                }
                if (buf[i] == '>' && buf[i + 1] == '=') {
                    buf[i] = '\0';
                    return (EvalExpr(buf, NULL, NULL) >= EvalExpr(buf + i + 2, NULL, NULL)) ? 1 : 0;
                }
                if (buf[i] == '<' && buf[i + 1] == '=') {
                    buf[i] = '\0';
                    return (EvalExpr(buf, NULL, NULL) <= EvalExpr(buf + i + 2, NULL, NULL)) ? 1 : 0;
                }
                if (buf[i] == '>' && buf[i + 1] != '>') {
                    buf[i] = '\0';
                    return (EvalExpr(buf, NULL, NULL) > EvalExpr(buf + i + 1, NULL, NULL)) ? 1 : 0;
                }
                if (buf[i] == '<' && buf[i + 1] != '<') {
                    buf[i] = '\0';
                    return (EvalExpr(buf, NULL, NULL) < EvalExpr(buf + i + 1, NULL, NULL)) ? 1 : 0;
                }
            }
        }
    }

    /* Bitwise OR '|' outside quotes/parens */
    depth = 0; inStr = 0;
    for (size_t i = 0; buf[i]; i++) {
        if (buf[i] == '"' && (i == 0 || buf[i - 1] != '\\')) inStr = !inStr;
        else if (!inStr) {
            if (buf[i] == '(') depth++;
            else if (buf[i] == ')') depth--;
            else if (depth == 0 && buf[i] == '|' && buf[i + 1] != '|') {
                buf[i] = '\0';
                return EvalExpr(buf, NULL, NULL) | EvalExpr(buf + i + 1, NULL, NULL);
            }
        }
    }

    /* sizeof(TypeName) */
    if (_strnicmp(buf, "sizeof(", 7) == 0 && buf[len - 1] == ')') {
        buf[len - 1] = '\0';
        char* typeName = buf + 7;
        Trim(typeName);
        size_t sz = QueryStructSize(typeName);
        if (sz > 0) return (INT_PTR)sz;
        Var* v = FindVar(typeName);
        return (v && v->kind == VAR_STRUCT) ? (INT_PTR)v->structSize : 0;
    }

    /* Function Call: FuncName(arg1, arg2, ...) */
    char* openParen = strchr(buf, '(');
    if (openParen && buf[len - 1] == ')') {
        *openParen = '\0';
        buf[len - 1] = '\0';
        char* funcName = buf;
        Trim(funcName);

        char rawArgs[MAX_ARGS][MAX_LINE_LEN];
        int argc = SplitArgs(openParen + 1, rawArgs);
        INT_PTR argv[MAX_ARGS] = { 0 };
        for (int i = 0; i < argc; i++) {
            argv[i] = EvalExpr(rawArgs[i], NULL, NULL);
        }
        return InvokeDynamicCall(funcName, argc, argv);
    }

    /* Address-of &var or &var.field */
    if (buf[0] == '&') {
        char* target = buf + 1;
        Trim(target);
        char* dot = strchr(target, '.');
        if (dot) {
            *dot = '\0';
            Var* v = FindVar(target);
            return ReadStructField(v, dot + 1, 1);
        }
        Var* v = FindVar(target);
        if (!v) return 0;
        if (v->kind == VAR_STRUCT) return (INT_PTR)v->structMem;
        if (v->kind == VAR_STR)    return (INT_PTR)v->sVal;
        return (INT_PTR)&v->iVal;
    }

    /* Struct field read: var.field */
    char* dot = strchr(buf, '.');
    if (dot) {
        *dot = '\0';
        Var* v = FindVar(buf);
        if (v && v->kind == VAR_STRUCT) {
            return ReadStructField(v, dot + 1, 0);
        }
        *dot = '.';
    }

    /* Numeric Literal (Hex or Decimal) */
    if (isdigit((unsigned char)buf[0]) || (buf[0] == '-' && isdigit((unsigned char)buf[1]))) {
        return (INT_PTR)_strtoi64(buf, NULL, 0);
    }

    /* Built-in Constants */
    if (strcmp(buf, "NULL") == 0 || strcmp(buf, "FALSE") == 0 || strcmp(buf, "false") == 0) return 0;
    if (strcmp(buf, "TRUE") == 0 || strcmp(buf, "true") == 0) return 1;
    if (strcmp(buf, "INVALID_HANDLE_VALUE") == 0) return (INT_PTR)INVALID_HANDLE_VALUE;
    if (strcmp(buf, "SW_HIDE") == 0) return SW_HIDE;
    if (strcmp(buf, "SW_SHOWNORMAL") == 0 || strcmp(buf, "SW_NORMAL") == 0) return SW_SHOWNORMAL;
    if (strcmp(buf, "SW_SHOW") == 0) return SW_SHOW;
    if (strcmp(buf, "WS_OVERLAPPED") == 0) return WS_OVERLAPPED;
    if (strcmp(buf, "WS_CAPTION") == 0) return WS_CAPTION;
    if (strcmp(buf, "WS_SYSMENU") == 0) return WS_SYSMENU;
    if (strcmp(buf, "WS_THICKFRAME") == 0 || strcmp(buf, "WS_SIZEBOX") == 0) return WS_THICKFRAME;
    if (strcmp(buf, "WS_MINIMIZEBOX") == 0) return WS_MINIMIZEBOX;
    if (strcmp(buf, "WS_MAXIMIZEBOX") == 0) return WS_MAXIMIZEBOX;
    if (strcmp(buf, "WS_VISIBLE") == 0) return WS_VISIBLE;
    if (strcmp(buf, "WS_CHILD") == 0) return WS_CHILD;
    if (strcmp(buf, "WS_OVERLAPPEDWINDOW") == 0) return WS_OVERLAPPEDWINDOW;
    if (strcmp(buf, "CW_USEDEFAULT") == 0) return (INT_PTR)CW_USEDEFAULT;
    if (strcmp(buf, "WM_DESTROY") == 0) return WM_DESTROY;
    if (strcmp(buf, "WM_PAINT") == 0) return WM_PAINT;
    if (strcmp(buf, "WM_COMMAND") == 0) return WM_COMMAND;
    if (strcmp(buf, "WM_CLOSE") == 0) return WM_CLOSE;
    if (strcmp(buf, "COLOR_WINDOW") == 0) return COLOR_WINDOW;
    if (strcmp(buf, "IDC_ARROW") == 0) return (INT_PTR)IDC_ARROW;
    if (strcmp(buf, "IDI_APPLICATION") == 0) return (INT_PTR)IDI_APPLICATION;
    if (strcmp(buf, "MB_OK") == 0) return MB_OK;
    if (strcmp(buf, "MB_ICONINFORMATION") == 0) return MB_ICONINFORMATION;

    /* Script Variable */
    Var* v = FindVar(buf);
    if (v) {
        if (v->kind == VAR_STR) {
            if (isStr) *isStr = 1;
            if (outStr) wcsncpy_s(outStr, MAX_STR_LEN, v->sVal, _TRUNCATE);
            return (INT_PTR)v->sVal;
        }
        if (v->kind == VAR_STRUCT) return (INT_PTR)v->structMem;
        return v->iVal;
    }

    /* Header Constant */
    INT_PTR cVal = 0;
    if (QueryConst(buf, &cVal)) return cVal;

    return 0;
}

INT_PTR EvalStatementRHS(const char* rhs, wchar_t* outStr, int* isStr) {
    return EvalExpr(rhs, outStr, isStr);
}
