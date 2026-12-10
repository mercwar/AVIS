#ifndef MAIN_GENERATION_H
#define MAIN_GENERATION_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <WebView2.h>
#include "cJSON.h"

#define MAX_ISSUE_NODES 64
#define MAX_PROMPT_CAPACITY (8u * 1024u * 1024u)
#define MAX_JSON_BYTES      (4u * 1024u * 1024u)

typedef struct {
    char *prompt;
    char *filenameUtf8;
    char *labelUtf8;
    BOOL downloaded;
    wchar_t outputPath[MAX_PATH];
    char created[32];
} GenerationNode;

typedef struct MessageHandler {
    ICoreWebView2WebMessageReceivedEventHandler iface;
    LONG refCount;
    ICoreWebView2 *webView;
    HWND hImageStatic;
    HWND hParent;
    HWND hStatusEdit;

    GenerationNode nodes[MAX_ISSUE_NODES];
    int nodeCount;
    int currentNode;
    BOOL issueMode;
    BOOL waiting;

    wchar_t outputFolder[MAX_PATH];
    wchar_t configPath[MAX_PATH];
    wchar_t scriptPath[MAX_PATH];

    int volume;
    char *issueNumber;
    char *issueTitle;
    char *issueSubtitle;
} MessageHandler;

HRESULT GeneratorEnsureReceiver(
    ICoreWebView2 *webView,
    HWND hImageStatic,
    HWND hParent,
    HWND hStatusEdit);

HRESULT GeneratorExecutePrompt(
    ICoreWebView2 *webView,
    const char *utf8Prompt);

char *GeneratorBuildNodePrompt(
    const cJSON *root,
    const cJSON *issue,
    const cJSON *node);

void GeneratorFreeIssueNodes(MessageHandler *handler);
BOOL GeneratorSaveManifest(MessageHandler *handler);
BOOL GeneratorSaveOriginalJson(const wchar_t *path, const char *json);

void ExecuteWebGenerationAndSetupReceiver(
    ICoreWebView2 *webView,
    HWND promptEdit,
    HWND imageStatic,
    HWND parent);

void ParsePastedJsonAndBuildScripts(
    HWND jsonEdit,
    ICoreWebView2 *webView,
    HWND imageStatic,
    HWND parent,
    HWND statusEdit);

#endif