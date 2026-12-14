#ifndef AVIS_REG_H
#define AVIS_REG_H

#include "avis_root.h"
#include "avis_tracker.h"
#include "avis_fio.h"

#if defined(AVIS_REG_EXPORTS)
  #define AVIS_REG_API __declspec(dllexport)
#else
  #define AVIS_REG_API __declspec(dllimport)
#endif

#define AVIS_HKEY_CLASSES_ROOT   0x80000000ULL
#define AVIS_HKEY_CURRENT_USER   0x80000001ULL
#define AVIS_HKEY_LOCAL_MACHINE  0x80000002ULL

#ifdef __cplusplus
extern "C" {
#endif

AVIS_REG_API int AVIS_CALL AvisReg_WriteStrW(uint64_t hRootKey, const AVIS_WCHAR* wSubKey, const AVIS_WCHAR* wValueName, const AVIS_WCHAR* wData);
AVIS_REG_API int AVIS_CALL AvisReg_WriteDwordW(uint64_t hRootKey, const AVIS_WCHAR* wSubKey, const AVIS_WCHAR* wValueName, uint32_t dwData);
AVIS_REG_API int AVIS_CALL AvisReg_ReadStrW(uint64_t hRootKey, const AVIS_WCHAR* wSubKey, const AVIS_WCHAR* wValueName, AVIS_WCHAR* outBuf, int maxChars);
AVIS_REG_API int AVIS_CALL AvisReg_DeleteKeyW(uint64_t hRootKey, const AVIS_WCHAR* wSubKey);

AVIS_REG_API int AVIS_CALL AvisReg_RegisterFileAssocW(const AVIS_WCHAR* wExt, const AVIS_WCHAR* wProgId, const AVIS_WCHAR* wDescription, const AVIS_WCHAR* wExePath, const AVIS_WCHAR* wIconPath);
AVIS_REG_API int AVIS_CALL AvisReg_RegisterUriProtocolW(const AVIS_WCHAR* wScheme, const AVIS_WCHAR* wDescription, const AVIS_WCHAR* wExePath);
AVIS_REG_API int AVIS_CALL AvisReg_RegisterStartupAppW(const AVIS_WCHAR* wAppName, const AVIS_WCHAR* wCmdLine, int enable);

AVIS_REG_API int AVIS_CALL AvisReg_SetEnvW(const AVIS_WCHAR* wVarName, const AVIS_WCHAR* wValue, int persistUser);
AVIS_REG_API int AVIS_CALL AvisReg_GetEnvW(const AVIS_WCHAR* wVarName, AVIS_WCHAR* outBuf, int maxChars);

#ifdef __cplusplus
}
#endif

#endif // AVIS_REG_H
