#include "avis.h"

void SetVarInt(const char* name, INT_PTR val) {
    Var* v = GetOrCreateVar(name, VAR_INT);
    if (v) v->iVal = val;
}

void SetVarStr(const char* name, const wchar_t* val) {
    Var* v = GetOrCreateVar(name, VAR_STR);
    if (v && val) wcsncpy_s(v->sVal, MAX_STR_LEN, val, _TRUNCATE);
}

Var* CreateStructVar(const char* varName, const char* structType) {
    size_t sz = QueryStructSize(structType);
    if (sz == 0) sz = 128;
    Var* v = GetOrCreateVar(varName, VAR_STRUCT);
    if (!v) return NULL;
    if (v->structMem) HeapFree(GetProcessHeap(), 0, v->structMem);
    strncpy_s(v->structType, MAX_NAME_LEN, structType, _TRUNCATE);
    v->structSize = sz;
    v->structMem  = (BYTE*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sz);
    v->iVal       = (INT_PTR)v->structMem;
    return v;
}

void WriteStructField(Var* v, const char* fieldPath, INT_PTR val, int isStr, const wchar_t* strVal) {
    if (!v || v->kind != VAR_STRUCT || !v->structMem) return;
    const char* fType = NULL;
    size_t offset = 0, fSize = 0;
    if (!QueryFieldInfo(v->structType, fieldPath, &fType, &offset, &fSize)) return;
    if (offset + fSize > v->structSize) return;
    if (isStr && strVal) {
        size_t bytes = (wcslen(strVal) + 1) * sizeof(wchar_t);
        wchar_t* copy = (wchar_t*)HeapAlloc(GetProcessHeap(), 0, bytes);
        if (copy) { memcpy(copy, strVal, bytes); val = (INT_PTR)copy; }
    }
    memcpy(v->structMem + offset, &val, fSize <= sizeof(INT_PTR) ? fSize : sizeof(INT_PTR));
}

INT_PTR EvalExpr(const char* expr, wchar_t* outStr, int* isStr) {
    char buf[MAX_STR_LEN];
    strncpy_s(buf, MAX_STR_LEN, expr, _TRUNCATE);
    Trim(buf);
    if (isStr) *isStr = 0;
    if (!buf[0]) return 0;

    if (buf[0] == '"') {
        StripQuotes(buf);
        if (outStr) ToWide(buf, outStr, MAX_STR_LEN);
        if (isStr) *isStr = 1;
        return (INT_PTR)outStr;
    }
    char* pipe = strchr(buf, '|');
    if (pipe) { *pipe = '\0'; return EvalExpr(buf, NULL, NULL) | EvalExpr(pipe + 1, NULL, NULL); }
    char* plus = strchr(buf, '+');
    if (plus) { *plus = '\0'; return EvalExpr(buf, NULL, NULL) + EvalExpr(plus + 1, NULL, NULL); }
    if (_strnicmp(buf, "sizeof(", 7) == 0) {
        char* cp = strrchr(buf, ')');
        if (cp) *cp = '\0';
        Trim(buf + 7);
        return (INT_PTR)QueryStructSize(buf + 7);
    }
    if (buf[0] == '&') {
        char* dot = strchr(buf + 1, '.');
        if (dot) *dot = '\0';
        Var* v = FindVar(buf + 1);
        if (!v) return 0;
        if (v->kind == VAR_STRUCT) return ReadStructField(v, dot ? dot + 1 : NULL, 1);
        return (INT_PTR)&v->iVal;
    }
    char* dot = strchr(buf, '.');
    if (dot) { *dot = '\0'; return ReadStructField(FindVar(buf), dot + 1, 0); }

    Var* v = FindVar(buf);
    if (v) {
        if (v->kind == VAR_STR) {
            if (outStr) wcsncpy_s(outStr, MAX_STR_LEN, v->sVal, _TRUNCATE);
            if (isStr) *isStr = 1;
            return (INT_PTR)v->sVal;
        }
        return v->iVal;
    }
    INT_PTR cVal = 0;
    if (QueryConst(buf, &cVal)) return cVal;
    return (INT_PTR)_strtoi64(buf, NULL, 0);
}
