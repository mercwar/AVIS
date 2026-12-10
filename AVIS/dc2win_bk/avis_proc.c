#include "avis.h"

TrackedWndProc g_procs[MAX_PROCS];
int            g_procCount    = 0;
TrackedEvent   g_tracker[MAX_TRACKER];
int            g_trackerCount = 0;

static void* AllocWndProcThunk(int slotIdx) {
    BYTE* code = (BYTE*)VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!code) return NULL;
    int p = 0;
    code[p++] = 0x48; code[p++] = 0x83; code[p++] = 0xEC; code[p++] = 0x28;
    code[p++] = 0x4C; code[p++] = 0x89; code[p++] = 0x4C; code[p++] = 0x24; code[p++] = 0x20;
    code[p++] = 0x4D; code[p++] = 0x89; code[p++] = 0xC1;
    code[p++] = 0x49; code[p++] = 0x89; code[p++] = 0xD0;
    code[p++] = 0x48; code[p++] = 0x89; code[p++] = 0xCA;
    code[p++] = 0xB9; memcpy(&code[p], &slotIdx, 4); p += 4;
    uintptr_t target = (uintptr_t)&AvisProc_MasterDispatch;
    code[p++] = 0x48; code[p++] = 0xB8; memcpy(&code[p], &target, 8); p += 8;
    code[p++] = 0xFF; code[p++] = 0xD0;
    code[p++] = 0x48; code[p++] = 0x83; code[p++] = 0xC4; code[p++] = 0x28;
    code[p++] = 0xC3;
    return code;
}

void* AvisProc_CreateTracked(const char* name, int startLine, int endLine, const wchar_t* phpScript) {
    if (g_procCount >= MAX_PROCS) return NULL;
    int idx = g_procCount++;
    TrackedWndProc* tp = &g_procs[idx];
    ZeroMemory(tp, sizeof(TrackedWndProc));
    tp->id = idx;
    strncpy_s(tp->name, MAX_NAME_LEN, name, _TRUNCATE);
    tp->startLine = startLine;
    tp->endLine   = endLine;
    tp->active    = 1;
    if (phpScript && phpScript[0]) wcsncpy_s(tp->phpScript, MAX_PATH, phpScript, _TRUNCATE);
    tp->procPtr = AllocWndProcThunk(idx);
    SetVarInt(name, (INT_PTR)tp->procPtr);
    return tp->procPtr;
}

void AvisProc_FreeAll(void) {
    for (int i = 0; i < g_procCount; i++) {
        if (g_procs[i].procPtr) {
            VirtualFree(g_procs[i].procPtr, 0, MEM_RELEASE);
            g_procs[i].procPtr = NULL;
        }
    }
    g_procCount = 0;
}

static LONG WINAPI WndProcCrashFilter(EXCEPTION_POINTERS* ep) {
    wchar_t msg[256] = { 0 };
    _snwprintf_s(msg, _countof(msg), _TRUNCATE,
                 L"WndProc Exception 0x%08X at 0x%p (line %d: %S)",
                 ep->ExceptionRecord->ExceptionCode,
                 ep->ExceptionRecord->ExceptionAddress,
                 g_curLineNum + 1,
                 (g_curLineNum >= 0 && g_curLineNum < g_lineCount) ? g_lines[g_curLineNum] : "");
    MessageBoxW(NULL, msg, L"AVIS WndProc Diagnostic", MB_ICONERROR);
    return EXCEPTION_EXECUTE_HANDLER;
}

LRESULT CALLBACK AvisProc_MasterDispatch(int slotIdx, HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    if (slotIdx < 0 || slotIdx >= g_procCount || !g_procs[slotIdx].active) {
        return DefWindowProcW(hwnd, uMsg, wParam, lParam);
    }

    Var* vHwnd = FindVar("hwnd");   INT_PTR prevHwnd   = vHwnd   ? vHwnd->iVal   : 0;
    Var* vMsg  = FindVar("uMsg");   INT_PTR prevMsg    = vMsg    ? vMsg->iVal    : 0;
    Var* vWp   = FindVar("wParam"); INT_PTR prevWParam = vWp     ? vWp->iVal     : 0;
    Var* vLp   = FindVar("lParam"); INT_PTR prevLParam = vLp     ? vLp->iVal     : 0;

    TrackedWndProc* tp = &g_procs[slotIdx];
    SetVarInt("hwnd",   (INT_PTR)hwnd);
    SetVarInt("uMsg",   (INT_PTR)uMsg);
    SetVarInt("wParam", (INT_PTR)wParam);
    SetVarInt("lParam", (INT_PTR)lParam);
    SetVarInt("_ret",   0);
    SetVarInt("_hasRet", 0);

    __try {
        ExecuteBlock(tp->startLine, tp->endLine);
    } __except (WndProcCrashFilter(GetExceptionInformation())) {
        SetVarInt("hwnd",   prevHwnd);
        SetVarInt("uMsg",   prevMsg);
        SetVarInt("wParam", prevWParam);
        SetVarInt("lParam", prevLParam);
        SetVarInt("_hasRet", 0);
        return DefWindowProcW(hwnd, uMsg, wParam, lParam);
    }

    Var* hasRet = FindVar("_hasRet");
    Var* retVal = FindVar("_ret");
    LRESULT out = (hasRet && hasRet->iVal && retVal)
                ? (LRESULT)retVal->iVal
                : DefWindowProcW(hwnd, uMsg, wParam, lParam);

    SetVarInt("hwnd",   prevHwnd);
    SetVarInt("uMsg",   prevMsg);
    SetVarInt("wParam", prevWParam);
    SetVarInt("lParam", prevLParam);
    SetVarInt("_hasRet", 0);
    return out;
}
