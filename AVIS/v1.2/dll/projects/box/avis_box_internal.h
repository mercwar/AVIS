#ifndef AVIS_BOX_INTERNAL_H
#define AVIS_BOX_INTERNAL_H

#ifndef AVIS_BOX_EXPORTS
#define AVIS_BOX_EXPORTS
#endif

#include "avis_box.h"
#include <windows.h>
#include <shellapi.h>
#include <wchar.h>
#include <stdio.h>
#include <stdint.h>

typedef intptr_t  sptr_t;
typedef uintptr_t uptr_t;

#define IDC_BOX_EDIT     4101
#define IDC_BOX_COPY     4102
#define IDC_BOX_OPEN     4103
#define IDC_BOX_CONTINUE 4104
#define IDC_BOX_ABORT    4105

/* Minimal Scintilla constants */
#define SCI_START                 2000
#define SCI_GETLENGTH             2006
#define SCI_GETCURRENTPOS         2008
#define SCI_GETANCHOR             2009
#define SCI_SETSEL                2160
#define SCI_GETSELTEXT            2161
#define SCI_LINEFROMPOSITION      2166
#define SCI_POSITIONFROMLINE      2167
#define SCI_GETLINEENDPOSITION    2136
#define SCI_SETTEXT               2181
#define SCI_SETREADONLY           2171
#define SCI_SETCODEPAGE           2037
#define SCI_STYLESETFORE          2051
#define SCI_STYLESETBACK          2052
#define SCI_STYLESETFONT          2056
#define SCI_STYLESETSIZE          2055
#define SCI_STYLECLEARALL         2050
#define SCI_SETMARGINWIDTHN       2242
#define SCI_SETMARGINTYPEN        2240
#define SCI_SETMARGINMASKN        2244
#define SCI_SETMARGINSENSITIVEN   2246
#define SCI_SETWRAPMODE           2268
#define SCI_SETSELBACK            2068
#define SCI_SETCARETFORE          2069
#define SCI_SETFOLDLEVEL          2222
#define SCI_TOGGLEFOLD            2231
#define SCI_SETFOLDMARGINCOLOUR     2290
#define SCI_SETFOLDMARGINHICOLOUR   2291
#define SCI_MARKERDEFINE          2040
#define SCI_MARKERSETFORE         2041
#define SCI_MARKERSETBACK         2042
#define SCI_MARKERADD             2043
#define SCI_MARKERDELETEALL       2045

#define SC_CP_UTF8                65001
#define STYLE_DEFAULT             32
#define SC_MARGIN_SYMBOL          0
#define SC_MASK_FOLDERS           0xFE000000
#define SC_FOLDLEVELBASE          0x400
#define SC_FOLDLEVELHEADERFLAG    0x2000

#define SC_MARK_BACKGROUND        22
#define MARKER_ACTIVE_BLOCK       1

#define SC_MARKNUM_FOLDEREND      25
#define SC_MARKNUM_FOLDEROPENMID  26
#define SC_MARKNUM_FOLDERMIDTAIL  27
#define SC_MARKNUM_FOLDERTAIL     28
#define SC_MARKNUM_FOLDERSUB      29
#define SC_MARKNUM_FOLDER         30
#define SC_MARKNUM_FOLDEROPEN     31

#define SC_MARK_EMPTY             5
#define SC_MARK_BOXPLUS           12
#define SC_MARK_BOXMINUS          14
#define SC_MARK_VLINE             9
#define SC_MARK_LCORNER           10
#define SC_MARK_BOXPLUSCONNECTED  13
#define SC_MARK_BOXMINUSCONNECTED 15
#define SC_MARK_TCORNER           11

#define SCN_MARGINCLICK           2010
#define SCN_DOUBLECLICK           2006
#define SCN_UPDATEUI              2007

typedef struct _BOX_BLOCK_RANGE {
    int headerLine;
    int startLine;
    int endLine;
} BOX_BLOCK_RANGE;

typedef struct _BOX_STATE {
    wchar_t         filePath[MAX_PATH];
    wchar_t         fullReport[32768];
    int             result;
    int             done;
    int             activeBlock;
    HFONT           hUiFont;
    HFONT           hMonoFont;
    HBRUSH          hBgBrush;
    HBRUSH          hEditBrush;
    HMODULE         hSciMod;
    HWND            hView;
    BOX_BLOCK_RANGE blocks[3]; /* 0 = Header/File, 1 = Message, 2 = Stack */
} BOX_STATE;

/* avis_box_format.c */
void AvisBox_FormatPrettyReport(
    BOX_STATE* st,
    const wchar_t* title,
    const wchar_t* file,
    int lineNum,
    const wchar_t* msg,
    const wchar_t* trace
);
void AvisBox_CopyTextToClipboardW(HWND hwnd, const wchar_t* text);

/* avis_box_ui.c */
LRESULT CALLBACK AvisBox_WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

#endif /* AVIS_BOX_INTERNAL_H */
