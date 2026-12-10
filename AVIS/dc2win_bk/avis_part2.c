#include "avis.h"

typedef INT_PTR (__cdecl *PFN_Call0)(void);
typedef INT_PTR (__cdecl *PFN_Call1)(INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call2)(INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call3)(INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call4)(INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call5)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call6)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call7)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call8)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call9)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call10)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call11)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call12)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call13)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call14)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call15)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);
typedef INT_PTR (__cdecl *PFN_Call16)(INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR, INT_PTR);

static wchar_t g_strPool[64][MAX_STR_LEN];
static int     g_strPoolIdx   = 0;
static int     g_vehInstalled = 0;

static wchar_t* AllocTempWide(const wchar_t* src) {
    wchar_t* slot = g_strPool[g_strPoolIdx++ & 63];
    wcsncpy_s(slot, MAX_STR_LEN, src ? src : L"", _TRUNCATE);
    return slot;
}

static void UnescapeToWide(const char* raw, wchar_t* outWide, size_t maxChars) {
    char temp[MAX_STR_LEN] = { 0 };
    size_t j = 0;
    for (size_t i = 0; raw[i] && j + 1 < MAX_STR_LEN; i++) {
        if (raw[i] == '\\' && raw[i + 1]) {
            i++;
            if (raw[i] == 'n') temp[j++] = '\n';
            else if (raw[i] == 'r') temp[j++] = '\r';
            else if (raw[i] == 't') temp[j++] = '\t';
            else if (raw[i] == '\\') temp[j++] = '\\';
            else if (raw[i] == '"') temp[j++] = '"';
            else temp[j++] = raw[i];
        } else {
            temp[j++] = raw[i];
        }
    }
    temp[j] = '\0';
    ToWide(temp, outWide, maxChars);
}

static int SplitArgs(const char* argStr, char args[MAX_ARGS][MAX_LINE_LEN]) {
    if (!argStr) return 0;
    char buf[MAX_LINE_LEN];
    strncpy_s(buf, MAX_LINE_LEN, argStr, _TRUNCATE);
    Trim(buf);
    if (!buf[0]) return 0;

    int count = 0, depth = 0, inStr = 0;
    char* start = buf;

    for (char* p = buf; *p; p++) {
        if (*p == '"' && (p == buf || *(p - 1) != '\\')) {
            inStr = !inStr;
        } else if (!inStr) {
            if (*p == '(') depth++;
            else if (*p == ')') depth--;
            else if (*p == ',' && depth == 0 && count < MAX_ARGS - 1) {
                *p = '\0';
                strncpy_s(args[count], MAX_LINE_LEN, start, _TRUNCATE);
                Trim(args[count]);
                count++;
                start = p + 1;
            }
        }
    }
    if (count < MAX_ARGS) {
        strncpy_s(args[count], MAX_LINE_LEN, start, _TRUNCATE);
        Trim(args[count]);
        count++;
    }
    return count;
}

static INT_PTR InvokeDynamicCall(const char* funcName, int argc, INT_PTR argv[MAX_ARGS]) {
    FARPROC fp = AvisLoader_ResolveExport(funcName);
    if (!fp) return 0;

    switch (argc) {
    case 0:  return ((PFN_Call0)fp)();
    case 1:  return ((PFN_Call1)fp)(argv[0]);
    case 2:  return ((PFN_Call2)fp)(argv[0], argv[1]);
    case 3:  return ((PFN_Call3)fp)(argv[0], argv[1], argv[2]);
    case 4:  return ((PFN_Call4)fp)(argv[0], argv[1], argv[2], argv[3]);
    case 5:  return ((PFN_Call5)fp)(argv[0], argv[1], argv[2], argv[3], argv[4]);
    case 6:  return ((PFN_Call6)fp)(argv[0], argv[1], argv[2], argv[3], argv[4], argv[5]);
    case 7:  return ((PFN_Call7)fp)(argv[0], argv[1], argv[2], argv[3], argv[4], argv[5], argv[6]);
    case 8:  return ((PFN_Call8)fp)(argv[0], argv[1], argv[2], argv[3], argv[4], argv[5], argv[6], argv[7]);
    case 9:  return ((PFN_Call9)fp)(argv[0], argv[1], argv[2], argv[3], argv[4], argv[5], argv[6], argv[7], argv[8]);
    case 10: return ((PFN_Call10)fp)(argv[0], argv[1], argv[2], argv[3], argv[4], argv[5], argv[6], argv[7], argv[8], argv[9]);
    case 11: return ((PFN_Call11)fp)(argv[0], argv[1], argv[2], argv[3], argv[4], argv[5], argv[6], argv[7], argv[8], argv[9], argv[10]);
    case 12: return ((PFN_Call12)fp)(argv[0], argv[1], argv[2], argv[3], argv[4], argv[5], argv[6], argv[7], argv[8], argv[9], argv[10], argv[11]);
    case 13: return ((PFN_Call13)fp)(argv[0], argv[1], argv[2], argv[3], argv[4], argv[5], argv[6], argv[7], argv[8], argv[9], argv[10], argv[11], argv[12]);
    case 14: return ((PFN_Call14)fp)(argv[0], argv[1], argv[2], argv[3], argv[4], argv[5], argv[6], argv[7], argv[8], argv[9], argv[10], argv[11], argv[12], argv[13]);
    case 15: return ((PFN_Call15)fp)(argv[0], argv[1], argv[2], argv[3], argv[4], argv[5], argv[6], argv[7], argv[8], argv[9], argv[10], argv[11], argv[12], argv[13], argv[14]);
    case 16: return ((PFN_Call16)fp)(argv[0], argv[1], argv[2], argv[3], argv[4], argv[5], argv[6], argv[7], argv[8], argv[9], argv[10], argv[11], argv[12], argv[13], argv[14], argv[15]);
    default: return 0;
    }
}

static INT_PTR EvalCodeStringA(const char* codeStr, wchar_t* outStr, int* isStr) {
    if (!codeStr || !codeStr[0]) return 0;
    char copy[MAX_STR_LEN * 2];
    strncpy_s(copy, sizeof(copy), codeStr, _TRUNCATE);
    Trim(copy);
    if (!copy[0]) return 0;

    if (strchr(copy, ';') || strchr(copy, '\n')) {
        INT_PTR lastVal = 0;
        char* ctx = NULL;
        char* stmt = strtok_s(copy, ";\r\n", &ctx);
        while (stmt) {
            Trim(stmt);
            if (stmt[0]) {
                int savedCount = g_lineCount;
                if (savedCount < MAX_LINES) {
                    strncpy_s(g_lines[savedCount], MAX_LINE_LEN, stmt, _TRUNCATE);
                    g_lineCount = savedCount + 1;
                    ExecuteBlock(savedCount, savedCount);
                    g_lineCount = savedCount;
                }
                Var* vRet = FindVar("return");
                if (vRet) lastVal = vRet->iVal;
            }
            stmt = strtok_s(NULL, ";\r\n", &ctx);
        }
        return lastVal;
    }

    return EvalExpr(copy, outStr, isStr);
}

INT_PTR ExecutePhpAndEvalW(const wchar_t* phpScript, const char* payload, wchar_t* outStr, int* isStr) {
    if (!phpScript || !phpScript[0]) return 0;
    wchar_t fullPhp[MAX_PATH] = { 0 };
    AvisLoader_ResolvePathW(phpScript, fullPhp, MAX_PATH);
    if (GetFileAttributesW(fullPhp) == INVALID_FILE_ATTRIBUTES) return 0;

    Var* vProc   = FindVar("proc");
    Var* vHwnd   = FindVar("hwnd");
    Var* vMsg    = FindVar("uMsg");
    Var* vWParam = FindVar("wParam");
    Var* vLParam = FindVar("lParam");
    char envBuf[64];
    if (vProc)   { snprintf(envBuf, sizeof(envBuf), "0x%p", (void*)vProc->iVal);                       SetEnvironmentVariableA("AVIS_PROC",   envBuf); }
    if (vHwnd)   { snprintf(envBuf, sizeof(envBuf), "%llu", (unsigned long long)(uintptr_t)vHwnd->iVal);   SetEnvironmentVariableA("AVIS_HWND",   envBuf); }
    if (vMsg)    { snprintf(envBuf, sizeof(envBuf), "%u",   (unsigned int)vMsg->iVal);                     SetEnvironmentVariableA("AVIS_UMSG",   envBuf); }
    if (vWParam) { snprintf(envBuf, sizeof(envBuf), "%llu", (unsigned long long)(uintptr_t)vWParam->iVal); SetEnvironmentVariableA("AVIS_WPARAM", envBuf); }
    if (vLParam) { snprintf(envBuf, sizeof(envBuf), "%lld", (long long)(intptr_t)vLParam->iVal);           SetEnvironmentVariableA("AVIS_LPARAM", envBuf); }
    if (payload) SetEnvironmentVariableA("AVIS_PAYLOAD", payload);

    wchar_t phpExe[MAX_PATH] = { 0 };
    wchar_t cand1[MAX_PATH] = { 0 }, cand2[MAX_PATH] = { 0 };
    _snwprintf_s(cand1, MAX_PATH, _TRUNCATE, L"%s\\php\\php.exe", g_exeDir);
    _snwprintf_s(cand2, MAX_PATH, _TRUNCATE, L"%s\\php.exe", g_exeDir);
    if (GetFileAttributesW(cand1) != INVALID_FILE_ATTRIBUTES) {
        wcsncpy_s(phpExe, MAX_PATH, cand1, _TRUNCATE);
    } else if (GetFileAttributesW(cand2) != INVALID_FILE_ATTRIBUTES) {
        wcsncpy_s(phpExe, MAX_PATH, cand2, _TRUNCATE);
    } else {
        wcsncpy_s(phpExe, MAX_PATH, L"php.exe", _TRUNCATE);
    }

    SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
    HANDLE hRead = NULL, hWrite = NULL;
    if (!CreatePipe(&hRead, &hWrite, &sa, 0)) return 0;
    SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);

    wchar_t cmdLine[MAX_LINE_LEN] = { 0 };
    wchar_t wPayload[256] = { 0 };
    ToWide(payload ? payload : "", wPayload, 256);
    _snwprintf_s(cmdLine, MAX_LINE_LEN, _TRUNCATE, L"\"%s\" \"%s\" %s", phpExe, fullPhp, wPayload);

    STARTUPINFOW si = { sizeof(si) };
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = hWrite;
    si.hStdError  = hWrite;

    PROCESS_INFORMATION pi = { 0 };
    INT_PTR result = 0;

    if (CreateProcessW(NULL, cmdLine, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        CloseHandle(hWrite);
        hWrite = NULL;

        char output[MAX_STR_LEN * 4] = { 0 };
        DWORD totalRead = 0, bytesRead = 0;
        while (totalRead + 1 < sizeof(output) &&
               ReadFile(hRead, output + totalRead, (DWORD)(sizeof(output) - 1 - totalRead), &bytesRead, NULL) &&
               bytesRead > 0) {
            totalRead += bytesRead;
        }
        output[totalRead] = '\0';
        WaitForSingleObject(pi.hProcess, 5000);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);

        Trim(output);
        if (output[0]) {
            result = EvalCodeStringA(output, outStr, isStr);
        }
    }

    if (hWrite) CloseHandle(hWrite);
    if (hRead)  CloseHandle(hRead);
    return result;
}

static ScriptFunc* FindScriptFunc(const char* name) {
    if (!name) return NULL;
    for (int i = 0; i < g_funcCount; i++) {
        if (strcmp(g_funcs[i].name, name) == 0) return &g_funcs[i];
    }
    return NULL;
}

static INT_PTR InvokeScriptFunc(ScriptFunc* fn, int argc, INT_PTR argv[MAX_ARGS], wchar_t* outStr, int* isStr) {
    if (!fn) return 0;
    for (int i = 0; i < fn->paramCount; i++) {
        SetVarInt(fn->params[i], (i < argc) ? argv[i] : 0);
    }
    SetVarInt("return", 0);
    ExecuteBlock(fn->startLine, fn->endLine);
    Var* vRet = FindVar("return");
    if (vRet) {
        if (vRet->kind == VAR_STR) {
            if (isStr) *isStr = 1;
            if (outStr) wcsncpy_s(outStr, MAX_STR_LEN, vRet->sVal, _TRUNCATE);
            return (INT_PTR)vRet->sVal;
        }
        return vRet->iVal;
    }
    return 0;
}

INT_PTR EvalExpr(const char* expr, wchar_t* outStr, int* isStr) {
    if (isStr) *isStr = 0;
    if (outStr) outStr[0] = 0;
    if (!expr) return 0;

    char buf[MAX_LINE_LEN];
    strncpy_s(buf, MAX_LINE_LEN, expr, _TRUNCATE);
    Trim(buf);
    if (!buf[0]) return 0;

    size_t len = strlen(buf);

    if (len >= 2 && buf[0] == '"' && buf[len - 1] == '"') {
        buf[len - 1] = '\0';
        wchar_t wTemp[MAX_STR_LEN] = { 0 };
        UnescapeToWide(buf + 1, wTemp, MAX_STR_LEN);
        wchar_t* pooled = AllocTempWide(wTemp);
        if (isStr) *isStr = 1;
        if (outStr) wcsncpy_s(outStr, MAX_STR_LEN, pooled, _TRUNCATE);
        return (INT_PTR)pooled;
    }

    int depth = 0, inStr = 0;
    for (size_t i = 0; buf[i]; i++) {
        if (buf[i] == '"' && (i == 0 || buf[i - 1] != '\\')) inStr = !inStr;
        else if (!inStr) {
            if (buf[i] == '(') depth++;
            else if (buf[i] == ')') depth--;
            else if (depth == 0) {
                if (buf[i] == '=' && buf[i + 1] == '=') { buf[i] = '\0'; return (EvalExpr(buf, NULL, NULL) == EvalExpr(buf + i + 2, NULL, NULL)) ? 1 : 0; }
                if (buf[i] == '!' && buf[i + 1] == '=') { buf[i] = '\0'; return (EvalExpr(buf, NULL, NULL) != EvalExpr(buf + i + 2, NULL, NULL)) ? 1 : 0; }
                if (buf[i] == '>' && buf[i + 1] == '=') { buf[i] = '\0'; return (EvalExpr(buf, NULL, NULL) >= EvalExpr(buf + i + 2, NULL, NULL)) ? 1 : 0; }
                if (buf[i] == '<' && buf[i + 1] == '=') { buf[i] = '\0'; return (EvalExpr(buf, NULL, NULL) <= EvalExpr(buf + i + 2, NULL, NULL)) ? 1 : 0; }
                if (buf[i] == '>' && buf[i + 1] != '>') { buf[i] = '\0'; return (EvalExpr(buf, NULL, NULL) >  EvalExpr(buf + i + 1, NULL, NULL)) ? 1 : 0; }
                if (buf[i] == '<' && buf[i + 1] != '<') { buf[i] = '\0'; return (EvalExpr(buf, NULL, NULL) <  EvalExpr(buf + i + 1, NULL, NULL)) ? 1 : 0; }
            }
        }
    }

    depth = 0; inStr = 0;
    for (size_t i = 0; buf[i]; i++) {
        if (buf[i] == '"' && (i == 0 || buf[i - 1] != '\\')) inStr = !inStr;
        else if (!inStr) {
            if (buf[i] == '(') depth++;
            else if (buf[i] == ')') depth--;
            else if (depth == 0 && buf[i] == '|' && buf[i + 1] != '|') {
                buf[i] = '\0';
                return EvalExpr(buf, NULL, NULL) | EvalExpr(buf + i + 1, NULL, NULL);
            }
        }
    }

    depth = 0; inStr = 0;
    for (size_t i = 0; buf[i]; i++) {
        if (buf[i] == '"' && (i == 0 || buf[i - 1] != '\\')) inStr = !inStr;
        else if (!inStr) {
            if (buf[i] == '(') depth++;
            else if (buf[i] == ')') depth--;
            else if (depth == 0 && i > 0) {
                if (buf[i] == '+') { buf[i] = '\0'; return EvalExpr(buf, NULL, NULL) + EvalExpr(buf + i + 1, NULL, NULL); }
                if (buf[i] == '-' && buf[i - 1] != 'x' && buf[i - 1] != 'X') {
                    buf[i] = '\0';
                    return EvalExpr(buf, NULL, NULL) - EvalExpr(buf + i + 1, NULL, NULL);
                }
            }
        }
    }

    if (_strnicmp(buf, "sizeof(", 7) == 0 && buf[len - 1] == ')') {
        buf[len - 1] = '\0';
        char* typeName = buf + 7;
        Trim(typeName);
        size_t sz = QueryStructSize(typeName);
        if (sz > 0) return (INT_PTR)sz;
        Var* v = FindVar(typeName);
        return (v && v->kind == VAR_STRUCT) ? (INT_PTR)v->structSize : 0;
    }

    if (_strnicmp(buf, "eval(", 5) == 0 && buf[len - 1] == ')') {
        buf[len - 1] = '\0';
        wchar_t wCode[MAX_STR_LEN] = { 0 };
        EvalExpr(buf + 5, wCode, NULL);
        char aCode[MAX_STR_LEN] = { 0 };
        WideCharToMultiByte(CP_UTF8, 0, wCode, -1, aCode, MAX_STR_LEN, NULL, NULL);
        return EvalCodeStringA(aCode, outStr, isStr);
    }

    if (_strnicmp(buf, "php_eval(", 9) == 0 && buf[len - 1] == ')') {
        buf[len - 1] = '\0';
        char rawArgs[MAX_ARGS][MAX_LINE_LEN];
        int argc = SplitArgs(buf + 9, rawArgs);
        if (argc >= 1) {
            wchar_t wScript[MAX_PATH] = { 0 };
            wchar_t wPay[MAX_STR_LEN] = { 0 };
            char aPay[MAX_STR_LEN] = { 0 };
            EvalExpr(rawArgs[0], wScript, NULL);
            if (argc >= 2) {
                EvalExpr(rawArgs[1], wPay, NULL);
                WideCharToMultiByte(CP_UTF8, 0, wPay, -1, aPay, MAX_STR_LEN, NULL, NULL);
            }
            return ExecutePhpAndEvalW(wScript, aPay, outStr, isStr);
        }
        return 0;
    }

    if (_strnicmp(buf, "CreateWndProc(", 14) == 0 && buf[len - 1] == ')') {
        buf[len - 1] = '\0';
        char rawArgs[MAX_ARGS][MAX_LINE_LEN];
        int argc = SplitArgs(buf + 14, rawArgs);
        wchar_t wName[MAX_NAME_LEN] = { 0 };
        wchar_t wPhp[MAX_PATH] = { 0 };
        char aName[MAX_NAME_LEN] = { 0 };
        if (argc >= 1) {
            EvalExpr(rawArgs[0], wName, NULL);
            WideCharToMultiByte(CP_UTF8, 0, wName, -1, aName, MAX_NAME_LEN, NULL, NULL);
        }
        if (argc >= 2) {
            EvalExpr(rawArgs[1], wPhp, NULL);
        }
        return (INT_PTR)AvisProc_CreateTracked(aName, -1, -1, wPhp);
    }

    char* openParen = strchr(buf, '(');
    if (openParen && buf[len - 1] == ')') {
        *openParen = '\0';
        buf[len - 1] = '\0';
        char* funcName = buf;
        Trim(funcName);

        char rawArgs[MAX_ARGS][MAX_LINE_LEN];
        int argc = SplitArgs(openParen + 1, rawArgs);
        INT_PTR argv[MAX_ARGS] = { 0 };
        for (int i = 0; i < argc; i++) argv[i] = EvalExpr(rawArgs[i], NULL, NULL);

        ScriptFunc* sfn = FindScriptFunc(funcName);
        if (sfn) {
            return InvokeScriptFunc(sfn, argc, argv, outStr, isStr);
        }
        return InvokeDynamicCall(funcName, argc, argv);
    }

    if (buf[0] == '&') {
        char* target = buf + 1;
        Trim(target);
        char* dot = strchr(target, '.');
        if (dot) {
            *dot = '\0';
            Var* v = FindVar(target);
            return ReadStructField(v, dot + 1, 1);
        }
        Var* v = FindVar(target);
        if (!v) return 0;
        if (v->kind == VAR_STRUCT) return (INT_PTR)v->structMem;
        if (v->kind == VAR_STR)    return (INT_PTR)v->sVal;
        return (INT_PTR)&v->iVal;
    }

    char* dot = strchr(buf, '.');
    if (dot) {
        *dot = '\0';
        Var* v = FindVar(buf);
        if (v && v->kind == VAR_STRUCT) return ReadStructField(v, dot + 1, 0);
        *dot = '.';
    }

    if (isdigit((unsigned char)buf[0]) || (buf[0] == '-' && isdigit((unsigned char)buf[1]))) {
        return (INT_PTR)_strtoi64(buf, NULL, 0);
    }

    Var* v = FindVar(buf);
    if (v) {
        if (v->kind == VAR_STR) {
            if (isStr) *isStr = 1;
            if (outStr) wcsncpy_s(outStr, MAX_STR_LEN, v->sVal, _TRUNCATE);
            return (INT_PTR)v->sVal;
        }
        if (v->kind == VAR_STRUCT) return (INT_PTR)v->structMem;
        return v->iVal;
    }

    INT_PTR cVal = 0;
    if (QueryConst(buf, &cVal)) return cVal;

    return 0;
}

INT_PTR EvalStatementRHS(const char* rhs, wchar_t* outStr, int* isStr) {
    return EvalExpr(rhs, outStr, isStr);
}

static LONG WINAPI AvisCrashHandler(EXCEPTION_POINTERS* ep) {
    if (ep && ep->ExceptionRecord) {
        DWORD code = ep->ExceptionRecord->ExceptionCode;
        if (code == 0x406D1388 || code == 0xE06D7363 || code == EXCEPTION_BREAKPOINT) {
            return EXCEPTION_CONTINUE_SEARCH;
        }
        wchar_t wline[256] = { 0 };
        if (g_curLineNum > 0 && g_curLineNum <= g_lineCount) {
            MultiByteToWideChar(CP_UTF8, 0, g_lines[g_curLineNum - 1], -1, wline, 255);
        }
        wchar_t msg[640];
        swprintf_s(msg, 640,
            L"AVIS Runtime Exception 0x%08lX at 0x%p\nLine %d: %s",
            code, ep->ExceptionRecord->ExceptionAddress, g_curLineNum, wline);
        MessageBoxW(NULL, msg, L"AVIS Fault", MB_OK | MB_ICONERROR);
        ExitProcess(1);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static int IsCommentOrEmpty(const char* line) {
    if (!line || !line[0]) return 1;
    if (line[0] == '#' || line[0] == ';' || strncmp(line, "//", 2) == 0) return 1;
    return 0;
}

static int IsDirectiveLine(const char* raw) {
    if (!raw || !raw[0]) return 0;
    if (_strnicmp(raw, "header ", 7) == 0) return 1;
    if (_strnicmp(raw, "import ", 7) == 0) return 1;
    if (_strnicmp(raw, "include ", 8) == 0) return 1;
    if (_strnicmp(raw, "php ", 4) == 0) return 1;
    if (_strnicmp(raw, "macro ", 6) == 0) return 1;
    if (_strnicmp(raw, "macros", 6) == 0) return 1;
    if (EndsWithIgnoreCaseA(raw, ".dll\"") || EndsWithIgnoreCaseA(raw, ".dll")) return 1;
    return 0;
}

static int FindMatchingEnd(int startLine, int maxLine, int* outElseLine) {
    int depth = 1;
    if (outElseLine) *outElseLine = -1;
    for (int i = startLine + 1; i <= maxLine; i++) {
        char line[MAX_LINE_LEN];
        strncpy_s(line, MAX_LINE_LEN, g_lines[i], _TRUNCATE);
        Trim(line);
        if (IsCommentOrEmpty(line)) continue;
        if (_strnicmp(line, "while ", 6) == 0 ||
            _strnicmp(line, "if ", 3) == 0 ||
            _strnicmp(line, "wndproc ", 8) == 0 ||
            _strnicmp(line, "func ", 5) == 0) {
            depth++;
        } else if (_stricmp(line, "else") == 0 && depth == 1) {
            if (outElseLine && *outElseLine < 0) *outElseLine = i;
        } else if (_stricmp(line, "end") == 0 || _stricmp(line, "@end") == 0) {
            depth--;
            if (depth == 0) return i;
        }
    }
    return maxLine;
}

static void ProcessDirectiveLine(const char* rawLine, int includeDepth) {
    char line[MAX_LINE_LEN];
    strncpy_s(line, MAX_LINE_LEN, rawLine, _TRUNCATE);
    Trim(line);
    if (IsCommentOrEmpty(line)) return;

    if (_strnicmp(line, "header ", 7) == 0) {
        char arg[MAX_LINE_LEN];
        strncpy_s(arg, MAX_LINE_LEN, line + 7, _TRUNCATE);
        StripQuotes(arg);
        wchar_t wPath[MAX_PATH] = { 0 };
        ToWide(arg, wPath, MAX_PATH);
        AvisLoader_LoadHeaderDll(wPath);
        return;
    }

    if (_strnicmp(line, "import ", 7) == 0 || EndsWithIgnoreCaseA(line, ".dll\"") || EndsWithIgnoreCaseA(line, ".dll")) {
        char arg[MAX_LINE_LEN];
        strncpy_s(arg, MAX_LINE_LEN, (_strnicmp(line, "import ", 7) == 0) ? (line + 7) : line, _TRUNCATE);
        StripQuotes(arg);
        wchar_t wPath[MAX_PATH] = { 0 };
        ToWide(arg, wPath, MAX_PATH);
        AvisLoader_LoadCodeDll(wPath);
        return;
    }

    if (_strnicmp(line, "php ", 4) == 0) {
        char arg[MAX_LINE_LEN];
        strncpy_s(arg, MAX_LINE_LEN, line + 4, _TRUNCATE);
        StripQuotes(arg);
        ToWide(arg, g_boundPhpScript, MAX_PATH);
        AvisLoader_BindMacroHotWire();
        return;
    }

    if (_strnicmp(line, "macros", 6) == 0) {
        char* eq = strchr(line, '=');
        if (eq) {
            char arg[MAX_LINE_LEN];
            strncpy_s(arg, MAX_LINE_LEN, eq + 1, _TRUNCATE);
            Trim(arg);
            ToWide(arg, g_macroList, MAX_STR_LEN);
            SetVarStr("macros", g_macroList);
            AvisLoader_BindMacroHotWire();
            AvisLoader_RunMacroList();
        }
        return;
    }

    if (_strnicmp(line, "macro ", 6) == 0) {
        char mName[64] = { 0 }, mScript[260] = { 0 };
        int trigMsg = 0, trigId = -1;
        if (sscanf_s(line + 6, "\"%63[^\"]\" %i %i \"%259[^\"]\"",
            mName, (unsigned)_countof(mName), &trigMsg, &trigId, mScript, (unsigned)_countof(mScript)) == 4) {
            HMODULE hM = AvisLoader_LoadCodeDll(L"ext\\avis_macro.dll");
            if (hM) {
                PFN_AvisMacro_RegisterCustomW pfnReg =
                    (PFN_AvisMacro_RegisterCustomW)GetProcAddress(hM, "AvisMacro_RegisterCustomW");
                if (pfnReg) {
                    wchar_t wName[64] = { 0 }, wScr[260] = { 0 }, wFull[MAX_PATH] = { 0 };
                    ToWide(mName, wName, 64);
                    ToWide(mScript, wScr, 260);
                    AvisLoader_ResolvePathW(wScr, wFull, MAX_PATH);
                    pfnReg(wName, trigMsg, trigId, wFull, L"");
                }
            }
        }
        return;
    }

    if (_strnicmp(line, "include ", 8) == 0 && includeDepth < MAX_INCLUDE_DEPTH) {
        char arg[MAX_LINE_LEN];
        strncpy_s(arg, MAX_LINE_LEN, line + 8, _TRUNCATE);
        StripQuotes(arg);
        wchar_t wRel[MAX_PATH] = { 0 }, wFull[MAX_PATH] = { 0 };
        ToWide(arg, wRel, MAX_PATH);
        AvisLoader_ResolvePathW(wRel, wFull, MAX_PATH);

        FILE* fp = NULL;
        if (_wfopen_s(&fp, wFull, L"rb") == 0 && fp) {
            wchar_t prevDir[MAX_PATH] = { 0 };
            wcsncpy_s(prevDir, MAX_PATH, g_curScriptDir, _TRUNCATE);

            wcsncpy_s(g_curScriptDir, MAX_PATH, wFull, _TRUNCATE);
            wchar_t* slash = wcsrchr(g_curScriptDir, L'\\');
            if (!slash) slash = wcsrchr(g_curScriptDir, L'/');
            if (slash) *slash = L'\0';
            else g_curScriptDir[0] = L'\0';

            char incLine[MAX_LINE_LEN];
            int incIdx = 0, inSubHeader = 0;
            while (fgets(incLine, sizeof(incLine), fp) && g_lineCount < MAX_LINES) {
                Trim(incLine);
                if (incIdx == 0 && (unsigned char)incLine[0] == 0xEF &&
                    (unsigned char)incLine[1] == 0xBB && (unsigned char)incLine[2] == 0xBF) {
                    memmove(incLine, incLine + 3, strlen(incLine + 3) + 1);
                    Trim(incLine);
                }
                if (IsCommentOrEmpty(incLine)) { incIdx++; continue; }
                if (_stricmp(incLine, "@avis") == 0) { inSubHeader = 1; incIdx++; continue; }
                if (_stricmp(incLine, "@end") == 0 && inSubHeader) { inSubHeader = 0; incIdx++; continue; }
                if (inSubHeader || IsDirectiveLine(incLine)) {
                    ProcessDirectiveLine(incLine, includeDepth + 1);
                } else {
                    strncpy_s(g_lines[g_lineCount++], MAX_LINE_LEN, incLine, _TRUNCATE);
                }
                incIdx++;
            }
            fclose(fp);
            wcsncpy_s(g_curScriptDir, MAX_PATH, prevDir, _TRUNCATE);
        }
        return;
    }
}

static int LoadAndPreprocessScriptW(const wchar_t* wScriptPath) {
    g_lineCount         = 0;
    g_funcCount         = 0;
    g_trackerCount      = 0;
    g_boundPhpScript[0] = 0;
    g_curScriptDir[0]   = 0;

    if (wScriptPath && wScriptPath[0]) {
        wcsncpy_s(g_curScriptDir, MAX_PATH, wScriptPath, _TRUNCATE);
        wchar_t* slash = wcsrchr(g_curScriptDir, L'\\');
        if (!slash) slash = wcsrchr(g_curScriptDir, L'/');
        if (slash) *slash = L'\0';
        else g_curScriptDir[0] = L'\0';
    }

    FILE* fp = NULL;
    if (_wfopen_s(&fp, wScriptPath, L"rb") != 0 || !fp) return 0;

    char raw[MAX_LINE_LEN];
    int lineIdx = 0, inHeader = 0;

    while (fgets(raw, sizeof(raw), fp) && g_lineCount < MAX_LINES) {
        Trim(raw);
        if (lineIdx == 0 && (unsigned char)raw[0] == 0xEF &&
            (unsigned char)raw[1] == 0xBB && (unsigned char)raw[2] == 0xBF) {
            memmove(raw, raw + 3, strlen(raw + 3) + 1);
            Trim(raw);
        }
        if (IsCommentOrEmpty(raw)) { lineIdx++; continue; }
        if (_stricmp(raw, "@avis") == 0) { inHeader = 1; lineIdx++; continue; }
        if (_stricmp(raw, "@end") == 0 && inHeader) { inHeader = 0; lineIdx++; continue; }

        if (inHeader || IsDirectiveLine(raw)) {
            ProcessDirectiveLine(raw, 0);
        } else {
            strncpy_s(g_lines[g_lineCount++], MAX_LINE_LEN, raw, _TRUNCATE);
        }
        lineIdx++;
    }

    fclose(fp);
    return 1;
}

void ExecuteBlock(int startLine, int endLine) {
    for (int i = startLine; i <= endLine && i < g_lineCount; i++) {
        g_curLineNum = i + 1;
        char line[MAX_LINE_LEN];
        strncpy_s(line, MAX_LINE_LEN, g_lines[i], _TRUNCATE);
        Trim(line);
        if (IsCommentOrEmpty(line)) continue;

        if (_strnicmp(line, "wndproc ", 8) == 0) {
            int endProc = FindMatchingEnd(i, endLine, NULL);
            char rest[MAX_LINE_LEN];
            strncpy_s(rest, MAX_LINE_LEN, line + 8, _TRUNCATE);
            Trim(rest);

            char procName[MAX_NAME_LEN] = { 0 };
            wchar_t wPhp[MAX_PATH] = { 0 };
            char* space = strchr(rest, ' ');
            if (space) {
                *space = '\0';
                strncpy_s(procName, MAX_NAME_LEN, rest, _TRUNCATE);
                char* phpArg = space + 1;
                Trim(phpArg);
                StripQuotes(phpArg);
                ToWide(phpArg, wPhp, MAX_PATH);
            } else {
                strncpy_s(procName, MAX_NAME_LEN, rest, _TRUNCATE);
            }

            AvisProc_CreateTracked(procName, i + 1, endProc - 1, wPhp);
            i = endProc;
            continue;
        }

        if (_strnicmp(line, "func ", 5) == 0) {
            int endFunc = FindMatchingEnd(i, endLine, NULL);
            char sig[MAX_LINE_LEN];
            strncpy_s(sig, MAX_LINE_LEN, line + 5, _TRUNCATE);
            Trim(sig);

            char* openP = strchr(sig, '(');
            char* closeP = strrchr(sig, ')');
            if (openP && closeP && closeP > openP && g_funcCount < MAX_FUNCS) {
                *openP = '\0';
                *closeP = '\0';
                ScriptFunc* fn = &g_funcs[g_funcCount++];
                memset(fn, 0, sizeof(*fn));
                Trim(sig);
                strncpy_s(fn->name, MAX_NAME_LEN, sig, _TRUNCATE);
                fn->startLine = i + 1;
                fn->endLine   = endFunc - 1;

                char rawParams[MAX_ARGS][MAX_LINE_LEN];
                int pCount = SplitArgs(openP + 1, rawParams);
                fn->paramCount = pCount;
                for (int p = 0; p < pCount; p++) {
                    strncpy_s(fn->params[p], MAX_NAME_LEN, rawParams[p], _TRUNCATE);
                }
            }
            i = endFunc;
            continue;
        }

        if (_strnicmp(line, "if ", 3) == 0) {
            int elseLine = -1;
            int endIf = FindMatchingEnd(i, endLine, &elseLine);
            if (EvalExpr(line + 3, NULL, NULL)) {
                ExecuteBlock(i + 1, (elseLine > 0) ? (elseLine - 1) : (endIf - 1));
            } else if (elseLine > 0) {
                ExecuteBlock(elseLine + 1, endIf - 1);
            }
            i = endIf;
            continue;
        }

        if (_strnicmp(line, "while ", 6) == 0) {
            int endWhile = FindMatchingEnd(i, endLine, NULL);
            int iterCount = 0;
            while (EvalExpr(line + 6, NULL, NULL) && iterCount < 100000) {
                ExecuteBlock(i + 1, endWhile - 1);
                iterCount++;
            }
            i = endWhile;
            continue;
        }

        char tok1[MAX_NAME_LEN] = { 0 }, tok2[MAX_NAME_LEN] = { 0 }, tok3[MAX_NAME_LEN] = { 0 };
        int nTok = sscanf_s(line, "%127s %127s %127s",
            tok1, (unsigned)_countof(tok1),
            tok2, (unsigned)_countof(tok2),
            tok3, (unsigned)_countof(tok3));

        if (strchr(line, '=') == NULL && strchr(line, '(') == NULL) {
            const char* sType = NULL;
            const char* sVar  = NULL;
            if (nTok == 3 && _stricmp(tok1, "struct") == 0) { sType = tok2; sVar = tok3; }
            else if (nTok == 2) { sType = tok1; sVar = tok2; }
            if (sType && sVar) {
                size_t stSize = QueryStructSize(sType);
                if (stSize > 0) {
                    Var* v = GetOrCreateVar(sVar, VAR_STRUCT);
                    if (v) {
                        v->kind = VAR_STRUCT;
                        strncpy_s(v->structType, MAX_NAME_LEN, sType, _TRUNCATE);
                        if (v->structMem) free(v->structMem);
                        v->structMem  = (BYTE*)calloc(stSize, 1);
                        v->structSize = stSize;
                    }
                    continue;
                }
            }
        }

        char* eq = NULL;
        int inStr = 0, depth = 0;
        for (char* p = line; *p; p++) {
            if (*p == '"' && (p == line || *(p - 1) != '\\')) inStr = !inStr;
            else if (!inStr) {
                if (*p == '(') depth++;
                else if (*p == ')') depth--;
                else if (*p == '=' && depth == 0 && *(p + 1) != '=' &&
                         (p == line || (*(p - 1) != '!' && *(p - 1) != '<' && *(p - 1) != '>'))) {
                    eq = p;
                    break;
                }
            }
        }

        if (eq) {
            *eq = '\0';
            char lhs[MAX_NAME_LEN];
            strncpy_s(lhs, MAX_NAME_LEN, line, _TRUNCATE);
            Trim(lhs);
            char* rhs = eq + 1;
            Trim(rhs);

            int isStr = 0;
            wchar_t strVal[MAX_STR_LEN] = { 0 };
            INT_PTR val = EvalStatementRHS(rhs, strVal, &isStr);

            char* dot = strchr(lhs, '.');
            if (dot) {
                *dot = '\0';
                Var* v = FindVar(lhs);
                WriteStructField(v, dot + 1, val, isStr, strVal);
            } else {
                Var* v = GetOrCreateVar(lhs, isStr ? VAR_STR : VAR_INT);
                if (v) {
                    if (isStr) {
                        v->kind = VAR_STR;
                        wcsncpy_s(v->sVal, MAX_STR_LEN, strVal, _TRUNCATE);
                        v->iVal = (INT_PTR)v->sVal;
                    } else {
                        v->kind = VAR_INT;
                        v->iVal = val;
                    }
                }
            }
            continue;
        }

        EvalStatementRHS(line, NULL, NULL);
    }
}

AVIS_ENG_API int AvisInit(const wchar_t* rootDir) {
    if (!g_vehInstalled) {
        AddVectoredExceptionHandler(1, AvisCrashHandler);
        g_vehInstalled = 1;
    }
    InterlockedExchange(&g_inTeardown, 0);
    AvisLoader_ResolveRootDir(rootDir);
    AvisLoader_BootstrapAvisDll();
    AvisLoader_EnsureDefaultHeaders();
    return 1;
}

AVIS_ENG_API int AvisRunFileW(const wchar_t* filePath) {
    if (!filePath || !*filePath) return 0;
    AvisInit(NULL);
    wchar_t fullScript[MAX_PATH] = { 0 };
    AvisLoader_ResolvePathW(filePath, fullScript, MAX_PATH);
    if (!LoadAndPreprocessScriptW(fullScript)) return 0;
    ExecuteBlock(0, g_lineCount - 1);
    return 1;
}

AVIS_ENG_API int AvisRunLineA(const char* line) {
    if (!line || !*line) return 0;
    AvisInit(NULL);
    strncpy_s(g_lines[0], MAX_LINE_LEN, line, _TRUNCATE);
    g_lineCount = 1;
    ExecuteBlock(0, 0);
    return 1;
}

AVIS_ENG_API void AvisShutdown(void) {
    InterlockedExchange(&g_inTeardown, 1);
    ClearAllVars();
    AvisLoader_UnloadAll();
}

AVIS_ENG_API void CALLBACK AvisRunDllW(HWND hwnd, HINSTANCE hinst, LPSTR lpszCmdLine, int nCmdShow) {
    (void)hwnd;
    (void)hinst;
    (void)nCmdShow;
    if (!lpszCmdLine || !*lpszCmdLine) return;

    wchar_t widePath[MAX_PATH] = { 0 };
    MultiByteToWideChar(CP_ACP, 0, lpszCmdLine, -1, widePath, MAX_PATH);

    wchar_t cleanPath[MAX_PATH] = { 0 };
    const wchar_t* p = widePath;
    while (*p == L' ' || *p == L'"') p++;
    wcsncpy_s(cleanPath, MAX_PATH, p, _TRUNCATE);
    size_t len = wcslen(cleanPath);
    while (len > 0 && (cleanPath[len - 1] == L' ' || cleanPath[len - 1] == L'"')) {
        cleanPath[--len] = 0;
    }
    if (!cleanPath[0]) return;

    AvisRunFileW(cleanPath);
    AvisShutdown();
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)lpvReserved;
    if (fdwReason == DLL_PROCESS_ATTACH) {
        g_hEngineDll = hinstDLL;
        DisableThreadLibraryCalls(hinstDLL);
    }
    return TRUE;
}
