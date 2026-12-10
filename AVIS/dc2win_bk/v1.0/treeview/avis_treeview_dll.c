#include "avis_treeview.h"

static HMODULE TV_LoadExtDll(const wchar_t* dllName) {
    // 1. Check if AVIS already loaded the DLL into the process
    HMODULE hMod = GetModuleHandleW(dllName);
    if (hMod) return hMod;

    // 2. Try loading from ext\<dllName> relative to current working directory
    wchar_t relPath[MAX_PATH];
    wsprintfW(relPath, L"ext\\%s", dllName);
    hMod = LoadLibraryW(relPath);
    if (hMod) return hMod;

    // 3. Resolve from the exact folder where avis_treeview.dll lives (C:\...\AVIS\ext\)
    HMODULE hSelf = NULL;
    GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        (LPCWSTR)TV_LoadExtDll,
        &hSelf
    );
    if (hSelf) {
        wchar_t selfDir[MAX_PATH];
        GetModuleFileNameW(hSelf, selfDir, MAX_PATH);
        int lastSlash = -1;
        for (int i = 0; selfDir[i] != 0; i++) {
            if (selfDir[i] == L'\\' || selfDir[i] == L'/') lastSlash = i;
        }
        if (lastSlash >= 0) {
            selfDir[lastSlash + 1] = 0;
            lstrcpynW(selfDir + lastSlash + 1, dllName, MAX_PATH - (lastSlash + 1));
            hMod = LoadLibraryW(selfDir);
            if (hMod) return hMod;
        }
    }

    // 4. Final fallback: direct DLL name lookup
    return LoadLibraryW(dllName);
}

void TV_BindExternalDlls(TreeController* tv) {
    if (!tv) return;

    tv->hBtnDll   = TV_LoadExtDll(L"avis_btn.dll");
    tv->hEditDll  = TV_LoadExtDll(L"avis_edit.dll");
    tv->hListDll  = TV_LoadExtDll(L"avis_listbox.dll");
    tv->hComboDll = TV_LoadExtDll(L"avis_combo.dll");

    if (tv->hBtnDll) {
        tv->pBtn_Update = (PFN_Btn_Update)GetProcAddress(tv->hBtnDll, "Btn_Update");
    }
    if (tv->hEditDll) {
        tv->pEdit_GetText = (PFN_Edit_GetText)GetProcAddress(tv->hEditDll, "Edit_GetText");
        tv->pEdit_SetText = (PFN_Edit_SetText)GetProcAddress(tv->hEditDll, "Edit_SetText");
        tv->pEdit_Update  = (PFN_Edit_Update)GetProcAddress(tv->hEditDll, "Edit_Update");
    }
    if (tv->hListDll) {
        tv->pList_Clear            = (PFN_List_Clear)GetProcAddress(tv->hListDll, "List_Clear");
        tv->pList_AddItem          = (PFN_List_AddItem)GetProcAddress(tv->hListDll, "List_AddItem");
        tv->pList_Update           = (PFN_List_Update)GetProcAddress(tv->hListDll, "List_Update");
        tv->pList_Draw             = (PFN_List_Draw)GetProcAddress(tv->hListDll, "List_Draw");
        tv->pList_GetSelectedIndex = (PFN_List_GetSelectedIndex)GetProcAddress(tv->hListDll, "List_GetSelectedIndex");
        tv->pList_SetSelectedIndex = (PFN_List_SetSelectedIndex)GetProcAddress(tv->hListDll, "List_SetSelectedIndex");
        tv->pList_GetSelectedData  = (PFN_List_GetSelectedData)GetProcAddress(tv->hListDll, "List_GetSelectedData");
        tv->pList_WasDoubleClicked = (PFN_List_WasDoubleClicked)GetProcAddress(tv->hListDll, "List_WasDoubleClicked");
    }
    if (tv->hComboDll) {
        tv->pCombo_Update           = (PFN_Combo_Update)GetProcAddress(tv->hComboDll, "Combo_Update");
        tv->pCombo_GetSelectedIndex = (PFN_Combo_GetSelectedIndex)GetProcAddress(tv->hComboDll, "Combo_GetSelectedIndex");
        tv->pCombo_GetSelectedData  = (PFN_Combo_GetSelectedData)GetProcAddress(tv->hComboDll, "Combo_GetSelectedData");
        tv->pCombo_IsOpen           = (PFN_Combo_IsOpen)GetProcAddress(tv->hComboDll, "Combo_IsOpen");
    }
}
