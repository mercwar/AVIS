#ifndef AVIS_MSVCEX_H
#define AVIS_MSVCEX_H

#include "..\root\avis_root.h"

#if defined(AVIS_MSVCEX_EXPORTS)
  #define AVIS_MSVCEX_API __declspec(dllexport)
#else
  #define AVIS_MSVCEX_API __declspec(dllimport)
#endif

#ifdef __cplusplus
extern "C" {
#endif

AVIS_MSVCEX_API int      AVIS_CALL AvisMsvcEx_IsReady(void);
AVIS_MSVCEX_API uint32_t AVIS_CALL AvisMsvcEx_LaunchTargetW(const AVIS_WCHAR* wExePath, const AVIS_WCHAR* wArgs, const AVIS_WCHAR* wWorkDir, int debugMode);
AVIS_MSVCEX_API int      AVIS_CALL AvisMsvcEx_AttachPid(uint32_t pid);
AVIS_MSVCEX_API int      AVIS_CALL AvisMsvcEx_StopTarget(void);
AVIS_MSVCEX_API int      AVIS_CALL AvisMsvcEx_IsRunning(void);
AVIS_MSVCEX_API uint32_t AVIS_CALL AvisMsvcEx_GetLastExitCode(void);
AVIS_MSVCEX_API int      AVIS_CALL AvisMsvcEx_ReadDebugLogW(AVIS_WCHAR* outLogBuf, int maxChars);
AVIS_MSVCEX_API void     AVIS_CALL AvisMsvcEx_ClearDebugLog(void);

#ifdef __cplusplus
}
#endif

#endif /* AVIS_MSVCEX_H */
