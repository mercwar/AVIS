#ifndef AVIS_INTERNAL_H
#define AVIS_INTERNAL_H

#include "avis_php_redist.h"

/* Global state accessors (avis_state.c) */
HINSTANCE   Avis_GetInstance(void);
void        Avis_SetInstance(HINSTANCE hInst);
const wchar_t* Avis_GetExtDir(void);
void        Avis_InitExtDirFromModule(HINSTANCE hInst);

int         Avis_IsSapiStarted(void);
void        Avis_SetSapiStarted(int started);

const char* Avis_GetSessionPathUtf8(void);
void        Avis_SetSessionPathUtf8(const char* pathUtf8);

void        WriteCLogW(const wchar_t* text);
void        Avis_InitDllSearchPaths(void);
HRESULT     Avis_EnsureComSta(BOOL* pDidInitCom);
void        Avis_ReleaseComSta(BOOL didInitCom);

/* Cache & AVISBIN1 packaging (avis_cache.c) */
void        EnsureParentDirectoriesW(const wchar_t* fullFilePathW);
void        ClearCacheBinsRecursiveW(const wchar_t* dirW);
int         FindAnyBinRecursiveW(const wchar_t* dirW, wchar_t* outBinW);
int         PackageBinFileW(const wchar_t* srcScriptW, const wchar_t* cacheDirW, const wchar_t* rawCacheBinW, const wchar_t* outBinW);
int         UnpackBinToCacheW(const wchar_t* inBinW, wchar_t* outOrigScriptW);

/* CLI argument parsing (avis_cli.c) */
void        CleanPathArgumentW(wchar_t* str);
void        ParseCommandArgsW(LPWSTR cmdLine, int* outMode, wchar_t* outIn, wchar_t* outOut);

#endif /* AVIS_INTERNAL_H */