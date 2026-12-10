#include "avis_dao32.h"

static const CLSID CLSID_DaoDBEngine36 = { 0x00000100, 0x0000, 0x0010, { 0x80, 0x00, 0x00, 0xAA, 0x00, 0x6D, 0x2E, 0xA4 } };
typedef HRESULT (STDAPICALLTYPE *PFN_DllGetClassObject)(REFCLSID rclsid, REFIID riid, LPVOID* ppv);

static HMODULE g_hDao    = NULL;
IDispatch*     g_pEngine = NULL;

void WriteResponse(HANDLE hOut, int ok, const char* utf8Text) {
    const char* msg = utf8Text ? utf8Text : "";
    int len = (int)strlen(msg);
    char hdr[64];
    int hlen = _snprintf_s(hdr, sizeof(hdr), _TRUNCATE, "%s|%d\n", ok ? "OK" : "ERR", len);
    DWORD w = 0;
    WriteFile(hOut, hdr, (DWORD)hlen, &w, NULL);
    if (len > 0) WriteFile(hOut, msg, (DWORD)len, &w, NULL);
}

static int InitDaoFromLocalDll(char* errBuf, size_t errCap) {
    if (g_pEngine) return 1;
    CoInitialize(NULL);

    wchar_t dir[MAX_PATH] = { 0 };
    GetModuleFileNameW(NULL, dir, MAX_PATH);
    wchar_t* slash = wcsrchr(dir, L'\\');
    if (slash) *slash = L'\0';

    wchar_t daoPath[MAX_PATH];
    _snwprintf_s(daoPath, MAX_PATH, _TRUNCATE, L"%s\\dao360.dll", dir);
    g_hDao = LoadLibraryExW(daoPath, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!g_hDao) g_hDao = LoadLibraryW(L"dao360.dll");
    if (!g_hDao) {
        _snprintf_s(errBuf, errCap, _TRUNCATE, "Failed loading dao360.dll (Win32 err %lu)", GetLastError());
        return 0;
    }

    PFN_DllGetClassObject pfnGetClass = (PFN_DllGetClassObject)GetProcAddress(g_hDao, "DllGetClassObject");
    if (!pfnGetClass) {
        _snprintf_s(errBuf, errCap, _TRUNCATE, "DllGetClassObject missing in dao360.dll");
        return 0;
    }

    IClassFactory* pCF = NULL;
    HRESULT hr = pfnGetClass(&CLSID_DaoDBEngine36, &IID_IClassFactory, (void**)&pCF);
    if (FAILED(hr) || !pCF) {
        hr = CoCreateInstance(&CLSID_DaoDBEngine36, NULL, CLSCTX_INPROC_SERVER, &IID_IDispatch, (void**)&g_pEngine);
        if (FAILED(hr) || !g_pEngine) {
            _snprintf_s(errBuf, errCap, _TRUNCATE, "DAO DBEngine.36 activation failed (0x%08lX)", hr);
            return 0;
        }
        return 1;
    }

    hr = IClassFactory_CreateInstance(pCF, NULL, &IID_IDispatch, (void**)&g_pEngine);
    IClassFactory_Release(pCF);
    if (FAILED(hr) || !g_pEngine) {
        _snprintf_s(errBuf, errCap, _TRUNCATE, "DBEngine CreateInstance failed (0x%08lX)", hr);
        return 0;
    }
    return 1;
}

HRESULT InvokeDisp(IDispatch* pDisp, WORD flags, LPCOLESTR name, int argc, VARIANT* argv, VARIANT* outRes, EXCEPINFO* outEx) {
    if (!pDisp) return E_POINTER;
    DISPID dispid = 0;
    LPOLESTR names[1] = { (LPOLESTR)name };
    HRESULT hr = IDispatch_GetIDsOfNames(pDisp, &IID_NULL, names, 1, LOCALE_USER_DEFAULT, &dispid);
    if (FAILED(hr)) return hr;

    DISPPARAMS dp = { argv, NULL, (UINT)argc, 0 };
    DISPID propPutId = DISPID_PROPERTYPUT;
    if (flags & (DISPATCH_PROPERTYPUT | DISPATCH_PROPERTYPUTREF)) {
        dp.cNamedArgs = 1;
        dp.rgdispidNamedArgs = &propPutId;
    }
    if (outRes) VariantInit(outRes);
    return IDispatch_Invoke(pDisp, dispid, &IID_NULL, LOCALE_USER_DEFAULT, flags, &dp, outRes, outEx, NULL);
}

void FormatExcep(HRESULT hr, EXCEPINFO* ex, char* errBuf, size_t errCap) {
    if (ex && ex->bstrDescription) {
        WideCharToMultiByte(CP_UTF8, 0, ex->bstrDescription, -1, errBuf, (int)errCap, NULL, NULL);
        SysFreeString(ex->bstrDescription);
        if (ex->bstrSource) SysFreeString(ex->bstrSource);
        if (ex->bstrHelpFile) SysFreeString(ex->bstrHelpFile);
    } else {
        _snprintf_s(errBuf, errCap, _TRUNCATE, "DAO COM error 0x%08lX", hr);
    }
}

int main(void) {
    HANDLE hIn  = GetStdHandle(STD_INPUT_HANDLE);
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);

    while (1) {
        char hdr[64] = { 0 };
        int pos = 0;
        while (pos < 63) {
            char ch = 0;
            DWORD rd = 0;
            if (!ReadFile(hIn, &ch, 1, &rd, NULL) || rd == 0) return 0;
            if (ch == '\n') break;
            hdr[pos++] = ch;
        }
        hdr[pos] = '\0';

        char* bar = strchr(hdr, '|');
        if (!bar) continue;
        *bar = '\0';
        int payloadLen = atoi(bar + 1);

        char* payload = (char*)calloc(1, (size_t)payloadLen + 1);
        int total = 0;
        while (total < payloadLen) {
            DWORD rd = 0;
            if (!ReadFile(hIn, payload + total, (DWORD)(payloadLen - total), &rd, NULL) || rd == 0) break;
            total += (int)rd;
        }
        payload[total] = '\0';

        if (strcmp(hdr, "QUIT") == 0) { free(payload); break; }

        char errBuf[512] = { 0 };
        if (!InitDaoFromLocalDll(errBuf, sizeof(errBuf))) {
            WriteResponse(hOut, 0, errBuf);
            free(payload);
            continue;
        }

        int wlen = MultiByteToWideChar(CP_UTF8, 0, payload, -1, NULL, 0);
        wchar_t* wArg = (wchar_t*)calloc((size_t)wlen + 1, sizeof(wchar_t));
        MultiByteToWideChar(CP_UTF8, 0, payload, -1, wArg, wlen);
        free(payload);

        if (DaoWs_HandleCommand(hOut, hdr, wArg)) {
            free(wArg);
            continue;
        }

        if (strcmp(hdr, "OPEN") == 0 || strcmp(hdr, "CREATE") == 0) {
            int createMode = (strcmp(hdr, "CREATE") == 0) ? 1 : 0;
            if (DaoWs_OpenOrCreate(L"default", wArg, createMode, errBuf, sizeof(errBuf))) WriteResponse(hOut, 1, "OK");
            else WriteResponse(hOut, 0, errBuf);
        } else if (strcmp(hdr, "EXEC") == 0) {
            if (g_activeSlot < 0 || !g_slots[g_activeSlot].pDb) {
                WriteResponse(hOut, 0, "No active database open.");
            } else {
                EXCEPINFO ex = { 0 };
                VARIANT arg;
                VariantInit(&arg);
                arg.vt = VT_BSTR; arg.bstrVal = SysAllocString(wArg);
                HRESULT hr = InvokeDisp(g_slots[g_activeSlot].pDb, DISPATCH_METHOD, L"Execute", 1, &arg, NULL, &ex);
                VariantClear(&arg);
                if (SUCCEEDED(hr)) WriteResponse(hOut, 1, "OK");
                else { FormatExcep(hr, &ex, errBuf, sizeof(errBuf)); WriteResponse(hOut, 0, errBuf); }
            }
        } else if (strcmp(hdr, "QUERY") == 0) {
            if (g_activeSlot < 0 || !g_slots[g_activeSlot].pDb) {
                WriteResponse(hOut, 0, "No active database open.");
            } else {
                EXCEPINFO ex = { 0 };
                VARIANT arg, rsVar;
                VariantInit(&arg);
                arg.vt = VT_BSTR; arg.bstrVal = SysAllocString(wArg);
                HRESULT hr = InvokeDisp(g_slots[g_activeSlot].pDb, DISPATCH_METHOD, L"OpenRecordset", 1, &arg, &rsVar, &ex);
                VariantClear(&arg);

                if (FAILED(hr) || rsVar.vt != VT_DISPATCH || !rsVar.pdispVal) {
                    FormatExcep(hr, &ex, errBuf, sizeof(errBuf));
                    WriteResponse(hOut, 0, errBuf);
                } else {
                    IDispatch* pRs = rsVar.pdispVal;
                    char* outRows = (char*)calloc(1, 65536);
                    size_t used = 0;

                    while (1) {
                        VARIANT eofVar;
                        if (FAILED(InvokeDisp(pRs, DISPATCH_PROPERTYGET, L"EOF", 0, NULL, &eofVar, NULL))) break;
                        if (eofVar.vt == VT_BOOL && eofVar.boolVal == VARIANT_TRUE) break;

                        VARIANT fldsVar;
                        if (SUCCEEDED(InvokeDisp(pRs, DISPATCH_PROPERTYGET, L"Fields", 0, NULL, &fldsVar, NULL)) &&
                            fldsVar.vt == VT_DISPATCH && fldsVar.pdispVal) {
                            IDispatch* pFlds = fldsVar.pdispVal;
                            VARIANT cntVar;
                            int count = 0;
                            if (SUCCEEDED(InvokeDisp(pFlds, DISPATCH_PROPERTYGET, L"Count", 0, NULL, &cntVar, NULL))) {
                                VariantChangeType(&cntVar, &cntVar, 0, VT_I4);
                                count = cntVar.lVal;
                            }
                            for (int c = 0; c < count; c++) {
                                VARIANT idx, fldVar;
                                VariantInit(&idx); idx.vt = VT_I4; idx.lVal = c;
                                if (SUCCEEDED(InvokeDisp(pFlds, DISPATCH_PROPERTYGET, L"Item", 1, &idx, &fldVar, NULL)) &&
                                    fldVar.vt == VT_DISPATCH && fldVar.pdispVal) {
                                    VARIANT valVar;
                                    if (SUCCEEDED(InvokeDisp(fldVar.pdispVal, DISPATCH_PROPERTYGET, L"Value", 0, NULL, &valVar, NULL))) {
                                        if (SUCCEEDED(VariantChangeType(&valVar, &valVar, 0, VT_BSTR)) && valVar.bstrVal) {
                                            char cellUtf8[1024] = { 0 };
                                            WideCharToMultiByte(CP_UTF8, 0, valVar.bstrVal, -1, cellUtf8, sizeof(cellUtf8), NULL, NULL);
                                            used += (size_t)_snprintf_s(outRows + used, 65536 - used, _TRUNCATE, "%s%s", (c > 0 ? "\t" : ""), cellUtf8);
                                        }
                                        VariantClear(&valVar);
                                    }
                                    IDispatch_Release(fldVar.pdispVal);
                                }
                            }
                            used += (size_t)_snprintf_s(outRows + used, 65536 - used, _TRUNCATE, "\n");
                            IDispatch_Release(pFlds);
                        }
                        if (FAILED(InvokeDisp(pRs, DISPATCH_METHOD, L"MoveNext", 0, NULL, NULL, NULL))) break;
                    }
                    InvokeDisp(pRs, DISPATCH_METHOD, L"Close", 0, NULL, NULL, NULL);
                    IDispatch_Release(pRs);
                    WriteResponse(hOut, 1, outRows);
                    free(outRows);
                }
            }
        }

        free(wArg);
    }

    DaoWs_CloseAll();
    if (g_pEngine) IDispatch_Release(g_pEngine);
    if (g_hDao) FreeLibrary(g_hDao);
    CoUninitialize();
    return 0;
}
