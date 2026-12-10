#ifndef AVIS_REG_H
#define AVIS_REG_H

#include "..\root\avis_root.h"
#include "..\tracker\avis_tracker.h"

#if defined(AVIS_REG_EXPORTS)
  #define AVIS_REG_API __declspec(dllexport)
#else
  #define AVIS_REG_API __declspec(dllimport)
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Core Win32 Registry API (avis_reg.c) */
AVIS_REG_API int      AVIS_CALL AvisReg_KeyExistsW(AVIS_INT_PTR hRoot, const AVIS_WCHAR* wSubKey);
AVIS_REG_API int      AVIS_CALL AvisReg_WriteStrW(AVIS_INT_PTR hRoot, const AVIS_WCHAR* wSubKey, const AVIS_WCHAR* wValName, const AVIS_WCHAR* wData);
AVIS_REG_API int      AVIS_CALL AvisReg_ReadStrW(AVIS_INT_PTR hRoot, const AVIS_WCHAR* wSubKey, const AVIS_WCHAR* wValName, AVIS_WCHAR* outBuf, int maxChars);
AVIS_REG_API int      AVIS_CALL AvisReg_WriteDwordW(AVIS_INT_PTR hRoot, const AVIS_WCHAR* wSubKey, const AVIS_WCHAR* wValName, uint32_t dwVal);
AVIS_REG_API uint32_t AVIS_CALL AvisReg_ReadDwordW(AVIS_INT_PTR hRoot, const AVIS_WCHAR* wSubKey, const AVIS_WCHAR* wValName, uint32_t defaultVal);
AVIS_REG_API int      AVIS_CALL AvisReg_DeleteValueW(AVIS_INT_PTR hRoot, const AVIS_WCHAR* wSubKey, const AVIS_WCHAR* wValName);
AVIS_REG_API int      AVIS_CALL AvisReg_DeleteKeyW(AVIS_INT_PTR hRoot, const AVIS_WCHAR* wSubKey);

/* DOS / reg.exe Command-Line Registration Wrapper (avis_reg_dos.c) */
AVIS_REG_API int      AVIS_CALL AvisRegDos_ExecCmdW(const AVIS_WCHAR* wRegArgs);
AVIS_REG_API int      AVIS_CALL AvisRegDos_AddStrW(const AVIS_WCHAR* wKeyPath, const AVIS_WCHAR* wValName, const AVIS_WCHAR* wData);
AVIS_REG_API int      AVIS_CALL AvisRegDos_AddDwordW(const AVIS_WCHAR* wKeyPath, const AVIS_WCHAR* wValName, uint32_t dwVal);
AVIS_REG_API int      AVIS_CALL AvisRegDos_DeleteKeyW(const AVIS_WCHAR* wKeyPath);
AVIS_REG_API int      AVIS_CALL AvisRegDos_ImportRegFileW(const AVIS_WCHAR* wRegFilePath);
AVIS_REG_API int      AVIS_CALL AvisRegDos_ExportRegFileW(const AVIS_WCHAR* wKeyPath, const AVIS_WCHAR* wOutRegFile);

/* Windows Shell / File Extension / ProgID / GUI Registration (avis_reg_win.c) */
AVIS_REG_API int      AVIS_CALL AvisRegWin_RegisterExtW(const AVIS_WCHAR* wExt, const AVIS_WCHAR* wProgId, const AVIS_WCHAR* wFriendlyName, const AVIS_WCHAR* wIconPath, const AVIS_WCHAR* wOpenCmd);
AVIS_REG_API int      AVIS_CALL AvisRegWin_UnregisterExtW(const AVIS_WCHAR* wExt, const AVIS_WCHAR* wProgId);
AVIS_REG_API int      AVIS_CALL AvisRegWin_RegisterAvisDefaultW(const AVIS_WCHAR* wAvisRootDir);
AVIS_REG_API void     AVIS_CALL AvisRegWin_NotifyShellRefresh(void);

#ifdef __cplusplus
}
#endif

#endif /* AVIS_REG_H */
