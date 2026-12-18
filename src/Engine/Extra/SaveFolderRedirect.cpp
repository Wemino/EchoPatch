#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"

HRESULT(WINAPI* ori_SHGetFolderPathA)(HWND, int, HANDLE, DWORD, LPSTR);

static HRESULT WINAPI SHGetFolderPathA_Hook(HWND hwnd, int csidl, HANDLE hToken, DWORD dwFlags, LPSTR pszPath)
{
    if (csidl != (CSIDL_COMMON_DOCUMENTS | CSIDL_FLAG_CREATE))
        return ori_SHGetFolderPathA(hwnd, csidl, hToken, dwFlags, pszPath);

    wchar_t widePath[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(hwnd, CSIDL_MYDOCUMENTS | CSIDL_FLAG_CREATE, hToken, dwFlags, widePath)) && PathAppendW(widePath, L"My Games"))
    {
        BOOL isCharLost = FALSE;
        if (WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, widePath, -1, pszPath, MAX_PATH, nullptr, &isCharLost) && !isCharLost)
            return S_OK;

        CreateDirectoryW(widePath, nullptr);
        if (GetShortPathNameW(widePath, widePath, MAX_PATH) && WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, widePath, -1, pszPath, MAX_PATH, nullptr, &isCharLost) && !isCharLost)
            return S_OK;
    }

    // Public Documents when the redirected path can't be written in ANSI
    return ori_SHGetFolderPathA(hwnd, csidl, hToken, dwFlags, pszPath);
}

static void ApplySaveFolderRedirect()
{
    if (!RedirectSaveFolder) return;

    HookHelper::ApplyHookAPI(L"shell32.dll", "SHGetFolderPathA", &SHGetFolderPathA_Hook, (LPVOID*)&ori_SHGetFolderPathA);
}
