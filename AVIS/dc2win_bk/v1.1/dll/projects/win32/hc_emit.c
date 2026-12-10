#include "avis_hc.h"

static int CmpConst(const void* a, const void* b)  { return strcmp(((const ConstEntry*)a)->name, ((const ConstEntry*)b)->name); }
static int CmpType(const void* a, const void* b)   { return strcmp(((const TypeEntry*)a)->alias, ((const TypeEntry*)b)->alias); }
static int CmpStruct(const void* a, const void* b) { return strcmp(((const StructEntry*)a)->name, ((const StructEntry*)b)->name); }
static int CmpFunc(const void* a, const void* b)   { return strcmp(((const FuncEntry*)a)->name, ((const FuncEntry*)b)->name); }

static void WriteEscapedCStr(FILE* out, const char* s) {
    fputc('"', out);
    if (s) {
        for (const char* p = s; *p; p++) {
            unsigned char c = (unsigned char)*p;
            if (c == 92) { fputc(92, out); fputc(92, out); }
            else if (c == '"') { fputc(92, out); fputc('"', out); }
            else if (c == '\n' || c == '\r' || c == '\t') fputc(' ', out);
            else if (c >= 32 && c < 127) fputc(c, out);
        }
    }
    fputc('"', out);
}

int EmitHeaderDllFiles(const char* headerArg, const char* outDir, const char* baseName,
                       const char* defFile, const char* genC, const char* outDll,
                       const char* logPath, int (*runCmd)(const char*)) {
    qsort(g_consts,  g_constCount,  sizeof(ConstEntry),  CmpConst);
    qsort(g_types,   g_typeCount,   sizeof(TypeEntry),   CmpType);
    qsort(g_structs, g_structCount, sizeof(StructEntry), CmpStruct);
    qsort(g_funcs,   g_funcCount,   sizeof(FuncEntry),   CmpFunc);

    FILE* df = fopen(defFile, "w");
    if (!df) return 0;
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
    if (!out) return 0;

    fprintf(out, "#define UNICODE\n#define _UNICODE\n");
    if (strchr(headerArg, 92) || strchr(headerArg, '/')) {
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
        if (i > 0 && strcmp(g_consts[i].name, g_consts[i - 1].name) == 0) continue;
        fprintf(out, "    { ");
        WriteEscapedCStr(out, g_consts[i].name);
        fprintf(out, ", (INT_PTR)%lldLL },\n", g_consts[i].val);
        uConsts++;
    }
    fprintf(out, "};\nstatic const int g_constCount = %d;\n\n", uConsts);

    fprintf(out, "static const AvisType g_types[] = {\n");
    int uTypes = 0;
    for (int i = 0; i < g_typeCount; i++) {
        if (i > 0 && strcmp(g_types[i].alias, g_types[i - 1].alias) == 0) continue;
        fprintf(out, "    { ");
        WriteEscapedCStr(out, g_types[i].alias);
        fprintf(out, ", ");
        WriteEscapedCStr(out, g_types[i].target);
        fprintf(out, " },\n");
        uTypes++;
    }
    fprintf(out, "};\nstatic const int g_typeCount = %d;\n\n", uTypes);

    fprintf(out, "static const AvisStruct g_structs[] = {\n");
    int uStructs = 0;
    for (int i = 0; i < g_structCount; i++) {
        if (i > 0 && strcmp(g_structs[i].name, g_structs[i - 1].name) == 0) continue;
        fprintf(out, "    { \"%s\", sizeof(%s) },\n", g_structs[i].name, g_structs[i].name);
        uStructs++;
    }
    fprintf(out, "    { \"\", 0 }\n};\nstatic const int g_structCount = %d;\n\n", uStructs);

    fprintf(out, "static const AvisField g_fields[] = {\n");
    int uFields = 0;
    for (int i = 0; i < g_structCount; i++) {
        if (i > 0 && strcmp(g_structs[i].name, g_structs[i - 1].name) == 0) continue;
        for (int f = 0; f < g_structs[i].fieldCount; f++) {
            FieldEntry* fe = &g_fields[g_structs[i].firstField + f];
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
        if (i > 0 && strcmp(g_funcs[i].name, g_funcs[i - 1].name) == 0) continue;
        fprintf(out, "    { ");
        WriteEscapedCStr(out, g_funcs[i].name);
        fprintf(out, ", ");
        WriteEscapedCStr(out, g_funcs[i].retType);
        fprintf(out, ", %d, {", g_funcs[i].paramCount);
        for (int p = 0; p < 16; p++) {
            fprintf(out, "%s", p ? ", " : " ");
            WriteEscapedCStr(out, p < g_funcs[i].paramCount ? g_funcs[i].paramTypes[p] : "");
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

    char cmd[MAX_PATH * 4];
    snprintf(cmd, sizeof(cmd),
        "cl.exe /nologo /LD /O2 /bigobj \"%s\" /Fe:\"%s\" /Fo:\"%s\\%s_meta.obj\" /link /DEF:\"%s\" >\"%s\" 2>&1",
        genC, outDll, outDir, baseName, defFile, logPath);
    if (runCmd(cmd) != 0) {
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
        return 0;
    }
    return 1;
}