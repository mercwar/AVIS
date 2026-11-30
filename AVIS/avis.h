#ifndef AVIS_H
#define AVIS_H

#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_VARS      512
#define MAX_LINES     4096
#define MAX_LINE_LEN  1024
#define MAX_PAINTS    64
#define MAX_ARGS      16
#define MAX_MODULES   32
#define MAX_STR_LEN   512
#define MAX_NAME_LEN  128

typedef int         (*PFN_AvisGetConst)(const char* name, INT_PTR* outVal);
typedef const char* (*PFN_AvisGetType)(const char* alias);
typedef size_t      (*PFN_AvisGetStructSize)(const char* sname);
typedef int         (*PFN_AvisGetFieldInfo)(const char* sname, const char* fname, const char** outType, size_t* outOffset, size_t* outSize);
typedef int         (*PFN_AvisGetFunc)(const char* name, const char** outRetType, int* outParamCount, const char* const** outParamTypes);

typedef struct {
    HMODULE hMod;
    PFN_AvisGetConst      getConst;
    PFN_AvisGetType       getType;
    PFN_AvisGetStructSize getStructSize;
    PFN_AvisGetFieldInfo  getFieldInfo;
    PFN_AvisGetFunc       getFunc;
} HeaderModule;

typedef enum {
    VAR_INT,
    VAR_STR,
    VAR_STRUCT
} VarKind;

typedef struct {
    char name[MAX_NAME_LEN];
    VarKind kind;
    INT_PTR iVal;
    wchar_t sVal[MAX_STR_LEN];
    char structType[MAX_NAME_LEN];
    BYTE* structMem;
    size_t structSize;
} Var;

typedef struct {
    HWND hwnd;
    int startLine;
    int endLine;
} PaintHandler;

extern wchar_t g_exeDir[MAX_PATH];
extern char g_lines[MAX_LINES][MAX_LINE_LEN];
extern int g_lineCount;
extern int g_curLineNum;
extern int g_windowCount;

void Trim(char* s);
void ToWide(const char* src, wchar_t* dst, size_t maxChars);

int LoadHeaderDll(const wchar_t* dllName);
void LoadCodeDll(const wchar_t* dllName);
int QueryConst(const char* name, INT_PTR* outVal);
size_t QueryStructSize(const char* sname);
int QueryFieldInfo(const char* sname, const char* fname, const char** outType, size_t* outOffset, size_t* outSize);
FARPROC ResolveExport(const char* funcName);

Var* FindVar(const char* name);
Var* GetOrCreateVar(const char* name, VarKind kind);
INT_PTR ReadStructField(Var* v, const char* fieldPath, int addrOf);
void WriteStructField(Var* v, const char* fieldPath, INT_PTR val, int isStr, const wchar_t* strVal);

INT_PTR EvalExpr(const char* expr, wchar_t* outStr, int* isStr);
INT_PTR EvalStatementRHS(const char* rhs, wchar_t* outStr, int* isStr);

LRESULT CALLBACK AvisWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
void ExecuteBlock(int startLine, int endLine);

#endif
