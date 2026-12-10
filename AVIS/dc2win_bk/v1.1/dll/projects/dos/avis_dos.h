#ifndef AVIS_DOS_H
#define AVIS_DOS_H

#include "avis_root.h"
#include "avis_tracker.h"
#include "avis_fio.h"

#if defined(AVIS_DOS_EXPORTS)
  #define AVIS_DOS_API __declspec(dllexport)
#else
  #define AVIS_DOS_API __declspec(dllimport)
#endif

#define AVIS_HKEY_CLASSES_ROOT   0x80000000ULL
#define AVIS_HKEY_CURRENT_USER   0x80000001ULL
#define AVIS_HKEY_LOCAL_MACHINE  0x80000002ULL

#ifdef __cplusplus
extern "C" {
#endif

AVIS_DOS_API int AVIS_CALL AvisDos_RegWriteStrW(uint64_t hRootKey, const AVIS_WCHAR* wSubKey, const AVIS_WCHAR* wValueName, const AVIS_WCHAR* wData);
AVIS_DOS_API int AVIS_CALL AvisDos_RegWriteDwordW(uint64_t hRootKey, const AVIS_WCHAR* wSubKey, const AVIS_WCHAR* wValueName, uint32_t dwData);
AVIS_DOS_API int AVIS_CALL AvisDos_RegReadStrW(uint64_t hRootKey, const AVIS_WCHAR* wSubKey, const AVIS_WCHAR* wValueName, AVIS_WCHAR* outBuf, int maxChars);
AVIS_DOS_API int AVIS_CALL AvisDos_RegDeleteKeyW(uint64_t hRootKey, const AVIS_WCHAR* wSubKey);

AVIS_DOS_API int AVIS_CALL AvisDos_RegisterFileAssocW(const AVIS_WCHAR* wExt, const AVIS_WCHAR* wProgId, const AVIS_WCHAR* wDescription, const AVIS_WCHAR* wExePath, const AVIS_WCHAR* wIconPath);
AVIS_DOS_API int AVIS_CALL AvisDos_RegisterUriProtocolW(const AVIS_WCHAR* wScheme, const AVIS_WCHAR* wDescription, const AVIS_WCHAR* wExePath);
AVIS_DOS_API int AVIS_CALL AvisDos_RegisterStartupAppW(const AVIS_WCHAR* wAppName, const AVIS_WCHAR* wCmdLine, int enable);

AVIS_DOS_API int AVIS_CALL AvisDos_ExecCmdW(const AVIS_WCHAR* wDosCmd, AVIS_WCHAR* outCaptureBuf, int maxChars);
AVIS_DOS_API int AVIS_CALL AvisDos_ExecBatchFileW(const AVIS_WCHAR* wBatPath, const AVIS_WCHAR* wArgs, AVIS_WCHAR* outCaptureBuf, int maxChars);
AVIS_DOS_API int AVIS_CALL AvisDos_SetEnvW(const AVIS_WCHAR* wVarName, const AVIS_WCHAR* wValue, int persistUser);
AVIS_DOS_API int AVIS_CALL AvisDos_GetEnvW(const AVIS_WCHAR* wVarName, AVIS_WCHAR* outBuf, int maxChars);

AVIS_DOS_API int AVIS_CALL AvisDos_CompileScriptToExeW(const AVIS_WCHAR* wScriptPath, const AVIS_WCHAR* wOutExePath, const AVIS_WCHAR* wIconPath);

#ifdef __cplusplus
}
#endif

#endif // AVIS_DOS_H
