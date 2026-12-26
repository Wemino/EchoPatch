#pragma once

#include "../../Globals.cpp"

// ===========================
// FixSoundWindow
// ===========================

static HWND WINAPI FindWindowA_Hook(LPCSTR lpClassName, LPCSTR lpWindowName)
{
    // The 'SndDrv.dll' of Extraction Point looks for the window class 'FEAR' instead of 'FEARXP'
    if (!IS_INTRESOURCE(lpClassName) && strcmp(lpClassName, "FEAR") == 0)
        return g_State.hWnd;

    return FindWindowA(lpClassName, lpWindowName);
}
