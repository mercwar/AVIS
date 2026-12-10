#ifndef AVIS_DAO32_H
#define AVIS_DAO32_H

#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <objbase.h>
#include <oaidl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_DAO_WORKSPACES 16

typedef struct {
    int        inUse;
    wchar_t    name[64];
    wchar_t    dbPath[MAX_PATH];
    IDispatch* pWs;
    IDispatch* pDb;
} DaoWorkspaceSlot;

extern IDispatch*       g_pEngine;
extern DaoWorkspaceSlot g_slots[MAX_DAO_WORKSPACES];
extern int              g_activeSlot;

void    WriteResponse(HANDLE hOut, int ok, const char* utf8Text);
HRESULT InvokeDisp(IDispatch* pDisp, WORD flags, LPCOLESTR name, int argc, VARIANT* argv, VARIANT* outRes, EXCEPINFO* outEx);
void    FormatExcep(HRESULT hr, EXCEPINFO* ex, char* errBuf, size_t errCap);

int     DaoWs_FindSlot(const wchar_t* wName);
int     DaoWs_AllocSlot(const wchar_t* wName);
void    DaoWs_CloseSlot(int idx);
void    DaoWs_CloseAll(void);
int     DaoWs_OpenOrCreate(const wchar_t* wName, const wchar_t* wDbPath, int createMode, char* errBuf, size_t errCap);
int     DaoWs_HandleCommand(HANDLE hOut, const char* op, const wchar_t* wArg);

#endif /* AVIS_DAO32_H */
