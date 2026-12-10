#ifndef AVIS_INI_H
#define AVIS_INI_H

#include "avis_root.h"

#if defined(AVIS_INI_EXPORTS)
  #define AVIS_INI_API __declspec(dllexport)
#else
  #define AVIS_INI_API __declspec(dllimport)
#endif

#ifdef __cplusplus
extern "C" {
#endif

// Read / Write Keys
AVIS_INI_API int      AVIS_CALL AvisIni_ReadStrW(const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wSection, const AVIS_WCHAR* wKey, const AVIS_WCHAR* wDefault, AVIS_WCHAR* outBuf, int maxChars);
AVIS_INI_API int32_t  AVIS_CALL AvisIni_ReadIntW(const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wSection, const AVIS_WCHAR* wKey, int32_t defaultVal);
AVIS_INI_API int      AVIS_CALL AvisIni_WriteStrW(const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wSection, const AVIS_WCHAR* wKey, const AVIS_WCHAR* wValue);
AVIS_INI_API int      AVIS_CALL AvisIni_WriteIntW(const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wSection, const AVIS_WCHAR* wKey, int32_t value);

// Delete Keys & Sections
AVIS_INI_API int      AVIS_CALL AvisIni_DeleteKeyW(const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wSection, const AVIS_WCHAR* wKey);
AVIS_INI_API int      AVIS_CALL AvisIni_DeleteSectionW(const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wSection);

// Enumerate Sections & Keys (Newline-Delimited "\n" Lists)
AVIS_INI_API int      AVIS_CALL AvisIni_ListSectionsW(const AVIS_WCHAR* wFilePath, AVIS_WCHAR* outBuf, int maxChars);
AVIS_INI_API int      AVIS_CALL AvisIni_ListSectionKeysW(const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wSection, AVIS_WCHAR* outBuf, int maxChars);

#ifdef __cplusplus
}
#endif

#endif // AVIS_INI_H
