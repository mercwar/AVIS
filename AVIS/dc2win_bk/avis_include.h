#ifndef AVIS_INCLUDE_H
#define AVIS_INCLUDE_H

#include "avis.h"

/* Recursively loads a .avis script and splices any `include "*.avis"` files
 * directly into g_lines[0..g_lineCount-1] up to MAX_INCLUDE_DEPTH.
 * Returns 1 on success, 0 on error (displaying a MessageBoxW diagnostic). */
int AvisInclude_LoadScriptW(const wchar_t* fullPath);

#endif /* AVIS_INCLUDE_H */
