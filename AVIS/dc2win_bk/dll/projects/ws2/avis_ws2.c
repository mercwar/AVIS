#ifndef AVIS_WS2_EXPORTS
#define AVIS_WS2_EXPORTS
#endif

#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <winhttp.h>
#include <stdio.h>
#include "avis_ws2.h"

typedef int              (AVIS_CALL *PFN_RootUtf8ToWide)(const char* utf8, AVIS_WCHAR* outWide, int maxChars);
typedef int              (AVIS_CALL *PFN_RootWideToUtf8)(const AVIS_WCHAR* wide, char* outUtf8, int maxBytes);
typedef int              (AVIS_CALL *PFN_RootGetWorkDirW)(AVIS_WCHAR* outBuf, int maxChars);
typedef void             (AVIS_CALL *PFN_TrackSetEx)(FG_NAMESPACE ns, uint64_t id, void* src, size_t size);
typedef int              (AVIS_CALL *PFN_TrackDelEx)(FG_NAMESPACE ns, uint64_t id);
typedef AVIS_FILE_HANDLE (AVIS_CALL *PFN_FioOpenWriteW)(const AVIS_WCHAR* wFilePath, int appendMode);
typedef uint32_t         (AVIS_CALL *PFN_FioWriteBytes)(AVIS_FILE_HANDLE hFile, const void* inBuf, uint32_t bytesToWrite);
typedef int              (AVIS_CALL *PFN_FioClose)(AVIS_FILE_HANDLE hFile);
typedef int              (AVIS_CALL *PFN_FioReadAllWideW)(const AVIS_WCHAR* wFilePath, AVIS_WCHAR* outWideBuf, int maxChars);
typedef int              (AVIS_CALL *PFN_FioDeleteFileW)(const AVIS_WCHAR* wFilePath);
typedef AVIS_JSON_HANDLE (AVIS_CALL *PFN_JsonParseFileW)(const AVIS_WCHAR* wFilePath);

static PFN_RootUtf8ToWide   pfnUtf8ToWide  = NULL;
static PFN_RootWideToUtf8   pfnWideToUtf8  = NULL;
static PFN_RootGetWorkDirW  pfnGetWorkDir  = NULL;
static PFN_TrackSetEx       pfnTrackSetEx  = NULL;
static PFN_TrackDelEx       pfnTrackDelEx  = NULL;
static PFN_FioOpenWriteW    pfnFioOpenW    = NULL;
static PFN_FioWriteBytes    pfnFioWrite    = NULL;
static PFN_FioClose         pfnFioClose    = NULL;
static PFN_FioReadAllWideW  pfnFioReadWide = NULL;
static PFN_FioDeleteFileW   pfnFioDelFile  = NULL;
static PFN_JsonParseFileW   pfnJsonParseF  = NULL;

static volatile LONG        g_wsInitCount  = 0;

typedef struct {
    wchar_t*      wUrl;
    wchar_t*      wDestPath;
    NetworkConfig config;
    int           success;
} Ws2WorkerCtx;

static HMODULE g_hSelfDll = NULL;

static void* FindExposedSymbol(const wchar_t* modName, const wchar_t* altModName, const char* procName) {
    HMODULE h = GetModuleHandleW(modName);
    if (!h && altModName) h = GetModuleHandleW(altModName);
    if (!h && g_hSelfDll) {
        wchar_t path[MAX_PATH] = { 0 };
        if (GetModuleFileNameW(g_hSelfDll, path, MAX_PATH)) {
            wchar_t* slash = wcsrchr(path, L'\\');
            if (slash) {
                wcscpy_s(slash + 1, MAX_PATH - (slash + 1 - path), modName);
                h = GetModuleHandleW(path);
                if (!h) h = LoadLibraryExW(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
            }
        }
    }
    if (!h) h = GetModuleHandleW(NULL);
    return h ? (void*)GetProcAddress(h, procName) : NULL;
}

static int TryBindExposedAvisDefs(void) {
    if (!pfnUtf8ToWide)  pfnUtf8ToWide  = (PFN_RootUtf8ToWide)FindExposedSymbol(L"avis_root.dll", L"ext\\avis_root.dll", "AvisRoot_Utf8ToWide");
    if (!pfnWideToUtf8)  pfnWideToUtf8  = (PFN_RootWideToUtf8)FindExposedSymbol(L"avis_root.dll", L"ext\\avis_root.dll", "AvisRoot_WideToUtf8");
    if (!pfnGetWorkDir)  pfnGetWorkDir  = (PFN_RootGetWorkDirW)FindExposedSymbol(L"avis_root.dll", L"ext\\avis_root.dll", "AvisRoot_GetWorkDirW");

    if (!pfnTrackSetEx)  pfnTrackSetEx  = (PFN_TrackSetEx)FindExposedSymbol(L"avis_tracker.dll", L"ext\\avis_tracker.dll", "_FG_SetEx");
    if (!pfnTrackDelEx)  pfnTrackDelEx  = (PFN_TrackDelEx)FindExposedSymbol(L"avis_tracker.dll", L"ext\\avis_tracker.dll", "_FG_DelEx");

    if (!pfnFioOpenW)    pfnFioOpenW    = (PFN_FioOpenWriteW)FindExposedSymbol(L"avis_fio.dll", L"ext\\avis_fio.dll", "AvisFio_OpenWriteW");
    if (!pfnFioWrite)    pfnFioWrite    = (PFN_FioWriteBytes)FindExposedSymbol(L"avis_fio.dll", L"ext\\avis_fio.dll", "AvisFio_WriteBytes");
    if (!pfnFioClose)    pfnFioClose    = (PFN_FioClose)FindExposedSymbol(L"avis_fio.dll", L"ext\\avis_fio.dll", "AvisFio_Close");
    if (!pfnFioReadWide) pfnFioReadWide = (PFN_FioReadAllWideW)FindExposedSymbol(L"avis_fio.dll", L"ext\\avis_fio.dll", "AvisFio_ReadAllWideW");
    if (!pfnFioDelFile)  pfnFioDelFile  = (PFN_FioDeleteFileW)FindExposedSymbol(L"avis_fio.dll", L"ext\\avis_fio.dll", "AvisFio_DeleteFileW");

    if (!pfnJsonParseF)  pfnJsonParseF  = (PFN_JsonParseFileW)FindExposedSymbol(L"avis_json.dll", L"ext\\avis_json.dll", "AvisJson_ParseFileW");

    return (pfnUtf8ToWide && pfnWideToUtf8 && pfnFioOpenW && pfnFioWrite && pfnFioClose) ? 1 : 0;
}

static int WaitForExposedAvisDefs(uint32_t timeoutMs) {
    if (TryBindExposedAvisDefs()) return 1;

    DWORD maxWait = (timeoutMs > 0) ? timeoutMs : 3000;
    DWORD start = GetTickCount();
    MSG msg;

    while (GetTickCount() - start < maxWait) {
        if (TryBindExposedAvisDefs()) return 1;
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        Sleep(25);
    }
    return TryBindExposedAvisDefs();
}

static void InternalLog(const NetworkConfig* config, LogLevel level, const char* fmt, ...) {
    if (!config || !config->enable_logging || !config->log_callback) return;
    char buf[1024];
    va_list args;
    va_start(args, fmt);
    _vsnprintf_s(buf, sizeof(buf), _TRUNCATE, fmt, args);
    va_end(args);
    config->log_callback(level, buf);
}

static void UpdateTrackerTransfer(const wchar_t* wUrl, const wchar_t* wDest, int running, int status, uint32_t bytes) {
    if (!pfnTrackSetEx) return;
    AVIS_WS2_TRANSFER tr;
    SecureZeroMemory(&tr, sizeof(tr));
    tr.isRunning       = running;
    tr.lastStatus      = status;
    tr.bytesDownloaded = bytes;
    tr.hThread         = (uint64_t)GetCurrentThreadId();
    if (wUrl)  lstrcpynW(tr.url, wUrl, 512);
    if (wDest) lstrcpynW(tr.destPath, wDest, 260);
    pfnTrackSetEx(FG_NS_ID64, AVIS_WS2_STATE_KEY, &tr, sizeof(tr));
}

static int ExecuteTransferSync(Ws2WorkerCtx* ctx) {
    if (!ctx || !ctx->wUrl || !ctx->wDestPath) return 0;
    if (!WaitForExposedAvisDefs(3000)) return 0;

    NetworkConfig* cfg = &ctx->config;
    const char* activeUa = (cfg->custom_user_agent[0] != '\0') ? cfg->custom_user_agent : "AVIS-WS2/1.0";
    DWORD timeoutMs = (cfg->timeout_ms > 0) ? cfg->timeout_ms : 15000;

    UpdateTrackerTransfer(ctx->wUrl, ctx->wDestPath, 1, 0, 0);

    if (_wcsnicmp(ctx->wUrl, L"https://", 8) == 0) {
        wchar_t wUa[256] = { 0 };
        pfnUtf8ToWide(activeUa, wUa, 256);

        HINTERNET hSession = WinHttpOpen(wUa, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (!hSession) {
            InternalLog(cfg, LOG_LEVEL_ERROR, "[avis_ws2] WinHttpOpen failed.");
            UpdateTrackerTransfer(ctx->wUrl, ctx->wDestPath, 0, -1, 0);
            return 0;
        }
        if (pfnTrackSetEx) pfnTrackSetEx(FG_NS_REG, (uint64_t)(uintptr_t)hSession, &hSession, sizeof(HINTERNET));

        WinHttpSetTimeouts(hSession, (int)timeoutMs, (int)timeoutMs, (int)timeoutMs, (int)timeoutMs);

        URL_COMPONENTSW urlComp;
        SecureZeroMemory(&urlComp, sizeof(urlComp));
        urlComp.dwStructSize = sizeof(urlComp);

        wchar_t hostName[512] = { 0 };
        wchar_t urlPath[2048] = { 0 };
        urlComp.lpszHostName     = hostName;
        urlComp.dwHostNameLength = 512;
        urlComp.lpszUrlPath      = urlPath;
        urlComp.dwUrlPathLength  = 2048;

        if (!WinHttpCrackUrl(ctx->wUrl, (DWORD)lstrlenW(ctx->wUrl), 0, &urlComp)) {
            if (pfnTrackDelEx) pfnTrackDelEx(FG_NS_REG, (uint64_t)(uintptr_t)hSession);
            WinHttpCloseHandle(hSession);
            UpdateTrackerTransfer(ctx->wUrl, ctx->wDestPath, 0, -2, 0);
            return 0;
        }

        HINTERNET hConnect = WinHttpConnect(hSession, hostName, urlComp.nPort ? urlComp.nPort : INTERNET_DEFAULT_HTTPS_PORT, 0);
        if (!hConnect) {
            if (pfnTrackDelEx) pfnTrackDelEx(FG_NS_REG, (uint64_t)(uintptr_t)hSession);
            WinHttpCloseHandle(hSession);
            UpdateTrackerTransfer(ctx->wUrl, ctx->wDestPath, 0, -3, 0);
            return 0;
        }

        HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", urlPath, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
        if (!hRequest) {
            WinHttpCloseHandle(hConnect);
            if (pfnTrackDelEx) pfnTrackDelEx(FG_NS_REG, (uint64_t)(uintptr_t)hSession);
            WinHttpCloseHandle(hSession);
            UpdateTrackerTransfer(ctx->wUrl, ctx->wDestPath, 0, -4, 0);
            return 0;
        }

        DWORD secFlags = SECURITY_FLAG_IGNORE_UNKNOWN_CA | SECURITY_FLAG_IGNORE_CERT_DATE_INVALID | SECURITY_FLAG_IGNORE_CERT_CN_INVALID;
        WinHttpSetOption(hRequest, WINHTTP_OPTION_SECURITY_FLAGS, &secFlags, sizeof(secFlags));

        wchar_t headers[512];
        wsprintfW(headers, L"User-Agent: %ls\r\nAccept: */*\r\nAccept-Encoding: identity\r\n", wUa);

        int ok = 0;
        DWORD dwStatusCode = 0;
        uint32_t totalWritten = 0;

        if (WinHttpSendRequest(hRequest, headers, -1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
            WinHttpReceiveResponse(hRequest, NULL)) {

            DWORD dwSize = sizeof(dwStatusCode);
            WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &dwStatusCode, &dwSize, WINHTTP_NO_HEADER_INDEX);

            if (dwStatusCode < 400) {
                AVIS_FILE_HANDLE hOut = pfnFioOpenW(ctx->wDestPath, 0);
                if (hOut) {
                    DWORD downloaded = 0;
                    char chunk[16384];
                    while (WinHttpReadData(hRequest, chunk, sizeof(chunk), &downloaded) && downloaded > 0) {
                        pfnFioWrite(hOut, chunk, downloaded);
                        totalWritten += downloaded;
                    }
                    pfnFioClose(hOut);
                    ok = 1;
                    InternalLog(cfg, LOG_LEVEL_INFO, "[avis_ws2] WinHTTP HTTPS transfer committed via avis_fio.");
                }
            } else {
                InternalLog(cfg, LOG_LEVEL_ERROR, "[avis_ws2] HTTP error status: %lu", dwStatusCode);
            }
        }

        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        if (pfnTrackDelEx) pfnTrackDelEx(FG_NS_REG, (uint64_t)(uintptr_t)hSession);
        WinHttpCloseHandle(hSession);

        UpdateTrackerTransfer(ctx->wUrl, ctx->wDestPath, 0, (int)dwStatusCode, totalWritten);
        return ok;
    }

    char urlUtf8[2048] = { 0 };
    pfnWideToUtf8(ctx->wUrl, urlUtf8, 2048);

    char host[256]  = { 0 };
    char port[16]   = "80";
    char path[1536] = "/";

    const char* p = urlUtf8;
    if (_strnicmp(p, "http://", 7) == 0) p += 7;

    const char* slash = strchr(p, '/');
    if (!slash) {
        lstrcpynA(host, p, sizeof(host));
    } else {
        size_t hostLen = (size_t)(slash - p);
        if (hostLen >= sizeof(host)) hostLen = sizeof(host) - 1;
        memcpy(host, p, hostLen);
        host[hostLen] = '\0';
        lstrcpynA(path, slash, sizeof(path));
    }

    char* colon = strchr(host, ':');
    if (colon) {
        *colon = '\0';
        lstrcpynA(port, colon + 1, sizeof(port));
    }

    struct addrinfo hints;
    SecureZeroMemory(&hints, sizeof(hints));
    hints.ai_family   = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    struct addrinfo* res = NULL;
    if (getaddrinfo(host, port, &hints, &res) != 0) {
        InternalLog(cfg, LOG_LEVEL_ERROR, "[avis_ws2] DNS lookup failed for %s", host);
        UpdateTrackerTransfer(ctx->wUrl, ctx->wDestPath, 0, -5, 0);
        return 0;
    }

    SOCKET sock = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (sock == INVALID_SOCKET || connect(sock, res->ai_addr, (int)res->ai_addrlen) == SOCKET_ERROR) {
        if (sock != INVALID_SOCKET) closesocket(sock);
        freeaddrinfo(res);
        UpdateTrackerTransfer(ctx->wUrl, ctx->wDestPath, 0, -6, 0);
        return 0;
    }
    freeaddrinfo(res);

    if (pfnTrackSetEx) pfnTrackSetEx(FG_NS_KERNEL, (uint64_t)sock, &sock, sizeof(SOCKET));
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeoutMs, sizeof(timeoutMs));

    char reqBuf[2048];
    int reqLen = _snprintf_s(reqBuf, sizeof(reqBuf), _TRUNCATE,
        "GET %s HTTP/1.1\r\n"
        "Host: %s\r\n"
        "User-Agent: %s\r\n"
        "Accept: */*\r\n"
        "Accept-Encoding: identity\r\n"
        "Connection: close\r\n\r\n",
        path, host, activeUa);

    if (send(sock, reqBuf, reqLen, 0) == SOCKET_ERROR) {
        if (pfnTrackDelEx) pfnTrackDelEx(FG_NS_KERNEL, (uint64_t)sock);
        closesocket(sock);
        UpdateTrackerTransfer(ctx->wUrl, ctx->wDestPath, 0, -7, 0);
        return 0;
    }

    HANDLE heap = GetProcessHeap();
    size_t capacity = 1024 * 1024;
    size_t totalData = 0;
    char* stream = (char*)HeapAlloc(heap, HEAP_ZERO_MEMORY, capacity);
    if (!stream) {
        if (pfnTrackDelEx) pfnTrackDelEx(FG_NS_KERNEL, (uint64_t)sock);
        closesocket(sock);
        return 0;
    }

    while (1) {
        if (capacity - totalData <= 65536) {
            size_t newCap = capacity * 2;
            char* nextBuf = (char*)HeapReAlloc(heap, HEAP_ZERO_MEMORY, stream, newCap);
            if (!nextBuf) break;
            stream = nextBuf;
            capacity = newCap;
        }
        int n = recv(sock, stream + totalData, (int)(capacity - totalData - 1), 0);
        if (n > 0) {
            totalData += (size_t)n;
        } else {
            break;
        }
    }

    if (pfnTrackDelEx) pfnTrackDelEx(FG_NS_KERNEL, (uint64_t)sock);
    closesocket(sock);

    int ok = 0;
    uint32_t bodyWritten = 0;
    if (totalData > 0) {
        char* body = stream;
        size_t bodyLen = totalData;
        for (size_t i = 0; i + 3 < totalData; i++) {
            if (stream[i] == '\r' && stream[i + 1] == '\n' && stream[i + 2] == '\r' && stream[i + 3] == '\n') {
                body = stream + i + 4;
                bodyLen = totalData - (i + 4);
                break;
            }
        }

        AVIS_FILE_HANDLE hOut = pfnFioOpenW(ctx->wDestPath, 0);
        if (hOut) {
            bodyWritten = pfnFioWrite(hOut, body, (uint32_t)bodyLen);
            pfnFioClose(hOut);
            ok = 1;
            InternalLog(cfg, LOG_LEVEL_INFO, "[avis_ws2] Raw WinSock2 stream committed via avis_fio.");
        }
    }

    HeapFree(heap, 0, stream);
    UpdateTrackerTransfer(ctx->wUrl, ctx->wDestPath, 0, ok ? 200 : -8, bodyWritten);
    return ok;
}

static DWORD WINAPI AsyncWorkerProc(LPVOID lpParam) {
    Ws2WorkerCtx* ctx = (Ws2WorkerCtx*)lpParam;
    if (!ctx) return 1;

    ctx->success = ExecuteTransferSync(ctx);

    HANDLE heap = GetProcessHeap();
    if (ctx->wUrl) HeapFree(heap, 0, ctx->wUrl);
    if (ctx->wDestPath) HeapFree(heap, 0, ctx->wDestPath);
    HeapFree(heap, 0, ctx);
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)lpvReserved;
    if (fdwReason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinstDLL);
    } else if (fdwReason == DLL_PROCESS_DETACH) {
        if (lpvReserved == NULL) {
            while (g_wsInitCount > 0) {
                WSACleanup();
                InterlockedDecrement(&g_wsInitCount);
            }
        }
    }
    return TRUE;
}

AVIS_WS2_API int AVIS_CALL AvisWs2_IsReady(void) {
    return WaitForExposedAvisDefs(3000);
}

AVIS_WS2_API int AVIS_CALL AvisWs2_Init(void) {
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) == 0) {
        InterlockedIncrement(&g_wsInitCount);
        return 1;
    }
    return 0;
}

AVIS_WS2_API void AVIS_CALL AvisWs2_Cleanup(void) {
    if (g_wsInitCount > 0) {
        WSACleanup();
        InterlockedDecrement(&g_wsInitCount);
    }
}

AVIS_WS2_API int AVIS_CALL AvisWs2_DownloadW(const AVIS_WCHAR* wUrl, const AVIS_WCHAR* wDestPath, const AVIS_WCHAR* wUserAgent) {
    if (!wUrl || !wDestPath || !WaitForExposedAvisDefs(3000)) return 0;
    if (g_wsInitCount <= 0 && !AvisWs2_Init()) return 0;

    Ws2WorkerCtx ctx;
    SecureZeroMemory(&ctx, sizeof(ctx));
    ctx.wUrl = (wchar_t*)wUrl;
    ctx.wDestPath = (wchar_t*)wDestPath;
    if (wUserAgent && wUserAgent[0]) {
        pfnWideToUtf8(wUserAgent, ctx.config.custom_user_agent, sizeof(ctx.config.custom_user_agent));
    }
    return ExecuteTransferSync(&ctx);
}

AVIS_WS2_API AVIS_HANDLE AVIS_CALL AvisWs2_DownloadAsyncW(const AVIS_WCHAR* wUrl, const AVIS_WCHAR* wDestPath, const AVIS_WCHAR* wUserAgent) {
    if (!wUrl || !wDestPath || !WaitForExposedAvisDefs(3000)) return NULL;
    if (g_wsInitCount <= 0 && !AvisWs2_Init()) return NULL;

    HANDLE heap = GetProcessHeap();
    Ws2WorkerCtx* ctx = (Ws2WorkerCtx*)HeapAlloc(heap, HEAP_ZERO_MEMORY, sizeof(Ws2WorkerCtx));
    if (!ctx) return NULL;

    size_t uLen = (size_t)lstrlenW(wUrl) + 1;
    size_t dLen = (size_t)lstrlenW(wDestPath) + 1;
    ctx->wUrl = (wchar_t*)HeapAlloc(heap, HEAP_ZERO_MEMORY, uLen * sizeof(wchar_t));
    ctx->wDestPath = (wchar_t*)HeapAlloc(heap, HEAP_ZERO_MEMORY, dLen * sizeof(wchar_t));
    if (!ctx->wUrl || !ctx->wDestPath) {
        if (ctx->wUrl) HeapFree(heap, 0, ctx->wUrl);
        if (ctx->wDestPath) HeapFree(heap, 0, ctx->wDestPath);
        HeapFree(heap, 0, ctx);
        return NULL;
    }

    lstrcpynW(ctx->wUrl, wUrl, (int)uLen);
    lstrcpynW(ctx->wDestPath, wDestPath, (int)dLen);
    if (wUserAgent && wUserAgent[0]) {
        pfnWideToUtf8(wUserAgent, ctx->config.custom_user_agent, sizeof(ctx->config.custom_user_agent));
    }

    HANDLE hThread = CreateThread(NULL, 0, AsyncWorkerProc, ctx, 0, NULL);
    if (!hThread) {
        HeapFree(heap, 0, ctx->wUrl);
        HeapFree(heap, 0, ctx->wDestPath);
        HeapFree(heap, 0, ctx);
        return NULL;
    }

    if (pfnTrackSetEx) pfnTrackSetEx(FG_NS_KERNEL, (uint64_t)(uintptr_t)hThread, &hThread, sizeof(HANDLE));
    return (AVIS_HANDLE)hThread;
}

AVIS_WS2_API int AVIS_CALL AvisWs2_WaitTransfer(AVIS_HANDLE hThread, uint32_t timeoutMs) {
    if (!hThread) return 0;
    DWORD res = WaitForSingleObject((HANDLE)hThread, (timeoutMs > 0) ? timeoutMs : 15000);
    if (pfnTrackDelEx) pfnTrackDelEx(FG_NS_KERNEL, (uint64_t)(uintptr_t)hThread);
    CloseHandle((HANDLE)hThread);
    return (res == WAIT_OBJECT_0) ? 1 : 0;
}

AVIS_WS2_API int AVIS_CALL AvisWs2_FetchToWideW(const AVIS_WCHAR* wUrl, const AVIS_WCHAR* wUserAgent, AVIS_WCHAR* outWideBuf, int maxChars) {
    if (!wUrl || !outWideBuf || maxChars <= 0 || !WaitForExposedAvisDefs(3000)) return 0;

    wchar_t tempDir[MAX_PATH] = { 0 };
    wchar_t tempFile[MAX_PATH] = { 0 };
    if (pfnGetWorkDir && pfnGetWorkDir(tempDir, MAX_PATH) > 0) {
        wsprintfW(tempFile, L"%s\\avis_ws2_tmp_%lu.dat", tempDir, GetCurrentThreadId());
    } else {
        GetTempPathW(MAX_PATH, tempDir);
        wsprintfW(tempFile, L"%savis_ws2_tmp_%lu.dat", tempDir, GetCurrentThreadId());
    }

    if (!AvisWs2_DownloadW(wUrl, tempFile, wUserAgent)) return 0;

    int n = pfnFioReadWide ? pfnFioReadWide(tempFile, outWideBuf, maxChars) : 0;
    if (pfnFioDelFile) pfnFioDelFile(tempFile);
    return n;
}

AVIS_WS2_API AVIS_JSON_HANDLE AVIS_CALL AvisWs2_FetchToJsonW(const AVIS_WCHAR* wUrl, const AVIS_WCHAR* wUserAgent) {
    if (!wUrl || !WaitForExposedAvisDefs(3000) || !pfnJsonParseF) return 0;

    wchar_t tempDir[MAX_PATH] = { 0 };
    wchar_t tempFile[MAX_PATH] = { 0 };
    if (pfnGetWorkDir && pfnGetWorkDir(tempDir, MAX_PATH) > 0) {
        wsprintfW(tempFile, L"%s\\avis_ws2_json_%lu.json", tempDir, GetCurrentThreadId());
    } else {
        GetTempPathW(MAX_PATH, tempDir);
        wsprintfW(tempFile, L"%savis_ws2_json_%lu.json", tempDir, GetCurrentThreadId());
    }

    if (!AvisWs2_DownloadW(wUrl, tempFile, wUserAgent)) return 0;

    AVIS_JSON_HANDLE hJson = pfnJsonParseF(tempFile);
    if (pfnFioDelFile) pfnFioDelFile(tempFile);
    return hJson;
}

AVIS_WS2_API int AVIS_CALL Dc2ws2Init(void) {
    return AvisWs2_Init();
}

AVIS_WS2_API void AVIS_CALL Dc2ws2Cleanup(void) {
    AvisWs2_Cleanup();
}

AVIS_WS2_API AVIS_HANDLE AVIS_CALL Dc2ws2DownloadAsync(const char* url, const char* dest_path, const NetworkConfig* config) {
    if (!url || !dest_path || !WaitForExposedAvisDefs(3000)) return NULL;
    if (g_wsInitCount <= 0 && !AvisWs2_Init()) return NULL;

    HANDLE heap = GetProcessHeap();
    Ws2WorkerCtx* ctx = (Ws2WorkerCtx*)HeapAlloc(heap, HEAP_ZERO_MEMORY, sizeof(Ws2WorkerCtx));
    if (!ctx) return NULL;

    ctx->wUrl = (wchar_t*)HeapAlloc(heap, HEAP_ZERO_MEMORY, 2048 * sizeof(wchar_t));
    ctx->wDestPath = (wchar_t*)HeapAlloc(heap, HEAP_ZERO_MEMORY, MAX_PATH * sizeof(wchar_t));
    if (!ctx->wUrl || !ctx->wDestPath) {
        if (ctx->wUrl) HeapFree(heap, 0, ctx->wUrl);
        if (ctx->wDestPath) HeapFree(heap, 0, ctx->wDestPath);
        HeapFree(heap, 0, ctx);
        return NULL;
    }

    pfnUtf8ToWide(url, ctx->wUrl, 2048);
    pfnUtf8ToWide(dest_path, ctx->wDestPath, MAX_PATH);
    if (config) ctx->config = *config;

    HANDLE hThread = CreateThread(NULL, 0, AsyncWorkerProc, ctx, 0, NULL);
    if (!hThread) {
        HeapFree(heap, 0, ctx->wUrl);
        HeapFree(heap, 0, ctx->wDestPath);
        HeapFree(heap, 0, ctx);
        return NULL;
    }

    if (pfnTrackSetEx) pfnTrackSetEx(FG_NS_KERNEL, (uint64_t)(uintptr_t)hThread, &hThread, sizeof(HANDLE));
    return (AVIS_HANDLE)hThread;
}
