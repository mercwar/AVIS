$bridge = FFI::cdef("
    int AvisPhpBridge_Open(void);
    void* AvisPhpBridge_GetMainHwnd(void);
    void* AvisPhpBridge_FindHwndById(int controlId);
    int AvisPhpBridge_GetLastEventId(void);
    int AvisPhpBridge_WritePayload(const void* data, uint32_t byteSize, int32_t eventId, int32_t exitCode);
    int AvisPhpBridge_PostCommand(void* targetHwnd, int commandId, uintptr_t lParam);
", "C:\\Mercwar-AI\\dc2win\\dc2win_bk\\AVIS\\avis_php.dll");
