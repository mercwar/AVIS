#ifndef SYSTEM_LOADER_H
#define SYSTEM_LOADER_H

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

// Resolves and loads DarkComHeadless.dll and dc2ws2.dll with local directory override support
HMODULE LoadSystemDarkComHeadless(int forceLocalDir);

#ifdef __cplusplus
}
#endif

#endif // SYSTEM_LOADER_H