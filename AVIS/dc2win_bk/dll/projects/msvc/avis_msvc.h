#ifndef AVIS_MSVC_H
#define AVIS_MSVC_H

#include "..\root\avis_root.h"

#if defined(AVIS_MSVC_EXPORTS)
  #define AVIS_MSVC_API __declspec(dllexport)
#else
  #define AVIS_MSVC_API __declspec(dllimport)
#endif

#ifdef __cplusplus
extern "C" {
#endif

AVIS_MSVC_API int AVIS_CALL AvisMsvc_IsReady(void);
AVIS_MSVC_API int AVIS_CALL AvisMsvc_FindVsInstallW(AVIS_WCHAR* outPathBuf, int maxChars);
AVIS_MSVC_API int AVIS_CALL AvisMsvc_FindVcVarsW(AVIS_WCHAR* outPathBuf, int maxChars);
AVIS_MSVC_API int AVIS_CALL AvisMsvc_InitX64(void);
AVIS_MSVC_API int AVIS_CALL AvisMsvc_GetVarW(const AVIS_WCHAR* wVarName, AVIS_WCHAR* outValBuf, int maxChars);
AVIS_MSVC_API int AVIS_CALL AvisMsvc_GetToolPathW(const AVIS_WCHAR* wToolExe, AVIS_WCHAR* outFullPathBuf, int maxChars);
AVIS_MSVC_API int AVIS_CALL AvisMsvc_GetSummaryW(AVIS_WCHAR* outSummaryBuf, int maxChars);
AVIS_MSVC_API int AVIS_CALL AvisMsvc_ExecToolW(const AVIS_WCHAR* wWorkDir, const AVIS_WCHAR* wCmdLine, AVIS_WCHAR* outLogBuf, int maxChars);

#ifdef __cplusplus
}
#endif

#endif /* AVIS_MSVC_H */
