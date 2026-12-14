#include "avis_hc.h"

void Trim(char* s) {
    for (char* q = s; *q; q++) {
        if (*q == '\r' || *q == '\n' || *q == '\t') *q = ' ';
    }
    char* p = s;
    while (*p && isspace((unsigned char)*p)) p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    size_t l = strlen(s);
    while (l > 0 && isspace((unsigned char)*(s + l - 1))) *(s + --l) = 0;
}

int IsIdent(const char* s) {
    if (!s || !*s) return 0;
    if (!isalpha((unsigned char)*s) && *s != '_') return 0;
    for (const char* p = s + 1; *p; p++) {
        if (!isalnum((unsigned char)*p) && *p != '_') return 0;
    }
    return 1;
}

void StripSalAnnotations(char* s) {
    const char* drop[19] = {
        "WINAPI", "APIENTRY", "CALLBACK", "__stdcall", "__cdecl", "__fastcall",
        "WINUSERAPI", "WINGDIAPI", "WINBASEAPI", "NTSYSAPI", "DECLSPEC_IMPORT",
        "EXTERN_C", "extern", "CONST", "const", "volatile", "struct", "enum", NULL
    };
    char out[1024] = {0};
    char* ctx = NULL;
    char* tok = strtok_s(s, " \t\r\n", &ctx);
    while (tok) {
        int skip = 0;
        if (*tok == '_' && (strncmp(tok, "_In", 3) == 0 || strncmp(tok, "_Out", 4) == 0 ||
            strncmp(tok, "_Inout", 6) == 0 || strncmp(tok, "_Ret", 4) == 0 ||
            strncmp(tok, "_Deref", 6) == 0 || strncmp(tok, "_Field", 6) == 0 ||
            strncmp(tok, "__in", 4) == 0 || strncmp(tok, "__out", 5) == 0 ||
            strncmp(tok, "__inout", 7) == 0 || strncmp(tok, "__deref", 7) == 0)) {
            skip = 1;
        }
        for (int i = 0; *(drop + i) && !skip; i++) {
            if (strcmp(tok, *(drop + i)) == 0) skip = 1;
        }
        if (!skip) {
            if (*out != 0) strncat(out, " ", sizeof(out) - strlen(out) - 1);
            strncat(out, tok, sizeof(out) - strlen(out) - 1);
        }
        tok = strtok_s(NULL, " \t\r\n", &ctx);
    }
    strcpy(s, out);
}

int EvalIntExpr(const char* raw, long long* out) {
    char s[1024];
    strncpy(s, raw, sizeof(s) - 1);
    *(s + sizeof(s) - 1) = 0;

    char* cmt = strstr(s, "//"); if (cmt) *cmt = 0;
    cmt = strstr(s, "/*"); if (cmt) *cmt = 0;
    Trim(s);

    size_t l = strlen(s);
    while (l >= 2 && *s == '(' && *(s + l - 1) == ')') {
        int depth = 0, valid = 1;
        for (size_t i = 0; i < l - 1; i++) {
            if (*(s + i) == '(') depth++;
            else if (*(s + i) == ')') { depth--; if (depth == 0) { valid = 0; break; } }
        }
        if (!valid) break;
        *(s + l - 1) = 0;
        memmove(s, s + 1, l - 1);
        Trim(s);
        l = strlen(s);
    }
    if (*s == 0) return 0;

    if (*s == '(') {
        char* closeCast = strchr(s, ')');
        if (closeCast && closeCast > s + 1) {
            char castInner[64] = {0};
            size_t clen = (size_t)(closeCast - (s + 1));
            if (clen < sizeof(castInner)) {
                memcpy(castInner, s + 1, clen);
                Trim(castInner);
                if (IsIdent(castInner)) {
                    long long sub = 0;
                    if (EvalIntExpr(closeCast + 1, &sub)) {
                        *out = sub;
                        return 1;
                    }
                }
            }
        }
    }

    if (*s == '~') {
        long long sub = 0;
        if (EvalIntExpr(s + 1, &sub)) { *out = ~sub; return 1; }
        return 0;
    }

    if (strchr(s, '|')) {
        long long acc = 0;
        char copy[1024];
        strcpy(copy, s);
        char* ctx = NULL;
        char* tok = strtok_s(copy, "|", &ctx);
        while (tok) {
            long long part = 0;
            if (!EvalIntExpr(tok, &part)) return 0;
            acc |= part;
            tok = strtok_s(NULL, "|", &ctx);
        }
        *out = acc;
        return 1;
    }

    char* shl = strstr(s, "<<");
    if (shl) {
        *shl = 0;
        long long a = 0, b = 0;
        if (EvalIntExpr(s, &a) && EvalIntExpr(shl + 2, &b)) { *out = a << b; return 1; }
        return 0;
    }

    if (IsIdent(s)) {
        for (int i = g_constCount - 1; i >= 0 && i >= g_constCount - 24576; i--) {
            ConstEntry* ce = g_consts + i;
            if (strcmp(ce->name, s) == 0) { *out = ce->val; return 1; }
        }
        return 0;
    }

    char* end = NULL;
    long long v = 0;
    if (strncmp(s, "0x", 2) == 0 || strncmp(s, "0X", 2) == 0) {
        v = (long long)strtoull(s, &end, 16);
    } else if (isdigit((unsigned char)*s) || (*s == '-' && isdigit((unsigned char)*(s + 1)))) {
        v = strtoll(s, &end, 10);
    } else {
        return 0;
    }
    while (end && (*end == 'L' || *end == 'l' || *end == 'U' || *end == 'u')) end++;
    while (end && isspace((unsigned char)*end)) end++;
    if (end && *end == 0) { *out = v; return 1; }
    return 0;
}

void AddConst(const char* name, long long val) {
    if (!IsIdent(name) || g_constCount >= MAX_CONSTS) return;
    ConstEntry* ce = g_consts + g_constCount++;
    strncpy(ce->name, name, 95);
    *(ce->name + 95) = 0;
    ce->val = val;
}

void AddTypeAlias(const char* alias, const char* target) {
    if (!IsIdent(alias) || !*target || g_typeCount >= MAX_TYPES) return;
    if (strpbrk(target, "\"\\{}();=#") != NULL) return;
    TypeEntry* te = g_types + g_typeCount;
    strncpy(te->alias, alias, 95);
    *(te->alias + 95) = 0;
    strncpy(te->target, target, 95);
    *(te->target + 95) = 0;
    Trim(te->target);
    if (*(te->target) == 0) return;
    g_typeCount++;
}

void RegisterStructWithFields(const char* structName, char fieldNames[128][96], char fieldTypes[128][64], int fieldCount) {
    if (!IsIdent(structName) || fieldCount <= 0 || g_structCount >= MAX_STRUCTS) return;
    StructEntry* se = g_structs + g_structCount++;
    strcpy(se->name, structName);
    se->firstField = g_fieldCount;
    se->fieldCount = 0;
    for (int f = 0; f < fieldCount && g_fieldCount < MAX_FIELDS; f++) {
        FieldEntry* fe = g_fields + g_fieldCount++;
        strcpy(fe->structName, structName);
        strcpy(fe->fieldName, *(fieldNames + f));
        strcpy(fe->fieldType, *(fieldTypes + f));
        se->fieldCount++;
    }
}

void ParseFunctionDecl(const char* stmt) {
    char buf[2048];
    strncpy(buf, stmt, sizeof(buf) - 1);
    *(buf + sizeof(buf) - 1) = 0;
    Trim(buf);
    if (strpbrk(buf, "\"\\{}#") != NULL) return;

    char* openP = strchr(buf, '(');
    char* closeP = strrchr(buf, ')');
    if (!openP || !closeP || closeP < openP) return;
    *openP = 0;
    *closeP = 0;

    char left[512], paramStr[1536];
    strncpy(left, buf, sizeof(left) - 1); *(left + sizeof(left) - 1) = 0;
    strncpy(paramStr, openP + 1, sizeof(paramStr) - 1); *(paramStr + sizeof(paramStr) - 1) = 0;
    StripSalAnnotations(left);
    Trim(left);

    size_t len = strlen(left);
    if (len == 0) return;
    char* fnStart = left + len;
    while (fnStart > left && (isalnum((unsigned char)*(fnStart - 1)) || *(fnStart - 1) == '_')) fnStart--;
    if (!IsIdent(fnStart)) return;

    char fnName[96], retType[64];
    strncpy(fnName, fnStart, 95); *(fnName + 95) = 0;
    *fnStart = 0;
    Trim(left);
    strcpy(retType, *left == 0 ? "void" : left);
    *(retType + 63) = 0;

    if (g_funcCount >= MAX_FUNCS) return;
    FuncEntry* fe = g_funcs + g_funcCount;
    memset(fe, 0, sizeof(FuncEntry));
    strcpy(fe->name, fnName);
    strcpy(fe->retType, retType);

    Trim(paramStr);
    if (*paramStr != 0 && strcmp(paramStr, "void") != 0 && strcmp(paramStr, "VOID") != 0) {
        char* ctx = NULL;
        char* ptok = strtok_s(paramStr, ",", &ctx);
        while (ptok && fe->paramCount < MAX_PARAMS) {
            char pclean[256];
            strncpy(pclean, ptok, sizeof(pclean) - 1);
            *(pclean + sizeof(pclean) - 1) = 0;
            StripSalAnnotations(pclean);
            Trim(pclean);

            char* sp = strrchr(pclean, ' ');
            char* star = strrchr(pclean, '*');
            if (sp && (!star || sp > star)) {
                if (IsIdent(sp + 1)) *sp = 0;
            } else if (star && IsIdent(star + 1)) {
                *(star + 1) = 0;
            }
            Trim(pclean);
            if (*pclean == 0) strcpy(pclean, "INT_PTR");
            char* dstParam = *(fe->paramTypes + fe->paramCount);
            strncpy(dstParam, pclean, 63);
            *(dstParam + 63) = 0;
            fe->paramCount++;
            ptok = strtok_s(NULL, ",", &ctx);
        }
    }
    g_funcCount++;
}
