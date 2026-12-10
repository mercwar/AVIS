#include "avis_include.h"
#include <wctype.h>

static int HasAvisExtensionA(const char* str) {
    if (!str) return 0;
    size_t len = strlen(str);
    if (len < 5) return 0;
    return _stricmp(str + (len - 5), ".avis") == 0;
}

static void ResolveAvisIncludePathW(const wchar_t* baseDir, const wchar_t* relOrAbs, wchar_t* outPath, size_t maxChars) {
    if (!outPath || maxChars == 0) return;
    outPath[0] = L'\0';
    if (!relOrAbs || !relOrAbs[0]) return;

    /* 1. Absolute drive or UNC path */
    if ((iswalpha(relOrAbs[0]) && relOrAbs[1] == L':') ||
        (relOrAbs[0] == L'\\' && relOrAbs[1] == L'\\')) {
        wcsncpy_s(outPath, maxChars, relOrAbs, _TRUNCATE);
        return;
    }

    /* 2. Relative to the directory of the script containing the `include` */
    if (baseDir && baseDir[0]) {
        _snwprintf_s(outPath, maxChars, _TRUNCATE, L"%s\\%s", baseDir, relOrAbs);
        if (GetFileAttributesW(outPath) != INVALID_FILE_ATTRIBUTES) {
            return;
        }
    }

    /* 3. Fall back to AVIS root directory resolution */
    AvisLoader_ResolvePathW(relOrAbs, outPath, maxChars);
}

static int LoadScriptRecursiveW(const wchar_t* fullPath, int depth) {
    if (depth > MAX_INCLUDE_DEPTH) {
        MessageBoxW(NULL, fullPath, L"AVIS Error: Max .avis Include Depth Exceeded", MB_ICONERROR);
        return 0;
    }

    FILE* f = NULL;
    if (_wfopen_s(&f, fullPath, L"r") != 0 || !f) {
        MessageBoxW(NULL, fullPath, L"AVIS Error: Cannot Open .avis Script File", MB_ICONERROR);
        return 0;
    }

    wchar_t thisDir[MAX_PATH] = { 0 };
    wcsncpy_s(thisDir, MAX_PATH, fullPath, _TRUNCATE);
    wchar_t* slash = wcsrchr(thisDir, L'\\');
    if (!slash) slash = wcsrchr(thisDir, L'/');
    if (slash) *slash = L'\0';

    char rawLine[MAX_LINE_LEN];
    while (fgets(rawLine, MAX_LINE_LEN, f)) {
        size_t len = strlen(rawLine);
        while (len > 0 && (rawLine[len - 1] == '\r' || rawLine[len - 1] == '\n')) {
            rawLine[--len] = '\0';
        }

        char trimmed[MAX_LINE_LEN];
        strncpy_s(trimmed, MAX_LINE_LEN, rawLine, _TRUNCATE);
        Trim(trimmed);

        /* Splice `include "path/to/mod.avis"` inline; leave DLL includes untouched */
        if (_strnicmp(trimmed, "include ", 8) == 0) {
            char spec[MAX_STR_LEN];
            strncpy_s(spec, sizeof(spec), trimmed + 8, _TRUNCATE);
            StripQuotes(spec);

            if (HasAvisExtensionA(spec)) {
                wchar_t wIncRel[MAX_PATH]  = { 0 };
                wchar_t wIncFull[MAX_PATH] = { 0 };
                ToWide(spec, wIncRel, MAX_PATH);
                ResolveAvisIncludePathW(thisDir, wIncRel, wIncFull, MAX_PATH);

                if (!LoadScriptRecursiveW(wIncFull, depth + 1)) {
                    fclose(f);
                    return 0;
                }
                continue;
            }
        }

        if (g_lineCount >= MAX_LINES) {
            fclose(f);
            MessageBoxW(NULL, fullPath, L"AVIS Error: Script Exceeds MAX_LINES (8192)", MB_ICONERROR);
            return 0;
        }

        strncpy_s(g_lines[g_lineCount], MAX_LINE_LEN, rawLine, _TRUNCATE);
        g_lineCount++;
    }

    fclose(f);
    return 1;
}

int AvisInclude_LoadScriptW(const wchar_t* fullPath) {
    g_lineCount = 0;
    if (!fullPath || !fullPath[0]) return 0;
    return LoadScriptRecursiveW(fullPath, 0);
}
