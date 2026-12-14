#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_EXPORTS 32768
#define MAX_FUNCS   16384
#define MAX_CONSTS  32768

typedef struct { char name[128]; char dll[64]; } ExportItem;
typedef struct { char name[128]; char dll[64]; int paramCount; int isPtr[16]; } FuncItem;
typedef struct { char name[128]; char val[128]; } ConstItem;

static ExportItem g_exports[MAX_EXPORTS];
static int        g_exportCount = 0;

static FuncItem   g_funcs[MAX_FUNCS];
static int        g_funcCount = 0;

static ConstItem  g_consts[MAX_CONSTS];
static int        g_constCount = 0;

static int CmpExport(const void* a, const void* b) {
    return strcmp(((const ExportItem*)a)->name, ((const ExportItem*)b)->name);
}
static int CmpFunc(const void* a, const void* b) {
    return strcmp(((const FuncItem*)a)->name, ((const FuncItem*)b)->name);
}
static int CmpConst(const void* a, const void* b) {
    return strcmp(((const ConstItem*)a)->name, ((const ConstItem*)b)->name);
}

static void ParseLibExports(const char* exportsTxt) {
    FILE* f = fopen(exportsTxt, "r");
    if (!f) return;

    char line[1024];
    char curDll[64] = {0};

    while (fgets(line, sizeof(line), f)) {
        char* trim = line;
        while (*trim && isspace((unsigned char)*trim)) trim++;

        if (strncmp(trim, "DLL_MODULE:", 11) == 0) {
            char* mod = trim + 11;
            char* end = mod;
            while (*end && (isalnum((unsigned char)*end) || *end == '_')) end++;
            size_t len = (size_t)(end - mod);
            if (len > 0 && len < sizeof(curDll)) {
                memcpy(curDll, mod, len);
                curDll[len] = '\0';
            }
            continue;
        }

        if (curDll[0] == '\0') continue;

        /* System32 DLL dumpbin /EXPORTS line: "<ordinal> <hint> <RVA> <FunctionName>" */
        if (isdigit((unsigned char)trim[0])) {
            char* p = trim;
            while (*p && isdigit((unsigned char)*p)) p++;
            while (*p && isspace((unsigned char)*p)) p++;
            while (*p && isxdigit((unsigned char)*p)) p++;
            while (*p && isspace((unsigned char)*p)) p++;
            while (*p && isxdigit((unsigned char)*p)) p++;
            while (*p && isspace((unsigned char)*p)) p++;

            if (isalpha((unsigned char)*p) || *p == '_') {
                char* end = p;
                while (*end && (isalnum((unsigned char)*end) || *end == '_')) end++;
                size_t slen = (size_t)(end - p);
                if (slen > 1 && slen < 120 && g_exportCount < MAX_EXPORTS) {
                    memcpy(g_exports[g_exportCount].name, p, slen);
                    g_exports[g_exportCount].name[slen] = '\0';
                    strcpy_s(g_exports[g_exportCount].dll, sizeof(g_exports[g_exportCount].dll), curDll);
                    g_exportCount++;
                }
            }
        }
    }
    fclose(f);
    qsort(g_exports, g_exportCount, sizeof(ExportItem), CmpExport);
}

static const char* FindDllForSymbol(const char* sym) {
    ExportItem key;
    strcpy_s(key.name, sizeof(key.name), sym);
    ExportItem* found = (ExportItem*)bsearch(&key, g_exports, g_exportCount, sizeof(ExportItem), CmpExport);
    return found ? found->dll : NULL;
}

static int IsPointerType(const char* param) {
    if (strchr(param, '*')) return 1;
    if (strstr(param, "LPCSTR") || strstr(param, "LPSTR") || strstr(param, "LPCWSTR") || strstr(param, "LPWSTR") ||
        strstr(param, "LPVOID") || strstr(param, "LPCVOID") || strstr(param, "HWND") || strstr(param, "HANDLE") ||
        strstr(param, "HINSTANCE") || strstr(param, "HMODULE") || strstr(param, "HDC") || strstr(param, "HMENU")) {
        return 1;
    }
    return 0;
}
static void ParsePreprocessedHeader(const char* flatH) {
    FILE* f = fopen(flatH, "r");
    if (!f) return;

    char* buf = (char*)malloc(16 * 1024 * 1024);
    if (!buf) { fclose(f); return; }
    size_t n = fread(buf, 1, 16 * 1024 * 1024 - 1, f);
    buf[n] = '\0';
    fclose(f);

    /* Normalize newlines/tabs to single spaces so multi-line declarations parse cleanly */
    for (size_t i = 0; i < n; i++) {
        if (buf[i] == '\r' || buf[i] == '\n' || buf[i] == '\t') {
            buf[i] = ' ';
        }
    }

    char* p = buf;
    while (*p) {
        char* semi = strchr(p, ';');
        if (!semi) break;
        *semi = '\0';

        if (!strchr(p, '{') && !strchr(p, '}') && !strstr(p, "typedef")) {
            char* closeP = strrchr(p, ')');
            if (closeP) {
                /* Find matching '(' for the outer parameter list */
                int depth = 0;
                char* openP = NULL;
                for (char* c = closeP; c >= p; c--) {
                    if (*c == ')') depth++;
                    else if (*c == '(') {
                        depth--;
                        if (depth == 0) {
                            openP = c;
                            break;
                        }
                    }
                }

                if (openP && openP > p) {
                    char* idEnd = openP - 1;
                    while (idEnd > p && *idEnd == ' ') idEnd--;
                    /* Skip trailing ')' if declaration wrapped function name like (__stdcall MessageBoxA)(...) */
                    if (*idEnd == ')') {
                        idEnd--;
                        while (idEnd > p && *idEnd == ' ') idEnd--;
                    }
                    char* idStart = idEnd;
                    while (idStart > p && (isalnum((unsigned char)*(idStart - 1)) || *(idStart - 1) == '_')) idStart--;

                    size_t idLen = (size_t)(idEnd - idStart + 1);
                    if (idLen > 1 && idLen < 120 && (isalpha((unsigned char)*idStart) || *idStart == '_')) {
                        char fnName[128] = {0};
                        memcpy(fnName, idStart, idLen);

                        const char* dll = FindDllForSymbol(fnName);
                        if (dll &&
                            strcmp(fnName, "DllCanUnloadNow") != 0 &&
                            strcmp(fnName, "DllGetClassObject") != 0 &&
                            strcmp(fnName, "DllRegisterServer") != 0 &&
                            strcmp(fnName, "DllUnregisterServer") != 0 &&
                            strncmp(fnName, "LZ", 2) != 0 &&
                            strcmp(fnName, "CopyLZFile") != 0 &&
                            strncmp(fnName, "GetExpandedName", 15) != 0 &&
                            strcmp(fnName, "GetClipboardMetadata") != 0 &&
                            strncmp(fnName, "IdnTo", 5) != 0 &&
                            strstr(fnName, "ConsoleCommandHistory") == NULL &&
                            strncmp(fnName, "SetConsoleNumberOfCommands", 26) != 0 &&
                            strcmp(fnName, "SetThreadCursorCreationScaling") != 0 &&
                            g_funcCount < MAX_FUNCS) {



                            *closeP = '\0';
                            char* params = openP + 1;
                            while (*params == ' ') params++;

                            FuncItem item;
                            memset(&item, 0, sizeof(item));
                            strcpy_s(item.name, sizeof(item.name), fnName);
                            strcpy_s(item.dll, sizeof(item.dll), dll);

                            if (strcmp(params, "void") != 0 && params[0] != '\0') {
                                int pdepth = 0;
                                char* tokStart = params;
                                for (char* c = params; ; c++) {
                                    if (*c == '(') pdepth++;
                                    else if (*c == ')') pdepth--;
                                    else if ((*c == ',' && pdepth == 0) || *c == '\0') {
                                        char saved = *c;
                                        *c = '\0';
                                        if (item.paramCount < 16) {
                                            item.isPtr[item.paramCount] = IsPointerType(tokStart);
                                            item.paramCount++;
                                        }
                                        if (saved == '\0') break;
                                        tokStart = c + 1;
                                    }
                                }
                            }
                            if (item.paramCount <= 8) {
                                g_funcs[g_funcCount++] = item;
                            }
                        }
                    }
                }
            }
        }
        p = semi + 1;
    }

    free(buf);
    qsort(g_funcs, g_funcCount, sizeof(FuncItem), CmpFunc);
}


static void ParseMacroConstants(const char* defsH) {
    FILE* f = fopen(defsH, "r");
    if (!f) return;

    char line[1024];
    while (fgets(line, sizeof(line), f)) {
        char* p = line;
        while (*p && isspace((unsigned char)*p)) p++;
        if (strncmp(p, "#define", 7) != 0) continue;
        p += 7;
        while (*p && isspace((unsigned char)*p)) p++;

        char* nameStart = p;
        while (*p && (isalnum((unsigned char)*p) || *p == '_')) p++;
        size_t nLen = (size_t)(p - nameStart);
        if (nLen < 2 || nLen >= 120 || *p == '(') continue;

        char name[128] = {0};
        memcpy(name, nameStart, nLen);

        while (*p && isspace((unsigned char)*p)) p++;
        char* valEnd = p + strlen(p);
        while (valEnd > p && isspace((unsigned char)*(valEnd - 1))) *(--valEnd) = '\0';

        if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
            char* chk = p + 2;
            while (*chk && isxdigit((unsigned char)*chk)) chk++;
            if (*chk == 'L' || *chk == 'U' || *chk == 'l' || *chk == 'u') *chk = '\0';
            if (*chk == '\0' && g_constCount < MAX_CONSTS) {
                strcpy_s(g_consts[g_constCount].name, sizeof(g_consts[g_constCount].name), name);
                strcpy_s(g_consts[g_constCount].val, sizeof(g_consts[g_constCount].val), p);
                g_constCount++;
            }
        } else if (isdigit((unsigned char)p[0])) {
            char* chk = p;
            while (*chk && isdigit((unsigned char)*chk)) chk++;
            if (*chk == 'L' || *chk == 'U' || *chk == 'l' || *chk == 'u') *chk = '\0';
            if (*chk == '\0' && g_constCount < MAX_CONSTS) {
                strcpy_s(g_consts[g_constCount].name, sizeof(g_consts[g_constCount].name), name);
                strcpy_s(g_consts[g_constCount].val, sizeof(g_consts[g_constCount].val), p);
                g_constCount++;
            }
        }
    }
    fclose(f);
    qsort(g_consts, g_constCount, sizeof(ConstItem), CmpConst);
}
int main(int argc, char** argv) {
    if (argc < 6) return 1;
    const char* exportsTxt = argv[1];
    const char* flatH      = argv[2];
    const char* defsH      = argv[3];
    const char* outTableH  = argv[4];
    const char* outDef     = argv[5];

    ParseLibExports(exportsTxt);
    ParsePreprocessedHeader(flatH);
    ParseMacroConstants(defsH);

    FILE* th = fopen(outTableH, "w");
    if (!th) return 1;

    fprintf(th, "#pragma once\n");
    fprintf(th, "#undef WIN32_LEAN_AND_MEAN\n");
    fprintf(th, "#include <windows.h>\n\n");
    fprintf(th, "typedef INT_PTR (WINAPI *CBORD_FN8)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);\n");
    fprintf(th, "typedef struct { const char* name; CBORD_FN8 fn; int paramCount; int isWide; } CbordFuncEntry;\n");
    fprintf(th, "typedef struct { const char* name; INT_PTR value; } CbordConstEntry;\n\n");

    fprintf(th, "static const CbordFuncEntry g_cbordFuncs[] = {\n");
    int uFuncs = 0;
    for (int i = 0; i < g_funcCount; i++) {
        if (i > 0 && strcmp(g_funcs[i].name, g_funcs[i - 1].name) == 0) continue;
        size_t len = strlen(g_funcs[i].name);
        int isWide = (len > 1 && g_funcs[i].name[len - 1] == 'W') ? 1 : 0;
        fprintf(th, "    { \x22%s\x22, (CBORD_FN8)(void*)&%s, %d, %d },\n",
            g_funcs[i].name, g_funcs[i].name, g_funcs[i].paramCount, isWide);
        uFuncs++;
    }
    fprintf(th, "    { \x22\x22, NULL, 0, 0 }\n};\nstatic const int g_cbordFuncCount = %d;\n\n", uFuncs);

    fprintf(th, "static const CbordConstEntry g_cbordConsts[] = {\n");
    int uConsts = 0;
    for (int i = 0; i < g_constCount; i++) {
        if (i > 0 && strcmp(g_consts[i].name, g_consts[i - 1].name) == 0) continue;
        fprintf(th, "    { \x22%s\x22, (INT_PTR)%s },\n", g_consts[i].name, g_consts[i].val);
        uConsts++;
    }
    fprintf(th, "    { \x22\x22, 0 }\n};\nstatic const int g_cbordConstCount = %d;\n", uConsts);
    fclose(th);

    FILE* df = fopen(outDef, "w");
    if (!df) return 1;
    fprintf(df,
        "LIBRARY cbord\n"
        "EXPORTS\n"
        "    API @1\n"
        "    CbordGetConst @2\n"
        "    CbordExec @3\n"
        "    MessageBox=user32.MessageBoxA\n"
    );
    for (int i = 0; i < g_funcCount; i++) {
        if (i > 0 && strcmp(g_funcs[i].name, g_funcs[i - 1].name) == 0) continue;
        fprintf(df, "    %s=%s.%s\n", g_funcs[i].name, g_funcs[i].dll, g_funcs[i].name);
    }
    fclose(df);

    printf("[cbord_gen] Compiled %d Win32 functions and %d constants into static tables.\n", uFuncs, uConsts);
    return 0;
}
