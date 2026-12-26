#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"
#include "../Fixes/FixMissingMP3Codec.cpp"
#include "../Fixes/FixSoundWindow.cpp"
#include "../Fixes/FixSoundWrapperLoading.cpp"

// ============================================================
// FixMissingMP3Codec & FixSoundWindow & FixSoundWrapperLoading
// ============================================================

static HMODULE WINAPI LoadSoundDriver_Hook(LPCSTR lpLibFileName)
{
    HMODULE soundDriver = LoadLibraryA(lpLibFileName);
    if (!soundDriver)
        return nullptr;

    if (FixMissingMP3Codec)
    {
        MemoryHelper::ReplaceImport(soundDriver, "LoadLibraryA", &LoadLibraryA_Hook);
    }

    if (FixSoundWindow && g_State.CurrentFEARGame == FEARXP)
    {
        MemoryHelper::ReplaceImport(soundDriver, "FindWindowA", &FindWindowA_Hook);
    }

    // 'SndDrv.dll' creates DirectSound through 'eax.dll'
    HMODULE eax = GetModuleHandleA("eax.dll");
    if (eax && DirectSoundHelper::cachedDSCreate8)
    {
        MemoryHelper::ReplaceImport(eax, "CoCreateInstance", &DirectSoundHelper::CoCreateInstance_Hook);
    }

    return soundDriver;
}

static void ApplyLoadSoundDriverHook()
{
    if (!FixMissingMP3Codec && !FixSoundWindow && !FixSoundWrapperLoading) return;

    MemoryHelper::MakeNOP(GetAddress(Addr::LoadSoundDriver), 6);
    MemoryHelper::MakeCALL(GetAddress(Addr::LoadSoundDriver), reinterpret_cast<uintptr_t>(&LoadSoundDriver_Hook));
}
