#define PCRE2_STATIC
#define PCRE2_CODE_UNIT_WIDTH 8

#include "avis_cobj_avis.h"
#include <pcre2.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    const char* kind;
    const char* pattern;
    int         captureGroup;
} AvisRule;

static const AvisRule g_avisLangRules[] = {
    { "Include", "^[ \\t]*include[ \\t]+\"([^\"]+)\"",                                                1 },
    { "Type",    "^[ \\t]*struct[ \\t]+([A-Za-z_][A-Za-z0-9_]*[ \\t]*=[ \\t]*[A-Za-z_][A-Za-z0-9_]*)", 1 },
    { "Var",     "^[ \\t]*let[ \\t]+([A-Za-z_][A-Za-z0-9_]*)[ \\t]*=",                               1 },
    { "WndProc", "^[ \\t]*wndproc[ \\t]+([A-Za-z_][A-Za-z0-9_]*[ \\t]*\\([^\\r\\n]*\\))",             1 },
    { "Func",    "^[ \\t]*proc[ \\t]+([A-Za-z_][A-Za-z0-9_]*[ \\t]*\\([^\\r\\n]*\\))",                1 }
};

static int CountAvisLine(const char* buf, PCRE2_SIZE offset) {
    int line = 1;
    PCRE2_SIZE i;
    for (i = 0; i < offset; i++) {
        if (buf[i] == '\n') line++;
    }
    return line;
}

static void AppendAvisEntry(char* dst, size_t dstCap, size_t* ioLen, const char* line) {
    size_t addLen = strlen(line);
    if (*ioLen + addLen + 3 >= dstCap) return;
    memcpy(dst + *ioLen, line, addLen);
    *ioLen += addLen;
    dst[(*ioLen)++] = '\r';
    dst[(*ioLen)++] = '\n';
    dst[*ioLen] = '\0';
}

int AvisCobj_ScanAvisBuffer(const char* src, size_t srcLen, char* outUtf8, size_t outCap, size_t* ioOutLen) {
    int total = 0;
    int r;
    pcre2_compile_context* cctx = NULL;

    if (!src || srcLen == 0 || !outUtf8 || !ioOutLen) return 0;

    /* Strip UTF-8 BOM if present */
    if (srcLen >= 3 && (unsigned char)src[0] == 0xEF && (unsigned char)src[1] == 0xBB && (unsigned char)src[2] == 0xBF) {
        src += 3;
        srcLen -= 3;
    }

    cctx = pcre2_compile_context_create(NULL);
    if (cctx) {
        pcre2_set_newline(cctx, PCRE2_NEWLINE_ANYCRLF);
    }

    for (r = 0; r < (int)(sizeof(g_avisLangRules) / sizeof(g_avisLangRules[0])); r++) {
        int errCode = 0;
        PCRE2_SIZE errOffset = 0;
        pcre2_code* re = pcre2_compile(
            (PCRE2_SPTR)g_avisLangRules[r].pattern,
            PCRE2_ZERO_TERMINATED,
            PCRE2_MULTILINE | PCRE2_CASELESS,
            &errCode,
            &errOffset,
            cctx
        );
        if (!re) continue;

        pcre2_match_data* md = pcre2_match_data_create_from_pattern(re, NULL);
        if (!md) {
            pcre2_code_free(re);
            continue;
        }

        PCRE2_SIZE startOffset = 0;
        while (startOffset < srcLen) {
            int rc = pcre2_match(re, (PCRE2_SPTR)src, srcLen, startOffset, 0, md, NULL);
            if (rc < 0) break;

            PCRE2_SIZE* ovector = pcre2_get_ovector_pointer(md);
            int grp = g_avisLangRules[r].captureGroup;
            if (rc > grp && ovector[2 * grp] != PCRE2_UNSET) {
                PCRE2_SIZE s = ovector[2 * grp];
                PCRE2_SIZE e = ovector[2 * grp + 1];
                size_t capLen = (e > s) ? (size_t)(e - s) : 0;
                if (capLen > 0) {
                    char sym[256] = { 0 };
                    char entry[384] = { 0 };
                    int lineNum = CountAvisLine(src, s);
                    if (capLen >= sizeof(sym)) capLen = sizeof(sym) - 1;
                    memcpy(sym, src + s, capLen);
                    sym[capLen] = '\0';

                    _snprintf_s(entry, sizeof(entry), _TRUNCATE, "L%d [%s] %s", lineNum, g_avisLangRules[r].kind, sym);
                    AppendAvisEntry(outUtf8, outCap, ioOutLen, entry);
                    total++;
                }
            }

            if (ovector[1] <= startOffset) {
                startOffset++;
            } else {
                startOffset = ovector[1];
            }
        }

        pcre2_match_data_free(md);
        pcre2_code_free(re);
    }

    if (cctx) {
        pcre2_compile_context_free(cctx);
    }

    return total;
}
