#ifndef AVIS_XML_H
#define AVIS_XML_H

#include "avis_root.h"

#if defined(AVIS_XML_EXPORTS)
  #define AVIS_XML_API __declspec(dllexport)
#else
  #define AVIS_XML_API __declspec(dllimport)
#endif

typedef uint64_t AVIS_XML_WRITER;

#ifdef __cplusplus
extern "C" {
#endif

// Native XmlLite File & Memory Readers
AVIS_XML_API int             AVIS_CALL AvisXml_ReadTagTextW(const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wTagName, AVIS_WCHAR* outBuf, int maxChars);
AVIS_XML_API int             AVIS_CALL AvisXml_ReadTagAttrW(const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wTagName, const AVIS_WCHAR* wAttrName, AVIS_WCHAR* outBuf, int maxChars);
AVIS_XML_API int             AVIS_CALL AvisXml_ReadMemTagTextW(const AVIS_WCHAR* wXmlContent, const AVIS_WCHAR* wTagName, AVIS_WCHAR* outBuf, int maxChars);
AVIS_XML_API int             AVIS_CALL AvisXml_ListElementsW(const AVIS_WCHAR* wFilePath, AVIS_WCHAR* outBuf, int maxChars);

// Native XmlLite Builder / Writer (Creates Indented UTF-8 XML Files)
AVIS_XML_API AVIS_XML_WRITER AVIS_CALL AvisXml_CreateFileW(const AVIS_WCHAR* wOutFilePath, const AVIS_WCHAR* wRootElement);
AVIS_XML_API int             AVIS_CALL AvisXml_BeginElementW(AVIS_XML_WRITER hWriter, const AVIS_WCHAR* wTagName);
AVIS_XML_API int             AVIS_CALL AvisXml_WriteAttrW(AVIS_XML_WRITER hWriter, const AVIS_WCHAR* wAttrName, const AVIS_WCHAR* wValue);
AVIS_XML_API int             AVIS_CALL AvisXml_WriteTextW(AVIS_XML_WRITER hWriter, const AVIS_WCHAR* wText);
AVIS_XML_API int             AVIS_CALL AvisXml_WriteTagValueW(AVIS_XML_WRITER hWriter, const AVIS_WCHAR* wTagName, const AVIS_WCHAR* wText);
AVIS_XML_API int             AVIS_CALL AvisXml_EndElement(AVIS_XML_WRITER hWriter);
AVIS_XML_API int             AVIS_CALL AvisXml_CloseFile(AVIS_XML_WRITER hWriter);

#ifdef __cplusplus
}
#endif

#endif // AVIS_XML_H
