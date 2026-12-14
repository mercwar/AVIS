#define AVIS_CSV_EXPORTS
#include "avis_csv.h"

__declspec(dllimport) AVIS_HANDLE AVIS_CALL GetProcessHeap(void);
__declspec(dllimport) void*       AVIS_CALL HeapAlloc(AVIS_HANDLE hHeap, AVIS_DWORD dwFlags, size_t dwBytes);
__declspec(dllimport) AVIS_BOOL   AVIS_CALL HeapFree(AVIS_HANDLE hHeap, AVIS_DWORD dwFlags, void* lpMem);

typedef struct {
    AVIS_WCHAR** cells;
    int          colCount;
    int          colCap;
} AvisCsvRow;

typedef struct {
    AvisCsvRow* rows;
    int         rowCount;
    int         rowCap;
    int         hasHeader;
} AvisCsvDoc;

static size_t WideLen(const AVIS_WCHAR* s) {
    size_t n = 0;
    if (!s) return 0;
    while (s[n]) n++;
    return n;
}

static AVIS_WCHAR ToLowerW(AVIS_WCHAR c) {
    return (c >= L'A' && c <= L'Z') ? (AVIS_WCHAR)(c + 32) : c;
}

static int EqualsNoCaseW(const AVIS_WCHAR* a, const AVIS_WCHAR* b) {
    if (!a || !b) return 0;
    size_t i = 0;
    while (a[i] && b[i]) {
        if (ToLowerW(a[i]) != ToLowerW(b[i])) return 0;
        i++;
    }
    return (a[i] == 0 && b[i] == 0) ? 1 : 0;
}

static void CopyWideSafe(AVIS_WCHAR* dst, const AVIS_WCHAR* src, size_t maxChars) {
    if (!dst || maxChars == 0) return;
    if (!src) { dst[0] = 0; return; }
    size_t i = 0;
    while (i < maxChars - 1 && src[i]) { dst[i] = src[i]; i++; }
    dst[i] = 0;
}

static AVIS_WCHAR* DupWide(const AVIS_WCHAR* src, size_t len) {
    AVIS_HANDLE heap = GetProcessHeap();
    AVIS_WCHAR* out = (AVIS_WCHAR*)HeapAlloc(heap, 0x08, (len + 1) * sizeof(AVIS_WCHAR));
    if (!out) return NULL;
    for (size_t i = 0; i < len; i++) out[i] = src[i];
    out[len] = 0;
    return out;
}

static int EnsureRowCapacity(AvisCsvDoc* doc, int needed) {
    if (needed <= doc->rowCap) return 1;
    int newCap = (doc->rowCap == 0) ? 64 : doc->rowCap * 2;
    while (newCap < needed) newCap *= 2;

    AVIS_HANDLE heap = GetProcessHeap();
    AvisCsvRow* next = (AvisCsvRow*)HeapAlloc(heap, 0x08, (size_t)newCap * sizeof(AvisCsvRow));
    if (!next) return 0;

    for (int i = 0; i < doc->rowCount; i++) next[i] = doc->rows[i];
    if (doc->rows) HeapFree(heap, 0, doc->rows);
    doc->rows = next;
    doc->rowCap = newCap;
    return 1;
}

static int EnsureColCapacity(AvisCsvRow* row, int needed) {
    if (needed <= row->colCap) return 1;
    int newCap = (row->colCap == 0) ? 16 : row->colCap * 2;
    while (newCap < needed) newCap *= 2;

    AVIS_HANDLE heap = GetProcessHeap();
    AVIS_WCHAR** next = (AVIS_WCHAR**)HeapAlloc(heap, 0x08, (size_t)newCap * sizeof(AVIS_WCHAR*));
    if (!next) return 0;

    for (int i = 0; i < row->colCount; i++) next[i] = row->cells[i];
    if (row->cells) HeapFree(heap, 0, row->cells);
    row->cells = next;
    row->colCap = newCap;
    return 1;
}

static int AppendCellToRow(AvisCsvRow* row, const AVIS_WCHAR* val, size_t len) {
    if (!EnsureColCapacity(row, row->colCount + 1)) return 0;
    AVIS_WCHAR* copy = DupWide(val, len);
    if (!copy) return 0;
    row->cells[row->colCount++] = copy;
    return 1;
}

AVIS_BOOL AVIS_CALL DllMain(AVIS_HANDLE hinstDLL, AVIS_DWORD fdwReason, void* lpvReserved) {
    (void)hinstDLL; (void)fdwReason; (void)lpvReserved;
    return 1;
}

// --- Create, Open, Save & Close ---

AVIS_CSV_API AVIS_CSV_HANDLE AVIS_CALL AvisCsv_Create(int hasHeader) {
    AvisCsvDoc* doc = (AvisCsvDoc*)HeapAlloc(GetProcessHeap(), 0x08, sizeof(AvisCsvDoc));
    if (!doc) return 0;
    doc->hasHeader = hasHeader ? 1 : 0;

    uint64_t id = (uint64_t)(uintptr_t)doc;
    _FG_SetEx(FG_NS_ID64, id, doc, sizeof(AvisCsvDoc));
    return id;
}

AVIS_CSV_API AVIS_CSV_HANDLE AVIS_CALL AvisCsv_OpenFileW(const AVIS_WCHAR* wFilePath, int hasHeader) {
    if (!wFilePath || !wFilePath[0]) return 0;

    AVIS_WCHAR fullPath[260] = { 0 };
    AvisRoot_MakePathW(NULL, wFilePath, fullPath, 260);

    uint32_t utf8Bytes = 0;
    char* utf8Text = AvisFio_ReadAllUtf8W(fullPath, &utf8Bytes);
    if (!utf8Text) return 0;

    AVIS_HANDLE heap = GetProcessHeap();
    int maxWide = (int)utf8Bytes + 4;
    AVIS_WCHAR* wText = (AVIS_WCHAR*)HeapAlloc(heap, 0x08, (size_t)maxWide * sizeof(AVIS_WCHAR));
    if (!wText) {
        AvisFio_FreeBuffer(utf8Text);
        return 0;
    }

    AvisRoot_Utf8ToWide(utf8Text, wText, maxWide);
    AvisFio_FreeBuffer(utf8Text);

    AVIS_CSV_HANDLE hCsv = AvisCsv_Create(hasHeader);
    AvisCsvDoc* doc = (AvisCsvDoc*)(uintptr_t)hCsv;
    if (!doc) {
        HeapFree(heap, 0, wText);
        return 0;
    }

    // Skip UTF-8 BOM if present
    size_t idx = (wText[0] == 0xFEFF) ? 1 : 0;
    AVIS_WCHAR cellBuf[8192];
    size_t ci = 0;
    int inQuotes = 0;

    if (!EnsureRowCapacity(doc, 1)) {
        HeapFree(heap, 0, wText);
        AvisCsv_Close(hCsv);
        return 0;
    }
    AvisCsvRow* curRow = &doc->rows[doc->rowCount++];

    while (wText[idx]) {
        AVIS_WCHAR ch = wText[idx];
        if (inQuotes) {
            if (ch == L'"') {
                if (wText[idx + 1] == L'"') {
                    if (ci < 8191) cellBuf[ci++] = L'"';
                    idx += 2;
                    continue;
                } else {
                    inQuotes = 0;
                    idx++;
                    continue;
                }
            }
            if (ci < 8191) cellBuf[ci++] = ch;
            idx++;
        } else {
            if (ch == L'"') {
                inQuotes = 1;
                idx++;
            } else if (ch == L',') {
                cellBuf[ci] = 0;
                AppendCellToRow(curRow, cellBuf, ci);
                ci = 0;
                idx++;
            } else if (ch == L'\r' || ch == L'\n') {
                cellBuf[ci] = 0;
                AppendCellToRow(curRow, cellBuf, ci);
                ci = 0;
                if (ch == L'\r' && wText[idx + 1] == L'\n') idx += 2;
                else idx++;

                if (wText[idx]) {
                    if (!EnsureRowCapacity(doc, doc->rowCount + 1)) break;
                    curRow = &doc->rows[doc->rowCount++];
                }
            } else {
                if (ci < 8191) cellBuf[ci++] = ch;
                idx++;
            }
        }
    }

    if (ci > 0 || curRow->colCount > 0) {
        cellBuf[ci] = 0;
        AppendCellToRow(curRow, cellBuf, ci);
    } else if (doc->rowCount > 0 && curRow->colCount == 0) {
        doc->rowCount--;
    }

    HeapFree(heap, 0, wText);
    return hCsv;
}

static void WriteEscapedCell(AVIS_FILE_HANDLE hFile, const AVIS_WCHAR* wVal) {
    if (!wVal || !wVal[0]) return;

    int needsQuotes = 0;
    size_t len = WideLen(wVal);
    for (size_t i = 0; i < len; i++) {
        if (wVal[i] == L',' || wVal[i] == L'"' || wVal[i] == L'\r' || wVal[i] == L'\n') {
            needsQuotes = 1;
            break;
        }
    }

    AVIS_HANDLE heap = GetProcessHeap();
    AVIS_WCHAR* escaped = (AVIS_WCHAR*)HeapAlloc(heap, 0x08, (len * 2 + 4) * sizeof(AVIS_WCHAR));
    if (!escaped) return;

    size_t ei = 0;
    if (needsQuotes) escaped[ei++] = L'"';
    for (size_t i = 0; i < len; i++) {
        if (wVal[i] == L'"') escaped[ei++] = L'"';
        escaped[ei++] = wVal[i];
    }
    if (needsQuotes) escaped[ei++] = L'"';
    escaped[ei] = 0;

    int utf8Cap = (int)((ei + 1) * 4);
    char* utf8 = (char*)HeapAlloc(heap, 0x08, (size_t)utf8Cap);
    if (utf8) {
        int bytes = AvisRoot_WideToUtf8(escaped, utf8, utf8Cap);
        if (bytes > 1) {
            AvisFio_WriteBytes(hFile, utf8, (uint32_t)(bytes - 1));
        }
        HeapFree(heap, 0, utf8);
    }
    HeapFree(heap, 0, escaped);
}

AVIS_CSV_API int AVIS_CALL AvisCsv_SaveFileW(AVIS_CSV_HANDLE hCsv, const AVIS_WCHAR* wOutFilePath) {
    AvisCsvDoc* doc = (AvisCsvDoc*)(uintptr_t)hCsv;
    if (!doc || !wOutFilePath || !wOutFilePath[0]) return 0;

    AVIS_WCHAR fullPath[260] = { 0 };
    AvisRoot_MakePathW(NULL, wOutFilePath, fullPath, 260);

    AVIS_FILE_HANDLE hFile = AvisFio_OpenWriteW(fullPath, 0);
    if (!hFile) return 0;

    for (int r = 0; r < doc->rowCount; r++) {
        AvisCsvRow* row = &doc->rows[r];
        for (int c = 0; c < row->colCount; c++) {
            if (c > 0) AvisFio_WriteBytes(hFile, ",", 1);
            WriteEscapedCell(hFile, row->cells[c]);
        }
        AvisFio_WriteBytes(hFile, "\r\n", 2);
    }

    AvisFio_Close(hFile);
    return 1;
}

AVIS_CSV_API void AVIS_CALL AvisCsv_Close(AVIS_CSV_HANDLE hCsv) {
    AvisCsvDoc* doc = (AvisCsvDoc*)(uintptr_t)hCsv;
    if (!doc) return;

    _FG_DelEx(FG_NS_ID64, hCsv);

    AVIS_HANDLE heap = GetProcessHeap();
    if (doc->rows) {
        for (int r = 0; r < doc->rowCount; r++) {
            AvisCsvRow* row = &doc->rows[r];
            if (row->cells) {
                for (int c = 0; c < row->colCount; c++) {
                    if (row->cells[c]) HeapFree(heap, 0, row->cells[c]);
                }
                HeapFree(heap, 0, row->cells);
            }
        }
        HeapFree(heap, 0, doc->rows);
    }
    HeapFree(heap, 0, doc);
}

// --- Dimensions, Header & Cell Access ---

AVIS_CSV_API int AVIS_CALL AvisCsv_GetRowCount(AVIS_CSV_HANDLE hCsv) {
    AvisCsvDoc* doc = (AvisCsvDoc*)(uintptr_t)hCsv;
    return doc ? doc->rowCount : 0;
}

AVIS_CSV_API int AVIS_CALL AvisCsv_GetColCount(AVIS_CSV_HANDLE hCsv, int rowIndex) {
    AvisCsvDoc* doc = (AvisCsvDoc*)(uintptr_t)hCsv;
    if (!doc || rowIndex < 0 || rowIndex >= doc->rowCount) return 0;
    return doc->rows[rowIndex].colCount;
}

AVIS_CSV_API int AVIS_CALL AvisCsv_FindColByNameW(AVIS_CSV_HANDLE hCsv, const AVIS_WCHAR* wColName) {
    AvisCsvDoc* doc = (AvisCsvDoc*)(uintptr_t)hCsv;
    if (!doc || !doc->hasHeader || doc->rowCount <= 0 || !wColName || !wColName[0]) return -1;

    AvisCsvRow* hdr = &doc->rows[0];
    for (int c = 0; c < hdr->colCount; c++) {
        if (EqualsNoCaseW(hdr->cells[c], wColName)) return c;
    }
    return -1;
}

AVIS_CSV_API int AVIS_CALL AvisCsv_GetCellW(AVIS_CSV_HANDLE hCsv, int rowIndex, int colIndex, AVIS_WCHAR* outBuf, int maxChars) {
    if (!outBuf || maxChars <= 0) return 0;
    outBuf[0] = 0;

    AvisCsvDoc* doc = (AvisCsvDoc*)(uintptr_t)hCsv;
    if (!doc || rowIndex < 0 || rowIndex >= doc->rowCount) return 0;

    AvisCsvRow* row = &doc->rows[rowIndex];
    if (colIndex < 0 || colIndex >= row->colCount || !row->cells[colIndex]) return 0;

    CopyWideSafe(outBuf, row->cells[colIndex], (size_t)maxChars);
    return (int)WideLen(outBuf);
}

AVIS_CSV_API int AVIS_CALL AvisCsv_GetCellByNameW(AVIS_CSV_HANDLE hCsv, int rowIndex, const AVIS_WCHAR* wColName, AVIS_WCHAR* outBuf, int maxChars) {
    int col = AvisCsv_FindColByNameW(hCsv, wColName);
    if (col < 0) {
        if (outBuf && maxChars > 0) outBuf[0] = 0;
        return 0;
    }
    return AvisCsv_GetCellW(hCsv, rowIndex, col, outBuf, maxChars);
}

AVIS_CSV_API int AVIS_CALL AvisCsv_SetCellW(AVIS_CSV_HANDLE hCsv, int rowIndex, int colIndex, const AVIS_WCHAR* wValue) {
    AvisCsvDoc* doc = (AvisCsvDoc*)(uintptr_t)hCsv;
    if (!doc || rowIndex < 0 || colIndex < 0) return 0;

    if (!EnsureRowCapacity(doc, rowIndex + 1)) return 0;
    while (doc->rowCount <= rowIndex) doc->rowCount++;

    AvisCsvRow* row = &doc->rows[rowIndex];
    if (!EnsureColCapacity(row, colIndex + 1)) return 0;
    while (row->colCount <= colIndex) {
        row->cells[row->colCount++] = DupWide(L"", 0);
    }

    AVIS_HANDLE heap = GetProcessHeap();
    if (row->cells[colIndex]) HeapFree(heap, 0, row->cells[colIndex]);
    const AVIS_WCHAR* safeVal = wValue ? wValue : L"";
    row->cells[colIndex] = DupWide(safeVal, WideLen(safeVal));
    return (row->cells[colIndex] != NULL) ? 1 : 0;
}

// --- Pipe-Separated Row Builders ("Col1|Col2|Col3") ---

AVIS_CSV_API int AVIS_CALL AvisCsv_AddRowW(AVIS_CSV_HANDLE hCsv, const AVIS_WCHAR* wPipeSeparatedFields) {
    AvisCsvDoc* doc = (AvisCsvDoc*)(uintptr_t)hCsv;
    if (!doc || !wPipeSeparatedFields) return -1;

    if (!EnsureRowCapacity(doc, doc->rowCount + 1)) return -1;
    int rowIdx = doc->rowCount++;
    AvisCsvRow* row = &doc->rows[rowIdx];

    const AVIS_WCHAR* start = wPipeSeparatedFields;
    const AVIS_WCHAR* p = start;
    while (1) {
        if (*p == L'|' || *p == 0) {
            AppendCellToRow(row, start, (size_t)(p - start));
            if (*p == 0) break;
            start = p + 1;
        }
        p++;
    }
    return rowIdx;
}

AVIS_CSV_API int AVIS_CALL AvisCsv_AppendRowToFileW(const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wPipeSeparatedFields) {
    if (!wFilePath || !wPipeSeparatedFields) return 0;

    AVIS_WCHAR fullPath[260] = { 0 };
    AvisRoot_MakePathW(NULL, wFilePath, fullPath, 260);

    AVIS_FILE_HANDLE hFile = AvisFio_OpenWriteW(fullPath, 1); // Append mode
    if (!hFile) return 0;

    const AVIS_WCHAR* start = wPipeSeparatedFields;
    const AVIS_WCHAR* p = start;
    int colIdx = 0;

    while (1) {
        if (*p == L'|' || *p == 0) {
            if (colIdx > 0) AvisFio_WriteBytes(hFile, ",", 1);
            size_t len = (size_t)(p - start);
            AVIS_WCHAR* cell = DupWide(start, len);
            if (cell) {
                WriteEscapedCell(hFile, cell);
                HeapFree(GetProcessHeap(), 0, cell);
            }
            colIdx++;
            if (*p == 0) break;
            start = p + 1;
        }
        p++;
    }
    AvisFio_WriteBytes(hFile, "\r\n", 2);
    AvisFio_Close(hFile);
    return 1;
}
