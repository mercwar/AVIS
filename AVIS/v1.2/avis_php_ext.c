#include "avis_internal.h"

#ifdef ZTS
ZEND_TSRMLS_CACHE_DEFINE()
#endif

static char g_iniEntriesBuf[1024] = {0};
static int  g_didShowZendError    = 0;
static void (*g_orig_zend_error_cb)(int type, zend_string *error_filename, const uint32_t error_lineno, zend_string *message) = NULL;

int Avis_DidShowZendError(void) {
    return g_didShowZendError;
}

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

    if (!(op_array->fn_flags & ZEND_ACC_IMMUTABLE)) {
        destroy_op_array(op_array);
        efree(op_array);
    }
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

static zend_module_entry avis_module_entry = {
    STANDARD_MODULE_HEADER,
    "avis",
    avis_php_functions,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    "1.2",
    STANDARD_MODULE_PROPERTIES
};

static int avis_sapi_startup(sapi_module_struct *sapi_module) {
    return php_module_startup(sapi_module, &avis_module_entry);
}

static size_t avis_sapi_ub_write(const char* str, size_t str_length) {
    AvisPhp_StreamAppendUtf8(str, str_length);
    return str_length;
}

static void avis_sapi_flush(void *server_context) {
    (void)server_context;
}

static void avis_sapi_send_header(sapi_header_struct *sapi_header, void *server_context) {
    (void)sapi_header;
    (void)server_context;
}

static int avis_sapi_send_headers(sapi_headers_struct *sapi_headers) {
    (void)sapi_headers;
    return SAPI_HEADER_SENT_SUCCESSFULLY;
}

static char* avis_sapi_read_cookies(void) {
    return NULL;
}

static void avis_sapi_register_variables(zval *track_vars_array) {
    php_import_environment_variables(track_vars_array);
    php_register_variable("SERVER_SOFTWARE", "AVIS-PHP-Host/1.2", track_vars_array);
    const char* sess = Avis_GetSessionPathUtf8();
    if (sess && sess[0] != '\0') {
        php_register_variable("AVIS_SESSION_FILE", sess, track_vars_array);
    }
}

static void avis_sapi_log_message(const char* message, int syslog_type_int) {
    (void)syslog_type_int;
    if (message) {
        AvisPhp_StreamAppendUtf8("[PHP] ", 6);
        AvisPhp_StreamAppendUtf8(message, strlen(message));
        AvisPhp_StreamAppendUtf8("\n", 1);
    }
}

static sapi_module_struct avis_sapi_module = {
    "embed",
    "AVIS PHP Embedded Host",
    avis_sapi_startup,
    php_module_shutdown_wrapper,
    NULL,
    NULL,
    avis_sapi_ub_write,
    avis_sapi_flush,
    NULL,
    NULL,
    php_error,
    NULL,
    avis_sapi_send_headers,
    avis_sapi_send_header,
    NULL,
    avis_sapi_read_cookies,
    avis_sapi_register_variables,
    avis_sapi_log_message,
    NULL,
    NULL,
    STANDARD_SAPI_MODULE_PROPERTIES
};

static void Avis_ZendErrorCallback(int type, zend_string *error_filename, const uint32_t error_lineno, zend_string *message) {
    int isFatalOrError = (type & (E_ERROR | E_PARSE | E_CORE_ERROR | E_COMPILE_ERROR | E_USER_ERROR | E_RECOVERABLE_ERROR)) != 0;

    if (isFatalOrError) {
        const char* fileStr = error_filename ? ZSTR_VAL(error_filename) : "[unknown]";
        const char* msgStr  = message ? ZSTR_VAL(message) : "Unhandled PHP Error";

        const char* title = "AVIS PHP Runtime Error";
        if (type & (E_PARSE | E_COMPILE_ERROR)) {
            title = "AVIS PHP Syntax / Compile Error";
        } else if (type & E_USER_ERROR) {
            title = "AVIS User Triggered Error";
        }

        char traceBuf[4096] = {0};
        size_t off = 0;
        if (Avis_IsSapiStarted()) {
            zend_execute_data *ex = EG(current_execute_data);
            int depth = 0;
            while (ex && depth < 32 && off + 256 < sizeof(traceBuf)) {
                if (ex->func && ex->func->common.function_name) {
                    const char* fn = ZSTR_VAL(ex->func->common.function_name);
                    const char* fFile = (ex->func->type == ZEND_USER_FUNCTION && ex->func->op_array.filename)
                        ? ZSTR_VAL(ex->func->op_array.filename) : "[internal]";
                    uint32_t fLine = (ex->opline) ? ex->opline->lineno : 0;
                    int n = _snprintf_s(traceBuf + off, sizeof(traceBuf) - off, _TRUNCATE,
                        "%s() at %s:%u\n", fn, fFile, fLine);
                    if (n > 0) off += (size_t)n;
                }
                ex = ex->prev_execute_data;
                depth++;
            }
        }

        if (off == 0) {
            _snprintf_s(traceBuf, sizeof(traceBuf), _TRUNCATE,
                "Triggered at %s:%u (Zend error type %d)", fileStr, error_lineno, type);
        }

        g_didShowZendError = 1;
        int choice = Avis_ShowErrorReportA(title, fileStr, (int)error_lineno, msgStr, traceBuf);
        if (choice == 1 && !(type & (E_PARSE | E_COMPILE_ERROR | E_CORE_ERROR))) {
            return;
        }
    }

    if (g_orig_zend_error_cb) {
        g_orig_zend_error_cb(type, error_filename, error_lineno, message);
    }
}

static int Avis_SapiInit(int argc, char **argv, const char* scriptPathUtf8) {
    WriteCLogW(L"[SAPI] 1. php_tsrm_startup...");
    _putenv("USE_ZEND_ALLOC=0");
    php_tsrm_startup();
#ifdef ZTS
    ZEND_TSRMLS_CACHE_UPDATE();
#endif

    static char exeLocUtf8[MAX_PATH * 3] = {0};
    wchar_t dllFullW[MAX_PATH] = {0};
    _snwprintf_s(dllFullW, MAX_PATH, _TRUNCATE, L"%s\\avis.dll", Avis_GetExtDir());
    WideCharToMultiByte(CP_UTF8, 0, dllFullW, -1, exeLocUtf8, sizeof(exeLocUtf8), NULL, NULL);
    avis_sapi_module.executable_location = exeLocUtf8;

    WriteCLogW(L"[SAPI] 2. sapi_startup...");
    sapi_startup(&avis_sapi_module);

    SG(options) |= SAPI_OPTION_NO_CHDIR;
    SG(request_info).argc = argc;
    SG(request_info).argv = argv;
    SG(request_info).path_translated = (char*)scriptPathUtf8;

    WriteCLogW(L"[SAPI] 3. php_module_startup...");
    int modOk = FAILURE;
    zend_first_try {
        modOk = avis_sapi_module.startup(&avis_sapi_module);
    } zend_catch {
        WriteCLogW(L"[ERR] zend_bailout inside php_module_startup");
        modOk = FAILURE;
    } zend_end_try();

    if (modOk == FAILURE) {
        WriteCLogW(L"[ERR] php_module_startup returned FAILURE");
        return FAILURE;
    }

    WriteCLogW(L"[SAPI] 4. php_request_startup...");
    if (php_request_startup() == FAILURE) {
        WriteCLogW(L"[ERR] php_request_startup returned FAILURE");
        php_module_shutdown();
        return FAILURE;
    }

    if (!g_orig_zend_error_cb) {
        g_orig_zend_error_cb = zend_error_cb;
    }
    zend_error_cb = Avis_ZendErrorCallback;

    SG(headers_sent) = 1;
    SG(request_info).no_headers = 1;
    php_register_variable("PHP_SELF", (char*)scriptPathUtf8, NULL);

    zend_string* maxExecKey = zend_string_init("max_execution_time", sizeof("max_execution_time") - 1, 0);
    zend_alter_ini_entry_chars(maxExecKey, "0", 1, PHP_INI_SYSTEM, PHP_INI_STAGE_RUNTIME);
    zend_string_release(maxExecKey);

    WriteCLogW(L"[SAPI] 5. Ready");
    return SUCCESS;
}
static void Avis_SapiShutdown(void) {
    if (g_orig_zend_error_cb) {
        zend_error_cb = g_orig_zend_error_cb;
        g_orig_zend_error_cb = NULL;
    }

    WriteCLogW(L"[SHUTDOWN] php_request_shutdown...");
    __try {
        php_request_shutdown((void *)0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        WriteCLogW(L"[WARN] SEH in php_request_shutdown");
    }

    WriteCLogW(L"[SHUTDOWN] php_module_shutdown...");
    __try {
        php_module_shutdown();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        WriteCLogW(L"[WARN] SEH in php_module_shutdown");
    }

    WriteCLogW(L"[SHUTDOWN] sapi_shutdown...");
    __try {
        sapi_shutdown();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        WriteCLogW(L"[WARN] SEH in sapi_shutdown");
    }

    WriteCLogW(L"[SHUTDOWN] tsrm_shutdown...");
    __try {
        tsrm_shutdown();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        WriteCLogW(L"[WARN] SEH in tsrm_shutdown");
    }

    WriteCLogW(L"[SHUTDOWN] complete");
}

int Avis_RunEngine(int mode, const wchar_t* inFileW, const wchar_t* outFileW) {
    g_didShowZendError = 0;

    const wchar_t* extDir = Avis_GetExtDir();
    SetCurrentDirectoryW(extDir);

    wchar_t cacheDirW[MAX_PATH]    = {0};
    wchar_t sessionFileW[MAX_PATH] = {0};
    _snwprintf_s(cacheDirW,    MAX_PATH, _TRUNCATE, L"%s\\cache", extDir);
    _snwprintf_s(sessionFileW, MAX_PATH, _TRUNCATE, L"%s\\cache\\avis_session.bin", extDir);
    CreateDirectoryW(cacheDirW, NULL);
    if (mode != 2) {
        ClearCacheBinsRecursiveW(cacheDirW);
    }

    wchar_t execScriptW[MAX_PATH] = {0};
    if (mode == 2) {
        if (!UnpackBinToCacheW(inFileW, execScriptW)) {
            WriteCLogW(L"[ERR] Invalid or missing AVISBIN1 file");
            Avis_ShowErrorReportW(
                L"AVIS Error: Invalid .bin Module",
                inFileW,
                0,
                L"UnpackBinToCacheW() rejected this .bin module (invalid AVISBIN1 header or corrupted payload).",
                L"Triggered in Avis_RunEngine() during Mode 2 (.bin execution)."
            );
            return 0;
        }
    } else {
        wcsncpy_s(execScriptW, MAX_PATH, inFileW, _TRUNCATE);
    }

    char cacheUtf8[MAX_PATH * 3]   = {0};
    char scriptUtf8[MAX_PATH * 3]  = {0};
    char sessionUtf8[MAX_PATH * 3] = {0};

    WideCharToMultiByte(CP_UTF8, 0, cacheDirW,    -1, cacheUtf8,   sizeof(cacheUtf8),   NULL, NULL);
    WideCharToMultiByte(CP_UTF8, 0, execScriptW,  -1, scriptUtf8,  sizeof(scriptUtf8),  NULL, NULL);
    WideCharToMultiByte(CP_UTF8, 0, sessionFileW, -1, sessionUtf8, sizeof(sessionUtf8), NULL, NULL);

    if (mode == 1) {
        _snprintf_s(
            g_iniEntriesBuf, sizeof(g_iniEntriesBuf), _TRUNCATE,
            "html_errors=0\n"
            "register_argc_argv=1\n"
            "implicit_flush=1\n"
            "output_buffering=0\n"
            "max_execution_time=0\n"
            "max_input_time=-1\n"
            "opcache.enable=1\n"
            "opcache.enable_cli=1\n"
            "opcache.validate_timestamps=0\n"
            "opcache.file_cache=\"%s\"\n"
            "opcache.file_cache_only=0\n",
            cacheUtf8
        );
    } else {
        _snprintf_s(
            g_iniEntriesBuf, sizeof(g_iniEntriesBuf), _TRUNCATE,
            "html_errors=0\n"
            "register_argc_argv=1\n"
            "implicit_flush=1\n"
            "output_buffering=0\n"
            "max_execution_time=0\n"
            "max_input_time=-1\n"
        );
    }

    avis_sapi_module.php_ini_path_override = NULL;
    avis_sapi_module.php_ini_ignore_cwd    = 0;
    avis_sapi_module.ini_entries           = g_iniEntriesBuf;

    char* argv[2] = { "avis", scriptUtf8 };
    int ok = 0;

    __try {
        if (Avis_SapiInit(2, argv, scriptUtf8) == FAILURE) {
            WriteCLogW(L"[ERR] Avis_SapiInit failed");
            char inFileA[MAX_PATH] = {0};
            WideCharToMultiByte(CP_UTF8, 0, inFileW, -1, inFileA, MAX_PATH, NULL, NULL);
            const char* sBuf = AvisPhp_StreamGetBuffer();
            Avis_ShowErrorReportA(
                "AVIS Engine Startup Error",
                inFileA,
                0,
                (sBuf && sBuf[0] != '\0') ? sBuf : "Avis_SapiInit() failed to initialize the embedded PHP 8 runtime.",
                "Check ext\\dll_boot.log and ext\\php.ini."
            );
            return 0;
        }
        Avis_SetSapiStarted(1);

        Avis_SetSessionPathUtf8(sessionUtf8);
        zval zSess;
        ZVAL_STRING(&zSess, Avis_GetSessionPathUtf8());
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
            WriteCLogW(L"[EXEC] php_execute_script...");
            zend_first_try {
                zend_file_handle file_handle;
                memset(&file_handle, 0, sizeof(file_handle));
                zend_stream_init_filename(&file_handle, scriptUtf8);
                ok = php_execute_script(&file_handle);
                zend_destroy_file_handle(&file_handle);
            } zend_catch {
                WriteCLogW(L"[EXEC] zend_catch triggered");
                ok = 0;
            } zend_end_try();
        }

        Avis_SapiShutdown();
        Avis_SetSapiStarted(0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        wchar_t err[512] = {0};
        wchar_t activeFileW[MAX_PATH] = {0};
        wchar_t streamW[8192] = {0};

        const char* activeFile = zend_get_executed_filename();
        uint32_t activeLine    = zend_get_executed_lineno();
        const char* streamA    = AvisPhp_StreamGetBuffer();

        if (activeFile && activeFile[0] != '\0') {
            MultiByteToWideChar(CP_UTF8, 0, activeFile, -1, activeFileW, MAX_PATH);
        } else {
            wcsncpy_s(activeFileW, MAX_PATH, inFileW, _TRUNCATE);
        }

        if (streamA && streamA[0] != '\0') {
            MultiByteToWideChar(CP_UTF8, 0, streamA, -1, streamW, _countof(streamW));
        }

        _snwprintf_s(
            err, 512, _TRUNCATE,
            L"[CRASH] SEH 0x%08X in Avis_RunEngine at %s:%u",
            GetExceptionCode(),
            activeFileW,
            activeLine
        );
        WriteCLogW(err);

        if (Avis_ShowErrorReportW(
                L"AVIS Engine Crash / Runtime Error",
                activeFileW,
                (int)activeLine,
                err,
                streamW
            ) == 0) {
            ExitProcess(1);
        }

        ok = 0;
    }

    return ok ? 1 : 0;
}
