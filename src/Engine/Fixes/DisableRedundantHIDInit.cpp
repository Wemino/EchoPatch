#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"

static void ApplyDisableRedundantHIDInit()
{
    // Root cause documented by Methanhydrat: https://community.pcgamingwiki.com/files/file/789-directinput-fps-fix/
    // Fix SetWindowsHookExA input lag from: https://github.com/Vityacv/fearservmod
    if (DisableRedundantHIDInit)
    {
        MemoryHelper::MakeNOP(GetAddress(Addr::DirectInputFps_HID1), 22);
    }

    // The keyboard hook also blocks the Windows key
    if (DisableRedundantHIDInit || WindowedFixes)
    {
        MemoryHelper::MakeNOP(GetAddress(Addr::DirectInputFps_HID2), 29);
    }
}

static void ApplyDisableJoystickInit()
{
    if (!SDLGamepadSupport && !DisableRedundantHIDInit) return;

    MemoryHelper::MakeNOP(GetAddress(Addr::DisableJoystickInit), 25);
}
