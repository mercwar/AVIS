#define AVIS_XML_EXPORTS
#include "avis_xml.h"

#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlwapi.h>
#include <xmllite.h>

// Inline XmlLite Interface GUIDs (avoids requiring uuid.lib)
static const GUID AVIS_IID_IXmlReader = { 0x7279FC81, 0x709D, 0x4095, { 0xB6, 0x3D, 0x69, 0xFE, 0x4B, 0x0D, 0x90, 0x30 } };
static const GUID AVIS_IID_IXmlWriter = { 0x7279FC88, 0x709D, 0x4095, { 0xB6, 0x3D, 0x69, 0xFE, 0x4B, 0x0D, 0x90, 0x30 } };

typedef struct {
    IStream*    pStream;
    IXmlWriter* pWriter;
} AvisXmlWriterCtx;

AVIS_BOOL AVIS_CALL DllMain(AVIS_HANDLE hinstDLL, AVIS_DWORD fdwReason, void* lpvReserved) {
    (void)hinstDLL; (void)fdwReason; (void)lpvReserved;
    return 1;
}

static int QueryReaderTag(IXmlReader* pReader, const wchar_t* wTagName, const wchar_t* wAttrName, wchar_t* outBuf, int maxChars) {
    XmlNodeType nodeType = XmlNodeType_None;
    int inTargetTag = 0;

    while (S_OK == IXmlReader_Read(pReader, &nodeType)) {
        if (nodeType == XmlNodeType_Element) {
            LPCWSTR localName = NULL;
            if (SUCCEEDED(IXmlReader_GetLocalName(pReader, &localName, NULL)) && localName) {
                if (lstrcmpiW(localName, wTagName) == 0) {
                    if (wAttrName && wAttrName[0]) {
                        if (S_OK == IXmlReader_MoveToAttributeByName(pReader, wAttrName, NULL)) {
                            LPCWSTR attrVal = NULL;
                            if (SUCCEEDED(IXmlReader_GetValue(pReader, &attrVal, NULL)) && attrVal) {
                                lstrcpynW(outBuf, attrVal, maxChars);
                                return lstrlenW(outBuf);
                            }
                        }
                        return 0;
                    }
                    inTargetTag = !IXmlReader_IsEmptyElement(pReader);
                }
            }
        } else if (inTargetTag && (nodeType == XmlNodeType_Text || nodeType == XmlNodeType_CDATA)) {
            LPCWSTR textVal = NULL;
            if (SUCCEEDED(IXmlReader_GetValue(pReader, &textVal, NULL)) && textVal) {
                lstrcpynW(outBuf, textVal, maxChars);
                return lstrlenW(outBuf);
            }
        } else if (nodeType == XmlNodeType_EndElement && inTargetTag) {
            break;
        }
    }
    return 0;
}

// --- Native XmlLite Readers ---

AVIS_XML_API int AVIS_CALL AvisXml_ReadTagTextW(const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wTagName, AVIS_WCHAR* outBuf, int maxChars) {
    if (!wFilePath || !wTagName || !outBuf || maxChars <= 0) return 0;
    outBuf[0] = 0;

    AVIS_WCHAR fullPath[260] = { 0 };
    AvisRoot_MakePathW(NULL, wFilePath, fullPath, 260);

    IStream* pStream = NULL;
    if (FAILED(SHCreateStreamOnFileW(fullPath, STGM_READ | STGM_SHARE_DENY_NONE, &pStream))) return 0;

    IXmlReader* pReader = NULL;
    if (FAILED(CreateXmlReader(&AVIS_IID_IXmlReader, (void**)&pReader, NULL))) {
        IStream_Release(pStream);
        return 0;
    }

    IXmlReader_SetInput(pReader, (IUnknown*)pStream);
    int len = QueryReaderTag(pReader, wTagName, NULL, outBuf, maxChars);

    IXmlReader_Release(pReader);
    IStream_Release(pStream);
    return len;
}

AVIS_XML_API int AVIS_CALL AvisXml_ReadTagAttrW(const AVIS_WCHAR* wFilePath, const AVIS_WCHAR* wTagName, const AVIS_WCHAR* wAttrName, AVIS_WCHAR* outBuf, int maxChars) {
    if (!wFilePath || !wTagName || !wAttrName || !outBuf || maxChars <= 0) return 0;
    outBuf[0] = 0;

    AVIS_WCHAR fullPath[260] = { 0 };
    AvisRoot_MakePathW(NULL, wFilePath, fullPath, 260);

    IStream* pStream = NULL;
    if (FAILED(SHCreateStreamOnFileW(fullPath, STGM_READ | STGM_SHARE_DENY_NONE, &pStream))) return 0;

    IXmlReader* pReader = NULL;
    if (FAILED(CreateXmlReader(&AVIS_IID_IXmlReader, (void**)&pReader, NULL))) {
        IStream_Release(pStream);
        return 0;
    }

    IXmlReader_SetInput(pReader, (IUnknown*)pStream);
    int len = QueryReaderTag(pReader, wTagName, wAttrName, outBuf, maxChars);

    IXmlReader_Release(pReader);
    IStream_Release(pStream);
    return len;
}

AVIS_XML_API int AVIS_CALL AvisXml_ReadMemTagTextW(const AVIS_WCHAR* wXmlContent, const AVIS_WCHAR* wTagName, AVIS_WCHAR* outBuf, int maxChars) {
    if (!wXmlContent || !wTagName || !outBuf || maxChars <= 0) return 0;
    outBuf[0] = 0;

    int wLen = lstrlenW(wXmlContent);
    int utf8Max = (wLen + 1) * 4;
    HANDLE heap = GetProcessHeap();
    char* utf8Buf = (char*)HeapAlloc(heap, HEAP_ZERO_MEMORY, (SIZE_T)utf8Max);
    if (!utf8Buf) return 0;

    int bytes = AvisRoot_WideToUtf8(wXmlContent, utf8Buf, utf8Max);
    if (bytes <= 1) {
        HeapFree(heap, 0, utf8Buf);
        return 0;
    }

    IStream* pStream = SHCreateMemStream((const BYTE*)utf8Buf, (UINT)(bytes - 1));
    HeapFree(heap, 0, utf8Buf);
    if (!pStream) return 0;

    IXmlReader* pReader = NULL;
    if (FAILED(CreateXmlReader(&AVIS_IID_IXmlReader, (void**)&pReader, NULL))) {
        IStream_Release(pStream);
        return 0;
    }

    IXmlReader_SetInput(pReader, (IUnknown*)pStream);
    int len = QueryReaderTag(pReader, wTagName, NULL, outBuf, maxChars);

    IXmlReader_Release(pReader);
    IStream_Release(pStream);
    return len;
}

AVIS_XML_API int AVIS_CALL AvisXml_ListElementsW(const AVIS_WCHAR* wFilePath, AVIS_WCHAR* outBuf, int maxChars) {
    if (!wFilePath || !outBuf || maxChars <= 0) return 0;
    outBuf[0] = 0;

    AVIS_WCHAR fullPath[260] = { 0 };
    AvisRoot_MakePathW(NULL, wFilePath, fullPath, 260);

    IStream* pStream = NULL;
    if (FAILED(SHCreateStreamOnFileW(fullPath, STGM_READ | STGM_SHARE_DENY_NONE, &pStream))) return 0;

    IXmlReader* pReader = NULL;
    if (FAILED(CreateXmlReader(&AVIS_IID_IXmlReader, (void**)&pReader, NULL))) {
        IStream_Release(pStream);
        return 0;
    }

    IXmlReader_SetInput(pReader, (IUnknown*)pStream);
    XmlNodeType nodeType = XmlNodeType_None;
    int count = 0;
    int pos = 0;

    while (S_OK == IXmlReader_Read(pReader, &nodeType)) {
        if (nodeType == XmlNodeType_Element) {
            LPCWSTR localName = NULL;
            if (SUCCEEDED(IXmlReader_GetLocalName(pReader, &localName, NULL)) && localName) {
                int nLen = lstrlenW(localName);
                if (pos + nLen + 2 < maxChars) {
                    if (count > 0) outBuf[pos++] = L'\n';
                    CopyMemory(outBuf + pos, localName, (SIZE_T)nLen * sizeof(wchar_t));
                    pos += nLen;
                    outBuf[pos] = 0;
                    count++;
                }
            }
        }
    }

    IXmlReader_Release(pReader);
    IStream_Release(pStream);
    return count;
}

// --- Native XmlLite Writer / Builder ---

AVIS_XML_API AVIS_XML_WRITER AVIS_CALL AvisXml_CreateFileW(const AVIS_WCHAR* wOutFilePath, const AVIS_WCHAR* wRootElement) {
    if (!wOutFilePath || !wRootElement || !wRootElement[0]) return 0;

    AVIS_WCHAR fullPath[260] = { 0 };
    AvisRoot_MakePathW(NULL, wOutFilePath, fullPath, 260);

    IStream* pStream = NULL;
    if (FAILED(SHCreateStreamOnFileW(fullPath, STGM_CREATE | STGM_WRITE | STGM_SHARE_DENY_WRITE, &pStream))) {
        return 0;
    }

    IXmlWriter* pWriter = NULL;
    if (FAILED(CreateXmlWriter(&AVIS_IID_IXmlWriter, (void**)&pWriter, NULL))) {
        IStream_Release(pStream);
        return 0;
    }

    IXmlWriter_SetOutput(pWriter, (IUnknown*)pStream);
    IXmlWriter_SetProperty(pWriter, XmlWriterProperty_Indent, TRUE);
    IXmlWriter_WriteStartDocument(pWriter, XmlStandalone_Omit);
    IXmlWriter_WriteStartElement(pWriter, NULL, wRootElement, NULL);

    AvisXmlWriterCtx* ctx = (AvisXmlWriterCtx*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(AvisXmlWriterCtx));
    if (!ctx) {
        IXmlWriter_Release(pWriter);
        IStream_Release(pStream);
        return 0;
    }
    ctx->pStream = pStream;
    ctx->pWriter = pWriter;
    return (AVIS_XML_WRITER)(uintptr_t)ctx;
}

AVIS_XML_API int AVIS_CALL AvisXml_BeginElementW(AVIS_XML_WRITER hWriter, const AVIS_WCHAR* wTagName) {
    AvisXmlWriterCtx* ctx = (AvisXmlWriterCtx*)(uintptr_t)hWriter;
    if (!ctx || !ctx->pWriter || !wTagName) return 0;
    return SUCCEEDED(IXmlWriter_WriteStartElement(ctx->pWriter, NULL, wTagName, NULL)) ? 1 : 0;
}

AVIS_XML_API int AVIS_CALL AvisXml_WriteAttrW(AVIS_XML_WRITER hWriter, const AVIS_WCHAR* wAttrName, const AVIS_WCHAR* wValue) {
    AvisXmlWriterCtx* ctx = (AvisXmlWriterCtx*)(uintptr_t)hWriter;
    if (!ctx || !ctx->pWriter || !wAttrName) return 0;
    return SUCCEEDED(IXmlWriter_WriteAttributeString(ctx->pWriter, NULL, wAttrName, NULL, wValue ? wValue : L"")) ? 1 : 0;
}

AVIS_XML_API int AVIS_CALL AvisXml_WriteTextW(AVIS_XML_WRITER hWriter, const AVIS_WCHAR* wText) {
    AvisXmlWriterCtx* ctx = (AvisXmlWriterCtx*)(uintptr_t)hWriter;
    if (!ctx || !ctx->pWriter) return 0;
    return SUCCEEDED(IXmlWriter_WriteString(ctx->pWriter, wText ? wText : L"")) ? 1 : 0;
}

AVIS_XML_API int AVIS_CALL AvisXml_WriteTagValueW(AVIS_XML_WRITER hWriter, const AVIS_WCHAR* wTagName, const AVIS_WCHAR* wText) {
    AvisXmlWriterCtx* ctx = (AvisXmlWriterCtx*)(uintptr_t)hWriter;
    if (!ctx || !ctx->pWriter || !wTagName) return 0;
    return SUCCEEDED(IXmlWriter_WriteElementString(ctx->pWriter, NULL, wTagName, NULL, wText ? wText : L"")) ? 1 : 0;
}

AVIS_XML_API int AVIS_CALL AvisXml_EndElement(AVIS_XML_WRITER hWriter) {
    AvisXmlWriterCtx* ctx = (AvisXmlWriterCtx*)(uintptr_t)hWriter;
    if (!ctx || !ctx->pWriter) return 0;
    return SUCCEEDED(IXmlWriter_WriteEndElement(ctx->pWriter)) ? 1 : 0;
}

AVIS_XML_API int AVIS_CALL AvisXml_CloseFile(AVIS_XML_WRITER hWriter) {
    AvisXmlWriterCtx* ctx = (AvisXmlWriterCtx*)(uintptr_t)hWriter;
    if (!ctx) return 0;

    if (ctx->pWriter) {
        IXmlWriter_WriteEndDocument(ctx->pWriter);
        IXmlWriter_Flush(ctx->pWriter);
        IXmlWriter_Release(ctx->pWriter);
    }
    if (ctx->pStream) {
        IStream_Release(ctx->pStream);
    }
    HeapFree(GetProcessHeap(), 0, ctx);
    return 1;
}
