#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "avis_chm.h"

/* CLSID_ITStorage = {5D02926A-212E-11D0-9DF9-00A0C922E6EC} */
static const GUID CLSID_ITStorage = {
    0x5D02926A, 0x212E, 0x11D0, { 0x9D, 0xF9, 0x00, 0xA0, 0xC9, 0x22, 0xE6, 0xEC }
};

/* IID_ITStorage = {88CC31DE-27FD-11D0-9DF9-00A0C922E6EC} */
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

typedef struct ByteBuf {
    uint8_t* data;
    uint32_t len;
    uint32_t cap;
} ByteBuf;

typedef struct ChmContext {
    IITStorage* itStorage;
    IStorage*   rootStg;
    char        title[256];
    char        defaultTopic[256];
    ByteBuf     stringsBuf;
    ByteBuf     urlStrBuf;
    ByteBuf     urlTblBuf;
    ByteBuf     topicsBuf;
    uint32_t    topicCount;
} ChmContext;

static void BufInit(ByteBuf* b, uint32_t initialCap) {
    b->data = (uint8_t*)calloc(1, initialCap);
    b->len = 0;
    b->cap = initialCap;
}

static void BufAppend(ByteBuf* b, const void* src, uint32_t n) {
    if (!n) return;
    if (b->len + n > b->cap) {
        uint32_t nextCap = (b->cap + n) * 2;
        b->data = (uint8_t*)realloc(b->data, nextCap);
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

static void WideToAnsi(const wchar_t* w, char* out, int maxOut) {
    if (!w) { out[0] = 0; return; }
    WideCharToMultiByte(1252, 0, w, -1, out, maxOut, NULL, NULL);
}

__declspec(dllexport) int __stdcall AvisChm_IsReady(void) {
    return 1;
}

__declspec(dllexport) uint64_t __stdcall AvisChm_CreateW(const wchar_t* wChmPath, const wchar_t* wTitle, const wchar_t* wDefaultTopic) {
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
    ctx->itStorage = pITStg;
    ctx->rootStg = pRootStg;
    WideToAnsi(wTitle, ctx->title, sizeof(ctx->title));
    WideToAnsi(wDefaultTopic, ctx->defaultTopic, sizeof(ctx->defaultTopic));

    BufInit(&ctx->stringsBuf, 4096);
    BufInit(&ctx->urlStrBuf, 4096);
    BufInit(&ctx->urlTblBuf, 4096);
    BufInit(&ctx->topicsBuf, 4096);

    uint8_t zero = 0;
    BufAppend(&ctx->stringsBuf, &zero, 1);
    BufAppend(&ctx->urlStrBuf, &zero, 1);

    return (uint64_t)(uintptr_t)ctx;
}

__declspec(dllexport) int __stdcall AvisChm_AddRawStreamW(uint64_t hChm, const wchar_t* wStreamName, const void* data, uint32_t byteLen) {
    ChmContext* ctx = (ChmContext*)(uintptr_t)hChm;
    if (!ctx || !ctx->rootStg) return 0;
    return WriteStreamBytes(ctx->rootStg, wStreamName, data, byteLen);
}

__declspec(dllexport) int __stdcall AvisChm_AddTopicW(uint64_t hChm, const wchar_t* wFileName, const wchar_t* wTopicTitle, const void* data, uint32_t byteLen) {
    ChmContext* ctx = (ChmContext*)(uintptr_t)hChm;
    if (!ctx || !ctx->rootStg) return 0;

    if (!WriteStreamBytes(ctx->rootStg, wFileName, data, byteLen)) return 0;

    char fileAnsi[260];
    char titleAnsi[260];
    WideToAnsi(wFileName, fileAnsi, sizeof(fileAnsi));
    WideToAnsi(wTopicTitle, titleAnsi, sizeof(titleAnsi));

    uint32_t titleOff = AddString(&ctx->stringsBuf, titleAnsi);
    uint32_t urlTblOff = ctx->urlTblBuf.len;
    uint32_t urlStrOff = ctx->urlStrBuf.len;

    uint32_t zero2[2] = { 0, 0 };
    BufAppend(&ctx->urlStrBuf, zero2, 8);
    BufAppend(&ctx->urlStrBuf, "/", 1);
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

static void WriteSysRec(ByteBuf* sys, uint16_t code, const void* data, uint16_t len) {
    BufAppend(sys, &code, 2);
    BufAppend(sys, &len, 2);
    BufAppend(sys, data, len);
}

__declspec(dllexport) int __stdcall AvisChm_Commit(uint64_t hChm) {
    ChmContext* ctx = (ChmContext*)(uintptr_t)hChm;
    if (!ctx || !ctx->rootStg) return 0;

    ByteBuf sys;
    BufInit(&sys, 2048);
    uint32_t ver = 3;
    BufAppend(&sys, &ver, 4);

    WriteSysRec(&sys, 0, "avis_sdk.hhc", 13);
    WriteSysRec(&sys, 1, "avis_sdk.hhk", 13);
    WriteSysRec(&sys, 2, ctx->defaultTopic, (uint16_t)strlen(ctx->defaultTopic) + 1);
    WriteSysRec(&sys, 3, ctx->title, (uint16_t)strlen(ctx->title) + 1);

    uint32_t opts[8] = { 0x0409, 0, 0, 0, 0, 0, 0, 0 };
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    opts[5] = ft.dwLowDateTime;
    opts[6] = ft.dwHighDateTime;
    WriteSysRec(&sys, 4, opts, sizeof(opts));
    WriteSysRec(&sys, 9, "AVIS CHM Engine 1.0", 20);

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

    BufFree(&sys);
    BufFree(&ctx->stringsBuf);
    BufFree(&ctx->urlStrBuf);
    BufFree(&ctx->urlTblBuf);
    BufFree(&ctx->topicsBuf);
    free(ctx);
    return 1;
}
