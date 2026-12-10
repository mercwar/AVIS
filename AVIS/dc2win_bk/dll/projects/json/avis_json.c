#define AVIS_JSON_EXPORTS
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "avis_json.h"

#define MAX_JSON_HANDLES 256

typedef enum {
    JTYPE_NULL = 0,
    JTYPE_BOOL,
    JTYPE_NUMBER,
    JTYPE_STRING,
    JTYPE_ARRAY,
    JTYPE_OBJECT
} JsonNodeType;

typedef struct JsonNode {
    JsonNodeType     type;
    char*            key;
    char*            strVal;
    double           numVal;
    int              boolVal;
    struct JsonNode* child;
    struct JsonNode* next;
    int              isBorrowed;
} JsonNode;

typedef struct {
    int              inUse;
    AVIS_JSON_HANDLE handleId;
    JsonNode*        root;
} JsonSlot;

static JsonSlot         g_slots[MAX_JSON_HANDLES];
static AVIS_JSON_HANDLE g_nextHandle = 0x2000ULL;

/* ============================================================================
 * Internal UTF-8 / Wide Helpers & Handle Table
 * ============================================================================ */

static char* WideToUtf8Alloc(const AVIS_WCHAR* wStr) {
    if (!wStr) return _strdup("");
    int bytes = WideCharToMultiByte(CP_UTF8, 0, wStr, -1, NULL, 0, NULL, NULL);
    if (bytes <= 0) return _strdup("");
    char* out = (char*)calloc((size_t)bytes, 1);
    if (out) WideCharToMultiByte(CP_UTF8, 0, wStr, -1, out, bytes, NULL, NULL);
    return out;
}

static int Utf8ToWideBuf(const char* uStr, AVIS_WCHAR* outBuf, int maxChars) {
    if (!outBuf || maxChars <= 0) return 0;
    outBuf[0] = 0;
    if (!uStr || !*uStr) return 0;
    int written = MultiByteToWideChar(CP_UTF8, 0, uStr, -1, outBuf, maxChars);
    return (written > 0) ? (written - 1) : 0;
}

static JsonNode* AllocNode(JsonNodeType type) {
    JsonNode* n = (JsonNode*)calloc(1, sizeof(JsonNode));
    if (n) n->type = type;
    return n;
}

static void FreeNode(JsonNode* n) {
    if (!n) return;
    if (n->isBorrowed) {
        free(n);
        return;
    }
    JsonNode* cur = n->child;
    while (cur) {
        JsonNode* nxt = cur->next;
        FreeNode(cur);
        cur = nxt;
    }
    if (n->key) free(n->key);
    if (n->strVal) free(n->strVal);
    free(n);
}

static AVIS_JSON_HANDLE RegisterNode(JsonNode* node, int isBorrowed) {
    if (!node) return 0;
    for (int i = 0; i < MAX_JSON_HANDLES; i++) {
        if (!g_slots[i].inUse) {
            if (isBorrowed) {
                JsonNode* wrapper = (JsonNode*)calloc(1, sizeof(JsonNode));
                if (!wrapper) return 0;
                *wrapper = *node;
                wrapper->next = NULL;
                wrapper->isBorrowed = 1;
                g_slots[i].root = wrapper;
            } else {
                g_slots[i].root = node;
            }
            g_slots[i].inUse    = 1;
            g_slots[i].handleId = g_nextHandle++;
            return g_slots[i].handleId;
        }
    }
    if (!isBorrowed) FreeNode(node);
    return 0;
}

static JsonNode* LookupNode(AVIS_JSON_HANDLE hJson) {
    if (!hJson) return NULL;
    for (int i = 0; i < MAX_JSON_HANDLES; i++) {
        if (g_slots[i].inUse && g_slots[i].handleId == hJson) {
            return g_slots[i].root;
        }
    }
    return NULL;
}

/* ============================================================================
 * Built-in Recursive Descent JSON Parser
 * ============================================================================ */

typedef struct {
    const char* src;
    size_t      pos;
} JsonParser;

static void SkipWs(JsonParser* p) {
    while (p->src[p->pos] &&
          (p->src[p->pos] == ' ' || p->src[p->pos] == '\t' ||
           p->src[p->pos] == '\r' || p->src[p->pos] == '\n')) {
        p->pos++;
    }
}

static JsonNode* ParseValue(JsonParser* p);

static char* ParseRawString(JsonParser* p) {
    if (p->src[p->pos] != '"') return NULL;
    p->pos++;

    size_t cap = 64;
    size_t len = 0;
    char* buf = (char*)malloc(cap);
    if (!buf) return NULL;

    while (p->src[p->pos] && p->src[p->pos] != '"') {
        char c = p->src[p->pos++];
        if (c == '\\' && p->src[p->pos]) {
            char esc = p->src[p->pos++];
            switch (esc) {
                case '"':  c = '"'; break;
                case '\\': c = '\\'; break;
                case '/':  c = '/'; break;
                case 'b':  c = '\b'; break;
                case 'f':  c = '\f'; break;
                case 'n':  c = '\n'; break;
                case 'r':  c = '\r'; break;
                case 't':  c = '\t'; break;
                default:   c = esc; break;
            }
        }
        if (len + 2 >= cap) {
            cap *= 2;
            char* nb = (char*)realloc(buf, cap);
            if (!nb) { free(buf); return NULL; }
            buf = nb;
        }
        buf[len++] = c;
    }

    if (p->src[p->pos] == '"') p->pos++;
    buf[len] = 0;
    return buf;
}

static JsonNode* ParseArray(JsonParser* p) {
    p->pos++; /* skip '[' */
    JsonNode* arr = AllocNode(JTYPE_ARRAY);
    if (!arr) return NULL;

    SkipWs(p);
    if (p->src[p->pos] == ']') {
        p->pos++;
        return arr;
    }

    JsonNode* tail = NULL;
    while (p->src[p->pos]) {
        SkipWs(p);
        JsonNode* item = ParseValue(p);
        if (!item) { FreeNode(arr); return NULL; }

        if (!arr->child) arr->child = item;
        else tail->next = item;
        tail = item;

        SkipWs(p);
        if (p->src[p->pos] == ',') {
            p->pos++;
        } else if (p->src[p->pos] == ']') {
            p->pos++;
            return arr;
        } else {
            FreeNode(arr);
            return NULL;
        }
    }
    FreeNode(arr);
    return NULL;
}

static JsonNode* ParseObject(JsonParser* p) {
    p->pos++; /* skip '{' */
    JsonNode* obj = AllocNode(JTYPE_OBJECT);
    if (!obj) return NULL;

    SkipWs(p);
    if (p->src[p->pos] == '}') {
        p->pos++;
        return obj;
    }

    JsonNode* tail = NULL;
    while (p->src[p->pos]) {
        SkipWs(p);
        char* key = ParseRawString(p);
        if (!key) { FreeNode(obj); return NULL; }

        SkipWs(p);
        if (p->src[p->pos] != ':') {
            free(key);
            FreeNode(obj);
            return NULL;
        }
        p->pos++;

        SkipWs(p);
        JsonNode* val = ParseValue(p);
        if (!val) {
            free(key);
            FreeNode(obj);
            return NULL;
        }
        val->key = key;

        if (!obj->child) obj->child = val;
        else tail->next = val;
        tail = val;

        SkipWs(p);
        if (p->src[p->pos] == ',') {
            p->pos++;
        } else if (p->src[p->pos] == '}') {
            p->pos++;
            return obj;
        } else {
            FreeNode(obj);
            return NULL;
        }
    }
    FreeNode(obj);
    return NULL;
}

static JsonNode* ParseValue(JsonParser* p) {
    SkipWs(p);
    char c = p->src[p->pos];
    if (!c) return NULL;

    if (c == '{') return ParseObject(p);
    if (c == '[') return ParseArray(p);
    if (c == '"') {
        char* s = ParseRawString(p);
        if (!s) return NULL;
        JsonNode* n = AllocNode(JTYPE_STRING);
        if (!n) { free(s); return NULL; }
        n->strVal = s;
        return n;
    }
    if (strncmp(&p->src[p->pos], "true", 4) == 0) {
        p->pos += 4;
        JsonNode* n = AllocNode(JTYPE_BOOL);
        if (n) n->boolVal = 1;
        return n;
    }
    if (strncmp(&p->src[p->pos], "false", 5) == 0) {
        p->pos += 5;
        JsonNode* n = AllocNode(JTYPE_BOOL);
        if (n) n->boolVal = 0;
        return n;
    }
    if (strncmp(&p->src[p->pos], "null", 4) == 0) {
        p->pos += 4;
        return AllocNode(JTYPE_NULL);
    }
    if (c == '-' || isdigit((unsigned char)c)) {
        char* endPtr = NULL;
        double num = strtod(&p->src[p->pos], &endPtr);
        if (endPtr > &p->src[p->pos]) {
            p->pos = (size_t)(endPtr - p->src);
            JsonNode* n = AllocNode(JTYPE_NUMBER);
            if (n) n->numVal = num;
            return n;
        }
    }
    return NULL;
}

/* ============================================================================
 * JSON Serializer
 * ============================================================================ */

static void WriteEscapedString(FILE* fp, const char* s) {
    fputc('"', fp);
    if (s) {
        for (const char* p = s; *p; p++) {
            switch (*p) {
                case '"':  fputs("\\\"", fp); break;
                case '\\': fputs("\\\\", fp); break;
                case '\b': fputs("\\b", fp); break;
                case '\f': fputs("\\f", fp); break;
                case '\n': fputs("\\n", fp); break;
                case '\r': fputs("\\r", fp); break;
                case '\t': fputs("\\t", fp); break;
                default:   fputc(*p, fp); break;
            }
        }
    }
    fputc('"', fp);
}

static void WriteIndent(FILE* fp, int depth) {
    for (int i = 0; i < depth * 2; i++) fputc(' ', fp);
}

static void SerializeNode(FILE* fp, const JsonNode* n, int formatted, int depth) {
    if (!n) { fputs("null", fp); return; }

    switch (n->type) {
        case JTYPE_NULL:
            fputs("null", fp);
            break;
        case JTYPE_BOOL:
            fputs(n->boolVal ? "true" : "false", fp);
            break;
        case JTYPE_NUMBER: {
            long long asInt = (long long)n->numVal;
            if ((double)asInt == n->numVal) {
                fprintf(fp, "%lld", asInt);
            } else {
                fprintf(fp, "%.15g", n->numVal);
            }
            break;
        }
        case JTYPE_STRING:
            WriteEscapedString(fp, n->strVal);
            break;
        case JTYPE_ARRAY: {
            fputc('[', fp);
            if (n->child) {
                if (formatted) fputc('\n', fp);
                for (JsonNode* c = n->child; c; c = c->next) {
                    if (formatted) WriteIndent(fp, depth + 1);
                    SerializeNode(fp, c, formatted, depth + 1);
                    if (c->next) fputc(',', fp);
                    if (formatted) fputc('\n', fp);
                }
                if (formatted) WriteIndent(fp, depth);
            }
            fputc(']', fp);
            break;
        }
        case JTYPE_OBJECT: {
            fputc('{', fp);
            if (n->child) {
                if (formatted) fputc('\n', fp);
                for (JsonNode* c = n->child; c; c = c->next) {
                    if (formatted) WriteIndent(fp, depth + 1);
                    WriteEscapedString(fp, c->key ? c->key : "");
                    fputs(formatted ? ": " : ":", fp);
                    SerializeNode(fp, c, formatted, depth + 1);
                    if (c->next) fputc(',', fp);
                    if (formatted) fputc('\n', fp);
                }
                if (formatted) WriteIndent(fp, depth);
            }
            fputc('}', fp);
            break;
        }
    }
}

/* ============================================================================
 * Exported AVIS_JSON API
 * ============================================================================ */

AVIS_JSON_API int AVIS_CALL AvisJson_IsReady(void) {
    return 1;
}

AVIS_JSON_API AVIS_JSON_HANDLE AVIS_CALL AvisJson_ParseStringW(const AVIS_WCHAR* wJsonText) {
    if (!wJsonText || !*wJsonText) return 0;
    char* utf8 = WideToUtf8Alloc(wJsonText);
    if (!utf8) return 0;

    JsonParser parser;
    parser.src = utf8;
    parser.pos = 0;

    JsonNode* root = ParseValue(&parser);
    free(utf8);

    return RegisterNode(root, 0);
}

AVIS_JSON_API AVIS_JSON_HANDLE AVIS_CALL AvisJson_ParseFileW(const AVIS_WCHAR* wFilePath) {
    if (!wFilePath || !*wFilePath) return 0;

    FILE* fp = NULL;
    if (_wfopen_s(&fp, wFilePath, L"rb") != 0 || !fp) return 0;

    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (sz <= 0 || sz > 32 * 1024 * 1024) {
        fclose(fp);
        return 0;
    }

    char* buf = (char*)calloc((size_t)sz + 1, 1);
    if (!buf) {
        fclose(fp);
        return 0;
    }
    fread(buf, 1, (size_t)sz, fp);
    fclose(fp);

    /* Skip UTF-8 BOM if present */
    const char* start = buf;
    if ((unsigned char)buf[0] == 0xEF &&
        (unsigned char)buf[1] == 0xBB &&
        (unsigned char)buf[2] == 0xBF) {
        start += 3;
    }

    JsonParser parser;
    parser.src = start;
    parser.pos = 0;

    JsonNode* root = ParseValue(&parser);
    free(buf);

    return RegisterNode(root, 0);
}

AVIS_JSON_API int AVIS_CALL AvisJson_SaveFileW(AVIS_JSON_HANDLE hJson, const AVIS_WCHAR* wFilePath, int formatted) {
    JsonNode* root = LookupNode(hJson);
    if (!root || !wFilePath || !*wFilePath) return 0;

    FILE* fp = NULL;
    if (_wfopen_s(&fp, wFilePath, L"wb") != 0 || !fp) return 0;

    SerializeNode(fp, root, formatted, 0);
    if (formatted) fputc('\n', fp);
    fclose(fp);
    return 1;
}

AVIS_JSON_API void AVIS_CALL AvisJson_Free(AVIS_JSON_HANDLE hJson) {
    if (!hJson) return;
    for (int i = 0; i < MAX_JSON_HANDLES; i++) {
        if (g_slots[i].inUse && g_slots[i].handleId == hJson) {
            FreeNode(g_slots[i].root);
            g_slots[i].root     = NULL;
            g_slots[i].handleId = 0;
            g_slots[i].inUse    = 0;
            return;
        }
    }
}

static JsonNode* FindObjectChild(JsonNode* obj, const AVIS_WCHAR* wKey) {
    if (!obj || obj->type != JTYPE_OBJECT || !wKey) return NULL;
    char* kUtf8 = WideToUtf8Alloc(wKey);
    if (!kUtf8) return NULL;

    JsonNode* found = NULL;
    for (JsonNode* c = obj->child; c; c = c->next) {
        if (c->key && strcmp(c->key, kUtf8) == 0) {
            found = c;
            break;
        }
    }
    free(kUtf8);
    return found;
}

static JsonNode* SetOrReplaceObjectChild(JsonNode* obj, const AVIS_WCHAR* wKey, JsonNode* newVal) {
    if (!obj || obj->type != JTYPE_OBJECT || !wKey || !newVal) return NULL;
    char* kUtf8 = WideToUtf8Alloc(wKey);
    if (!kUtf8) return NULL;

    JsonNode* prev = NULL;
    for (JsonNode* c = obj->child; c; prev = c, c = c->next) {
        if (c->key && strcmp(c->key, kUtf8) == 0) {
            newVal->key  = kUtf8;
            newVal->next = c->next;
            if (prev) prev->next = newVal;
            else obj->child = newVal;
            FreeNode(c);
            return newVal;
        }
    }

    newVal->key  = kUtf8;
    newVal->next = NULL;
    if (!obj->child) {
        obj->child = newVal;
    } else {
        JsonNode* tail = obj->child;
        while (tail->next) tail = tail->next;
        tail->next = newVal;
    }
    return newVal;
}

AVIS_JSON_API int AVIS_CALL AvisJson_GetStringW(AVIS_JSON_HANDLE hJson, const AVIS_WCHAR* wKey, AVIS_WCHAR* outBuf, int maxChars) {
    if (!outBuf || maxChars <= 0) return 0;
    outBuf[0] = 0;

    JsonNode* obj = LookupNode(hJson);
    JsonNode* item = FindObjectChild(obj, wKey);
    if (!item) return 0;

    if (item->type == JTYPE_STRING) {
        return Utf8ToWideBuf(item->strVal, outBuf, maxChars);
    }
    if (item->type == JTYPE_NUMBER) {
        wchar_t numBuf[64];
        long long asInt = (long long)item->numVal;
        if ((double)asInt == item->numVal) swprintf_s(numBuf, 64, L"%lld", asInt);
        else swprintf_s(numBuf, 64, L"%.15g", item->numVal);
        wcsncpy_s(outBuf, (size_t)maxChars, numBuf, _TRUNCATE);
        return (int)wcslen(outBuf);
    }
    if (item->type == JTYPE_BOOL) {
        wcsncpy_s(outBuf, (size_t)maxChars, item->boolVal ? L"true" : L"false", _TRUNCATE);
        return (int)wcslen(outBuf);
    }
    return 0;
}

AVIS_JSON_API int AVIS_CALL AvisJson_SetStringW(AVIS_JSON_HANDLE hJson, const AVIS_WCHAR* wKey, const AVIS_WCHAR* wValue) {
    JsonNode* obj = LookupNode(hJson);
    if (!obj || obj->type != JTYPE_OBJECT || !wKey) return 0;

    JsonNode* valNode = AllocNode(JTYPE_STRING);
    if (!valNode) return 0;
    valNode->strVal = WideToUtf8Alloc(wValue ? wValue : L"");

    if (!SetOrReplaceObjectChild(obj, wKey, valNode)) {
        FreeNode(valNode);
        return 0;
    }
    return 1;
}

AVIS_JSON_API AVIS_INT_PTR AVIS_CALL AvisJson_GetIntW(AVIS_JSON_HANDLE hJson, const AVIS_WCHAR* wKey, AVIS_INT_PTR defaultVal) {
    JsonNode* obj = LookupNode(hJson);
    JsonNode* item = FindObjectChild(obj, wKey);
    if (!item) return defaultVal;

    if (item->type == JTYPE_NUMBER) return (AVIS_INT_PTR)item->numVal;
    if (item->type == JTYPE_BOOL)   return item->boolVal ? 1 : 0;
    if (item->type == JTYPE_STRING && item->strVal) return (AVIS_INT_PTR)_atoi64(item->strVal);
    return defaultVal;
}

AVIS_JSON_API int AVIS_CALL AvisJson_SetIntW(AVIS_JSON_HANDLE hJson, const AVIS_WCHAR* wKey, AVIS_INT_PTR val) {
    JsonNode* obj = LookupNode(hJson);
    if (!obj || obj->type != JTYPE_OBJECT || !wKey) return 0;

    JsonNode* valNode = AllocNode(JTYPE_NUMBER);
    if (!valNode) return 0;
    valNode->numVal = (double)val;

    if (!SetOrReplaceObjectChild(obj, wKey, valNode)) {
        FreeNode(valNode);
        return 0;
    }
    return 1;
}

AVIS_JSON_API int AVIS_CALL AvisJson_ArrayCount(AVIS_JSON_HANDLE hArray) {
    JsonNode* arr = LookupNode(hArray);
    if (!arr || arr->type != JTYPE_ARRAY) return 0;

    int count = 0;
    for (JsonNode* c = arr->child; c; c = c->next) count++;
    return count;
}

AVIS_JSON_API AVIS_JSON_HANDLE AVIS_CALL AvisJson_GetArrayItem(AVIS_JSON_HANDLE hArray, int index) {
    JsonNode* arr = LookupNode(hArray);
    if (!arr || arr->type != JTYPE_ARRAY || index < 0) return 0;

    int idx = 0;
    for (JsonNode* c = arr->child; c; c = c->next, idx++) {
        if (idx == index) {
            return RegisterNode(c, 1);
        }
    }
    return 0;
}

AVIS_JSON_API AVIS_JSON_HANDLE AVIS_CALL AvisJson_GetObjectItemW(AVIS_JSON_HANDLE hObj, const AVIS_WCHAR* wKey) {
    JsonNode* obj = LookupNode(hObj);
    JsonNode* item = FindObjectChild(obj, wKey);
    if (!item) return 0;
    return RegisterNode(item, 1);
}

AVIS_JSON_API int AVIS_CALL AvisJson_PushKeyToHwndW(AVIS_JSON_HANDLE hJson, const AVIS_WCHAR* wKey, AVIS_HANDLE targetHwnd) {
    if (!targetHwnd) return 0;
    AVIS_WCHAR buf[4096] = {0};
    if (!AvisJson_GetStringW(hJson, wKey, buf, 4096)) return 0;
    return SetWindowTextW((HWND)targetHwnd, buf) ? 1 : 0;
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)hinstDLL;
    (void)lpvReserved;
    if (fdwReason == DLL_PROCESS_DETACH) {
        for (int i = 0; i < MAX_JSON_HANDLES; i++) {
            if (g_slots[i].inUse) {
                FreeNode(g_slots[i].root);
                g_slots[i].inUse = 0;
            }
        }
    }
    return TRUE;
}
