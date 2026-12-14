#include "avis_php_redist.h"

#ifdef ZTS
ZEND_TSRMLS_CACHE_DEFINE()
#endif

static HINSTANCE g_hAvisInst = NULL;
static wchar_t   g_ExtDir[MAX_PATH] = {0};
static int       g_sapiStarted = 0;
static char      g_sessionPathUtf8[260] = {0};

static char         g_streamBuf[AVIS_PHP_STREAM_CAP] = {0};
static size_t       g_streamLen = 0;
static uint8_t      g_cdataBuf[AVIS_PHP_CDATA_CAP] = {0};
static unsigned int g_cdataLen = 0;

static void WriteCLogW(const wchar_t* text) {
    wchar_t logPath[MAX_PATH] = {0};
    _snwprintf_s(logPath, MAX_PATH, _TRUNCATE, L"%s\\dll_boot.log", g_ExtDir);
    HANDLE hFile = CreateFileW(logPath, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile != INVALID_HANDLE_VALUE) {
        char buf[1024] = {0};
        int len = WideCharToMultiByte(CP_UTF8, 0, text, -1, buf, sizeof(buf) - 3, NULL, NULL);
        if (len > 1) {
            buf[len - 1] = '\r';
            buf[len]     = '\n';
            DWORD wr = 0;
            WriteFile(hFile, buf, (DWORD)(len + 1), &wr, NULL);
        }
        CloseHandle(hFile);
    }
}

void AvisPhp_StreamClear(void) {
    g_streamLen = 0;
    g_streamBuf[0] = '\0';
}

void AvisPhp_StreamAppendUtf8(const char* str, size_t len) {
    if (!str || len == 0) return;
    OutputDebugStringA(str);
    size_t avail = (AVIS_PHP_STREAM_CAP - 1) - g_streamLen;
    if (avail == 0) return;
    size_t copyLen = (len < avail) ? len : avail;
    memcpy(g_streamBuf + g_streamLen, str, copyLen);
    g_streamLen += copyLen;
    g_streamBuf[g_streamLen] = '\0';
}

int AvisPhp_SetCData(const void* pData, unsigned int byteSize) {
    if (!pData || byteSize == 0) {
        g_cdataLen = 0;
        return 1;
    }
    if (byteSize > AVIS_PHP_CDATA_CAP) byteSize = AVIS_PHP_CDATA_CAP;
    memcpy(g_cdataBuf, pData, byteSize);
    g_cdataLen = byteSize;
    return 1;
}

unsigned int AvisPhp_GetCData(void* outBuf, unsigned int maxBytes) {
    if (!outBuf || maxBytes == 0) return g_cdataLen;
    unsigned int copyBytes = (g_cdataLen < maxBytes) ? g_cdataLen : maxBytes;
    memcpy(outBuf, g_cdataBuf, copyBytes);
    return copyBytes;
}

typedef int (__stdcall *PFN_ConDcExecute)(const char* mode, const char* path, const char* name, const char* extension);

int AvisPhp_CallConsoleExecute(const char* mode, const char* path, const char* name, const char* extension) {
    HMODULE hCon = GetModuleHandleW(L"avis_console.dll");
    if (!hCon) {
        wchar_t conPath[MAX_PATH] = {0};
        _snwprintf_s(conPath, MAX_PATH, _TRUNCATE, L"%s\\avis_console.dll", g_ExtDir);
        hCon = LoadLibraryW(conPath);
    }
    if (!hCon) return 0;
    PFN_ConDcExecute fn = (PFN_ConDcExecute)GetProcAddress(hCon, "DC_Execute");
    return fn ? fn(mode, path, name, extension) : 0;
}

// --- Filesystem & OPcache .bin Packaging Helpers ---

static void EnsureParentDirectoriesW(const wchar_t* fullFilePathW) {
    wchar_t dirBuf[MAX_PATH] = {0};
    wcsncpy_s(dirBuf, MAX_PATH, fullFilePathW, _TRUNCATE);

    for (wchar_t* p = dirBuf + 3; *p != L'\0'; p++) {
        if (*p == L'\\' || *p == L'/') {
            wchar_t saved = *p;
            *p = L'\0';
            CreateDirectoryW(dirBuf, NULL);
            *p = saved;
        }
    }
}

static void ClearCacheBinsRecursiveW(const wchar_t* dirW) {
    wchar_t pattern[MAX_PATH] = {0};
    _snwprintf_s(pattern, MAX_PATH, _TRUNCATE, L"%s\\*", dirW);

    WIN32_FIND_DATAW fd;
    HANDLE hFind = FindFirstFileW(pattern, &fd);
    if (hFind == INVALID_HANDLE_VALUE) return;

    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        wchar_t full[MAX_PATH] = {0};
        _snwprintf_s(full, MAX_PATH, _TRUNCATE, L"%s\\%s", dirW, fd.cFileName);

        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            ClearCacheBinsRecursiveW(full);
        } else {
            size_t len = wcslen(fd.cFileName);
            if (len > 4 && _wcsicmp(fd.cFileName + len - 4, L".bin") == 0) {
                DeleteFileW(full);
            }
        }
    } while (FindNextFileW(hFind, &fd));

    FindClose(hFind);
}

static int FindAnyBinRecursiveW(const wchar_t* dirW, wchar_t* outBinW) {
    wchar_t pattern[MAX_PATH] = {0};
    _snwprintf_s(pattern, MAX_PATH, _TRUNCATE, L"%s\\*", dirW);

    WIN32_FIND_DATAW fd;
    HANDLE hFind = FindFirstFileW(pattern, &fd);
    if (hFind == INVALID_HANDLE_VALUE) return 0;

    int found = 0;
    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        wchar_t full[MAX_PATH] = {0};
        _snwprintf_s(full, MAX_PATH, _TRUNCATE, L"%s\\%s", dirW, fd.cFileName);

        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (FindAnyBinRecursiveW(full, outBinW)) {
                found = 1;
                break;
            }
        } else {
            size_t len = wcslen(fd.cFileName);
            if (len > 4 && _wcsicmp(fd.cFileName + len - 4, L".bin") == 0) {
                wcsncpy_s(outBinW, MAX_PATH, full, _TRUNCATE);
                found = 1;
                break;
            }
        }
    } while (FindNextFileW(hFind, &fd));

    FindClose(hFind);
    return found;
}

static int PackageBinFileW(const wchar_t* srcScriptW, const wchar_t* cacheDirW, const wchar_t* rawCacheBinW, const wchar_t* outBinW) {
    HANDLE hIn = CreateFileW(rawCacheBinW, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hIn == INVALID_HANDLE_VALUE) return 0;

    DWORD binSize = GetFileSize(hIn, NULL);
    if (binSize == INVALID_FILE_SIZE || binSize == 0) {
        CloseHandle(hIn);
        return 0;
    }

    uint8_t* binBuf = (uint8_t*)HeapAlloc(GetProcessHeap(), 0, binSize);
    if (!binBuf) {
        CloseHandle(hIn);
        return 0;
    }

    DWORD bytesRead = 0;
    ReadFile(hIn, binBuf, binSize, &bytesRead, NULL);
    CloseHandle(hIn);

    // Extract relative subpath under cacheDirW so UnpackBinToCacheW restores the exact OPcache slot
    const wchar_t* relStartW = rawCacheBinW;
    size_t cachePrefixLen = wcslen(cacheDirW);
    if (_wcsnicmp(rawCacheBinW, cacheDirW, cachePrefixLen) == 0) {
        relStartW = rawCacheBinW + cachePrefixLen;
        while (*relStartW == L'\\' || *relStartW == L'/') relStartW++;
    }

    char origUtf8[MAX_PATH * 3] = {0};
    char relUtf8[MAX_PATH * 3]  = {0};
    int origLen = WideCharToMultiByte(CP_UTF8, 0, srcScriptW, -1, origUtf8, sizeof(origUtf8), NULL, NULL);
    int relLen  = WideCharToMultiByte(CP_UTF8, 0, relStartW,  -1, relUtf8,  sizeof(relUtf8),  NULL, NULL);
    if (origLen > 0) origLen -= 1;
    if (relLen  > 0) relLen  -= 1;

    AVIS_BIN_HEADER hdr;
    memcpy(hdr.magic, "AVISBIN1", 8);
    hdr.origPathUtf8Len = (uint32_t)origLen;
    hdr.relCacheUtf8Len = (uint32_t)relLen;
    hdr.binDataLen      = (uint32_t)bytesRead;

    EnsureParentDirectoriesW(outBinW);
    HANDLE hOut = CreateFileW(outBinW, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hOut == INVALID_HANDLE_VALUE) {
        HeapFree(GetProcessHeap(), 0, binBuf);
        return 0;
    }

    DWORD wr = 0;
    WriteFile(hOut, &hdr, sizeof(hdr), &wr, NULL);
    WriteFile(hOut, origUtf8, (DWORD)origLen, &wr, NULL);
    WriteFile(hOut, relUtf8,  (DWORD)relLen,  &wr, NULL);
    WriteFile(hOut, binBuf,   bytesRead,      &wr, NULL);
    CloseHandle(hOut);

    HeapFree(GetProcessHeap(), 0, binBuf);
    return 1;
}

static int UnpackBinToCacheW(const wchar_t* inBinW, wchar_t* outOrigScriptW) {
    HANDLE hIn = CreateFileW(inBinW, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hIn == INVALID_HANDLE_VALUE) return 0;

    AVIS_BIN_HEADER hdr;
    DWORD rd = 0;
    if (!ReadFile(hIn, &hdr, sizeof(hdr), &rd, NULL) || rd != sizeof(hdr) || memcmp(hdr.magic, "AVISBIN1", 8) != 0) {
        CloseHandle(hIn);
        return 0;
    }

    char origUtf8[MAX_PATH * 3] = {0};
    char relUtf8[MAX_PATH * 3]  = {0};
    if (hdr.origPathUtf8Len >= sizeof(origUtf8) || hdr.relCacheUtf8Len >= sizeof(relUtf8)) {
        CloseHandle(hIn);
        return 0;
    }

    ReadFile(hIn, origUtf8, hdr.origPathUtf8Len, &rd, NULL);
    origUtf8[hdr.origPathUtf8Len] = '\0';

    ReadFile(hIn, relUtf8, hdr.relCacheUtf8Len, &rd, NULL);
    relUtf8[hdr.relCacheUtf8Len] = '\0';

    wchar_t relCacheW[MAX_PATH] = {0};
    MultiByteToWideChar(CP_UTF8, 0, origUtf8, -1, outOrigScriptW, MAX_PATH);
    MultiByteToWideChar(CP_UTF8, 0, relUtf8,  -1, relCacheW,      MAX_PATH);

    uint8_t* binBuf = (uint8_t*)HeapAlloc(GetProcessHeap(), 0, hdr.binDataLen);
    if (!binBuf) {
        CloseHandle(hIn);
        return 0;
    }
    ReadFile(hIn, binBuf, hdr.binDataLen, &rd, NULL);
    CloseHandle(hIn);

    wchar_t targetCacheBinW[MAX_PATH] = {0};
    _snwprintf_s(targetCacheBinW, MAX_PATH, _TRUNCATE, L"%s\\cache\\%s", g_ExtDir, relCacheW);
    EnsureParentDirectoriesW(targetCacheBinW);

    HANDLE hOut = CreateFileW(targetCacheBinW, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hOut == INVALID_HANDLE_VALUE) {
        HeapFree(GetProcessHeap(), 0, binBuf);
        return 0;
    }

    DWORD wr = 0;
    WriteFile(hOut, binBuf, rd, &wr, NULL);
    CloseHandle(hOut);

    HeapFree(GetProcessHeap(), 0, binBuf);
    return 1;
}

// --- Native PHP Functions Exposed to .avis / .php / .bin Modules ---

PHP_FUNCTION(avis_stream_write) {
    char* str = NULL;
    size_t str_len = 0;
    if (zend_parse_parameters(ZEND_NUM_ARGS(), "s", &str, &str_len) == FAILURE) RETURN_THROWS();
    AvisPhp_StreamAppendUtf8(str, str_len);
    RETURN_LONG((zend_long)str_len);
}

PHP_FUNCTION(avis_set_cdata) {
    char* data = NULL;
    size_t data_len = 0;
    if (zend_parse_parameters(ZEND_NUM_ARGS(), "s", &data, &data_len) == FAILURE) RETURN_THROWS();
    AvisPhp_SetCData(data, (unsigned int)data_len);
    RETURN_TRUE;
}

PHP_FUNCTION(avis_get_cdata) {
    ZEND_PARSE_PARAMETERS_NONE();
    unsigned int sz = AvisPhp_GetCData(NULL, 0);
    if (sz == 0) RETURN_EMPTY_STRING();
    zend_string* out = zend_string_alloc(sz, 0);
    AvisPhp_GetCData(ZSTR_VAL(out), sz);
    ZSTR_VAL(out)[sz] = '\0';
    RETURN_NEW_STR(out);
}

PHP_FUNCTION(avis_console_exec) {
    char *mode = NULL, *path = NULL, *name = NULL, *ext = NULL;
    size_t m_len = 0, p_len = 0, n_len = 0, e_len = 0;
    if (zend_parse_parameters(ZEND_NUM_ARGS(), "ssss", &mode, &m_len, &path, &p_len, &name, &n_len, &ext, &e_len) == FAILURE) RETURN_THROWS();
    RETURN_LONG((zend_long)AvisPhp_CallConsoleExecute(mode, path, name, ext));
}

PHP_FUNCTION(avis_load_bin) {
    char* binPathUtf8 = NULL;
    size_t binPathLen = 0;
    if (zend_parse_parameters(ZEND_NUM_ARGS(), "s", &binPathUtf8, &binPathLen) == FAILURE) RETURN_THROWS();

    wchar_t binPathW[MAX_PATH]    = {0};
    wchar_t origScriptW[MAX_PATH] = {0};
    MultiByteToWideChar(CP_UTF8, 0, binPathUtf8, -1, binPathW, MAX_PATH);

    if (!UnpackBinToCacheW(binPathW, origScriptW)) {
        RETURN_FALSE;
    }

    char origUtf8[MAX_PATH * 3] = {0};
    WideCharToMultiByte(CP_UTF8, 0, origScriptW, -1, origUtf8, sizeof(origUtf8), NULL, NULL);

    zend_file_handle fh;
    memset(&fh, 0, sizeof(fh));
    zend_stream_init_filename(&fh, origUtf8);

    zend_op_array* op_array = zend_compile_file(&fh, ZEND_INCLUDE);
    zend_destroy_file_handle(&fh);

    if (!op_array) {
        RETURN_FALSE;
    }

    ZVAL_UNDEF(return_value);
    zend_execute(op_array, return_value);
    destroy_op_array(op_array);
    efree(op_array);
}

ZEND_BEGIN_ARG_INFO_EX(arginfo_avis_stream_write, 0, 0, 1)
    ZEND_ARG_INFO(0, data)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_INFO_EX(arginfo_avis_set_cdata, 0, 0, 1)
    ZEND_ARG_INFO(0, rawBytes)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_INFO_EX(arginfo_avis_get_cdata, 0, 0, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_INFO_EX(arginfo_avis_console_exec, 0, 0, 4)
    ZEND_ARG_INFO(0, mode)
    ZEND_ARG_INFO(0, path)
    ZEND_ARG_INFO(0, name)
    ZEND_ARG_INFO(0, ext)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_INFO_EX(arginfo_avis_load_bin, 0, 0, 1)
    ZEND_ARG_INFO(0, binFilePath)
ZEND_END_ARG_INFO()

static const zend_function_entry avis_php_functions[] = {
    PHP_FE(avis_stream_write, arginfo_avis_stream_write)
    PHP_FE(avis_set_cdata,    arginfo_avis_set_cdata)
    PHP_FE(avis_get_cdata,    arginfo_avis_get_cdata)
    PHP_FE(avis_console_exec, arginfo_avis_console_exec)
    PHP_FE(avis_load_bin,     arginfo_avis_load_bin)
    PHP_FE_END
};

// --- Embedded PHP SAPI Implementation ---

static int php_embed_startup(sapi_module_struct *sapi_module) {
    return php_module_startup(sapi_module, NULL);
}

static size_t avis_embed_ub_write(const char* str, size_t str_length) {
    AvisPhp_StreamAppendUtf8(str, str_length);
    return str_length;
}

static void avis_embed_flush(void *server_context) { (void)server_context; }
static void avis_embed_send_header(sapi_header_struct *sapi_header, void *server_context) { (void)sapi_header; (void)server_context; }
static int avis_embed_send_headers(sapi_headers_struct *sapi_headers) { (void)sapi_headers; return SAPI_HEADER_SENT_SUCCESSFULLY; }
static char* avis_embed_read_cookies(void) { return NULL; }

static void avis_embed_register_variables(zval *track_vars_array) {
    php_import_environment_variables(track_vars_array);
    php_register_variable("SERVER_SOFTWARE", "AVIS-PHP-Host/1.1", track_vars_array);
    if (g_sessionPathUtf8[0] != '\0') {
        php_register_variable("AVIS_SESSION_FILE", g_sessionPathUtf8, track_vars_array);
    }
}

static void avis_embed_log_message(const char* message, int syslog_type_int) {
    (void)syslog_type_int;
    if (message) {
        AvisPhp_StreamAppendUtf8("[PHP] ", 6);
        AvisPhp_StreamAppendUtf8(message, strlen(message));
        AvisPhp_StreamAppendUtf8("\n", 1);
    }
}

EMBED_SAPI_API sapi_module_struct php_embed_module = {
    "embed",
    "PHP Embedded Library",
    php_embed_startup,
    php_module_shutdown_wrapper,
    NULL,
    NULL,
    avis_embed_ub_write,
    avis_embed_flush,
    NULL,
    NULL,
    php_error,
    NULL,
    avis_embed_send_headers,
    avis_embed_send_header,
    NULL,
    avis_embed_read_cookies,
    avis_embed_register_variables,
    avis_embed_log_message,
    NULL,
    NULL,
    STANDARD_SAPI_MODULE_PROPERTIES
};

EMBED_SAPI_API int php_embed_init(int argc, char **argv) {
    php_tsrm_startup();
#ifdef ZTS
    ZEND_TSRMLS_CACHE_UPDATE();
#endif
    sapi_startup(&php_embed_module);

    if (php_embed_module.startup(&php_embed_module) == FAILURE) {
        return FAILURE;
    }

    SG(request_info).argc = argc;
    SG(request_info).argv = argv;

    if (php_request_startup() == FAILURE) {
        php_module_shutdown();
        return FAILURE;
    }

    SG(headers_sent) = 1;
    SG(request_info).no_headers = 1;
    php_register_variable("PHP_SELF", "-", NULL);

    return SUCCESS;
}

EMBED_SAPI_API void php_embed_shutdown(void) {
    php_request_shutdown((void *)0);
    php_module_shutdown();
    sapi_shutdown();
    tsrm_shutdown();
}

static int Avis_RunEngine(int mode, const wchar_t* inFileW, const wchar_t* outFileW) {
    wchar_t cacheDirW[MAX_PATH]    = {0};
    wchar_t sessionFileW[MAX_PATH] = {0};
    _snwprintf_s(cacheDirW,    MAX_PATH, _TRUNCATE, L"%s\\cache", g_ExtDir);
    _snwprintf_s(sessionFileW, MAX_PATH, _TRUNCATE, L"%s\\cache\\avis_session.bin", g_ExtDir);
    CreateDirectoryW(cacheDirW, NULL);

    wchar_t execScriptW[MAX_PATH] = {0};
    if (mode == 2) {
        if (!UnpackBinToCacheW(inFileW, execScriptW)) {
            WriteCLogW(L"[ERR] Invalid or missing AVISBIN1 file");
            MessageBoxW(NULL, inFileW, L"AVIS Error: Invalid .bin Module", MB_ICONERROR | MB_TOPMOST);
            return 0;
        }
    } else {
        wcsncpy_s(execScriptW, MAX_PATH, inFileW, _TRUNCATE);
    }

    char iniUtf8[MAX_PATH * 3]     = {0};
    char cacheUtf8[MAX_PATH * 3]   = {0};
    char scriptUtf8[MAX_PATH * 3]  = {0};
    char sessionUtf8[MAX_PATH * 3] = {0};

    WideCharToMultiByte(CP_UTF8, 0, g_ExtDir,     -1, iniUtf8,     sizeof(iniUtf8),     NULL, NULL);
    WideCharToMultiByte(CP_UTF8, 0, cacheDirW,    -1, cacheUtf8,   sizeof(cacheUtf8),   NULL, NULL);
    WideCharToMultiByte(CP_UTF8, 0, execScriptW,  -1, scriptUtf8,  sizeof(scriptUtf8),  NULL, NULL);
    WideCharToMultiByte(CP_UTF8, 0, sessionFileW, -1, sessionUtf8, sizeof(sessionUtf8), NULL, NULL);

    char iniEntries[1024] = {0};
    _snprintf_s(
        iniEntries, sizeof(iniEntries), _TRUNCATE,
        "html_errors=0\n"
        "register_argc_argv=1\n"
        "implicit_flush=1\n"
        "output_buffering=0\n"
        "max_execution_time=0\n"
        "max_input_time=-1\n"
        "opcache.enable=1\n"
        "opcache.enable_cli=1\n"
        "opcache.file_cache=\"%s\"\n"
        "opcache.file_cache_only=%d\n",
        cacheUtf8, (mode == 2) ? 1 : 0
    );

    php_embed_module.php_ini_path_override = _strdup(iniUtf8);
    php_embed_module.php_ini_ignore_cwd    = 1;
    php_embed_module.ini_entries           = iniEntries;

    char* argv[2] = { "avis", scriptUtf8 };
    int ok = 0;

    __try {
        if (php_embed_init(2, argv) == FAILURE) {
            WriteCLogW(L"[ERR] php_embed_init failed");
            return 0;
        }
        g_sapiStarted = 1;

        zend_register_functions(NULL, avis_php_functions, NULL, MODULE_PERSISTENT);

        strncpy_s(g_sessionPathUtf8, sizeof(g_sessionPathUtf8), sessionUtf8, _TRUNCATE);
        zval zSess;
        ZVAL_STRING(&zSess, g_sessionPathUtf8);
        zend_hash_str_update(&EG(symbol_table), "AVIS_SESSION_FILE", sizeof("AVIS_SESSION_FILE") - 1, &zSess);

        if (mode == 1) {
            ClearCacheBinsRecursiveW(cacheDirW);

            char compileEval[512] =
                "if (!function_exists('opcache_compile_file')) { echo 'OPcache disabled'; exit(1); }\n"
                "$ok = opcache_compile_file($_SERVER['argv'][1]);\n"
                "if (!$ok) { echo 'opcache_compile_file returned false'; exit(1); }\n";

            zend_first_try {
                ok = (zend_eval_string(compileEval, NULL, "AVIS_BinCompiler") == SUCCESS) ? 1 : 0;
            } zend_catch {
                ok = 0;
            } zend_end_try();

            if (ok) {
                wchar_t generatedBinW[MAX_PATH] = {0};
                if (FindAnyBinRecursiveW(cacheDirW, generatedBinW)) {
                    WriteCLogW(L"[CACHE BIN]");
                    WriteCLogW(generatedBinW);
                    ok = PackageBinFileW(execScriptW, cacheDirW, generatedBinW, outFileW);
                } else {
                    WriteCLogW(L"[ERR] OPcache succeeded but no .bin found in cacheDir");
                    ok = 0;
                }
            }
        } else {
            zend_first_try {
                zend_file_handle file_handle;
                memset(&file_handle, 0, sizeof(file_handle));
                zend_stream_init_filename(&file_handle, scriptUtf8);
                ok = php_execute_script(&file_handle);
                zend_destroy_file_handle(&file_handle);
            } zend_catch {
                ok = 0;
            } zend_end_try();
        }

        php_embed_shutdown();
        g_sapiStarted = 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        wchar_t err[256] = {0};
        _snwprintf_s(err, 256, _TRUNCATE, L"[CRASH] SEH Exception 0x%08X in Avis_RunEngine", GetExceptionCode());
        WriteCLogW(err);
        MessageBoxW(NULL, err, L"AVIS Engine Crash", MB_ICONERROR | MB_TOPMOST);
        return 0;
    }

    if (php_embed_module.php_ini_path_override) {
        free(php_embed_module.php_ini_path_override);
        php_embed_module.php_ini_path_override = NULL;
    }

    return ok ? 1 : 0;
}

// --- Command-Line Flag Parser (-c / -o / -e / direct file) ---

static void CleanPathArgumentW(wchar_t* str) {
    wchar_t* p = str;
    while (*p == L' ' || *p == L'\t' || *p == L'"') p++;
    if (p != str) wmemmove(str, p, wcslen(p) + 1);

    size_t len = wcslen(str);
    while (len > 0 && (str[len - 1] == L' ' || str[len - 1] == L'\t' || str[len - 1] == L'"' || str[len - 1] == L'\r' || str[len - 1] == L'\n')) {
        str[--len] = L'\0';
    }
}

static void ParseCommandArgsW(LPWSTR cmdLine, int* outMode, wchar_t* outIn, wchar_t* outOut) {
    *outMode = 0;
    outIn[0]  = L'\0';
    outOut[0] = L'\0';

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(cmdLine ? cmdLine : L"", &argc);
    if (argv) {
        for (int i = 0; i < argc; i++) {
            if (_wcsicmp(argv[i], L"-c") == 0 && (i + 1) < argc) {
                *outMode = 1;
                wcsncpy_s(outIn, MAX_PATH, argv[++i], _TRUNCATE);
                CleanPathArgumentW(outIn);
            } else if (_wcsicmp(argv[i], L"-o") == 0 && (i + 1) < argc) {
                wcsncpy_s(outOut, MAX_PATH, argv[++i], _TRUNCATE);
                CleanPathArgumentW(outOut);
            } else if (_wcsicmp(argv[i], L"-e") == 0 && (i + 1) < argc) {
                *outMode = 2;
                wcsncpy_s(outIn, MAX_PATH, argv[++i], _TRUNCATE);
                CleanPathArgumentW(outIn);
            } else if (outIn[0] == L'\0') {
                wchar_t cand[MAX_PATH] = {0};
                wcsncpy_s(cand, MAX_PATH, argv[i], _TRUNCATE);
                CleanPathArgumentW(cand);
                size_t len = wcslen(cand);
                if (len > 4 && _wcsicmp(cand + len - 4, L".bin") == 0) {
                    *outMode = 2;
                    wcsncpy_s(outIn, MAX_PATH, cand, _TRUNCATE);
                } else if ((len > 5 && _wcsicmp(cand + len - 5, L".avis") == 0) ||
                           (len > 4 && _wcsicmp(cand + len - 4, L".php")  == 0)) {
                    wcsncpy_s(outIn, MAX_PATH, cand, _TRUNCATE);
                }
            }
        }
        LocalFree(argv);
    }

    if (outIn[0] == L'\0') {
        _snwprintf_s(outIn, MAX_PATH, _TRUNCATE, L"%s\\..\\main.avis", g_ExtDir);
    }
    if (*outMode == 1 && outOut[0] == L'\0') {
        _snwprintf_s(outOut, MAX_PATH, _TRUNCATE, L"%s.bin", outIn);
    }
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)lpvReserved;
    if (fdwReason == DLL_PROCESS_ATTACH) {
        g_hAvisInst = hinstDLL;
        DisableThreadLibraryCalls(hinstDLL);

        GetModuleFileNameW(hinstDLL, g_ExtDir, MAX_PATH);
        wchar_t* slash = wcsrchr(g_ExtDir, L'\\');
        if (slash) *slash = L'\0';
    }
    return TRUE;
}

AVIS_EXPORT void CALLBACK Avis_EntryW(HWND hwnd, HINSTANCE hinst, LPWSTR lpszCmdLine, int nCmdShow) {
    (void)hwnd; (void)hinst; (void)nCmdShow;

    wchar_t logPath[MAX_PATH] = {0};
    _snwprintf_s(logPath, MAX_PATH, _TRUNCATE, L"%s\\dll_boot.log", g_ExtDir);
    DeleteFileW(logPath);

    SetDllDirectoryW(g_ExtDir);
    AvisPhp_StreamClear();

    int mode = 0;
    wchar_t inFileW[MAX_PATH]  = {0};
    wchar_t outFileW[MAX_PATH] = {0};

    LPWSTR rawCmd = (lpszCmdLine && lpszCmdLine[0] != L'\0') ? lpszCmdLine : GetCommandLineW();
    ParseCommandArgsW(rawCmd, &mode, inFileW, outFileW);

    WriteCLogW(mode == 1 ? L"[MODE 1] Compile (-c -> -o)" : (mode == 2 ? L"[MODE 2] Execute .bin (-e)" : L"[MODE 0] Execute Script"));
    WriteCLogW(inFileW);

    if (GetFileAttributesW(inFileW) == INVALID_FILE_ATTRIBUTES) {
        WriteCLogW(L"[ERR] Input file not found");
        MessageBoxW(NULL, inFileW, L"AVIS Error: Input File Not Found", MB_ICONERROR | MB_TOPMOST);
        return;
    }

    int ok = Avis_RunEngine(mode, inFileW, outFileW);

    if (mode == 1) {
        if (ok) {
            WriteCLogW(L"[OK] Compiled .bin module:");
            WriteCLogW(outFileW);
            MessageBoxW(NULL, outFileW, L"AVIS .bin Compiled Successfully", MB_ICONINFORMATION | MB_TOPMOST);
        } else {
            WriteCLogW(L"[ERR] .bin compilation failed");
            MessageBoxA(NULL, g_streamLen > 0 ? g_streamBuf : "OPcache compilation failed.", "AVIS .bin Compiler Error", MB_ICONERROR | MB_TOPMOST);
        }
    } else if (!ok && g_streamLen > 0) {
        MessageBoxA(NULL, g_streamBuf, "AVIS PHP Runtime Error", MB_ICONERROR | MB_TOPMOST);
    }
}

AVIS_EXPORT void CALLBACK Avis_Entry(HWND hwnd, HINSTANCE hinst, LPSTR lpszCmdLine, int nCmdShow) {
    wchar_t cmdW[1024] = {0};
    if (lpszCmdLine && lpszCmdLine[0] != L'\0') {
        MultiByteToWideChar(CP_ACP, 0, lpszCmdLine, -1, cmdW, 1024);
    }
    Avis_EntryW(hwnd, hinst, cmdW, nCmdShow);
}
