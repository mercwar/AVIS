#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_CONSTS  131072
#define MAX_TYPES   16384
#define MAX_STRUCTS 8192
#define MAX_FIELDS  65536
#define MAX_FUNCS   32768
#define MAX_PARAMS  16

typedef struct {
    char name[96];
    long long val;
} ConstEntry;

typedef struct {
    char alias[96];
    char target[96];
} TypeEntry;

typedef struct {
    char structName[96];
    char fieldName[96];
    char fieldType[64];
} FieldEntry;

typedef struct {
    char name[96];
    int firstField;
    int fieldCount;
} StructEntry;

typedef struct {
    char name[96];
    char retType[64];
    int paramCount;
    char paramTypes[MAX_PARAMS][64];
} FuncEntry;

static ConstEntry*  g_consts  = NULL;
static int          g_constCount = 0;

static TypeEntry*   g_types   = NULL;
static int          g_typeCount = 0;

static StructEntry* g_structs = NULL;
static int          g_structCount = 0;

static FieldEntry*  g_fields  = NULL;
static int          g_fieldCount = 0;

static FuncEntry*   g_funcs   = NULL;
static int          g_funcCount = 0;

static char g_vcvarsCmd[MAX_PATH * 2] = {0};

static int CmpConst(const void* a, const void* b)  { return strcmp(((const ConstEntry*)a)->name, ((const ConstEntry*)b)->name); }
static int CmpType(const void* a, const void* b)   { return strcmp(((const TypeEntry*)a)->alias, ((const TypeEntry*)b)->alias); }
static int CmpStruct(const void* a, const void* b) { return strcmp(((const StructEntry*)a)->name, ((const StructEntry*)b)->name); }
static int CmpFunc(const void* a, const void* b)   { return strcmp(((const FuncEntry*)a)->name, ((const FuncEntry*)b)->name); }

static void WriteEscapedCStr(FILE* out, const char* s) {
    fputc('"', out);
    if (s) {
        for (const char* p = s; *p; p++) {
            unsigned char c = (unsigned char)*p;
            if (c == '\\') fputs("\\\\", out);
            else if (c == '"') fputs("\\\"", out);
            else if (c == '\n' || c == '\r' || c == '\t') fputc(' ', out);
            else if (c >= 32 && c < 127) fputc(c, out);
        }
    }
    fputc('"', out);
}

static void InitMsvcToolchain(void) {
    if (system("where cl.exe >nul 2>&1") == 0) {
        *g_vcvarsCmd = '\0';
        return;
    }

    char progFilesX86[MAX_PATH] = {0};
    if (!GetEnvironmentVariableA("ProgramFiles(x86)", progFilesX86, sizeof(progFilesX86))) {
        strcpy(progFilesX86, "C:\\Program Files (x86)");
    }

    char vswherePath[MAX_PATH];
    snprintf(vswherePath, sizeof(vswherePath), "%s\\Microsoft Visual Studio\\Installer\\vswhere.exe", progFilesX86);
    if (GetFileAttributesA(vswherePath) == INVALID_FILE_ATTRIBUTES) return;

    char queryCmd[MAX_PATH * 2];
    snprintf(queryCmd, sizeof(queryCmd),
        "\"\"%s\" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath\"",
        vswherePath);

    FILE* pipe = _popen(queryCmd, "r");
    if (!pipe) return;

    char vsInstallPath[MAX_PATH] = {0};
    if (fgets(vsInstallPath, sizeof(vsInstallPath), pipe)) {
        char* nl = strpbrk(vsInstallPath, "\r\n");
        if (nl) *nl = '\0';
    }
    _pclose(pipe);

    if (*vsInstallPath != '\0') {
        char vcvarsPath[MAX_PATH];
        snprintf(vcvarsPath, sizeof(vcvarsPath), "%s\\VC\\Auxiliary\\Build\\vcvars64.bat", vsInstallPath);
        if (GetFileAttributesA(vcvarsPath) != INVALID_FILE_ATTRIBUTES) {
            snprintf(g_vcvarsCmd, sizeof(g_vcvarsCmd), "call \"%s\" >nul 2>&1 && ", vcvarsPath);
        }
    }
}

static int RunMsvcCommand(const char* command) {
    char fullCmd[MAX_PATH * 4];
    snprintf(fullCmd, sizeof(fullCmd), "cmd.exe /c \"%s%s\"", g_vcvarsCmd, command);
    return system(fullCmd);
}

static void Trim(char* s) {
    for (char* q = s; *q; q++) {
        if (*q == '\r' || *q == '\n' || *q == '\t') *q = ' ';
    }
    char* p = s;
    while (*p && isspace((unsigned char)*p)) p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    size_t l = strlen(s);
    while (l > 0 && isspace((unsigned char)*(s + l - 1))) *(s + --l) = '\0';
}

static int IsIdent(const char* s) {
    if (!s || !*s) return 0;
    if (!isalpha((unsigned char)*s) && *s != '_') return 0;
    for (const char* p = s + 1; *p; p++) {
        if (!isalnum((unsigned char)*p) && *p != '_') return 0;
    }
    return 1;
}

static void StripSalAnnotations(char* s) {
    const char* drop[19] = {
        "WINAPI", "APIENTRY", "CALLBACK", "__stdcall", "__cdecl", "__fastcall",
        "WINUSERAPI", "WINGDIAPI", "WINBASEAPI", "NTSYSAPI", "DECLSPEC_IMPORT",
        "EXTERN_C", "extern", "CONST", "const", "volatile", "struct", "enum", NULL
    };
    char out[512] = {0};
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
            if (*out != '\0') strncat(out, " ", sizeof(out) - strlen(out) - 1);
            strncat(out, tok, sizeof(out) - strlen(out) - 1);
        }
        tok = strtok_s(NULL, " \t\r\n", &ctx);
    }
    strcpy(s, out);
}

static int EvalIntExpr(const char* raw, long long* out) {
    char s[512];
    strncpy(s, raw, sizeof(s) - 1);
    *(s + sizeof(s) - 1) = '\0';

    char* cmt = strstr(s, "//"); if (cmt) *cmt = '\0';
    cmt = strstr(s, "/*"); if (cmt) *cmt = '\0';
    Trim(s);

    size_t l = strlen(s);
    while (l >= 2 && *s == '(' && *(s + l - 1) == ')') {
        int depth = 0, valid = 1;
        for (size_t i = 0; i < l - 1; i++) {
            if (*(s + i) == '(') depth++;
            else if (*(s + i) == ')') { depth--; if (depth == 0) { valid = 0; break; } }
        }
        if (!valid) break;
        *(s + l - 1) = '\0';
        memmove(s, s + 1, l - 1);
        Trim(s);
        l = strlen(s);
    }
    if (*s == '\0') return 0;

    if (strchr(s, '|')) {
        long long acc = 0;
        char copy[512];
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
        *shl = '\0';
        long long a = 0, b = 0;
        if (EvalIntExpr(s, &a) && EvalIntExpr(shl + 2, &b)) {
            *out = a << b;
            return 1;
        }
        return 0;
    }

    if (IsIdent(s)) {
        for (int i = g_constCount - 1; i >= 0 && i >= g_constCount - 16384; i--) {
            ConstEntry* ce = g_consts + i;
            if (strcmp(ce->name, s) == 0) {
                *out = ce->val;
                return 1;
            }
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
    if (end && *end == '\0') {
        *out = v;
        return 1;
    }
    return 0;
}

static void AddConst(const char* name, long long val) {
    if (!IsIdent(name) || g_constCount >= MAX_CONSTS) return;
    ConstEntry* ce = g_consts + g_constCount++;
    strncpy(ce->name, name, 95);
    *(ce->name + 95) = '\0';
    ce->val = val;
}

static void AddTypeAlias(const char* alias, const char* target) {
    if (!IsIdent(alias) || !*target || g_typeCount >= MAX_TYPES) return;
    if (strpbrk(target, "\"\\{}();=#") != NULL) return;
    TypeEntry* te = g_types + g_typeCount;
    strncpy(te->alias, alias, 95);
    *(te->alias + 95) = '\0';
    strncpy(te->target, target, 95);
    *(te->target + 95) = '\0';
    Trim(te->target);
    if (*(te->target) == '\0') return;
    g_typeCount++;
}

static void ParseFunctionDecl(const char* stmt) {
    char buf[2048];
    strncpy(buf, stmt, sizeof(buf) - 1);
    *(buf + sizeof(buf) - 1) = '\0';
    Trim(buf);

    if (strpbrk(buf, "\"\\{}#") != NULL) return;

    char* openP = strchr(buf, '(');
    char* closeP = strrchr(buf, ')');
    if (!openP || !closeP || closeP < openP) return;

    *openP = '\0';
    *closeP = '\0';

    char left[512], paramStr[1536];
    strncpy(left, buf, sizeof(left) - 1); *(left + sizeof(left) - 1) = '\0';
    strncpy(paramStr, openP + 1, sizeof(paramStr) - 1); *(paramStr + sizeof(paramStr) - 1) = '\0';
    StripSalAnnotations(left);
    Trim(left);

    size_t len = strlen(left);
    if (len == 0) return;
    char* fnStart = left + len;
    while (fnStart > left && (isalnum((unsigned char)*(fnStart - 1)) || *(fnStart - 1) == '_')) {
        fnStart--;
    }
    if (!IsIdent(fnStart)) return;

    char fnName[96], retType[64];
    strncpy(fnName, fnStart, 95);
    *(fnName + 95) = '\0';
    *fnStart = '\0';
    Trim(left);
    if (*left == '\0') strcpy(retType, "void");
    else strncpy(retType, left, 63);
    *(retType + 63) = '\0';

    if (g_funcCount >= MAX_FUNCS) return;
    FuncEntry* fe = g_funcs + g_funcCount;
    memset(fe, 0, sizeof(FuncEntry));
    strcpy(fe->name, fnName);
    strcpy(fe->retType, retType);

    Trim(paramStr);
    if (*paramStr != '\0' && strcmp(paramStr, "void") != 0 && strcmp(paramStr, "VOID") != 0) {
        char* ctx = NULL;
        char* ptok = strtok_s(paramStr, ",", &ctx);
        while (ptok && fe->paramCount < MAX_PARAMS) {
            char pclean[256];
            strncpy(pclean, ptok, sizeof(pclean) - 1);
            *(pclean + sizeof(pclean) - 1) = '\0';
            StripSalAnnotations(pclean);
            Trim(pclean);

            char* sp = strrchr(pclean, ' ');
            char* star = strrchr(pclean, '*');
            if (sp && (!star || sp > star)) {
                char* ident = sp + 1;
                if (IsIdent(ident)) *sp = '\0';
            } else if (star && IsIdent(star + 1)) {
                *(star + 1) = '\0';
            }
            Trim(pclean);
            if (*pclean == '\0') strcpy(pclean, "INT_PTR");
            char* dstParam = *(fe->paramTypes + fe->paramCount);
            strncpy(dstParam, pclean, 63);
            *(dstParam + 63) = '\0';
            fe->paramCount++;
            ptok = strtok_s(NULL, ",", &ctx);
        }
    }
    g_funcCount++;
}

static void ParsePreprocessedFile(const char* ppPath) {
    FILE* fp = fopen(ppPath, "r");
    if (!fp) return;

    char rawChunk[2048];
    char line[8192];
    int inStruct = 0, inEnum = 0, braceDepth = 0;
    long long enumNextVal = 0;
    char curFieldNames[128][96];
    char curFieldTypes[128][64];
    int curFieldCount = 0;
    char stmtBuf[4096] = {0};

    while (fgets(rawChunk, sizeof(rawChunk), fp)) {
        *line = '\0';
        strncat(line, rawChunk, sizeof(line) - 1);

        while (1) {
            size_t curL = strlen(line);
            while (curL > 0 && (*(line + curL - 1) == '\r' || *(line + curL - 1) == '\n')) {
                *(line + --curL) = '\0';
            }
            if (curL > 0 && *(line + curL - 1) == '\\') {
                *(line + --curL) = ' ';
                if (!fgets(rawChunk, sizeof(rawChunk), fp)) break;
                strncat(line, rawChunk, sizeof(line) - strlen(line) - 1);
            } else {
                break;
            }
        }

        char* p = line;
        while (*p && isspace((unsigned char)*p)) p++;
        if (*p == '\0') continue;

        if (*p == '#') {
            if (strncmp(p, "#define ", 8) == 0 || strncmp(p, "#define\t", 8) == 0) {
                p += 8;
                while (*p && isspace((unsigned char)*p)) p++;
                char name[96];
                int n = 0;
                while (*p && (isalnum((unsigned char)*p) || *p == '_')) {
                    if (n < 95) *(name + n++) = *p;
                    p++;
                }
                *(name + n) = '\0';
                if (n > 0 && *p != '(') {
                    long long val = 0;
                    if (EvalIntExpr(p, &val)) AddConst(name, val);
                }
            }
            continue;
        }

        if (!inStruct && !inEnum && (strncmp(p, "enum ", 5) == 0 || strncmp(p, "typedef enum", 12) == 0) && strchr(p, '{')) {
            inEnum = 1;
            enumNextVal = 0;
            continue;
        }
        if (inEnum) {
            if (strchr(p, '}')) {
                inEnum = 0;
                continue;
            }
            char item[256];
            strncpy(item, p, sizeof(item) - 1);
            *(item + sizeof(item) - 1) = '\0';
            char* comma = strchr(item, ',');
            if (comma) *comma = '\0';
            Trim(item);
            if (*item != '\0') {
                char* eq = strchr(item, '=');
                if (eq) {
                    *eq = '\0';
                    Trim(item);
                    long long ev = 0;
                    if (EvalIntExpr(eq + 1, &ev)) enumNextVal = ev;
                }
                if (IsIdent(item)) {
                    AddConst(item, enumNextVal++);
                }
            }
            continue;
        }

        if (!inStruct && strncmp(p, "typedef struct", 14) == 0 && strchr(p, '{') && !strchr(p, '}')) {
            inStruct = 1;
            braceDepth = 1;
            curFieldCount = 0;
            continue;
        }
        if (inStruct) {
            for (char* c = p; *c; c++) {
                if (*c == '{') braceDepth++;
                else if (*c == '}') braceDepth--;
            }
            if (braceDepth == 1 && !strchr(p, '{') && !strchr(p, '}') && !strchr(p, '(') && strchr(p, ';')) {
                if (strchr(p, ':') != NULL) continue;
                if (strchr(p, ',') != NULL) continue;

                char fstmt[256];
                strncpy(fstmt, p, sizeof(fstmt) - 1);
                *(fstmt + sizeof(fstmt) - 1) = '\0';
                char* semi = strchr(fstmt, ';'); if (semi) *semi = '\0';
                char* brk  = strchr(fstmt, '['); if (brk)  *brk  = '\0';
                Trim(fstmt);

                size_t l = strlen(fstmt);
                char* fname = fstmt + l;
                while (fname > fstmt && (isalnum((unsigned char)*(fname - 1)) || *(fname - 1) == '_')) fname--;
                if (IsIdent(fname) && curFieldCount < 128) {
                    char savedName[96];
                    strcpy(savedName, fname);
                    *fname = '\0';
                    Trim(fstmt);
                    if (*fstmt != '\0') {
                        strcpy(*(curFieldNames + curFieldCount), savedName);
                        char* ft = *(curFieldTypes + curFieldCount);
                        strncpy(ft, fstmt, 63);
                        *(ft + 63) = '\0';
                        curFieldCount++;
                    }
                }
            } else if (braceDepth <= 0) {
                inStruct = 0;
                char* closeB = strrchr(p, '}');
                if (closeB) {
                    char* sname = closeB + 1;
                    while (*sname && (isspace((unsigned char)*sname) || *sname == '*')) sname++;
                    char sid[96];
                    int sn = 0;
                    while (*sname && (isalnum((unsigned char)*sname) || *sname == '_')) {
                        if (sn < 95) *(sid + sn++) = *sname;
                        sname++;
                    }
                    *(sid + sn) = '\0';
                    if (IsIdent(sid) && curFieldCount > 0 && g_structCount < MAX_STRUCTS) {
                        StructEntry* se = g_structs + g_structCount++;
                        strcpy(se->name, sid);
                        se->firstField = g_fieldCount;
                        se->fieldCount = 0;
                        for (int f = 0; f < curFieldCount && g_fieldCount < MAX_FIELDS; f++) {
                            FieldEntry* fe = g_fields + g_fieldCount++;
                            strcpy(fe->structName, sid);
                            strcpy(fe->fieldName, *(curFieldNames + f));
                            strcpy(fe->fieldType, *(curFieldTypes + f));
                            se->fieldCount++;
                        }
                    }
                }
            }
            continue;
        }

        if (strlen(stmtBuf) + strlen(p) + 2 < sizeof(stmtBuf)) {
            strcat(stmtBuf, " ");
            strcat(stmtBuf, p);
        } else {
            *stmtBuf = '\0';
        }

        if (strchr(stmtBuf, ';')) {
            char* semi = strchr(stmtBuf, ';');
            *semi = '\0';
            Trim(stmtBuf);

            if (strncmp(stmtBuf, "typedef ", 8) == 0 && !strchr(stmtBuf, '{') && !strchr(stmtBuf, '(')) {
                char* tbody = stmtBuf + 8;
                Trim(tbody);
                size_t tl = strlen(tbody);
                char* alias = tbody + tl;
                while (alias > tbody && (isalnum((unsigned char)*(alias - 1)) || *(alias - 1) == '_')) alias--;
                if (IsIdent(alias)) {
                    char aliasName[96];
                    strcpy(aliasName, alias);
                    *alias = '\0';
                    Trim(tbody);
                    AddTypeAlias(aliasName, tbody);
                }
            } else if (strchr(stmtBuf, '(') && strchr(stmtBuf, ')') && !strchr(stmtBuf, '{') && !strchr(stmtBuf, '=')) {
                ParseFunctionDecl(stmtBuf);
            }
            *stmtBuf = '\0';
        }
    }
    fclose(fp);
}

int main(int argc, char** argv) {
    if (argc < 2) {
        printf("Usage: avis_hc.exe <header.h> [output_dir]\n");
        return 1;
    }

    const char* headerArg = *(argv + 1);
    const char* outDir = (argc >= 3) ? *(argv + 2) : ".";

    InitMsvcToolchain();

    const char* slash1 = strrchr(headerArg, '\\');
    const char* slash2 = strrchr(headerArg, '/');
    const char* fileOnly = slash1 ? slash1 + 1 : (slash2 ? slash2 + 1 : headerArg);
    char baseName[128];
    strncpy(baseName, fileOnly, sizeof(baseName) - 1);
    *(baseName + sizeof(baseName) - 1) = '\0';
    char* dot = strrchr(baseName, '.');
    if (dot) *dot = '\0';

    g_consts  = (ConstEntry*)calloc(MAX_CONSTS, sizeof(ConstEntry));
    g_types   = (TypeEntry*)calloc(MAX_TYPES, sizeof(TypeEntry));
    g_structs = (StructEntry*)calloc(MAX_STRUCTS, sizeof(StructEntry));
    g_fields  = (FieldEntry*)calloc(MAX_FIELDS, sizeof(FieldEntry));
    g_funcs   = (FuncEntry*)calloc(MAX_FUNCS, sizeof(FuncEntry));

    char probeC[MAX_PATH], ppTxt[MAX_PATH], genC[MAX_PATH], defFile[MAX_PATH], outDll[MAX_PATH], logPath[MAX_PATH];
    snprintf(probeC,  sizeof(probeC),  "%s\\%s_probe.c",  outDir, baseName);
    snprintf(ppTxt,   sizeof(ppTxt),   "%s\\%s_pp.txt",     outDir, baseName);
    snprintf(genC,    sizeof(genC),    "%s\\%s_meta.c",   outDir, baseName);
    snprintf(defFile, sizeof(defFile), "%s\\%s_hdr.def",  outDir, baseName);
    snprintf(outDll,  sizeof(outDll),  "%s\\%s_hdr.dll",  outDir, baseName);
    snprintf(logPath, sizeof(logPath), "%s\\%s_build.log",outDir, baseName);

    FILE* pf = fopen(probeC, "w");
    if (!pf) return 1;
    fprintf(pf, "#define UNICODE\n#define _UNICODE\n");
    if (strchr(headerArg, '\\') || strchr(headerArg, '/')) {
        fprintf(pf, "#include \"%s\"\n", headerArg);
    } else {
        fprintf(pf, "#include <%s>\n", headerArg);
    }
    fclose(pf);

    printf("[AVIS Header Compiler] Preprocessing %s...\n", headerArg);
    char cmd[MAX_PATH * 4];
    snprintf(cmd, sizeof(cmd), "cl.exe /nologo /EP /d1PP \"%s\" > \"%s\" 2>\"%s\"", probeC, ppTxt, logPath);
    if (RunMsvcCommand(cmd) != 0) {
        printf("[ERROR] Failed to preprocess %s. See %s\n", headerArg, logPath);
        return 1;
    }

    ParsePreprocessedFile(ppTxt);

    qsort(g_consts,  g_constCount,  sizeof(ConstEntry),  CmpConst);
    qsort(g_types,   g_typeCount,   sizeof(TypeEntry),   CmpType);
    qsort(g_structs, g_structCount, sizeof(StructEntry), CmpStruct);
    qsort(g_funcs,   g_funcCount,   sizeof(FuncEntry),   CmpFunc);

    FILE* df = fopen(defFile, "w");
    if (!df) return 1;
    fprintf(df,
        "LIBRARY %s_hdr\n"
        "EXPORTS\n"
        "    AvisGetConst      @1\n"
        "    AvisGetType       @2\n"
        "    AvisGetStructSize @3\n"
        "    AvisGetFieldInfo  @4\n"
        "    AvisGetFunc       @5\n",
        baseName);
    fclose(df);

    FILE* out = fopen(genC, "w");
    if (!out) return 1;

    fprintf(out, "#define UNICODE\n#define _UNICODE\n");
    if (strchr(headerArg, '\\') || strchr(headerArg, '/')) {
        fprintf(out, "#include \"%s\"\n", headerArg);
    } else {
        fprintf(out, "#include <%s>\n", headerArg);
    }
    fprintf(out, "#include <stddef.h>\n#include <stdlib.h>\n#include <string.h>\n\n");

    fprintf(out, "typedef struct { const char* name; INT_PTR value; } AvisConst;\n");
    fprintf(out, "typedef struct { const char* alias; const char* target; } AvisType;\n");
    fprintf(out, "typedef struct { const char* name; size_t size; } AvisStruct;\n");
    fprintf(out, "typedef struct { const char* sname; const char* fname; const char* ftype; size_t offset; size_t size; } AvisField;\n");
    fprintf(out, "typedef struct { const char* name; const char* retType; int paramCount; const char* paramTypes[16]; } AvisFunc;\n\n");

    fprintf(out, "static const AvisConst g_consts[] = {\n");
    int uConsts = 0;
    for (int i = 0; i < g_constCount; i++) {
        ConstEntry* ce = g_consts + i;
        if (i > 0 && strcmp(ce->name, (g_consts + i - 1)->name) == 0) continue;
        fprintf(out, "    { ");
        WriteEscapedCStr(out, ce->name);
        fprintf(out, ", (INT_PTR)%lldLL },\n", ce->val);
        uConsts++;
    }
    fprintf(out, "};\nstatic const int g_constCount = %d;\n\n", uConsts);

    fprintf(out, "static const AvisType g_types[] = {\n");
    int uTypes = 0;
    for (int i = 0; i < g_typeCount; i++) {
        TypeEntry* te = g_types + i;
        if (i > 0 && strcmp(te->alias, (g_types + i - 1)->alias) == 0) continue;
        fprintf(out, "    { ");
        WriteEscapedCStr(out, te->alias);
        fprintf(out, ", ");
        WriteEscapedCStr(out, te->target);
        fprintf(out, " },\n");
        uTypes++;
    }
    fprintf(out, "};\nstatic const int g_typeCount = %d;\n\n", uTypes);

    fprintf(out, "static const AvisStruct g_structs[] = {\n");
    int uStructs = 0;
    for (int i = 0; i < g_structCount; i++) {
        StructEntry* se = g_structs + i;
        if (i > 0 && strcmp(se->name, (g_structs + i - 1)->name) == 0) continue;
        const char* sn = se->name;
        if (strncmp(sn, "LP", 2) == 0 || (*sn == 'P' && isupper((unsigned char)*(sn + 1)))) continue;
        fprintf(out, "    { \"%s\", sizeof(%s) },\n", sn, sn);
        uStructs++;
    }
    fprintf(out, "    { \"\", 0 }\n};\nstatic const int g_structCount = %d;\n\n", uStructs);

    fprintf(out, "static const AvisField g_fields[] = {\n");
    int uFields = 0;
    for (int i = 0; i < g_structCount; i++) {
        StructEntry* se = g_structs + i;
        if (i > 0 && strcmp(se->name, (g_structs + i - 1)->name) == 0) continue;
        const char* sn = se->name;
        if (strncmp(sn, "LP", 2) == 0 || (*sn == 'P' && isupper((unsigned char)*(sn + 1)))) continue;
        for (int f = 0; f < se->fieldCount; f++) {
            FieldEntry* fe = g_fields + se->firstField + f;
            fprintf(out, "    { ");
            WriteEscapedCStr(out, fe->structName);
            fprintf(out, ", ");
            WriteEscapedCStr(out, fe->fieldName);
            fprintf(out, ", ");
            WriteEscapedCStr(out, fe->fieldType);
            fprintf(out, ", offsetof(%s, %s), sizeof(((%s*)0)->%s) },\n",
                fe->structName, fe->fieldName,
                fe->structName, fe->fieldName);
            uFields++;
        }
    }
    fprintf(out, "    { \"\", \"\", \"\", 0, 0 }\n};\nstatic const int g_fieldCount = %d;\n\n", uFields);

    fprintf(out, "static const AvisFunc g_funcs[] = {\n");
    int uFuncs = 0;
    for (int i = 0; i < g_funcCount; i++) {
        FuncEntry* fe = g_funcs + i;
        if (i > 0 && strcmp(fe->name, (g_funcs + i - 1)->name) == 0) continue;
        fprintf(out, "    { ");
        WriteEscapedCStr(out, fe->name);
        fprintf(out, ", ");
        WriteEscapedCStr(out, fe->retType);
        fprintf(out, ", %d, {", fe->paramCount);
        for (int p = 0; p < 16; p++) {
            fprintf(out, "%s", p ? ", " : " ");
            WriteEscapedCStr(out, p < fe->paramCount ? *(fe->paramTypes + p) : "");
        }
        fprintf(out, " } },\n");
        uFuncs++;
    }
    fprintf(out, "};\nstatic const int g_funcCount = %d;\n\n", uFuncs);

    fprintf(out,
        "static int CmpC(const void* k, const void* e) { return strcmp((const char*)k, ((const AvisConst*)e)->name); }\n"
        "static int CmpT(const void* k, const void* e) { return strcmp((const char*)k, ((const AvisType*)e)->alias); }\n"
        "static int CmpS(const void* k, const void* e) { return strcmp((const char*)k, ((const AvisStruct*)e)->name); }\n"
        "static int CmpF(const void* k, const void* e) { return strcmp((const char*)k, ((const AvisFunc*)e)->name); }\n\n"
        "int AvisGetConst(const char* name, INT_PTR* outVal) {\n"
        "    if (!name || !outVal || g_constCount == 0) return 0;\n"
        "    AvisConst* c = (AvisConst*)bsearch(name, g_consts, g_constCount, sizeof(AvisConst), CmpC);\n"
        "    if (!c) return 0; *outVal = c->value; return 1;\n"
        "}\n\n"
        "const char* AvisGetType(const char* alias) {\n"
        "    if (!alias || g_typeCount == 0) return NULL;\n"
        "    AvisType* t = (AvisType*)bsearch(alias, g_types, g_typeCount, sizeof(AvisType), CmpT);\n"
        "    return t ? t->target : NULL;\n"
        "}\n\n"
        "size_t AvisGetStructSize(const char* sname) {\n"
        "    if (!sname || g_structCount == 0) return 0;\n"
        "    AvisStruct* s = (AvisStruct*)bsearch(sname, g_structs, g_structCount, sizeof(AvisStruct), CmpS);\n"
        "    return s ? s->size : 0;\n"
        "}\n\n"
        "int AvisGetFieldInfo(const char* sname, const char* fname, const char** outType, size_t* outOffset, size_t* outSize) {\n"
        "    for (int i = 0; i < g_fieldCount; i++) {\n"
        "        const AvisField* f = g_fields + i;\n"
        "        if (strcmp(f->sname, sname) == 0 && strcmp(f->fname, fname) == 0) {\n"
        "            if (outType) *outType = f->ftype;\n"
        "            if (outOffset) *outOffset = f->offset;\n"
        "            if (outSize) *outSize = f->size;\n"
        "            return 1;\n"
        "        }\n"
        "    }\n"
        "    return 0;\n"
        "}\n\n"
        "int AvisGetFunc(const char* name, const char** outRetType, int* outParamCount, const char* const** outParamTypes) {\n"
        "    if (!name || g_funcCount == 0) return 0;\n"
        "    AvisFunc* f = (AvisFunc*)bsearch(name, g_funcs, g_funcCount, sizeof(AvisFunc), CmpF);\n"
        "    if (!f) return 0;\n"
        "    if (outRetType) *outRetType = f->retType;\n"
        "    if (outParamCount) *outParamCount = f->paramCount;\n"
        "    if (outParamTypes) *outParamTypes = f->paramTypes;\n"
        "    return 1;\n"
        "}\n"
    );
    fclose(out);

    printf("[AVIS Header Compiler] Building %s with %s (%d constants, %d types, %d structs, %d functions)...\n",
        outDll, defFile, uConsts, uTypes, uStructs, uFuncs);
    snprintf(cmd, sizeof(cmd),
        "cl.exe /nologo /LD /O2 /bigobj \"%s\" /Fe:\"%s\" /Fo:\"%s\\%s_meta.obj\" /link /DEF:\"%s\" >\"%s\" 2>&1",
        genC, outDll, outDir, baseName, defFile, logPath);
    if (RunMsvcCommand(cmd) != 0) {
        printf("[ERROR] Failed to compile %s. Compiler log:\n", outDll);
        FILE* lf = fopen(logPath, "r");
        if (lf) {
            char errLine[512];
            int shown = 0;
            while (fgets(errLine, sizeof(errLine), lf) && shown < 25) {
                printf("  %s", errLine);
                shown++;
            }
            fclose(lf);
        }
        return 1;
    }

    DeleteFileA(probeC);
    DeleteFileA(ppTxt);
    DeleteFileA(logPath);
    char objTmp[MAX_PATH], expTmp[MAX_PATH], libTmp[MAX_PATH];
    snprintf(objTmp, sizeof(objTmp), "%s\\%s_meta.obj", outDir, baseName);
    snprintf(expTmp, sizeof(expTmp), "%s\\%s_hdr.exp",  outDir, baseName);
    snprintf(libTmp, sizeof(libTmp), "%s\\%s_hdr.lib",  outDir, baseName);
    DeleteFileA(objTmp);
    DeleteFileA(expTmp);
    DeleteFileA(libTmp);

    printf("[DONE] Ready-to-use DLL + DEF compiled: %s (%s)\n", outDll, defFile);
    return 0;
}
