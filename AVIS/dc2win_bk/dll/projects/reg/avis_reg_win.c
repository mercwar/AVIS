#define AVIS_REG_EXPORTS
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
#include "avis_reg.h"

typedef int (AVIS_CALL *PFN_GetRootDirW)(AVIS_WCHAR* outBuf, int maxChars);

AVIS_REG_API void AVIS_CALL AvisRegWin_NotifyShellRefresh(void) {
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
}

AVIS_REG_API int AVIS_CALL AvisRegWin_RegisterExtW(
    const AVIS_WCHAR* wExt,
    const AVIS_WCHAR* wProgId,
    const AVIS_WCHAR* wFriendlyName,
    const AVIS_WCHAR* wIconPath,
    const AVIS_WCHAR* wOpenCmd
) {
    if (!wExt || !wExt[0] || !wProgId || !wProgId[0] || !wOpenCmd || !wOpenCmd[0]) return 0;

    AVIS_INT_PTR hkcu = (AVIS_INT_PTR)HKEY_CURRENT_USER;
    wchar_t extKey[256]  = { 0 };
    wchar_t progKey[256] = { 0 };
    wchar_t iconKey[320] = { 0 };
    wchar_t cmdKey[320]  = { 0 };

    _snwprintf_s(extKey,  _countof(extKey),  _TRUNCATE, L"Software\\Classes\\%s", wExt);
    _snwprintf_s(progKey, _countof(progKey), _TRUNCATE, L"Software\\Classes\\%s", wProgId);
    _snwprintf_s(iconKey, _countof(iconKey), _TRUNCATE, L"Software\\Classes\\%s\\DefaultIcon", wProgId);
    _snwprintf_s(cmdKey,  _countof(cmdKey),  _TRUNCATE, L"Software\\Classes\\%s\\shell\\open\\command", wProgId);

    if (!AvisReg_WriteStrW(hkcu, extKey, NULL, wProgId)) return 0;
    if (!AvisReg_WriteStrW(hkcu, progKey, NULL, (wFriendlyName && wFriendlyName[0]) ? wFriendlyName : wProgId)) return 0;

    if (wIconPath && wIconPath[0]) {
        AvisReg_WriteStrW(hkcu, iconKey, NULL, wIconPath);
    }

    if (!AvisReg_WriteStrW(hkcu, cmdKey, NULL, wOpenCmd)) return 0;

    AvisRegWin_NotifyShellRefresh();
    return 1;
}

AVIS_REG_API int AVIS_CALL AvisRegWin_UnregisterExtW(const AVIS_WCHAR* wExt, const AVIS_WCHAR* wProgId) {
    AVIS_INT_PTR hkcu = (AVIS_INT_PTR)HKEY_CURRENT_USER;
    int ok = 1;
    if (wExt && wExt[0]) {
        wchar_t extKey[256] = { 0 };
        _snwprintf_s(extKey, _countof(extKey), _TRUNCATE, L"Software\\Classes\\%s", wExt);
        ok &= AvisReg_DeleteKeyW(hkcu, extKey);
    }
    if (wProgId && wProgId[0]) {
        wchar_t progKey[256] = { 0 };
        _snwprintf_s(progKey, _countof(progKey), _TRUNCATE, L"Software\\Classes\\%s", wProgId);
        ok &= AvisReg_DeleteKeyW(hkcu, progKey);
    }
    AvisRegWin_NotifyShellRefresh();
    return ok;
}

AVIS_REG_API int AVIS_CALL AvisRegWin_RegisterAvisDefaultW(const AVIS_WCHAR* wAvisRootDir) {
    wchar_t root[MAX_PATH] = { 0 };
    if (wAvisRootDir && wAvisRootDir[0]) {
        wcsncpy_s(root, MAX_PATH, wAvisRootDir, _TRUNCATE);
    } else {
        HMODULE hRoot = GetModuleHandleW(L"avis_root.dll");
        if (hRoot) {
            PFN_GetRootDirW pfnRoot = (PFN_GetRootDirW)GetProcAddress(hRoot, "AvisRoot_GetRootDirW");
            if (pfnRoot) pfnRoot(root, MAX_PATH);
        }
    }
    size_t len = wcslen(root);
    while (len > 0 && (root[len - 1] == L'\\' || root[len - 1] == L'/')) root[--len] = L'\0';

    wchar_t iconVal[MAX_PATH + 16] = { 0 };
    wchar_t openCmd[MAX_PATH * 2]  = { 0 };
    _snwprintf_s(iconVal, _countof(iconVal), _TRUNCATE, L"\"%s\\favi-con.ico\",0", root);
    _snwprintf_s(openCmd, _countof(openCmd), _TRUNCATE, L"rundll32.exe \"%s\\avis.dll\",AvisRunDllW \"%%1\"", root);

    return AvisRegWin_RegisterExtW(L".avis", L"Mercwar.AvisScript", L"AVIS Script File", iconVal, openCmd);
}
