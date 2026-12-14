#ifndef AVIS_BOX_H
#define AVIS_BOX_H

#include "..\root\avis_root.h"

#if defined(AVIS_BOX_EXPORTS)
  #define AVIS_BOX_API __declspec(dllexport)
#else
  #define AVIS_BOX_API __declspec(dllimport)
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Returns 1 = Continue/Ignore, 0 = Abort */
AVIS_BOX_API int AVIS_CALL AvisBox_IsReady(void);

AVIS_BOX_API int AVIS_CALL AvisBox_ShowReportW(
    const AVIS_WCHAR* wTitle,
    const AVIS_WCHAR* wFilePath,
    int lineNum,
    const AVIS_WCHAR* wMessage,
    const AVIS_WCHAR* wStackTrace
);

AVIS_BOX_API int AVIS_CALL AvisBox_ShowReportA(
    const char* title,
    const char* filePath,
    int lineNum,
    const char* message,
    const char* stackTrace
);

#ifdef __cplusplus
}
#endif

#endif /* AVIS_BOX_H */
