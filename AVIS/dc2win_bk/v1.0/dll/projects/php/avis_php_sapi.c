// Enable Thread-Safe (ZTS) globals matching php8ts.lib
#define ZTS 1
#define PHP_WIN32 1
#define ZEND_WIN32 1
#define WIN32_LEAN_AND_MEAN

#include <intsafe.h>

#pragma warning(push, 0)
#include <main/php.h>
#include <main/SAPI.h>
#include <main/php_main.h>
#include <main/php_variables.h>
#include <zend_API.h>
#include <zend_exceptions.h>
#pragma warning(pop)

// Forward bridge declarations to avoid typedef collisions with windows.h
extern void         AvisPhp_StreamAppendUtf8(const char* str, size_t len);
extern void         AvisPhp_StreamClear(void);
extern int          AvisPhp_SetCData(const void* pData, unsigned int byteSize);
extern unsigned int AvisPhp_GetCData(void* outBuf, unsigned int maxBytes);
extern int          AvisPhp_CallConsoleExecute(const char* mode, const char* path, const char* name, const char* extension);


static int g_sapiStarted = 0;
static char g_sessionPathUtf8[260] = { 0 };

// --- PHP Functions Exposed Directly to Your Game PHP Scripts ---

// PHP: avis_stream_write(string $data)
PHP_FUNCTION(avis_stream_write) {
    char* str = NULL;
    size_t str_len = 0;
    if (zend_parse_parameters(ZEND_NUM_ARGS(), "s", &str, &str_len) == FAILURE) {
        RETURN_THROWS();
    }
    AvisPhp_StreamAppendUtf8(str, str_len);
    RETURN_LONG((zend_long)str_len);
}

// PHP: avis_set_cdata(string $rawBytes) -> stores binary/string cdata for AVIS or game window
PHP_FUNCTION(avis_set_cdata) {
    char* data = NULL;
    size_t data_len = 0;
    if (zend_parse_parameters(ZEND_NUM_ARGS(), "s", &data, &data_len) == FAILURE) {
        RETURN_THROWS();
    }
    AvisPhp_SetCData(data, (unsigned int)data_len);
    RETURN_TRUE;
}

// PHP: avis_get_cdata(): string -> reads binary/string cdata sent from AVIS into PHP
PHP_FUNCTION(avis_get_cdata) {
    ZEND_PARSE_PARAMETERS_NONE();
    unsigned int sz = AvisPhp_GetCData(NULL, 0);
    if (sz == 0) {
        RETURN_EMPTY_STRING();
    }
    zend_string* out = zend_string_alloc(sz, 0);
    AvisPhp_GetCData(ZSTR_VAL(out), sz);
    ZSTR_VAL(out)[sz] = '\0';
    RETURN_NEW_STR(out);
}

// PHP: avis_console_exec(string $mode, string $path, string $name, string $ext): int
PHP_FUNCTION(avis_console_exec) {
    char *mode = NULL, *path = NULL, *name = NULL, *ext = NULL;
    size_t m_len = 0, p_len = 0, n_len = 0, e_len = 0;
    if (zend_parse_parameters(ZEND_NUM_ARGS(), "ssss", &mode, &m_len, &path, &p_len, &name, &n_len, &ext, &e_len) == FAILURE) {
        RETURN_THROWS();
    }
    int res = AvisPhp_CallConsoleExecute(mode, path, name, ext);
    RETURN_LONG((zend_long)res);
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

static const zend_function_entry avis_php_functions[] = {
    PHP_FE(avis_stream_write, arginfo_avis_stream_write)
    PHP_FE(avis_set_cdata,    arginfo_avis_set_cdata)
    PHP_FE(avis_get_cdata,    arginfo_avis_get_cdata)
    PHP_FE(avis_console_exec, arginfo_avis_console_exec)
    PHP_FE_END
};

// --- Custom Apache-Style SAPI Module Callbacks ---

static size_t avis_sapi_ub_write(const char* str, size_t str_length) {
    AvisPhp_StreamAppendUtf8(str, str_length);
    return str_length;
}

static void avis_sapi_flush(void* server_context) {
    (void)server_context;
}

static void avis_sapi_send_header(sapi_header_struct* sapi_header, void* server_context) {
    (void)sapi_header;
    (void)server_context;
}

static int avis_sapi_send_headers(sapi_headers_struct* sapi_headers) {
    (void)sapi_headers;
    return SAPI_HEADER_SENT_SUCCESSFULLY;
}

static char* avis_sapi_read_cookies(void) {
    return NULL;
}

static void avis_sapi_register_variables(zval* track_vars_array) {
    php_register_variable("SERVER_SOFTWARE", "AVIS-PHP-Host/1.0", track_vars_array);
    php_register_variable("GATEWAY_INTERFACE", "AVIS-SAPI/1.0", track_vars_array);
    if (g_sessionPathUtf8[0] != '\0') {
        php_register_variable("AVIS_SESSION_FILE", g_sessionPathUtf8, track_vars_array);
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
    "avis_php",                     // name
    "AVIS Game & Window Host SAPI", // pretty_name
    NULL,                           // startup (called explicitly)
    php_module_shutdown_wrapper,    // shutdown
    NULL,                           // activate
    NULL,                           // deactivate
    avis_sapi_ub_write,             // unbuffered write -> streams straight to AVIS
    avis_sapi_flush,                // flush
    NULL,                           // get_stat
    NULL,                           // getenv
    php_error,                      // sapi_error
    NULL,                           // header_handler
    avis_sapi_send_headers,         // send_headers
    avis_sapi_send_header,          // send_header
    NULL,                           // read_post
    avis_sapi_read_cookies,         // read_cookies
    avis_sapi_register_variables,   // register_server_variables ($_SERVER['AVIS_SESSION_FILE'])
    avis_sapi_log_message,          // log_message
    NULL,                           // get_request_time
    NULL,                           // terminate_process
    STANDARD_SAPI_MODULE_PROPERTIES
};

int AvisPhp_SapiStartup(const char* iniPathUtf8) {
    if (g_sapiStarted) return 1;

    sapi_startup(&avis_sapi_module);

    if (iniPathUtf8 && iniPathUtf8[0] != '\0') {
        avis_sapi_module.php_ini_path_override = _strdup(iniPathUtf8);
    }
    avis_sapi_module.php_ini_ignore_cwd = 1;

    if (php_module_startup(&avis_sapi_module, NULL) == FAILURE) {
        sapi_shutdown();
        return 0;
    }

    if (zend_register_functions(NULL, avis_php_functions, NULL, MODULE_PERSISTENT) == FAILURE) {
        php_module_shutdown();
        sapi_shutdown();
        return 0;
    }

    g_sapiStarted = 1;
    return 1;
}

void AvisPhp_SapiShutdown(void) {
    if (!g_sapiStarted) return;
    php_module_shutdown();
    sapi_shutdown();
    if (avis_sapi_module.php_ini_path_override) {
        free(avis_sapi_module.php_ini_path_override);
        avis_sapi_module.php_ini_path_override = NULL;
    }
    g_sapiStarted = 0;
}

int AvisPhp_SapiExecFile(const char* scriptUtf8, const char* sessionUtf8) {
    if (!g_sapiStarted || !scriptUtf8) return 0;

    if (sessionUtf8) {
        strncpy_s(g_sessionPathUtf8, sizeof(g_sessionPathUtf8), sessionUtf8, _TRUNCATE);
    } else {
        g_sessionPathUtf8[0] = '\0';
    }

    SG(request_info).path_translated = (char*)scriptUtf8;
    SG(request_info).request_method  = "CLI";
    SG(options) |= SAPI_OPTION_NO_CHDIR;

    if (php_request_startup() == FAILURE) {
        return 0;
    }

    // If a session file switch was set, expose $AVIS_SESSION_FILE in global scope before running script
    if (g_sessionPathUtf8[0] != '\0') {
        zval zSess;
        ZVAL_STRING(&zSess, g_sessionPathUtf8);
        zend_hash_str_update(&EG(symbol_table), "AVIS_SESSION_FILE", sizeof("AVIS_SESSION_FILE") - 1, &zSess);
    }

    zend_file_handle file_handle;
    zend_stream_init_filename(&file_handle, scriptUtf8);

    int ok = php_execute_script(&file_handle);
    zend_destroy_file_handle(&file_handle);

    php_request_shutdown(NULL);
    return ok ? 1 : 0;
}

int AvisPhp_SapiEvalCode(const char* codeUtf8, const char* sessionUtf8) {
    if (!g_sapiStarted || !codeUtf8) return 0;

    if (sessionUtf8) {
        strncpy_s(g_sessionPathUtf8, sizeof(g_sessionPathUtf8), sessionUtf8, _TRUNCATE);
    } else {
        g_sessionPathUtf8[0] = '\0';
    }

    SG(options) |= SAPI_OPTION_NO_CHDIR;
    if (php_request_startup() == FAILURE) {
        return 0;
    }

    if (g_sessionPathUtf8[0] != '\0') {
        zval zSess;
        ZVAL_STRING(&zSess, g_sessionPathUtf8);
        zend_hash_str_update(&EG(symbol_table), "AVIS_SESSION_FILE", sizeof("AVIS_SESSION_FILE") - 1, &zSess);
    }

    zend_result res = zend_eval_string((char*)codeUtf8, NULL, "AVIS_Inline_Eval");
    php_request_shutdown(NULL);
    return (res == SUCCESS) ? 1 : 0;
}
