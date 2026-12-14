#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <WebView2.h>

#ifdef __cplusplus
extern "C" {
#endif

void LoadAndDisplayImage(HWND hStaticCtrl, const wchar_t *filePath);
void SaveCurrentImageAs(HWND hParent);

void ExecuteWebGenerationAndSetupReceiver(
    ICoreWebView2 *webView,
    HWND hPromptEdit,
    HWND hImageStatic,
    HWND hParent);

void ParsePastedJsonAndBuildScripts(
    HWND hJsonEdit,
    ICoreWebView2 *webView,
    HWND hImageStatic,
    HWND hParent,
    HWND hStatusEdit);

#ifdef __cplusplus
}
#endif