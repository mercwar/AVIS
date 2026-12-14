#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_FUNCS   16384
#define MAX_CONSTS  32768
#define MAX_EXPORTS 32768

typedef struct {
    char name[128];
    char dll[64];
    int  isWide;
    char proto[512];
} FuncItem;

typedef struct {
    char      name[128];
    long long value;
} ConstItem;

typedef struct {
    char dll[64];
    char name[128];
} ExportItem;

static FuncItem   g_funcs[MAX_FUNCS];
static int        g_funcCount = 0;

static ConstItem  g_consts[MAX_CONSTS];
static int        g_constCount = 0;

static ExportItem g_exports[MAX_EXPORTS];
static int        g_exportCount = 0;

static int CmpFunc(const void* a, const void* b) {
    return strcmp(((const FuncItem*)a)->name, ((const FuncItem*)b)->name);
}

static int CmpConst(const void* a, const void* b) {
    return strcmp(((const ConstItem*)a)->name, ((const ConstItem*)b)->name);
}

static int CmpExport(const void* a, const void* b) {
    return strcmp(((const ExportItem*)a)->name, ((const ExportItem*)b)->name);
}

static void Trim(char* s) {
    char* p = s;
    while (*p && isspace((unsigned char)*p)) p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) s[--len] = '\0';
}

static int IsValidIdent(const char* s) {
    if (!s || (!isalpha((unsigned char)s[0]) && s[0] != '_')) return 0;
    for (size_t i = 1; s[i]; i++) {
        if (!isalnum((unsigned char)s[i]) && s[i] != '_') return 0;
    }
    return 1;
}

static void ParseDumpbinExports(const char* path) {
    FILE* f = fopen(path, "r");
    if (!f) return;

    char line[1024];
    char curDll[64] = {0};

    while (fgets(line, sizeof(line), f)) {
        Trim(line);
        if (strncmp(line, "DLL_MODULE:", 11) == 0) {
            strncpy_s(curDll, sizeof(curDll), line + 11, _TRUNCATE);
            Trim(curDll);
            continue;
        }
        if (curDll[0] == '\0') continue;

        unsigned int ordinal = 0, hint = 0;
        unsigned long long rva = 0;
        char sym[256] = {0};

        if (sscanf_s(line, "%u %x %llx %255s", &ordinal, &hint, &rva, sym, (unsigned)sizeof(sym)) == 4) {
            if (IsValidIdent(sym) && g_exportCount < MAX_EXPORTS) {
                strncpy_s(g_exports[g_exportCount].dll, sizeof(g_exports[g_exportCount].dll), curDll, _TRUNCATE);
                strncpy_s(g_exports[g_exportCount].name, sizeof(g_exports[g_exportCount].name), sym, _TRUNCATE);
                g_exportCount++;
            }
        }
    }
    fclose(f);
}

static const ExportItem* FindExport(const char* name) {
    ExportItem key;
    strncpy_s(key.name, sizeof(key.name), name, _TRUNCATE);
    return (const ExportItem*)bsearch(&key, g_exports, (size_t)g_exportCount, sizeof(ExportItem), CmpExport);
}

static int CountParams(const char* paramList) {
    char buf[2048];
    strncpy_s(buf, sizeof(buf), paramList, _TRUNCATE);
    Trim(buf);
    if (buf[0] == '\0' || strcmp(buf, "void") == 0) return 0;

    int depth = 0, commas = 0;
    for (size_t i = 0; buf[i]; i++) {
        if (buf[i] == '(') depth++;
        else if (buf[i] == ')') depth--;
        else if (buf[i] == ',' && depth == 0) commas++;
    }
    return commas + 1;
}

static void NormalizeWhitespace(const char* src, char* dst, size_t dstSz) {
    size_t j = 0;
    int inSpace = 1;
    for (size_t i = 0; src[i] && j + 1 < dstSz; i++) {
        if (isspace((unsigned char)src[i])) {
            if (!inSpace) {
                dst[j++] = ' ';
                inSpace = 1;
            }
        } else {
            dst[j++] = src[i];
            inSpace = 0;
        }
    }
    if (j > 0 && dst[j - 1] == ' ') j--;
    dst[j] = '\0';
}

static void ParseFlatHeader(const char* path) {
    FILE* f = fopen(path, "r");
    if (!f) return;

    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0) { fclose(f); return; }

    char* text = (char*)malloc((size_t)sz + 1);
    if (!text) { fclose(f); return; }
    size_t n = fread(text, 1, (size_t)sz, f);
    text[n] = '\0';
    fclose(f);

    for (size_t i = 0; i < n; i++) {
        if (text[i] == '\r' || text[i] == '\n') text[i] = ' ';
    }

    char* stmt = strtok(text, ";");
    while (stmt) {
        Trim(stmt);
        char* closeP = strrchr(stmt, ')');
        if (closeP && closeP[1] == '\0') {
            int depth = 0;
            char* openP = NULL;
            for (char* p = closeP; p >= stmt; p--) {
                if (*p == ')') depth++;
                else if (*p == '(') {
                    depth--;
                    if (depth == 0) { openP = p; break; }
                }
            }
            if (openP && openP > stmt) {
                char* idEnd = openP - 1;
                while (idEnd > stmt && isspace((unsigned char)*idEnd)) idEnd--;
                char* idStart = idEnd;
                while (idStart > stmt && (isalnum((unsigned char)*(idStart - 1)) || *(idStart - 1) == '_')) idStart--;

                size_t idLen = (size_t)(idEnd - idStart + 1);
                if (idLen > 0 && idLen < 128) {
                    char fnName[128] = {0};
                    memcpy(fnName, idStart, idLen);
                    fnName[idLen] = '\0';

                    const ExportItem* exp = IsValidIdent(fnName) ? FindExport(fnName) : NULL;
                    if (exp) {
                        char rawProto[1024] = {0};
                        snprintf(rawProto, sizeof(rawProto), "%s;", stmt);

                        *closeP = '\0';
                        char paramCopy[2048] = {0};
                        strncpy_s(paramCopy, sizeof(paramCopy), openP + 1, _TRUNCATE);
                        Trim(paramCopy);

                        int pCount = CountParams(paramCopy);
                        if (pCount <= 16 && g_funcCount < MAX_FUNCS) {
                            strncpy_s(g_funcs[g_funcCount].name, sizeof(g_funcs[g_funcCount].name), fnName, _TRUNCATE);
                            strncpy_s(g_funcs[g_funcCount].dll, sizeof(g_funcs[g_funcCount].dll), exp->dll, _TRUNCATE);
                            g_funcs[g_funcCount].isWide = (fnName[idLen - 1] == 'W') ? 1 : 0;

                            if (paramCopy[0] == '\0') {
                                *openP = '\0';
                                char retPart[256] = {0};
                                NormalizeWhitespace(stmt, retPart, sizeof(retPart));
                                snprintf(g_funcs[g_funcCount].proto, sizeof(g_funcs[g_funcCount].proto), "%s %s(void);", retPart, fnName);
                            } else {
                                NormalizeWhitespace(rawProto, g_funcs[g_funcCount].proto, sizeof(g_funcs[g_funcCount].proto));
                            }
                            g_funcCount++;
                        }
                    }
                }
            }
        }
        stmt = strtok(NULL, ";");
    }

    free(text);
}

static void ParseDefines(const char* path) {
    FILE* f = fopen(path, "r");
    if (!f) return;

    char line[2048];
    while (fgets(line, sizeof(line), f)) {
        Trim(line);
        if (strncmp(line, "#define ", 8) != 0) continue;

        char* p = line + 8;
        while (*p && isspace((unsigned char)*p)) p++;

        char name[128] = {0};
        size_t i = 0;
        while (*p && (isalnum((unsigned char)*p) || *p == '_') && i < 127) {
            name[i++] = *p++;
        }
        name[i] = '\0';

        if (*p == '(' || !IsValidIdent(name)) continue;

        while (*p && isspace((unsigned char)*p)) p++;
        if (*p == '\0') continue;

        char valBuf[256] = {0};
        strncpy_s(valBuf, sizeof(valBuf), p, _TRUNCATE);
        Trim(valBuf);

        size_t vlen = strlen(valBuf);
        while (vlen >= 2 && valBuf[0] == '(' && valBuf[vlen - 1] == ')') {
            valBuf[vlen - 1] = '\0';
            memmove(valBuf, valBuf + 1, vlen - 1);
            Trim(valBuf);
            vlen = strlen(valBuf);
        }

        while (vlen > 1 && (valBuf[vlen - 1] == 'U' || valBuf[vlen - 1] == 'u' ||
                           valBuf[vlen - 1] == 'L' || valBuf[vlen - 1] == 'l')) {
            valBuf[--vlen] = '\0';
        }

        char* endPtr = NULL;
        long long val = _strtoi64(valBuf, &endPtr, 0);
        if (endPtr != valBuf && *endPtr == '\0' && g_constCount < MAX_CONSTS) {
            strncpy_s(g_consts[g_constCount].name, sizeof(g_consts[g_constCount].name), name, _TRUNCATE);
            g_consts[g_constCount].value = val;
            g_constCount++;
        }
    }
    fclose(f);
}
int main(int argc, char** argv) {
    if (argc < 6) {
        fprintf(stderr, "Usage: cbord_gen <exports.txt> <win_flat.h> <win_defs.h> <cbord_table.h> <cbord.def>\n");
        return 1;
    }

    ParseDumpbinExports(argv[1]);
    qsort(g_exports, (size_t)g_exportCount, sizeof(ExportItem), CmpExport);

    int uniqExp = 0;
    for (int i = 0; i < g_exportCount; i++) {
        if (i == 0 || strcmp(g_exports[i].name, g_exports[i - 1].name) != 0) {
            g_exports[uniqExp++] = g_exports[i];
        }
    }
    g_exportCount = uniqExp;

    ParseFlatHeader(argv[2]);
    qsort(g_funcs, (size_t)g_funcCount, sizeof(FuncItem), CmpFunc);

    int uniqFunc = 0;
    for (int i = 0; i < g_funcCount; i++) {
        if (i == 0 || strcmp(g_funcs[i].name, g_funcs[i - 1].name) != 0) {
            g_funcs[uniqFunc++] = g_funcs[i];
        }
    }
    g_funcCount = uniqFunc;

    ParseDefines(argv[3]);
    qsort(g_consts, (size_t)g_constCount, sizeof(ConstItem), CmpConst);

    int uniqConst = 0;
    for (int i = 0; i < g_constCount; i++) {
        if (i == 0 || strcmp(g_consts[i].name, g_consts[i - 1].name) != 0) {
            g_consts[uniqConst++] = g_consts[i];
        }
    }
    g_constCount = uniqConst;

    /* 1. Write cbord_table.h */
    FILE* fHdr = fopen(argv[4], "w");
    if (!fHdr) return 1;

    fprintf(fHdr, "#pragma once\n");
    fprintf(fHdr, "#include <windows.h>\n\n");
    fprintf(fHdr, "typedef struct {\n    const char* name;\n    const char* dll;\n    int isWide;\n} CbordFuncEntry;\n\n");
    fprintf(fHdr, "typedef struct {\n    const char* name;\n    INT_PTR value;\n} CbordConstEntry;\n\n");

    fprintf(fHdr, "static const CbordFuncEntry g_cbordFuncs[] = {\n");
    for (int i = 0; i < g_funcCount; i++) {
        fprintf(fHdr, "    { \"%s\", \"%s.dll\", %d },\n", g_funcs[i].name, g_funcs[i].dll, g_funcs[i].isWide);
    }
    fprintf(fHdr, "};\nstatic const int g_cbordFuncCount = %d;\n\n", g_funcCount);

    fprintf(fHdr, "static const CbordConstEntry g_cbordConsts[] = {\n");
    for (int i = 0; i < g_constCount; i++) {
        fprintf(fHdr, "    { \"%s\", (INT_PTR)%lldLL },\n", g_consts[i].name, g_consts[i].value);
    }
    fprintf(fHdr, "};\nstatic const int g_cbordConstCount = %d;\n", g_constCount);
    fclose(fHdr);

    /* 2. Write cbord.def */
    FILE* fDef = fopen(argv[5], "w");
    if (!fDef) return 1;

    fprintf(fDef, "LIBRARY cbord\nEXPORTS\n");
    fprintf(fDef, "    CbordGetConst\n");
    fprintf(fDef, "    CbordExec\n");
    fprintf(fDef, "    API\n");

    for (int i = 0; i < g_exportCount; i++) {
        const char* sym = g_exports[i].name;
        int isPrivate = (
            strcmp(sym, "DllCanUnloadNow") == 0 ||
            strcmp(sym, "DllGetClassObject") == 0 ||
            strcmp(sym, "DllInstall") == 0 ||
            strcmp(sym, "DllRegisterServer") == 0 ||
            strcmp(sym, "DllUnregisterServer") == 0
        );
        if (isPrivate) {
            fprintf(fDef, "    %s=%s.%s PRIVATE\n", sym, g_exports[i].dll, sym);
        } else {
            fprintf(fDef, "    %s=%s.%s\n", sym, g_exports[i].dll, sym);
        }
    }
    fclose(fDef);

    /* 3. Write cbord.h alongside cbord_table.h */
    char pubHdrPath[260] = {0};
    strncpy_s(pubHdrPath, sizeof(pubHdrPath), argv[4], _TRUNCATE);
    char* slash = strrchr(pubHdrPath, '\\');
    if (slash) {
        strcpy_s(slash + 1, sizeof(pubHdrPath) - (size_t)(slash + 1 - pubHdrPath), "cbord.h");
    } else {
        strcpy_s(pubHdrPath, sizeof(pubHdrPath), "cbord.h");
    }

    FILE* fPub = fopen(pubHdrPath, "w");
    if (fPub) {
        fprintf(fPub, "#pragma once\n#include <windows.h>\n\n");
        fprintf(fPub, "int __stdcall CbordGetConst(const char* name, INT_PTR* outVal);\n");
        fprintf(fPub, "INT_PTR __stdcall CbordExec(const char* expr);\n");
        fprintf(fPub, "void __stdcall API(HWND hwnd, HINSTANCE hinst, LPSTR lpszCmdLine, int nCmdShow);\n\n");
        for (int i = 0; i < g_funcCount; i++) {
            if (g_funcs[i].proto[0] != '\0') {
                fprintf(fPub, "%s\n", g_funcs[i].proto);
            }
        }
        fclose(fPub);
    }

    printf("Generated %d Win32 functions, %d constants, %d DLL forwarders, and cbord.h.\n",
           g_funcCount, g_constCount, g_exportCount);
    return 0;
}
