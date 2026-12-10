#include "avis_dao32.h"

DaoWorkspaceSlot g_slots[MAX_DAO_WORKSPACES];
int              g_activeSlot = -1;

int DaoWs_FindSlot(const wchar_t* wName) {
    if (!wName || !wName[0]) return -1;
    for (int i = 0; i < MAX_DAO_WORKSPACES; i++) {
        if (g_slots[i].inUse && _wcsicmp(g_slots[i].name, wName) == 0) return i;
    }
    return -1;
}

int DaoWs_AllocSlot(const wchar_t* wName) {
    int existing = DaoWs_FindSlot(wName);
    if (existing >= 0) {
        DaoWs_CloseSlot(existing);
        return existing;
    }
    for (int i = 0; i < MAX_DAO_WORKSPACES; i++) {
        if (!g_slots[i].inUse) return i;
    }
    return -1;
}

void DaoWs_CloseSlot(int idx) {
    if (idx < 0 || idx >= MAX_DAO_WORKSPACES || !g_slots[idx].inUse) return;
    if (g_slots[idx].pDb) {
        InvokeDisp(g_slots[idx].pDb, DISPATCH_METHOD, L"Close", 0, NULL, NULL, NULL);
        IDispatch_Release(g_slots[idx].pDb);
        g_slots[idx].pDb = NULL;
    }
    if (g_slots[idx].pWs) {
        InvokeDisp(g_slots[idx].pWs, DISPATCH_METHOD, L"Close", 0, NULL, NULL, NULL);
        IDispatch_Release(g_slots[idx].pWs);
        g_slots[idx].pWs = NULL;
    }
    g_slots[idx].inUse = 0;
    g_slots[idx].name[0] = L'\0';
    g_slots[idx].dbPath[0] = L'\0';
    if (g_activeSlot == idx) {
        g_activeSlot = -1;
        for (int i = 0; i < MAX_DAO_WORKSPACES; i++) {
            if (g_slots[i].inUse) { g_activeSlot = i; break; }
        }
    }
}

void DaoWs_CloseAll(void) {
    for (int i = 0; i < MAX_DAO_WORKSPACES; i++) DaoWs_CloseSlot(i);
    g_activeSlot = -1;
}

int DaoWs_OpenOrCreate(const wchar_t* wName, const wchar_t* wDbPath, int createMode, char* errBuf, size_t errCap) {
    int slot = DaoWs_AllocSlot(wName);
    if (slot < 0) {
        _snprintf_s(errBuf, errCap, _TRUNCATE, "Maximum %d concurrent workspaces reached.", MAX_DAO_WORKSPACES);
        return 0;
    }

    EXCEPINFO ex = { 0 };
    VARIANT wsArgs[3], wsRes;
    VariantInit(&wsArgs[0]); VariantInit(&wsArgs[1]); VariantInit(&wsArgs[2]);
    wsArgs[2].vt = VT_BSTR; wsArgs[2].bstrVal = SysAllocString(wName);
    wsArgs[1].vt = VT_BSTR; wsArgs[1].bstrVal = SysAllocString(L"admin");
    wsArgs[0].vt = VT_BSTR; wsArgs[0].bstrVal = SysAllocString(L"");
    HRESULT hr = InvokeDisp(g_pEngine, DISPATCH_METHOD, L"CreateWorkspace", 3, wsArgs, &wsRes, &ex);
    VariantClear(&wsArgs[0]); VariantClear(&wsArgs[1]); VariantClear(&wsArgs[2]);

    IDispatch* pWs = NULL;
    if (SUCCEEDED(hr) && wsRes.vt == VT_DISPATCH && wsRes.pdispVal) {
        pWs = wsRes.pdispVal;
    } else {
        VARIANT wssVar, idx0;
        VariantInit(&idx0); idx0.vt = VT_I4; idx0.lVal = 0;
        if (SUCCEEDED(InvokeDisp(g_pEngine, DISPATCH_PROPERTYGET, L"Workspaces", 0, NULL, &wssVar, NULL)) &&
            wssVar.vt == VT_DISPATCH && wssVar.pdispVal) {
            VARIANT defWs;
            if (SUCCEEDED(InvokeDisp(wssVar.pdispVal, DISPATCH_PROPERTYGET, L"Item", 1, &idx0, &defWs, NULL)) &&
                defWs.vt == VT_DISPATCH && defWs.pdispVal) {
                pWs = defWs.pdispVal;
            }
            IDispatch_Release(wssVar.pdispVal);
        }
    }

    if (!pWs) {
        FormatExcep(hr, &ex, errBuf, errCap);
        return 0;
    }

    VARIANT dbRes;
    memset(&ex, 0, sizeof(ex));
    if (createMode) {
        VARIANT args[2];
        VariantInit(&args[0]); VariantInit(&args[1]);
        args[1].vt = VT_BSTR; args[1].bstrVal = SysAllocString(wDbPath);
        args[0].vt = VT_BSTR; args[0].bstrVal = SysAllocString(L";LANGID=0x0409;CP=1252;COUNTRY=0");
        hr = InvokeDisp(pWs, DISPATCH_METHOD, L"CreateDatabase", 2, args, &dbRes, &ex);
        VariantClear(&args[0]); VariantClear(&args[1]);
    } else {
        VARIANT arg;
        VariantInit(&arg);
        arg.vt = VT_BSTR; arg.bstrVal = SysAllocString(wDbPath);
        hr = InvokeDisp(pWs, DISPATCH_METHOD, L"OpenDatabase", 1, &arg, &dbRes, &ex);
        VariantClear(&arg);
    }

    if (FAILED(hr) || dbRes.vt != VT_DISPATCH || !dbRes.pdispVal) {
        FormatExcep(hr, &ex, errBuf, errCap);
        IDispatch_Release(pWs);
        return 0;
    }

    g_slots[slot].inUse = 1;
    wcsncpy_s(g_slots[slot].name, 64, wName, _TRUNCATE);
    wcsncpy_s(g_slots[slot].dbPath, MAX_PATH, wDbPath, _TRUNCATE);
    g_slots[slot].pWs = pWs;
    g_slots[slot].pDb = dbRes.pdispVal;
    g_activeSlot = slot;
    return 1;
}

static void AppendJsonEscaped(char* dst, size_t cap, size_t* used, const char* src) {
    for (const char* p = src; *p && *used + 6 < cap; p++) {
        unsigned char c = (unsigned char)*p;
        if (c == '"' || c == '\\') { dst[(*used)++] = '\\'; dst[(*used)++] = (char)c; }
        else if (c == '\n') { dst[(*used)++] = '\\'; dst[(*used)++] = 'n'; }
        else if (c == '\r') { dst[(*used)++] = '\\'; dst[(*used)++] = 'r'; }
        else if (c == '\t') { dst[(*used)++] = '\\'; dst[(*used)++] = 't'; }
        else if (c >= 0x20) { dst[(*used)++] = (char)c; }
    }
    dst[*used] = '\0';
}

int DaoWs_HandleCommand(HANDLE hOut, const char* op, const wchar_t* wArg) {
    char errBuf[512] = { 0 };

    if (strcmp(op, "WS_OPEN") == 0) {
        wchar_t buf[MAX_PATH + 160];
        wcsncpy_s(buf, _countof(buf), wArg, _TRUNCATE);
        wchar_t* t1 = wcschr(buf, L'\t');
        wchar_t* t2 = t1 ? wcschr(t1 + 1, L'\t') : NULL;
        if (!t1 || !t2) { WriteResponse(hOut, 0, "Malformed WS_OPEN packet."); return 1; }
        *t1 = L'\0'; *t2 = L'\0';
        int createFlag = _wtoi(t1 + 1);
        const wchar_t* dbPath = t2 + 1;
        int createMode = (createFlag && GetFileAttributesW(dbPath) == INVALID_FILE_ATTRIBUTES) ? 1 : 0;
        if (DaoWs_OpenOrCreate(buf, dbPath, createMode, errBuf, sizeof(errBuf))) WriteResponse(hOut, 1, "OK");
        else WriteResponse(hOut, 0, errBuf);
        return 1;
    }

    if (strcmp(op, "WS_SWITCH") == 0) {
        int slot = DaoWs_FindSlot(wArg);
        if (slot < 0) { WriteResponse(hOut, 0, "Workspace not found."); return 1; }
        g_activeSlot = slot;
        WriteResponse(hOut, 1, "OK");
        return 1;
    }

    if (strcmp(op, "WS_CLOSE") == 0) {
        int slot = DaoWs_FindSlot(wArg);
        if (slot < 0) { WriteResponse(hOut, 0, "Workspace not found."); return 1; }
        DaoWs_CloseSlot(slot);
        WriteResponse(hOut, 1, "OK");
        return 1;
    }

    if (strcmp(op, "WS_LIST") == 0) {
        char out[16384] = { 0 };
        size_t used = 0;
        for (int i = 0; i < MAX_DAO_WORKSPACES; i++) {
            if (g_slots[i].inUse) {
                char nUtf8[128] = { 0 }, pUtf8[512] = { 0 };
                WideCharToMultiByte(CP_UTF8, 0, g_slots[i].name, -1, nUtf8, 128, NULL, NULL);
                WideCharToMultiByte(CP_UTF8, 0, g_slots[i].dbPath, -1, pUtf8, 512, NULL, NULL);
                used += (size_t)_snprintf_s(out + used, sizeof(out) - used, _TRUNCATE, "%s%s\t%s\n",
                    (i == g_activeSlot ? "*" : ""), nUtf8, pUtf8);
            }
        }
        WriteResponse(hOut, 1, out);
        return 1;
    }

    if (strcmp(op, "TX_BEGIN") == 0 || strcmp(op, "TX_COMMIT") == 0 || strcmp(op, "TX_ROLLBACK") == 0) {
        if (g_activeSlot < 0 || !g_slots[g_activeSlot].pWs) { WriteResponse(hOut, 0, "No active workspace."); return 1; }
        LPCOLESTR mName = (strcmp(op, "TX_BEGIN") == 0) ? L"BeginTrans" :
                          (strcmp(op, "TX_COMMIT") == 0) ? L"CommitTrans" : L"Rollback";
        EXCEPINFO ex = { 0 };
        HRESULT hr = InvokeDisp(g_slots[g_activeSlot].pWs, DISPATCH_METHOD, mName, 0, NULL, NULL, &ex);
        if (SUCCEEDED(hr)) WriteResponse(hOut, 1, "OK");
        else { FormatExcep(hr, &ex, errBuf, sizeof(errBuf)); WriteResponse(hOut, 0, errBuf); }
        return 1;
    }

    if (strcmp(op, "COMPACT") == 0) {
        wchar_t buf[MAX_PATH * 2 + 8];
        wcsncpy_s(buf, _countof(buf), wArg, _TRUNCATE);
        wchar_t* tab = wcschr(buf, L'\t');
        if (!tab) { WriteResponse(hOut, 0, "Invalid COMPACT args."); return 1; }
        *tab = L'\0';
        EXCEPINFO ex = { 0 };
        VARIANT args[2];
        VariantInit(&args[0]); VariantInit(&args[1]);
        args[1].vt = VT_BSTR; args[1].bstrVal = SysAllocString(buf);
        args[0].vt = VT_BSTR; args[0].bstrVal = SysAllocString(tab + 1);
        HRESULT hr = InvokeDisp(g_pEngine, DISPATCH_METHOD, L"CompactDatabase", 2, args, NULL, &ex);
        VariantClear(&args[0]); VariantClear(&args[1]);
        if (SUCCEEDED(hr)) WriteResponse(hOut, 1, "OK");
        else { FormatExcep(hr, &ex, errBuf, sizeof(errBuf)); WriteResponse(hOut, 0, errBuf); }
        return 1;
    }

    if (strcmp(op, "TBL_EXISTS") == 0 || strcmp(op, "TBL_LIST") == 0) {
        if (g_activeSlot < 0 || !g_slots[g_activeSlot].pDb) { WriteResponse(hOut, 0, "No active database."); return 1; }
        VARIANT tdsVar;
        if (FAILED(InvokeDisp(g_slots[g_activeSlot].pDb, DISPATCH_PROPERTYGET, L"TableDefs", 0, NULL, &tdsVar, NULL)) ||
            tdsVar.vt != VT_DISPATCH || !tdsVar.pdispVal) {
            WriteResponse(hOut, 0, "Failed reading TableDefs.");
            return 1;
        }
        IDispatch* pTds = tdsVar.pdispVal;
        VARIANT cntVar;
        int count = 0;
        if (SUCCEEDED(InvokeDisp(pTds, DISPATCH_PROPERTYGET, L"Count", 0, NULL, &cntVar, NULL))) {
            VariantChangeType(&cntVar, &cntVar, 0, VT_I4);
            count = cntVar.lVal;
        }
        int found = 0;
        char listBuf[16384] = { 0 };
        size_t used = 0;
        for (int i = 0; i < count; i++) {
            VARIANT idx, tdVar;
            VariantInit(&idx); idx.vt = VT_I4; idx.lVal = i;
            if (SUCCEEDED(InvokeDisp(pTds, DISPATCH_PROPERTYGET, L"Item", 1, &idx, &tdVar, NULL)) &&
                tdVar.vt == VT_DISPATCH && tdVar.pdispVal) {
                VARIANT nameVar;
                if (SUCCEEDED(InvokeDisp(tdVar.pdispVal, DISPATCH_PROPERTYGET, L"Name", 0, NULL, &nameVar, NULL)) &&
                    nameVar.vt == VT_BSTR && nameVar.bstrVal) {
                    if (_wcsnicmp(nameVar.bstrVal, L"MSys", 4) != 0) {
                        if (_wcsicmp(nameVar.bstrVal, wArg) == 0) found = 1;
                        char tUtf8[256] = { 0 };
                        WideCharToMultiByte(CP_UTF8, 0, nameVar.bstrVal, -1, tUtf8, 256, NULL, NULL);
                        used += (size_t)_snprintf_s(listBuf + used, sizeof(listBuf) - used, _TRUNCATE, "%s\n", tUtf8);
                    }
                    VariantClear(&nameVar);
                }
                IDispatch_Release(tdVar.pdispVal);
            }
        }
        IDispatch_Release(pTds);
        if (strcmp(op, "TBL_EXISTS") == 0) WriteResponse(hOut, 1, found ? "1" : "0");
        else WriteResponse(hOut, 1, listBuf);
        return 1;
    }

    if (strcmp(op, "QUERY_JSON") == 0) {
        if (g_activeSlot < 0 || !g_slots[g_activeSlot].pDb) { WriteResponse(hOut, 0, "No active database."); return 1; }
        EXCEPINFO ex = { 0 };
        VARIANT arg, rsVar;
        VariantInit(&arg);
        arg.vt = VT_BSTR; arg.bstrVal = SysAllocString(wArg);
        HRESULT hr = InvokeDisp(g_slots[g_activeSlot].pDb, DISPATCH_METHOD, L"OpenRecordset", 1, &arg, &rsVar, &ex);
        VariantClear(&arg);

        if (FAILED(hr) || rsVar.vt != VT_DISPATCH || !rsVar.pdispVal) {
            FormatExcep(hr, &ex, errBuf, sizeof(errBuf));
            WriteResponse(hOut, 0, errBuf);
            return 1;
        }

        IDispatch* pRs = rsVar.pdispVal;
        char* json = (char*)calloc(1, 131072);
        size_t used = 0;
        json[used++] = '[';
        int rowIdx = 0;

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
                if (rowIdx > 0 && used + 2 < 131072) json[used++] = ',';
                if (used + 2 < 131072) json[used++] = '{';

                for (int c = 0; c < count; c++) {
                    VARIANT idx, fldVar;
                    VariantInit(&idx); idx.vt = VT_I4; idx.lVal = c;
                    if (SUCCEEDED(InvokeDisp(pFlds, DISPATCH_PROPERTYGET, L"Item", 1, &idx, &fldVar, NULL)) &&
                        fldVar.vt == VT_DISPATCH && fldVar.pdispVal) {
                        if (c > 0 && used + 2 < 131072) json[used++] = ',';
                        VARIANT colName, valVar;
                        char kUtf8[128] = { 0 }, vUtf8[1024] = { 0 };
                        if (SUCCEEDED(InvokeDisp(fldVar.pdispVal, DISPATCH_PROPERTYGET, L"Name", 0, NULL, &colName, NULL)) && colName.vt == VT_BSTR) {
                            WideCharToMultiByte(CP_UTF8, 0, colName.bstrVal, -1, kUtf8, 128, NULL, NULL);
                            VariantClear(&colName);
                        }
                        if (SUCCEEDED(InvokeDisp(fldVar.pdispVal, DISPATCH_PROPERTYGET, L"Value", 0, NULL, &valVar, NULL))) {
                            if (SUCCEEDED(VariantChangeType(&valVar, &valVar, 0, VT_BSTR)) && valVar.bstrVal) {
                                WideCharToMultiByte(CP_UTF8, 0, valVar.bstrVal, -1, vUtf8, 1024, NULL, NULL);
                            }
                            VariantClear(&valVar);
                        }
                        json[used++] = '"';
                        AppendJsonEscaped(json, 131072, &used, kUtf8);
                        json[used++] = '"'; json[used++] = ':'; json[used++] = '"';
                        AppendJsonEscaped(json, 131072, &used, vUtf8);
                        json[used++] = '"';
                        IDispatch_Release(fldVar.pdispVal);
                    }
                }
                if (used + 2 < 131072) json[used++] = '}';
                rowIdx++;
                IDispatch_Release(pFlds);
            }
            if (FAILED(InvokeDisp(pRs, DISPATCH_METHOD, L"MoveNext", 0, NULL, NULL, NULL))) break;
        }

        if (used + 2 < 131072) json[used++] = ']';
        json[used] = '\0';
        InvokeDisp(pRs, DISPATCH_METHOD, L"Close", 0, NULL, NULL, NULL);
        IDispatch_Release(pRs);
        WriteResponse(hOut, 1, json);
        free(json);
        return 1;
    }

    return 0;
}
