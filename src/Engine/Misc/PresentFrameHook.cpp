#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"
#include "../Console/ConsoleMgr.cpp"
#include "../Fixes/KeepRendererOnFocusLoss.cpp"
#include "../Extra/ExpansionsMenu.cpp"
#include "../Fixes/WindowedFixes.cpp"

int(__thiscall* PresentFrame)(void*) = nullptr;

// =========================================================================
// ConsoleEnabled & WindowedFixes & KeepRendererOnFocusLoss & ExpansionsMenu
// =========================================================================

// Presents the frame once all the rendering of the frame is done, the console and the gamma are drawn there
static int __fastcall PresentFrame_Hook(void* thisPtr, int)
{
    // Without focus the client clears the screen but doesn't draw the level
    if (isRendererKept && g_State.isInLevel)
        return 0;

    if (ConsoleEnabled)
    {
        Console::OnPresent();
    }

    if (WindowedFixes)
    {
        DrawWindowedGamma();
    }

    if (ExpansionsMenu)
    {
        Expansions::DrawFade();
    }

    return PresentFrame(thisPtr);
}

static void HookPresentFrame()
{
    if (!ConsoleEnabled && !KeepRendererOnFocusLoss && !ExpansionsMenu && (!WindowedFixes || EnableDX12)) return;

    DWORD addr_SetGamma = GetAddress(Addr::SetGamma);

    // The gamma 'SetGamma' last applied to the device
    s_gammaRed = MemoryHelper::ReadMemory<const float*>(addr_SetGamma + 0x0E);
    s_gammaGreen = MemoryHelper::ReadMemory<const float*>(addr_SetGamma + 0x17);
    s_gammaBlue = MemoryHelper::ReadMemory<const float*>(addr_SetGamma + 0x20);

    HookHelper::ApplyHook((void*)GetAddress(Addr::Console_Present), &PresentFrame_Hook, (LPVOID*)&PresentFrame);
}
