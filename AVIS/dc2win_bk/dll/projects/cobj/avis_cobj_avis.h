#ifndef AVIS_COBJ_AVIS_H
#define AVIS_COBJ_AVIS_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Scans UTF-8 .avis source buffer using PCRE2 with ANYCRLF support and appends
 * formatted lines ("L<num> [<Kind>] <Symbol>\r\n") into outUtf8.
 * Returns total matched symbol count. */
int AvisCobj_ScanAvisBuffer(const char* src, size_t srcLen, char* outUtf8, size_t outCap, size_t* ioOutLen);

#ifdef __cplusplus
}
#endif

#endif /* AVIS_COBJ_AVIS_H */
