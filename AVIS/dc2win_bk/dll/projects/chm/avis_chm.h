#ifndef AVIS_CHM_H
#define AVIS_CHM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef wchar_t  AVIS_WCHAR;
typedef uint64_t AVIS_CHM_HANDLE;

#define AVIS_CHM_STATE_KEY 0x43484D30ULL

__declspec(dllexport) int __stdcall AvisChm_IsReady(void);
__declspec(dllexport) int __stdcall AvisChm_CompileHhpW(const AVIS_WCHAR* wHhpPath, const AVIS_WCHAR* wOutChmPath);
__declspec(dllexport) AVIS_CHM_HANDLE __stdcall AvisChm_CreateW(const AVIS_WCHAR* wChmPath, const AVIS_WCHAR* wTitle, const AVIS_WCHAR* wDefaultTopic, const AVIS_WCHAR* wHhcName, const AVIS_WCHAR* wHhkName);
__declspec(dllexport) int __stdcall AvisChm_AddTopicW(AVIS_CHM_HANDLE hChm, const AVIS_WCHAR* wStreamName, const AVIS_WCHAR* wTopicTitle, const void* data, uint32_t byteLen);
__declspec(dllexport) int __stdcall AvisChm_AddStreamW(AVIS_CHM_HANDLE hChm, const AVIS_WCHAR* wStreamName, const void* data, uint32_t byteLen);
__declspec(dllexport) int __stdcall AvisChm_AddFileW(AVIS_CHM_HANDLE hChm, const AVIS_WCHAR* wStreamName, const AVIS_WCHAR* wDiskFilePath, const AVIS_WCHAR* wTopicTitle);
__declspec(dllexport) int __stdcall AvisChm_Commit(AVIS_CHM_HANDLE hChm);

#ifdef __cplusplus
}
#endif

#endif
