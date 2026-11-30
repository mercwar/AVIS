#include "avis.h"

typedef INT_PTR (WINAPI *Fn0)(void);
typedef INT_PTR (WINAPI *Fn1)(INT_PTR);
typedef INT_PTR (WINAPI *Fn2)(INT_PTR, INT_PTR);
typedef INT_PTR (WINAPI *Fn3)(INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (WINAPI *Fn4)(INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (WINAPI *Fn5)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (WINAPI *Fn6)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (WINAPI *Fn7)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (WINAPI *Fn8)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (WINAPI *Fn9)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (WINAPI *Fn10)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (WINAPI *Fn11)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (WINAPI *Fn12)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);

static INT_PTR EvalSingleToken(const char* raw, wchar_t* outStr, int* isStr) {
    char tok[MAX_STR_LEN];
    strncpy_s(tok, sizeof(tok), raw, _TRUNCATE);
    Trim(tok);
    if (isStr) *isStr = 0;

    size_t len = strlen(tok);
    if (len == 0) return 0;

    if (len >= 2 && *tok == '"' && *(tok + len - 1) == '"') {
        *(tok + len - 1) = 0;
        if (outStr) ToWide(tok + 1, outStr, MAX_STR_LEN);
        if (isStr) *isStr = 1;
        return (INT_PTR)(outStr ? outStr : L"");
    }

    if (strncmp(tok, "sizeof(", 7) == 0 && *(tok + len - 1) == ')') {
        char sname[MAX_NAME_LEN];
        strncpy_s(sname, sizeof(sname), tok + 7, len - 8);
        *(sname + len - 8) = 0;
        Trim(sname);
        return (INT_PTR)QueryStructSize(sname);
    }

    if (strncmp(tok, "RGB(", 4) == 0 && *(tok + len - 1) == ')') {
        char inner[MAX_NAME_LEN];
        strncpy_s(inner, sizeof(inner), tok + 4, len - 5);
        *(inner + len - 5) = 0;
        int r = 0, g = 0, b = 0;
        sscanf_s(inner, "%d , %d , %d", &r, &g, &b);
        return (INT_PTR)RGB(r, g, b);
    }

    if (strncmp(tok, "MAKEINTRESOURCE(", 16) == 0 && *(tok + len - 1) == ')') {
        char inner[MAX_NAME_LEN];
        strncpy_s(inner, sizeof(inner), tok + 16, len - 17);
        *(inner + len - 17) = 0;
        Trim(inner);
        return (INT_PTR)MAKEINTRESOURCEW((WORD)_strtoui64(inner, NULL, 0));
    }

    if (strcmp(tok, "IDC_ARROW") == 0)       return (INT_PTR)IDC_ARROW;
    if (strcmp(tok, "IDC_IBEAM") == 0)       return (INT_PTR)IDC_IBEAM;
    if (strcmp(tok, "IDC_WAIT") == 0)        return (INT_PTR)IDC_WAIT;
    if (strcmp(tok, "IDC_CROSS") == 0)       return (INT_PTR)IDC_CROSS;
    if (strcmp(tok, "IDC_HAND") == 0)        return (INT_PTR)IDC_HAND;
    if (strcmp(tok, "IDI_APPLICATION") == 0) return (INT_PTR)IDI_APPLICATION;

    if (strcmp(tok, "AvisWndProc") == 0)     return (INT_PTR)AvisWndProc;
    if (strcmp(tok, "DefWindowProcW") == 0)  return (INT_PTR)DefWindowProcW;
    if (strcmp(tok, "NULL") == 0)            return 0;

    if (*tok == '&') {
        char* dot = strchr(tok + 1, '.');
        if (dot) {
            *dot = 0;
            Var* v = FindVar(tok + 1);
            return ReadStructField(v, dot + 1, 1);
        }
        Var* v = FindVar(tok + 1);
        if (!v) return 0;
        if (v->kind == VAR_STRUCT) return (INT_PTR)v->structMem;
        return (INT_PTR)&v->iVal;
    }

    char* dot = strchr(tok, '.');
    if (dot) {
        *dot = 0;
        Var* v = FindVar(tok);
        return ReadStructField(v, dot + 1, 0);
    }

    Var* v = FindVar(tok);
    if (v) {
        if (v->kind == VAR_STR) {
            if (outStr) wcscpy_s(outStr, MAX_STR_LEN, v->sVal);
            if (isStr) *isStr = 1;
            return (INT_PTR)v->sVal;
        }
        if (v->kind == VAR_STRUCT) return (INT_PTR)v->structMem;
        return v->iVal;
    }

    if (strncmp(tok, "0x", 2) == 0 || strncmp(tok, "0X", 2) == 0) {
        return (INT_PTR)_strtoui64(tok, NULL, 16);
    }

    if (isdigit((unsigned char)*tok) || (*tok == '-' && isdigit((unsigned char)*(tok + 1)))) {
        return (INT_PTR)_strtoi64(tok, NULL, 10);
    }

    INT_PTR cval = 0;
    if (QueryConst(tok, &cval)) {
        return cval;
    }

    return 0;
}

INT_PTR EvalExpr(const char* expr, wchar_t* outStr, int* isStr) {
    char buf[MAX_STR_LEN];
    strncpy_s(buf, sizeof(buf), expr, _TRUNCATE);
    Trim(buf);

    if (*buf != '"' && strchr(buf, '|') != NULL) {
        INT_PTR acc = 0;
        char* ctx = NULL;
        char* part = strtok_s(buf, "|", &ctx);
        while (part) {
            acc |= EvalSingleToken(part, NULL, NULL);
            part = strtok_s(NULL, "|", &ctx);
        }
        if (isStr) *isStr = 0;
        return acc;
    }

    return EvalSingleToken(buf, outStr, isStr);
}

static int SplitArgs(const char* argStr, char args[MAX_ARGS][MAX_STR_LEN]) {
    int count = 0, inQuotes = 0, parenDepth = 0, pos = 0;
    for (const char* p = argStr; ; p++) {
        char c = *p;
        if (c == '"') inQuotes = !inQuotes;
        else if (!inQuotes && c == '(') parenDepth++;
        else if (!inQuotes && c == ')') parenDepth--;

        if ((c == ',' && !inQuotes && parenDepth == 0) || c == 0) {
            char* dst = *(args + count);
            *(dst + pos) = 0;
            Trim(dst);
            if (*dst != 0 || c == ',') {
                count++;
                if (count >= MAX_ARGS) break;
            }
            pos = 0;
            if (c == 0) break;
        } else {
            if (pos < MAX_STR_LEN - 1) {
                char* dst = *(args + count);
                *(dst + pos++) = c;
            }
        }
    }
    return count;
}

static INT_PTR InvokeDynamicWin32(const char* funcName, const char* rawArgs) {
    FARPROC proc = ResolveExport(funcName);
    if (!proc) return 0;

    char argTokens[MAX_ARGS][MAX_STR_LEN];
    INT_PTR a[MAX_ARGS] = {0};
    wchar_t strPool[MAX_ARGS][MAX_STR_LEN];
    int isStr[MAX_ARGS] = {0};

    int argc = SplitArgs(rawArgs, argTokens);
    for (int i = 0; i < argc; i++) {
        wchar_t* curStr = *(strPool + i);
        *curStr = 0;
        *(a + i) = EvalExpr(*(argTokens + i), curStr, isStr + i);
        if (*(isStr + i)) {
            *(a + i) = (INT_PTR)curStr;
        }
    }

    INT_PTR ret = 0;
    void* fp = (void*)proc;
    switch (argc) {
        case 0:  ret = ((Fn0)fp)(); break;
        case 1:  ret = ((Fn1)fp)(*(a + 0)); break;
        case 2:  ret = ((Fn2)fp)(*(a + 0), *(a + 1)); break;
        case 3:  ret = ((Fn3)fp)(*(a + 0), *(a + 1), *(a + 2)); break;
        case 4:  ret = ((Fn4)fp)(*(a + 0), *(a + 1), *(a + 2), *(a + 3)); break;
        case 5:  ret = ((Fn5)fp)(*(a + 0), *(a + 1), *(a + 2), *(a + 3), *(a + 4)); break;
        case 6:  ret = ((Fn6)fp)(*(a + 0), *(a + 1), *(a + 2), *(a + 3), *(a + 4), *(a + 5)); break;
        case 7:  ret = ((Fn7)fp)(*(a + 0), *(a + 1), *(a + 2), *(a + 3), *(a + 4), *(a + 5), *(a + 6)); break;
        case 8:  ret = ((Fn8)fp)(*(a + 0), *(a + 1), *(a + 2), *(a + 3), *(a + 4), *(a + 5), *(a + 6), *(a + 7)); break;
        case 9:  ret = ((Fn9)fp)(*(a + 0), *(a + 1), *(a + 2), *(a + 3), *(a + 4), *(a + 5), *(a + 6), *(a + 7), *(a + 8)); break;
        case 10: ret = ((Fn10)fp)(*(a + 0), *(a + 1), *(a + 2), *(a + 3), *(a + 4), *(a + 5), *(a + 6), *(a + 7), *(a + 8), *(a + 9)); break;
        case 11: ret = ((Fn11)fp)(*(a + 0), *(a + 1), *(a + 2), *(a + 3), *(a + 4), *(a + 5), *(a + 6), *(a + 7), *(a + 8), *(a + 9), *(a + 10)); break;
        default: ret = ((Fn12)fp)(*(a + 0), *(a + 1), *(a + 2), *(a + 3), *(a + 4), *(a + 5), *(a + 6), *(a + 7), *(a + 8), *(a + 9), *(a + 10), *(a + 11)); break;
    }

    if (ret != 0 && (strcmp(funcName, "CreateWindowExW") == 0 || strcmp(funcName, "CreateWindowExA") == 0)) {
        g_windowCount++;
    }
    return ret;
}

INT_PTR EvalStatementRHS(const char* rhs, wchar_t* outStr, int* isStr) {
    char buf[MAX_LINE_LEN];
    strncpy_s(buf, sizeof(buf), rhs, _TRUNCATE);
    Trim(buf);

    char* openParen = strchr(buf, '(');
    size_t len = strlen(buf);
    if (openParen && *(buf + len - 1) == ')' &&
        strncmp(buf, "RGB(", 4) != 0 &&
        strncmp(buf, "sizeof(", 7) != 0 &&
        strncmp(buf, "MAKEINTRESOURCE(", 16) != 0) {
        *openParen = 0;
        char funcName[MAX_NAME_LEN];
        strncpy_s(funcName, sizeof(funcName), buf, _TRUNCATE);
        Trim(funcName);

        char argPart[MAX_LINE_LEN];
        size_t argLen = strlen(openParen + 1) - 1;
        strncpy_s(argPart, sizeof(argPart), openParen + 1, argLen);
        *(argPart + argLen) = 0;

        if (isStr) *isStr = 0;
        return InvokeDynamicWin32(funcName, argPart);
    }

    return EvalExpr(buf, outStr, isStr);
}
