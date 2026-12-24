#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"

#include <mmreg.h>

static constexpr DWORD MAX_UNPACKED_SECONDS = 60;

BOOL(__cdecl* ParseWave)(int, int) = nullptr;

// ===========================
// SoundFixes
// ===========================

static BOOL __cdecl ParseWave_Hook(int stream, int wave)
{
    if (!ParseWave(stream, wave))
        return FALSE;

    // 0x0 = format tag, 0x8 = bytes per second, 0x20 = data size, 0x28 = flags (1 = streamed, 2 and 4 = unpacked at once)
    DWORD bytesPerSecond = *(DWORD*)(wave + 0x8);
    if (*(WORD*)wave == WAVE_FORMAT_MPEGLAYER3 && (*(DWORD*)(wave + 0x28) & 7) == 0 && bytesPerSecond != 0 && *(DWORD*)(wave + 0x20) / bytesPerSecond >= MAX_UNPACKED_SECONDS)
    {
        *(DWORD*)(wave + 0x28) |= 1;
    }

    return TRUE;
}

static void ApplySoundFixes()
{
    if (!SoundFixes) return;

    HookHelper::ApplyHook((void*)GetAddress(Addr::ParseWave), &ParseWave_Hook, (LPVOID*)&ParseWave, g_State.CurrentFEARGame == FEAR);
}
