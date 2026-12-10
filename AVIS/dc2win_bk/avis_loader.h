#ifndef AVIS_LOADER_H
#define AVIS_LOADER_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "avis_root.h"

#ifndef MAX_MODULES
#define MAX_MODULES 64
#endif

extern HMODULE g_hEngineDll;
extern wchar_t g_exeDir[MAX_PATH];
extern wchar_t g_curScriptDir[MAX_PATH];

typedef struct {
    const wchar_t* dllPath;
    HMODULE        hMod;
    int            loaded;
} AvisFlashItem;

typedef struct {
    AvisFlashItem* items;
    int            count;
    int            flashed;
} AvisFlashObject;

int              AvisLoader_FlashAll(const wchar_t* wOverrideRoot);
HMODULE          AvisLoader_LoadDllW(const wchar_t* dllPath);
void             AvisLoader_ResolvePathW(const wchar_t* wRelOrAbs, wchar_t* outFullPath, size_t maxChars);
AvisFlashObject* AvisLoader_GetFlashObject(void);
FARPROC          AvisLoader_ResolveExport(const char* funcName);
void             AvisLoader_UnloadAll(void);

#endif /* AVIS_LOADER_H */
