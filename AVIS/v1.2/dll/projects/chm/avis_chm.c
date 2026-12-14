#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "avis_chm.h"

/* Built-in Windows InfoTech Storage COM GUIDs (itss.dll) */
static const GUID CLSID_ITStorage = {
    0x5D02926A, 0x212E, 0x11D0, { 0x9D, 0xF9, 0x00, 0xA0, 0xC9, 0x22, 0xE6, 0xEC }
};

static const GUID IID_ITStorage = {
    0x88CC31DE, 0x27FD, 0x11D0, { 0x9D, 0xF9, 0x00, 0xA0, 0xC9, 0x22, 0xE6, 0xEC }
};

typedef struct IITStorage IITStorage;
typedef struct IITStorageVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IITStorage* This, REFIID riid, void** ppvObject);
    ULONG   (STDMETHODCALLTYPE *AddRef)(IITStorage* This);
    ULONG   (STDMETHODCALLTYPE *Release)(IITStorage* This);
    HRESULT (STDMETHODCALLTYPE *StgCreateDocfile)(IITStorage* This, const WCHAR* pwcsName, DWORD grfMode, DWORD reserved, IStorage** ppstgOpen);
    HRESULT (STDMETHODCALLTYPE *StgCreateDocfileOnILockBytes)(IITStorage* This, ILockBytes* plkbyt, DWORD grfMode, DWORD reserved, IStorage** ppstgOpen);
    HRESULT (STDMETHODCALLTYPE *StgIsStorageFile)(IITStorage* This, const WCHAR* pwcsName);
    HRESULT (STDMETHODCALLTYPE *StgIsStorageILockBytes)(IITStorage* This, ILockBytes* plkbyt);
    HRESULT (STDMETHODCALLTYPE *StgOpenStorage)(IITStorage* This, const WCHAR* pwcsName, IStorage* pstgPriority, DWORD grfMode, SNB snbExclude, DWORD reserved, IStorage** ppstgOpen);
    HRESULT (STDMETHODCALLTYPE *StgOpenStorageOnILockBytes)(IITStorage* This, ILockBytes* plkbyt, IStorage* pstgPriority, DWORD grfMode, SNB snbExclude, DWORD reserved, IStorage** ppstgOpen);
    HRESULT (STDMETHODCALLTYPE *SetControlData)(IITStorage* This, void* pControlData);
    HRESULT (STDMETHODCALLTYPE *DefaultControlData)(IITStorage* This, void** ppControlData);
    HRESULT (STDMETHODCALLTYPE *Compact)(IITStorage* This, const WCHAR* pwcsName, int iLevel);
} IITStorageVtbl;

struct IITStorage {
    IITStorageVtbl* lpVtbl;
};

/* Optional AVIS host exports resolved dynamically */
typedef char* (__stdcall *PFN_AvisFio_ReadAllUtf8W)(const wchar_t* wFilePath, uint32_t* outBytes);
typedef void  (__stdcall *PFN_AvisFio_FreeBuffer)(void* ptr);
typedef int   (__stdcall *PFN_AvisTracker_RegisterId64)(uint64_t key, void* ptr);
typedef void  (__stdcall *PFN_AvisTracker_UnregisterId64)(uint64_t key);

static PFN_AvisFio_ReadAllUtf8W       pfnFioReadAll = NULL;
static PFN_AvisFio_FreeBuffer         pfnFioFree = NULL;
static PFN_AvisTracker_RegisterId64   pfnTrkReg = NULL;
static PFN_AvisTracker_UnregisterId64 pfnTrkUnreg = NULL;

typedef struct ByteBuf {
    uint8_t* data;
    uint32_t len;
    uint32_t cap;
} ByteBuf;

typedef struct ChmContext {
    IITStorage* itStorage;
    IStorage*   rootStg;
    char        title[260];
    char        defaultTopic[260];
    char        hhcName[260];
    char        hhkName[260];
    uint32_t    lcid;
    ByteBuf     stringsBuf;
    ByteBuf     urlStrBuf;
    ByteBuf     urlTblBuf;
    ByteBuf     topicsBuf;
    uint32_t    topicCount;
} ChmContext;

static void ResolveAvisHosts(void) {
    HMODULE hFio = GetModuleHandleW(L"avis_fio.dll");
    if (hFio) {
        pfnFioReadAll = (PFN_AvisFio_ReadAllUtf8W)GetProcAddress(hFio, "AvisFio_ReadAllUtf8W");
        pfnFioFree    = (PFN_AvisFio_FreeBuffer)GetProcAddress(hFio, "AvisFio_FreeBuffer");
    }
    HMODULE hTrk = GetModuleHandleW(L"avis_tracker.dll");
    if (hTrk) {
        pfnTrkReg   = (PFN_AvisTracker_RegisterId64)GetProcAddress(hTrk, "AvisTracker_RegisterId64");
        pfnTrkUnreg = (PFN_AvisTracker_UnregisterId64)GetProcAddress(hTrk, "AvisTracker_UnregisterId64");
    }
}

static void BufInit(ByteBuf* b, uint32_t initialCap) {
    b->data = (uint8_t*)calloc(1, initialCap);
    b->len = 0;
    b->cap = initialCap;
}

static void BufAppend(ByteBuf* b, const void* src, uint32_t n) {
    if (!n) return;
    if (b->len + n > b->cap) {
        uint32_t nextCap = (b->cap + n) * 2;
        uint8_t* grown = (uint8_t*)realloc(b->data, nextCap);
        if (!grown) return;
        b->data = grown;
        b->cap = nextCap;
    }
    memcpy(b->data + b->len, src, n);
    b->len += n;
}

static void BufFree(ByteBuf* b) {
    if (b->data) free(b->data);
    b->data = NULL;
    b->len = b->cap = 0;
}

static uint32_t AddString(ByteBuf* stringsBuf, const char* str) {
    if (!str || !str[0]) return 0;
    uint32_t pos = stringsBuf->len;
    BufAppend(stringsBuf, str, (uint32_t)strlen(str) + 1);
    return pos;
}

static void WideToAnsi(const wchar_t* w, char* out, int maxOut) {
    if (!w || !w[0]) { out[0] = 0; return; }
    WideCharToMultiByte(1252, 0, w, -1, out, maxOut, NULL, NULL);
}

static void AnsiToWide(const char* a, wchar_t* out, int maxOut) {
    if (!a || !a[0]) { out[0] = 0; return; }
    MultiByteToWideChar(1252, 0, a, -1, out, maxOut);
}

static uint8_t* ReadFileBytes(const wchar_t* wPath, uint32_t* outLen, int* usedAvisFio) {
    *outLen = 0;
    *usedAvisFio = 0;

    if (pfnFioReadAll && pfnFioFree) {
        char* p = pfnFioReadAll(wPath, outLen);
        if (p) {
            *usedAvisFio = 1;
            return (uint8_t*)p;
        }
    }

    HANDLE hFile = CreateFileW(wPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) return NULL;

    LARGE_INTEGER sz;
    if (!GetFileSizeEx(hFile, &sz) || sz.QuadPart > 0x7FFFFFFF) {
        CloseHandle(hFile);
        return NULL;
    }

    uint32_t len = (uint32_t)sz.QuadPart;
    uint8_t* buf = (uint8_t*)malloc(len + 1);
    if (!buf) {
        CloseHandle(hFile);
        return NULL;
    }

    DWORD readBytes = 0;
    if (len > 0 && !ReadFile(hFile, buf, len, &readBytes, NULL)) {
        free(buf);
        CloseHandle(hFile);
        return NULL;
    }
    buf[readBytes] = 0;
    *outLen = readBytes;
    CloseHandle(hFile);
    return buf;
}

static void FreeFileBytes(uint8_t* ptr, int usedAvisFio) {
    if (!ptr) return;
    if (usedAvisFio && pfnFioFree) pfnFioFree(ptr);
    else free(ptr);
}

static int WriteStreamBytes(IStorage* stg, const wchar_t* name, const void* data, uint32_t len) {
    IStream* stm = NULL;
    HRESULT hr = stg->lpVtbl->CreateStream(
        stg, name, STGM_CREATE | STGM_WRITE | STGM_SHARE_EXCLUSIVE, 0, 0, &stm
    );
    if (FAILED(hr) || !stm) return 0;

    if (len > 0 && data) {
        ULONG written = 0;
        hr = stm->lpVtbl->Write(stm, data, len, &written);
        if (FAILED(hr) || written != len) {
            stm->lpVtbl->Release(stm);
            return 0;
        }
    }
    stm->lpVtbl->Commit(stm, STGC_DEFAULT);
    stm->lpVtbl->Release(stm);
    return 1;
}

static void WriteSysRec(ByteBuf* sys, uint16_t code, const void* data, uint16_t len) {
    BufAppend(sys, &code, 2);
    BufAppend(sys, &len, 2);
    BufAppend(sys, data, len);
}

static void ExtractHtmlTitle(const uint8_t* html, uint32_t len, char* outTitle, int maxOut) {
    outTitle[0] = 0;
    if (!html || len == 0) return;

    const char* s = (const char*)html;
    const char* p = s;
    const char* end = s + len;

    while (p < end - 7) {
        if (_strnicmp(p, "<title>", 7) == 0) {
            p += 7;
            const char* closeTag = p;
            while (closeTag < end - 8 && _strnicmp(closeTag, "</title>", 8) != 0) {
                closeTag++;
            }
            int copyLen = (int)(closeTag - p);
            if (copyLen >= maxOut) copyLen = maxOut - 1;
            if (copyLen > 0) {
                memcpy(outTitle, p, copyLen);
                outTitle[copyLen] = 0;
            }
            return;
        }
        p++;
    }
}

static void TrimLine(char* line) {
    size_t n = strlen(line);
    while (n > 0 && (line[n - 1] == '\r' || line[n - 1] == '\n' || line[n - 1] == ' ' || line[n - 1] == '\t')) {
        line[--n] = 0;
    }
    char* start = line;
    while (*start == ' ' || *start == '\t') start++;
    if (start != line) memmove(line, start, strlen(start) + 1);
}

__declspec(dllexport) int __stdcall AvisChm_IsReady(void) {
    ResolveAvisHosts();
    return 1;
}

__declspec(dllexport) AVIS_CHM_HANDLE __stdcall AvisChm_CreateW(
    const AVIS_WCHAR* wChmPath,
    const AVIS_WCHAR* wTitle,
    const AVIS_WCHAR* wDefaultTopic,
    const AVIS_WCHAR* wHhcName,
    const AVIS_WCHAR* wHhkName)
{
    if (!wChmPath || !wChmPath[0]) return 0;
    ResolveAvisHosts();
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);

    IITStorage* pITStg = NULL;
    HRESULT hr = CoCreateInstance(&CLSID_ITStorage, NULL, CLSCTX_INPROC_SERVER, &IID_ITStorage, (void**)&pITStg);
    if (FAILED(hr) || !pITStg) return 0;

    IStorage* pRootStg = NULL;
    hr = pITStg->lpVtbl->StgCreateDocfile(
        pITStg, wChmPath, STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE, 0, &pRootStg
    );
    if (FAILED(hr) || !pRootStg) {
        pITStg->lpVtbl->Release(pITStg);
        return 0;
    }

    ChmContext* ctx = (ChmContext*)calloc(1, sizeof(ChmContext));
    if (!ctx) {
        pRootStg->lpVtbl->Release(pRootStg);
        pITStg->lpVtbl->Release(pITStg);
        return 0;
    }

    ctx->itStorage = pITStg;
    ctx->rootStg = pRootStg;
    ctx->lcid = 0x0409;
    WideToAnsi(wTitle, ctx->title, sizeof(ctx->title));
    WideToAnsi(wDefaultTopic, ctx->defaultTopic, sizeof(ctx->defaultTopic));
    WideToAnsi(wHhcName, ctx->hhcName, sizeof(ctx->hhcName));
    WideToAnsi(wHhkName, ctx->hhkName, sizeof(ctx->hhkName));

    BufInit(&ctx->stringsBuf, 4096);
    BufInit(&ctx->urlStrBuf, 4096);
    BufInit(&ctx->urlTblBuf, 4096);
    BufInit(&ctx->topicsBuf, 4096);

    uint8_t zero = 0;
    BufAppend(&ctx->stringsBuf, &zero, 1);
    BufAppend(&ctx->urlStrBuf, &zero, 1);

    if (pfnTrkReg) pfnTrkReg(AVIS_CHM_STATE_KEY, ctx);
    return (AVIS_CHM_HANDLE)(uintptr_t)ctx;
}

__declspec(dllexport) int __stdcall AvisChm_AddStreamW(AVIS_CHM_HANDLE hChm, const AVIS_WCHAR* wStreamName, const void* data, uint32_t byteLen) {
    ChmContext* ctx = (ChmContext*)(uintptr_t)hChm;
    if (!ctx || !ctx->rootStg || !wStreamName) return 0;
    return WriteStreamBytes(ctx->rootStg, wStreamName, data, byteLen);
}

__declspec(dllexport) int __stdcall AvisChm_AddTopicW(
    AVIS_CHM_HANDLE hChm,
    const AVIS_WCHAR* wStreamName,
    const AVIS_WCHAR* wTopicTitle,
    const void* data,
    uint32_t byteLen)
{
    ChmContext* ctx = (ChmContext*)(uintptr_t)hChm;
    if (!ctx || !ctx->rootStg || !wStreamName) return 0;

    if (!WriteStreamBytes(ctx->rootStg, wStreamName, data, byteLen)) return 0;

    char fileAnsi[260];
    char titleAnsi[260];
    WideToAnsi(wStreamName, fileAnsi, sizeof(fileAnsi));
    WideToAnsi(wTopicTitle, titleAnsi, sizeof(titleAnsi));

    if (!titleAnsi[0]) {
        ExtractHtmlTitle((const uint8_t*)data, byteLen, titleAnsi, sizeof(titleAnsi));
    }

    uint32_t titleOff = AddString(&ctx->stringsBuf, titleAnsi);
    uint32_t urlTblOff = ctx->urlTblBuf.len;
    uint32_t urlStrOff = ctx->urlStrBuf.len;

    uint32_t zero2[2] = { 0, 0 };
    BufAppend(&ctx->urlStrBuf, zero2, 8);
    if (fileAnsi[0] != '/') BufAppend(&ctx->urlStrBuf, "/", 1);
    BufAppend(&ctx->urlStrBuf, fileAnsi, (uint32_t)strlen(fileAnsi) + 1);

    uint32_t tblRec[3] = { 0, ctx->topicCount, urlStrOff };
    BufAppend(&ctx->urlTblBuf, tblRec, sizeof(tblRec));

    uint32_t topRec[3] = { urlTblOff, titleOff, urlTblOff };
    uint16_t flags[2] = { 6, 0 };
    BufAppend(&ctx->topicsBuf, topRec, sizeof(topRec));
    BufAppend(&ctx->topicsBuf, flags, sizeof(flags));

    ctx->topicCount++;
    return 1;
}

__declspec(dllexport) int __stdcall AvisChm_AddFileW(
    AVIS_CHM_HANDLE hChm,
    const AVIS_WCHAR* wStreamName,
    const AVIS_WCHAR* wDiskFilePath,
    const AVIS_WCHAR* wTopicTitle)
{
    uint32_t len = 0;
    int usedFio = 0;
    uint8_t* bytes = ReadFileBytes(wDiskFilePath, &len, &usedFio);
    if (!bytes) return 0;

    int ok = AvisChm_AddTopicW(hChm, wStreamName, wTopicTitle, bytes, len);
    FreeFileBytes(bytes, usedFio);
    return ok;
}

__declspec(dllexport) int __stdcall AvisChm_Commit(AVIS_CHM_HANDLE hChm) {
    ChmContext* ctx = (ChmContext*)(uintptr_t)hChm;
    if (!ctx || !ctx->rootStg) return 0;

    ByteBuf sys;
    BufInit(&sys, 2048);
    uint32_t ver = 3;
    BufAppend(&sys, &ver, 4);

    if (ctx->hhcName[0])      WriteSysRec(&sys, 0, ctx->hhcName, (uint16_t)strlen(ctx->hhcName) + 1);
    if (ctx->hhkName[0])      WriteSysRec(&sys, 1, ctx->hhkName, (uint16_t)strlen(ctx->hhkName) + 1);
    if (ctx->defaultTopic[0]) WriteSysRec(&sys, 2, ctx->defaultTopic, (uint16_t)strlen(ctx->defaultTopic) + 1);
    if (ctx->title[0])        WriteSysRec(&sys, 3, ctx->title, (uint16_t)strlen(ctx->title) + 1);

    uint32_t opts[8] = { ctx->lcid, 0, 0, 0, 0, 0, 0, 0 };
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    opts[5] = ft.dwLowDateTime;
    opts[6] = ft.dwHighDateTime;
    WriteSysRec(&sys, 4, opts, sizeof(opts));
    WriteSysRec(&sys, 9, "AVIS CHM Compiler 1.0", 22);

    uint8_t idxHdr[4096];
    memset(idxHdr, 0xFF, sizeof(idxHdr));
    memcpy(idxHdr, "T#SM", 4);
    *(uint32_t*)(idxHdr + 4)  = 0;
    *(uint32_t*)(idxHdr + 8)  = 1;
    *(uint32_t*)(idxHdr + 12) = ctx->topicCount;
    *(uint32_t*)(idxHdr + 16) = 0;
    *(uint32_t*)(idxHdr + 24) = 0;
    *(uint32_t*)(idxHdr + 28) = 0;

    uint32_t ivb = 4;

    WriteStreamBytes(ctx->rootStg, L"#SYSTEM", sys.data, sys.len);
    WriteStreamBytes(ctx->rootStg, L"#STRINGS", ctx->stringsBuf.data, ctx->stringsBuf.len);
    WriteStreamBytes(ctx->rootStg, L"#TOPICS", ctx->topicsBuf.data, ctx->topicsBuf.len);
    WriteStreamBytes(ctx->rootStg, L"#URLSTR", ctx->urlStrBuf.data, ctx->urlStrBuf.len);
    WriteStreamBytes(ctx->rootStg, L"#URLTBL", ctx->urlTblBuf.data, ctx->urlTblBuf.len);
    WriteStreamBytes(ctx->rootStg, L"#IDXHDR", idxHdr, sizeof(idxHdr));
    WriteStreamBytes(ctx->rootStg, L"#IVB", &ivb, sizeof(ivb));

    ctx->rootStg->lpVtbl->Commit(ctx->rootStg, STGC_DEFAULT);
    ctx->rootStg->lpVtbl->Release(ctx->rootStg);
    ctx->itStorage->lpVtbl->Release(ctx->itStorage);

    if (pfnTrkUnreg) pfnTrkUnreg(AVIS_CHM_STATE_KEY);

    BufFree(&sys);
    BufFree(&ctx->stringsBuf);
    BufFree(&ctx->urlStrBuf);
    BufFree(&ctx->urlTblBuf);
    BufFree(&ctx->topicsBuf);
    free(ctx);
    return 1;
}

__declspec(dllexport) int __stdcall AvisChm_CompileHhpW(const AVIS_WCHAR* wHhpPath, const AVIS_WCHAR* wOutChmPath) {
    if (!wHhpPath || !wHhpPath[0]) return 0;

    uint32_t hhpLen = 0;
    int usedFio = 0;
    uint8_t* hhpRaw = ReadFileBytes(wHhpPath, &hhpLen, &usedFio);
    if (!hhpRaw) return 0;

    wchar_t baseDir[MAX_PATH];
    wcscpy_s(baseDir, MAX_PATH, wHhpPath);
    wchar_t* slash = wcsrchr(baseDir, L'\\');
    if (!slash) slash = wcsrchr(baseDir, L'/');
    if (slash) *(slash + 1) = 0;
    else baseDir[0] = 0;

    char compiledFile[MAX_PATH] = { 0 };
    char contentsFile[MAX_PATH] = { 0 };
    char indexFile[MAX_PATH]    = { 0 };
    char defaultTopic[MAX_PATH] = { 0 };
    char title[260]             = { 0 };
    uint32_t lcid = 0x0409;

    /* Pass 1: Read [OPTIONS] */
    char* copy1 = _strdup((const char*)hhpRaw);
    int section = 0; /* 1 = OPTIONS, 2 = FILES */
    char* ctxTok = NULL;
    char* line = strtok_s(copy1, "\n", &ctxTok);
    while (line) {
        TrimLine(line);
        if (line[0] == '[' ) {
            if (_stricmp(line, "[OPTIONS]") == 0) section = 1;
            else if (_stricmp(line, "[FILES]") == 0) section = 2;
            else section = 0;
        } else if (section == 1 && line[0] != 0 && line[0] != ';') {
            char* eq = strchr(line, '=');
            if (eq) {
                *eq = 0;
                char* key = line;
                char* val = eq + 1;
                TrimLine(key);
                TrimLine(val);
                if (_stricmp(key, "Compiled file") == 0) strcpy_s(compiledFile, MAX_PATH, val);
                else if (_stricmp(key, "Contents file") == 0) strcpy_s(contentsFile, MAX_PATH, val);
                else if (_stricmp(key, "Index file") == 0) strcpy_s(indexFile, MAX_PATH, val);
                else if (_stricmp(key, "Default topic") == 0) strcpy_s(defaultTopic, MAX_PATH, val);
                else if (_stricmp(key, "Title") == 0) strcpy_s(title, sizeof(title), val);
                else if (_stricmp(key, "Language") == 0) lcid = (uint32_t)strtoul(val, NULL, 0);
            }
        }
        line = strtok_s(NULL, "\n", &ctxTok);
    }
    free(copy1);

    wchar_t wFinalOut[MAX_PATH];
    if (wOutChmPath && wOutChmPath[0]) {
        wcscpy_s(wFinalOut, MAX_PATH, wOutChmPath);
    } else if (compiledFile[0]) {
        wchar_t wComp[MAX_PATH];
        AnsiToWide(compiledFile, wComp, MAX_PATH);
        if (wcschr(wComp, L':') || wComp[0] == L'\\') wcscpy_s(wFinalOut, MAX_PATH, wComp);
        else swprintf_s(wFinalOut, MAX_PATH, L"%s%s", baseDir, wComp);
    } else {
        FreeFileBytes(hhpRaw, usedFio);
        return 0;
    }

    wchar_t wTitle[260], wDef[MAX_PATH], wHhc[MAX_PATH], wHhk[MAX_PATH];
    AnsiToWide(title, wTitle, 260);
    AnsiToWide(defaultTopic, wDef, MAX_PATH);
    AnsiToWide(contentsFile, wHhc, MAX_PATH);
    AnsiToWide(indexFile, wHhk, MAX_PATH);

    AVIS_CHM_HANDLE hChm = AvisChm_CreateW(wFinalOut, wTitle, wDef, wHhc, wHhk);
    if (!hChm) {
        FreeFileBytes(hhpRaw, usedFio);
        return 0;
    }
    ((ChmContext*)(uintptr_t)hChm)->lcid = lcid;

    /* Add .hhc and .hhk raw streams if specified */
    if (wHhc[0]) {
        wchar_t wHhcPath[MAX_PATH];
        swprintf_s(wHhcPath, MAX_PATH, L"%s%s", baseDir, wHhc);
        uint32_t bLen = 0; int fUsed = 0;
        uint8_t* bData = ReadFileBytes(wHhcPath, &bLen, &fUsed);
        if (bData) {
            AvisChm_AddStreamW(hChm, wHhc, bData, bLen);
            FreeFileBytes(bData, fUsed);
        }
    }
    if (wHhk[0]) {
        wchar_t wHhkPath[MAX_PATH];
        swprintf_s(wHhkPath, MAX_PATH, L"%s%s", baseDir, wHhk);
        uint32_t bLen = 0; int fUsed = 0;
        uint8_t* bData = ReadFileBytes(wHhkPath, &bLen, &fUsed);
        if (bData) {
            AvisChm_AddStreamW(hChm, wHhk, bData, bLen);
            FreeFileBytes(bData, fUsed);
        }
    }

    /* Pass 2: Add all files listed under [FILES] */
    char* copy2 = _strdup((const char*)hhpRaw);
    section = 0;
    ctxTok = NULL;
    line = strtok_s(copy2, "\n", &ctxTok);
    while (line) {
        TrimLine(line);
        if (line[0] == '[') {
            section = (_stricmp(line, "[FILES]") == 0) ? 2 : 0;
        } else if (section == 2 && line[0] != 0 && line[0] != ';') {
            wchar_t wRel[MAX_PATH], wFull[MAX_PATH];
            AnsiToWide(line, wRel, MAX_PATH);
            swprintf_s(wFull, MAX_PATH, L"%s%s", baseDir, wRel);
            AvisChm_AddFileW(hChm, wRel, wFull, NULL);
        }
        line = strtok_s(NULL, "\n", &ctxTok);
    }
    free(copy2);
    FreeFileBytes(hhpRaw, usedFio);

    return AvisChm_Commit(hChm);
}
