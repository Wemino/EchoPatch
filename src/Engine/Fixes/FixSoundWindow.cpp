#pragma once

#include "../../Globals.cpp"

HWND(WINAPI* ori_FindWindowA)(LPCSTR, LPCSTR) = nullptr;

// ===========================
// FixSoundWindow
// ===========================

static HWND WINAPI FindWindowA_Hook(LPCSTR lpClassName, LPCSTR lpWindowName)
{
    // The 'SndDrv.dll' of Extraction Point looks for the window class 'FEAR' instead of 'FEARXP'
    if (!IS_INTRESOURCE(lpClassName) && strcmp(lpClassName, "FEAR") == 0)
        return g_State.hWnd;

    return ori_FindWindowA(lpClassName, lpWindowName);
}

static void ApplyFixSoundWindow()
{
    if (!FixSoundWindow || g_State.CurrentFEARGame != FEARXP) return;

    HookHelper::ApplyHookAPI(L"user32.dll", "FindWindowA", &FindWindowA_Hook, (LPVOID*)&ori_FindWindowA);
}
