typedef uint16_t wchar_t;
typedef intptr_t  AVIS_INT_PTR;
typedef uintptr_t AVIS_UINT_PTR;
typedef uint32_t  AVIS_DWORD;
typedef int32_t   AVIS_BOOL;
typedef void*     void*;
typedef wchar_t   wchar_t;
typedef AVIS_INT_PTR ( *AVIS_FN0)(void);
typedef AVIS_INT_PTR ( *AVIS_FN1)(AVIS_INT_PTR);
typedef AVIS_INT_PTR ( *AVIS_FN2)(AVIS_INT_PTR, AVIS_INT_PTR);
typedef AVIS_INT_PTR ( *AVIS_FN3)(AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR);
typedef AVIS_INT_PTR ( *AVIS_FN4)(AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR);
typedef AVIS_INT_PTR ( *AVIS_FN5)(AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR);
typedef AVIS_INT_PTR ( *AVIS_FN6)(AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR);
typedef AVIS_INT_PTR ( *AVIS_FN8)(AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR);
typedef AVIS_INT_PTR ( *AVIS_FN9)(AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR);
typedef AVIS_INT_PTR ( *AVIS_FN10)(AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR);
typedef AVIS_INT_PTR ( *AVIS_FN12)(AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR, AVIS_INT_PTR);
typedef uint64_t FG_Handle;
typedef enum {
    FG_NS_USER = 0,
    FG_NS_KERNEL,
    FG_NS_GDI,
    FG_NS_REG,
    FG_NS_MODULE,
    FG_NS_ID64,
    FG_NS_COUNT
} FG_NAMESPACE;
typedef struct FG_ENTRY {
    uint64_t         key;
    size_t           size;
    void*            data;
    struct FG_ENTRY* next;
} FG_ENTRY;
typedef struct AVIS_TAB_RECORD {
    int        tabIndex;
    int        isDirty;
    uint64_t   hTabCtrl;
    uint64_t   hEditorWnd;
    wchar_t filePath[260];
    wchar_t tabTitle[64];
} AVIS_TAB_RECORD;
typedef uint64_t AVIS_FILE_HANDLE;
typedef struct _AVIS_FIO_RECORD {
    uint64_t   hWin32File;
    uint64_t   fileSize;
    uint32_t   accessMode;     
    uint32_t   isOpen;
    wchar_t filePath[260];
} AVIS_FIO_RECORD;
typedef uint64_t AVIS_JSON_HANDLE;
typedef struct _AVIS_USER_SESSION {
    int32_t     isActive;
    void* hDbc;
    wchar_t  username[64];
    wchar_t  role[32];
    wchar_t  workspace[64];
    wchar_t  sessionId[64];
    wchar_t  userIniPath[260];
    wchar_t  mdbFullPath[260];
} AVIS_USER_SESSION;
typedef struct _DC_CommandPacket {
    char mode[16];
    char path[260];
    char name[260];
    char extension[16];
} DC_CommandPacket;
typedef struct _AVIS_TRACKED_MODULE {
    int32_t     slot;
    int32_t     isLoaded;
    void* hModule;
    wchar_t  baseName[64];
    wchar_t  fullPath[260];
} AVIS_TRACKED_MODULE;
typedef struct _AVIS_WINDOW_BLUEPRINT {
    int32_t    slot;
    uint32_t   dwExStyle;
    uint32_t   dwStyle;
    int32_t    x;
    int32_t    y;
    int32_t    width;
    int32_t    height;
    wchar_t className[64];
    wchar_t windowName[128];
} AVIS_WINDOW_BLUEPRINT;
typedef struct _AVIS_RUNTIME_INSTANCE {
    int32_t     slot;
    void* hWindowInstance;
} AVIS_RUNTIME_INSTANCE;
typedef struct _AVIS_PHP_INSTANCE {
    int32_t     isInitialized;
    int32_t     isRequestActive;
    uint32_t    requestCount;
    int32_t     lastExitStatus;
    uint32_t    streamWritePos;
    uint32_t    cdataPayloadSize;
    uint64_t    targetHwnd;
    wchar_t  iniPath[260];
    wchar_t  sessionFilePath[260];
    wchar_t  activeScriptPath[260];
} AVIS_PHP_INSTANCE;
int           AvisPhp_IsReady(void);
int           AvisPhp_InitAppW(const wchar_t* wIniPath, const wchar_t* wSessionFilePath);
void          AvisPhp_ShutdownApp(void);
int           AvisPhp_SetIniFileW(const wchar_t* wIniPath);
int           AvisPhp_SetSessionFileW(const wchar_t* wSessionFilePath);
int           AvisPhp_RunFileW(const wchar_t* wScriptPath);
int           AvisPhp_EvalW(const wchar_t* wPhpCode);
int           AvisPhp_CommandW(const wchar_t* wCmd, const wchar_t* wArg1, const wchar_t* wArg2);
void          AvisPhp_StreamClear(void);
uint32_t      AvisPhp_StreamReadW(wchar_t* outWideBuf, int maxChars);
int           AvisPhp_StreamFlushToFileW(const wchar_t* wOutFilePath);
int           AvisPhp_StreamPushToHwnd(void* targetHwnd);
int           AvisPhp_SetCData(const void* pData, uint32_t byteSize);
uint32_t      AvisPhp_GetCData(void* outBuf, uint32_t maxBytes);