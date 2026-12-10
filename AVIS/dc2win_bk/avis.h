#ifndef AVIS_H
#define AVIS_H

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <shellapi.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "avis_loader.h"

#ifdef AVIS_ENGINE_EXPORTS
  #define AVIS_ENG_API __declspec(dllexport)
#else
  #define AVIS_ENG_API __declspec(dllimport)
#endif

#define MAX_VARS          512
#define MAX_LINES         8192
#define MAX_LINE_LEN      1024
#define MAX_PROCS         64
#define MAX_FUNCS         128
#define MAX_TRACKER       256
#define MAX_ARGS          16
#define MAX_MODULES       64
#define MAX_STR_LEN       1024
#define MAX_NAME_LEN      128
#define MAX_INCLUDE_DEPTH 8

#define AVIS_MACRO_MODE_OFF     0
#define AVIS_MACRO_MODE_SAVE    1
#define AVIS_MACRO_MODE_CLEAR   2
#define AVIS_MACRO_MODE_IGNORE  3

typedef int         (__cdecl *PFN_AvisGetConst)(const char* name, INT_PTR* outVal);
typedef const char* (__cdecl *PFN_AvisGetType)(const char* alias);
typedef size_t      (__cdecl *PFN_AvisGetStructSize)(const char* sname);
typedef int         (__cdecl *PFN_AvisGetFieldInfo)(const char* sname, const char* fname, const char** outType, size_t* outOffset, size_t* outSize);
typedef int         (__cdecl *PFN_AvisGetFunc)(const char* name, const char** outRetType, int* outParamCount, const char* const** outParamTypes);

typedef struct {
    HMODULE               hMod;
    PFN_AvisGetConst      getConst;
    PFN_AvisGetType       getType;
    PFN_AvisGetStructSize getStructSize;
    PFN_AvisGetFieldInfo  getFieldInfo;
    PFN_AvisGetFunc       getFunc;
} HeaderModule;

typedef enum {
    VAR_INT = 0,
    VAR_STR,
    VAR_STRUCT,
    VAR_PTR
} VarKind;

typedef struct {
    char    name[MAX_NAME_LEN];
    VarKind kind;
    INT_PTR iVal;
    wchar_t sVal[MAX_STR_LEN];
    char    structType[MAX_NAME_LEN];
    BYTE*   structMem;
    size_t  structSize;
} Var;

typedef struct {
    int     id;
    char    name[MAX_NAME_LEN];
    void*   procPtr;
    void*   trackerSlotMem;
    int     startLine;
    int     endLine;
    wchar_t phpScript[MAX_PATH];
    int     active;
} TrackedWndProc;

typedef struct {
    void*   procPtr;
    HWND    hwnd;
    UINT    uMsg;
    WPARAM  wParam;
    LPARAM  lParam;
    LRESULT result;
} TrackedEvent;

typedef struct {
    char name[MAX_NAME_LEN];
    char params[MAX_ARGS][MAX_NAME_LEN];
    int  paramCount;
    int  startLine;
    int  endLine;
} ScriptFunc;

extern HMODULE        g_hEngineDll;
extern wchar_t        g_exeDir[MAX_PATH];
extern wchar_t        g_curScriptDir[MAX_PATH];
extern wchar_t        g_boundPhpScript[MAX_PATH];
extern wchar_t        g_macroList[MAX_STR_LEN];
extern char           g_lines[MAX_LINES][MAX_LINE_LEN];
extern int            g_lineCount;
extern int            g_curLineNum;
extern HeaderModule   g_headers[MAX_MODULES];
extern int            g_headerCount;
extern HMODULE        g_codeDlls[MAX_MODULES];
extern int            g_codeDllCount;
extern TrackedWndProc g_procs[MAX_PROCS];
extern int            g_procCount;
extern TrackedEvent   g_tracker[MAX_TRACKER];
extern int            g_trackerCount;
extern ScriptFunc     g_funcs[MAX_FUNCS];
extern int            g_funcCount;
extern volatile LONG  g_inTeardown;

/* String & Loader Helpers */
void    Trim(char* s);
void    StripQuotes(char* s);
void    ToWide(const char* src, wchar_t* dst, size_t maxChars);
int     EndsWithIgnoreCaseA(const char* str, const char* suffix);

void    AvisLoader_ResolveRootDir(const wchar_t* wOverrideDir);
void    AvisLoader_ResolvePathW(const wchar_t* wRelOrAbs, wchar_t* outFullPath, size_t maxChars);
int     AvisLoader_BootstrapAvisDll(void);
void    AvisLoader_EnsureDefaultHeaders(void);
int     AvisLoader_LoadHeaderDll(const wchar_t* dllName);
HMODULE AvisLoader_LoadCodeDll(const wchar_t* dllName);
FARPROC AvisLoader_ResolveExport(const char* funcName);
void    AvisLoader_BindMacroHotWire(void);
int     AvisLoader_ForwardToMacro4(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT* outRes);
void    AvisLoader_RunMacroList(void);
void    AvisLoader_UnloadAll(void);

/* Variables, Constants & Struct Memory */
int     QueryConst(const char* name, INT_PTR* outVal);
size_t  QueryStructSize(const char* sname);
int     QueryFieldInfo(const char* sname, const char* fname, const char** outType, size_t* outOffset, size_t* outSize);
Var*    FindVar(const char* name);
Var*    GetOrCreateVar(const char* name, VarKind kind);
void    SetVarInt(const char* name, INT_PTR val);
void    SetVarStr(const char* name, const wchar_t* val);
void    ClearAllVars(void);
INT_PTR ReadStructField(Var* v, const char* fieldPath, int addrOf);
void    WriteStructField(Var* v, const char* fieldPath, INT_PTR val, int isStr, const wchar_t* strVal);

/* Window Procedure Tracking */
void*   AvisProc_CreateTracked(const char* name, int startLine, int endLine, const wchar_t* phpScript);
void    AvisProc_FreeAll(void);
LRESULT CALLBACK AvisProc_MasterDispatch(int slotIdx, HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

/* Execution & Exports */
INT_PTR EvalExpr(const char* expr, wchar_t* outStr, int* isStr);
INT_PTR EvalStatementRHS(const char* rhs, wchar_t* outStr, int* isStr);
void    ExecuteBlock(int startLine, int endLine);
INT_PTR ExecutePhpAndEvalW(const wchar_t* phpScript, const char* payload, wchar_t* outStr, int* isStr);

AVIS_ENG_API int  AvisInit(const wchar_t* rootDir);
AVIS_ENG_API int  AvisRunFileW(const wchar_t* filePath);
AVIS_ENG_API int  AvisRunLineA(const char* line);
AVIS_ENG_API void AvisShutdown(void);
AVIS_ENG_API void CALLBACK AvisRunDllW(HWND hwnd, HINSTANCE hinst, LPSTR lpszCmdLine, int nCmdShow);




#endif /* AVIS_H */
