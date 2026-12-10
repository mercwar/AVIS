#include "avis_hc.h"

void ParsePreprocessedFile(const char* ppPath) {
    FILE* fp = fopen(ppPath, "r");
    if (!fp) return;

    char rawChunk[2048];
    char line[8192];
    int inStruct = 0, inEnum = 0, braceDepth = 0;
    long long enumNextVal = 0;
    char curFieldNames[128][96];
    char curFieldTypes[128][64];
    int curFieldCount = 0;
    char stmtBuf[4096] = {0};

    while (fgets(rawChunk, sizeof(rawChunk), fp)) {
        *line = 0;
        strncat(line, rawChunk, sizeof(line) - 1);

        while (1) {
            size_t curL = strlen(line);
            while (curL > 0 && (*(line + curL - 1) == '\r' || *(line + curL - 1) == '\n')) {
                *(line + --curL) = 0;
            }
            if (curL > 0 && *(line + curL - 1) == 92) {
                *(line + --curL) = ' ';
                if (!fgets(rawChunk, sizeof(rawChunk), fp)) break;
                strncat(line, rawChunk, sizeof(line) - strlen(line) - 1);
            } else {
                break;
            }
        }

        char* p = line;
        while (*p && isspace((unsigned char)*p)) p++;
        if (*p == 0) continue;

        if (*p == '#') {
            if (strncmp(p, "#define ", 8) == 0 || strncmp(p, "#define\t", 8) == 0) {
                p += 8;
                while (*p && isspace((unsigned char)*p)) p++;
                char name[96];
                int n = 0;
                while (*p && (isalnum((unsigned char)*p) || *p == '_')) {
                    if (n < 95) *(name + n++) = *p;
                    p++;
                }
                *(name + n) = 0;
                if (n > 0 && *p != '(') {
                    long long val = 0;
                    if (EvalIntExpr(p, &val)) AddConst(name, val);
                }
            }
            continue;
        }

        if (!inStruct && !inEnum && (strncmp(p, "enum ", 5) == 0 || strncmp(p, "typedef enum", 12) == 0) && strchr(p, '{')) {
            inEnum = 1;
            enumNextVal = 0;
            continue;
        }
        if (inEnum) {
            if (strchr(p, '}')) {
                inEnum = 0;
                continue;
            }
            char item[256];
            strncpy(item, p, sizeof(item) - 1);
            *(item + sizeof(item) - 1) = 0;
            char* comma = strchr(item, ',');
            if (comma) *comma = 0;
            Trim(item);
            if (*item != 0) {
                char* eq = strchr(item, '=');
                if (eq) {
                    *eq = 0;
                    Trim(item);
                    long long ev = 0;
                    if (EvalIntExpr(eq + 1, &ev)) enumNextVal = ev;
                }
                if (IsIdent(item)) AddConst(item, enumNextVal++);
            }
            continue;
        }

        if (!inStruct && strncmp(p, "typedef struct", 14) == 0 && strchr(p, '{') && !strchr(p, '}')) {
            inStruct = 1;
            braceDepth = 1;
            curFieldCount = 0;
            continue;
        }
        if (inStruct) {
            for (char* c = p; *c; c++) {
                if (*c == '{') braceDepth++;
                else if (*c == '}') braceDepth--;
            }
            if (braceDepth == 1 && !strchr(p, '{') && !strchr(p, '}') && !strchr(p, '(') && strchr(p, ';')) {
                if (strchr(p, ':') != NULL || strchr(p, ',') != NULL) continue;

                char fstmt[256];
                strncpy(fstmt, p, sizeof(fstmt) - 1);
                *(fstmt + sizeof(fstmt) - 1) = 0;
                char* semi = strchr(fstmt, ';'); if (semi) *semi = 0;
                char* brk  = strchr(fstmt, '['); if (brk)  *brk  = 0;
                Trim(fstmt);

                size_t l = strlen(fstmt);
                char* fname = fstmt + l;
                while (fname > fstmt && (isalnum((unsigned char)*(fname - 1)) || *(fname - 1) == '_')) fname--;
                if (IsIdent(fname) && curFieldCount < 128) {
                    char savedName[96];
                    strcpy(savedName, fname);
                    *fname = 0;
                    Trim(fstmt);
                    if (*fstmt != 0) {
                        strcpy(*(curFieldNames + curFieldCount), savedName);
                        char* ft = *(curFieldTypes + curFieldCount);
                        strncpy(ft, fstmt, 63);
                        *(ft + 63) = 0;
                        curFieldCount++;
                    }
                }
            } else if (braceDepth <= 0) {
                inStruct = 0;
                char* closeB = strrchr(p, '}');
                if (closeB && curFieldCount > 0) {
                    char tail[256];
                    strncpy(tail, closeB + 1, sizeof(tail) - 1);
                    *(tail + sizeof(tail) - 1) = 0;
                    char* semi = strchr(tail, ';');
                    if (semi) *semi = 0;

                    char* ctx = NULL;
                    char* aliasTok = strtok_s(tail, ",", &ctx);
                    while (aliasTok) {
                        Trim(aliasTok);
                        if (*aliasTok != '*' && IsIdent(aliasTok)) {
                            RegisterStructWithFields(aliasTok, curFieldNames, curFieldTypes, curFieldCount);
                        }
                        aliasTok = strtok_s(NULL, ",", &ctx);
                    }
                }
            }
            continue;
        }

        if (strlen(stmtBuf) + strlen(p) + 2 < sizeof(stmtBuf)) {
            strcat(stmtBuf, " ");
            strcat(stmtBuf, p);
        } else {
            *stmtBuf = 0;
        }

        if (strchr(stmtBuf, ';')) {
            char* semi = strchr(stmtBuf, ';');
            *semi = 0;
            Trim(stmtBuf);

            if (strncmp(stmtBuf, "typedef ", 8) == 0 && !strchr(stmtBuf, '{') && !strchr(stmtBuf, '(')) {
                char* tbody = stmtBuf + 8;
                Trim(tbody);
                size_t tl = strlen(tbody);
                char* alias = tbody + tl;
                while (alias > tbody && (isalnum((unsigned char)*(alias - 1)) || *(alias - 1) == '_')) alias--;
                if (IsIdent(alias)) {
                    char aliasName[96];
                    strcpy(aliasName, alias);
                    *alias = 0;
                    Trim(tbody);
                    AddTypeAlias(aliasName, tbody);
                }
            } else if (strchr(stmtBuf, '(') && strchr(stmtBuf, ')') && !strchr(stmtBuf, '{') && !strchr(stmtBuf, '=')) {
                ParseFunctionDecl(stmtBuf);
            }
            *stmtBuf = 0;
        }
    }
    fclose(fp);
}
