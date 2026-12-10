#define AVIS_PHP_EXPORTS
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "avis_php.h"
#include "avis_php_bridge.h"

/* Scintilla SetText message for transparent rich editor updates */
#define SCI_SETTEXT 2181

static HANDLE             g_hMapFile   = NULL;
static AVIS_BRIDGE_BLOCK* g_pBlock     = NULL;

static int IsScintillaControl(HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd)) return 0;
    wchar_t cls[64] = { 0 };
    if (GetClassNameW(hwnd, cls, 64) > 0) {
        return (_wcsicmp(cls, L"Scintilla") == 0) ? 1 : 0;
    }
    return 0;
}

AVIS_PHP_API int AVIS_CALL AvisPhpBridge_Open(void) {
    if (g_pBlock && g_hMapFile) return 1;

    g_hMapFile = CreateFileMappingW(
        INVALID_HANDLE_VALUE,
        NULL,
        PAGE_READWRITE,
        0,
        AVIS_BRIDGE_SHM_SIZE,
        AVIS_BRIDGE_SHM_NAME
    );
    if (!g_hMapFile) return 0;

    int alreadyExisted = (GetLastError() == ERROR_ALREADY_EXISTS);

    g_pBlock = (AVIS_BRIDGE_BLOCK*)MapViewOfFile(
        g_hMapFile,
        FILE_MAP_ALL_ACCESS,
        0,
        0,
        AVIS_BRIDGE_SHM_SIZE
    );
    if (!g_pBlock) {
        CloseHandle(g_hMapFile);
        g_hMapFile = NULL;
        return 0;
    }

    if (!alreadyExisted || g_pBlock->magic != AVIS_BRIDGE_MAGIC) {
        ZeroMemory(g_pBlock, sizeof(AVIS_BRIDGE_BLOCK));
        g_pBlock->magic   = AVIS_BRIDGE_MAGIC;
        g_pBlock->version = 1;
    }
    return 1;
}

AVIS_PHP_API void AVIS_CALL AvisPhpBridge_Close(void) {
    if (g_pBlock) {
        UnmapViewOfFile(g_pBlock);
        g_pBlock = NULL;
    }
    if (g_hMapFile) {
        CloseHandle(g_hMapFile);
        g_hMapFile = NULL;
    }
}

AVIS_PHP_API void* AVIS_CALL AvisPhpBridge_GetBlockPtr(void) {
    if (!AvisPhpBridge_Open()) return NULL;
    return (void*)g_pBlock;
}

AVIS_PHP_API int AVIS_CALL AvisPhpBridge_SetMainHwnd(AVIS_HANDLE hMainWnd) {
    if (!AvisPhpBridge_Open()) return 0;
    g_pBlock->mainHwnd = (uint64_t)(uintptr_t)hMainWnd;
    return 1;
}

AVIS_PHP_API AVIS_HANDLE AVIS_CALL AvisPhpBridge_GetMainHwnd(void) {
    if (!AvisPhpBridge_Open()) return NULL;
    return (AVIS_HANDLE)(uintptr_t)g_pBlock->mainHwnd;
}

AVIS_PHP_API int AVIS_CALL AvisPhpBridge_BindHwndA(int controlId, const char* tag, AVIS_HANDLE hwnd) {
    if (!AvisPhpBridge_Open()) return 0;

    uint64_t rawHwnd = (uint64_t)(uintptr_t)hwnd;

    /* Update existing slot if controlId already bound */
    for (uint32_t i = 0; i < g_pBlock->slotCount && i < AVIS_BRIDGE_MAX_HANDLES; i++) {
        if (g_pBlock->slots[i].controlId == controlId) {
            g_pBlock->slots[i].hwnd = rawHwnd;
            if (tag && *tag) {
                strncpy_s(g_pBlock->slots[i].tag, sizeof(g_pBlock->slots[i].tag), tag, _TRUNCATE);
            }
            return 1;
        }
    }

    if (g_pBlock->slotCount >= AVIS_BRIDGE_MAX_HANDLES) return 0;

    AVIS_BRIDGE_SLOT* slot = &g_pBlock->slots[g_pBlock->slotCount++];
    ZeroMemory(slot, sizeof(AVIS_BRIDGE_SLOT));
    slot->controlId = controlId;
    slot->hwnd      = rawHwnd;
    if (tag && *tag) {
        strncpy_s(slot->tag, sizeof(slot->tag), tag, _TRUNCATE);
    }
    return 1;
}

AVIS_PHP_API AVIS_HANDLE AVIS_CALL AvisPhpBridge_FindHwndById(int controlId) {
    if (!AvisPhpBridge_Open()) return NULL;
    for (uint32_t i = 0; i < g_pBlock->slotCount && i < AVIS_BRIDGE_MAX_HANDLES; i++) {
        if (g_pBlock->slots[i].controlId == controlId) {
            return (AVIS_HANDLE)(uintptr_t)g_pBlock->slots[i].hwnd;
        }
    }
    return NULL;
}

AVIS_PHP_API AVIS_HANDLE AVIS_CALL AvisPhpBridge_FindHwndByTagA(const char* tag) {
    if (!AvisPhpBridge_Open() || !tag || !*tag) return NULL;
    for (uint32_t i = 0; i < g_pBlock->slotCount && i < AVIS_BRIDGE_MAX_HANDLES; i++) {
        if (_stricmp(g_pBlock->slots[i].tag, tag) == 0) {
            return (AVIS_HANDLE)(uintptr_t)g_pBlock->slots[i].hwnd;
        }
    }
    return NULL;
}

AVIS_PHP_API int AVIS_CALL AvisPhpBridge_WritePayload(
    const void* data, uint32_t byteSize, int32_t eventId, int32_t exitCode)
{
    if (!AvisPhpBridge_Open()) return 0;

    uint32_t copyBytes = byteSize;
    if (copyBytes >= sizeof(g_pBlock->payload)) {
        copyBytes = (uint32_t)(sizeof(g_pBlock->payload) - 1);
    }

    if (data && copyBytes > 0) {
        memcpy(g_pBlock->payload, data, copyBytes);
    }
    g_pBlock->payload[copyBytes] = '\0';
    g_pBlock->payloadBytes       = copyBytes;
    g_pBlock->lastEventId        = eventId;
    g_pBlock->lastExitCode       = exitCode;
    return 1;
}

AVIS_PHP_API uint32_t AVIS_CALL AvisPhpBridge_ReadPayload(void* outBuf, uint32_t maxBytes) {
    if (!AvisPhpBridge_Open() || !outBuf || maxBytes == 0) return 0;
    uint32_t toCopy = g_pBlock->payloadBytes;
    if (toCopy >= maxBytes) toCopy = maxBytes - 1;
    if (toCopy > 0) {
        memcpy(outBuf, g_pBlock->payload, toCopy);
    }
    ((char*)outBuf)[toCopy] = '\0';
    return toCopy;
}

AVIS_PHP_API int AVIS_CALL AvisPhpBridge_GetLastEventId(void) {
    if (!AvisPhpBridge_Open()) return 0;
    return g_pBlock->lastEventId;
}

AVIS_PHP_API int AVIS_CALL AvisPhpBridge_GetLastExitCode(void) {
    if (!AvisPhpBridge_Open()) return -1;
    return g_pBlock->lastExitCode;
}

AVIS_PHP_API int AVIS_CALL AvisPhpBridge_PostCommand(AVIS_HANDLE targetHwnd, int commandId, uintptr_t lParam) {
    HWND hwnd = targetHwnd ? (HWND)targetHwnd : (HWND)AvisPhpBridge_GetMainHwnd();
    if (!hwnd || !IsWindow(hwnd)) return 0;
    return PostMessageW(hwnd, WM_COMMAND, (WPARAM)(commandId & 0xFFFF), (LPARAM)lParam) ? 1 : 0;
}

AVIS_PHP_API int AVIS_CALL AvisPhpBridge_SendCopyData(
    AVIS_HANDLE targetHwnd, uintptr_t dwData, const void* pData, uint32_t byteSize)
{
    HWND hwnd = targetHwnd ? (HWND)targetHwnd : (HWND)AvisPhpBridge_GetMainHwnd();
    if (!hwnd || !IsWindow(hwnd)) return 0;

    COPYDATASTRUCT cds;
    cds.dwData = (ULONG_PTR)dwData;
    cds.cbData = (DWORD)byteSize;
    cds.lpData = (PVOID)pData;

    return (int)SendMessageW(hwnd, WM_COPYDATA, (WPARAM)hwnd, (LPARAM)&cds);
}

AVIS_PHP_API int AVIS_CALL AvisPhpBridge_PushTextToControlW(int controlId, const AVIS_WCHAR* wText) {
    HWND hwnd = (HWND)AvisPhpBridge_FindHwndById(controlId);
    if (!hwnd || !IsWindow(hwnd)) return 0;

    const wchar_t* src = wText ? wText : L"";
    if (IsScintillaControl(hwnd)) {
        int utf8Len = WideCharToMultiByte(CP_UTF8, 0, src, -1, NULL, 0, NULL, NULL);
        if (utf8Len <= 0) return 0;
        char* utf8 = (char*)calloc((size_t)utf8Len, 1);
        if (!utf8) return 0;
        WideCharToMultiByte(CP_UTF8, 0, src, -1, utf8, utf8Len, NULL, NULL);
        SendMessageA(hwnd, SCI_SETTEXT, 0, (LPARAM)utf8);
        free(utf8);
        return 1;
    }

    return SetWindowTextW(hwnd, src) ? 1 : 0;
}

AVIS_PHP_API int AVIS_CALL AvisPhpBridge_DispatchEventW(
    const AVIS_WCHAR* wPhpScript, int eventId, const AVIS_WCHAR* wArgText)
{
    if (!wPhpScript || !*wPhpScript) return 0;
    if (!AvisPhpBridge_Open()) return 0;

    g_pBlock->lastEventId = eventId;
    if (wArgText && *wArgText) {
        int utf8Len = WideCharToMultiByte(CP_UTF8, 0, wArgText, -1,
            g_pBlock->payload, (int)sizeof(g_pBlock->payload), NULL, NULL);
        g_pBlock->payloadBytes = (utf8Len > 0) ? (uint32_t)(utf8Len - 1) : 0;
    } else {
        g_pBlock->payload[0]   = '\0';
        g_pBlock->payloadBytes = 0;
    }

    /* Mirror the shared block into AvisPhp_SetCData so PHP receives it via both SHM & CDATA */
    AvisPhp_SetCData(g_pBlock, (uint32_t)(offsetof(AVIS_BRIDGE_BLOCK, payload) + g_pBlock->payloadBytes + 1));

    wchar_t evStr[32];
    swprintf_s(evStr, 32, L"%d", eventId);
    SetEnvironmentVariableW(L"AVIS_EVENT_ID", evStr);
    SetEnvironmentVariableW(L"AVIS_BRIDGE_SHM", AVIS_BRIDGE_SHM_NAME);

    int ok = AvisPhp_RunFileW(wPhpScript);

    /* Sync PHP stdout stream back into shared bridge payload if PHP didn't overwrite it */
    AVIS_WCHAR* outWide = (AVIS_WCHAR*)calloc(32768, sizeof(AVIS_WCHAR));
    if (outWide) {
        uint32_t chars = AvisPhp_StreamReadW(outWide, 32768);
        if (chars > 0) {
            int u8 = WideCharToMultiByte(CP_UTF8, 0, outWide, -1,
                g_pBlock->payload, (int)sizeof(g_pBlock->payload), NULL, NULL);
            g_pBlock->payloadBytes = (u8 > 0) ? (uint32_t)(u8 - 1) : 0;
        }
        free(outWide);
    }

    g_pBlock->lastExitCode = ok ? 0 : 1;
    return ok;
}
