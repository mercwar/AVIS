@echo off
setlocal EnableDelayedExpansion

set "ROOT=C:\Mercwar-AI\dc2win\dc2win_bk\AVIS\v1.1"
set "PHP_INC=%ROOT%\php-dev\include"
set "PHP_LIB_DIR=%ROOT%\php-dev\lib"

where cl.exe >nul 2>&1
if errorlevel 1 (
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    if exist "!VSWHERE!" (
        for /f "usebackq tokens=*" %%I in (`"!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
            set "VS_PATH=%%I"
        )
    )
    if defined VS_PATH if exist "!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat" (
        call "!VS_PATH!\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
    )
)

echo [1/2] Writing php_embed.c...
(
    echo #define ZTS 1
    echo #define PHP_WIN32 1
    echo #define ZEND_WIN32 1
    echo #include ^<sapi/embed/php_embed.h^>
    echo.
    echo #ifdef ZTS
    echo ZEND_TSRMLS_CACHE_DEFINE(^)
    echo #endif
    echo.
    echo static int php_embed_startup(sapi_module_struct *sapi_module^) {
    echo     return php_module_startup(sapi_module, NULL^);
    echo }
    echo static size_t php_embed_ub_write(const char *str, size_t str_length^) {
    echo     return str_length;
    echo }
    echo static void php_embed_flush(void *server_context^) { (void^)server_context; }
    echo static void php_embed_send_header(sapi_header_struct *sapi_header, void *server_context^) { (void^)sapi_header; (void^)server_context; }
    echo static int php_embed_send_headers(sapi_headers_struct *sapi_headers^) { (void^)sapi_headers; return SAPI_HEADER_SENT_SUCCESSFULLY; }
    echo static char *php_embed_read_cookies(void^) { return NULL; }
    echo static void php_embed_register_variables(zval *track_vars_array^) { php_import_environment_variables(track_vars_array^); }
    echo static void php_embed_log_message(const char *message, int syslog_type_int^) { (void^)message; (void^)syslog_type_int; }
    echo.
    echo EMBED_SAPI_API sapi_module_struct php_embed_module = {
    echo     "embed", "PHP Embedded Library", php_embed_startup, php_module_shutdown_wrapper,
    echo     NULL, NULL, php_embed_ub_write, php_embed_flush, NULL, NULL, php_error, NULL,
    echo     php_embed_send_headers, php_embed_send_header, NULL, php_embed_read_cookies,
    echo     php_embed_register_variables, php_embed_log_message, NULL, NULL,
    echo     STANDARD_SAPI_MODULE_PROPERTIES
    echo };
    echo.
    echo EMBED_SAPI_API int php_embed_init(int argc, char **argv^) {
    echo     php_tsrm_startup(^);
    echo #ifdef ZTS
    echo     ZEND_TSRMLS_CACHE_UPDATE(^);
    echo #endif
    echo     sapi_startup(^&php_embed_module^);
    echo     php_embed_module.ini_entries = "html_errors=0\nregister_argc_argv=1\nimplicit_flush=1\noutput_buffering=0\nmax_execution_time=0\nmax_input_time=-1\n";
    echo     if (php_embed_module.startup(^&php_embed_module^) == FAILURE^) return FAILURE;
    echo     SG(request_info^).argc = argc;
    echo     SG(request_info^).argv = argv;
    echo     if (php_request_startup(^) == FAILURE^) { php_module_shutdown(^); return FAILURE; }
    echo     SG(headers_sent^) = 1;
    echo     SG(request_info^).no_headers = 1;
    echo     php_register_variable("PHP_SELF", "-", NULL^);
    echo     return SUCCESS;
    echo }
    echo.
    echo EMBED_SAPI_API void php_embed_shutdown(void^) {
    echo     php_request_shutdown((void *^)0^);
    echo     php_module_shutdown(^);
    echo     sapi_shutdown(^);
    echo     tsrm_shutdown(^);
    echo }
) > "%ROOT%\php_embed.c"

echo [2/2] Compiling php8embed.lib into %PHP_LIB_DIR%\php8embed.lib...
cl.exe /nologo /O2 /c "%ROOT%\php_embed.c" /I"%PHP_INC%" /I"%PHP_INC%\main" /I"%PHP_INC%\Zend" /I"%PHP_INC%\TSRM" /Fo:"%ROOT%\php_embed.obj"
if errorlevel 1 (
    echo [ERROR] Failed to compile php_embed.c
    pause
    exit /b 1
)

lib.exe /nologo "%ROOT%\php_embed.obj" /OUT:"%PHP_LIB_DIR%\php8embed.lib"
del /q "%ROOT%\php_embed.c" "%ROOT%\php_embed.obj" >nul 2>&1

echo [DONE] Created %PHP_LIB_DIR%\php8embed.lib
pause
endlocal
