#ifndef AVIS_HC_H
#define AVIS_HC_H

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

extern ConstEntry*  g_consts;
extern int          g_constCount;

extern TypeEntry*   g_types;
extern int          g_typeCount;

extern StructEntry* g_structs;
extern int          g_structCount;

extern FieldEntry*  g_fields;
extern int          g_fieldCount;

extern FuncEntry*   g_funcs;
extern int          g_funcCount;

void Trim(char* s);
int IsIdent(const char* s);
void StripSalAnnotations(char* s);
int EvalIntExpr(const char* raw, long long* out);
void AddConst(const char* name, long long val);
void AddTypeAlias(const char* alias, const char* target);
void RegisterStructWithFields(const char* structName, char fieldNames[128][96], char fieldTypes[128][64], int fieldCount);
void ParseFunctionDecl(const char* stmt);

void ParsePreprocessedFile(const char* ppPath);
int EmitHeaderDllFiles(const char* headerArg, const char* outDir, const char* baseName,
                       const char* defFile, const char* genC, const char* outDll,
                       const char* logPath, int (*runCmd)(const char*));

#endif
