#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"
#include "../Display/AutoResolution.cpp"
#include "../Fixes/CrashFixes.cpp"
#include "ConsoleVariableHook.cpp"

int(__cdecl* InitRender)(int) = nullptr;
int(__cdecl* WriteConfigFileFields)(const char*, unsigned int, const char**) = nullptr;
static bool isWaitingForRenderer = false;

// Borderless fullscreen renders at the screen size, the resolution chosen for the other modes is kept
static bool isScreenSizeForced = false;

static int forcedWidth = 0;
static int forcedHeight = 0;
static int chosenWidth = 0;
static int chosenHeight = 0;

// ===============================================================
// DisplayModeMenuOption & ForceBorderlessFullscreen & CrashFixes
// ===============================================================

static int __cdecl InitRender_Hook(int rMode)
{
    // The focus can come back while 'WaitForRenderer' handles window messages
    if (isWaitingForRenderer)
        return 0;

    // 0x84 = width, 0x88 = height
    int& width = *reinterpret_cast<int*>(rMode + 0x84);
    int& height = *reinterpret_cast<int*>(rMode + 0x88);

    // 'RestartRender' passes the mode of the last start, a new resolution from the options is kept
    // The display options select 640x480 when their list lacks the screen size
    if (isScreenSizeForced && ((width == forcedWidth && height == forcedHeight) || (!isScreenSizeListed && width == 640 && height == 480)))
    {
        width = chosenWidth;
        height = chosenHeight;
    }

    MONITORINFOEXA mi{};
    mi.cbSize = sizeof(mi);
    isScreenSizeForced = g_State.isBorderless && GetMonitorInfoA(MonitorFromWindow(g_State.hWnd, MONITOR_DEFAULTTOPRIMARY), &mi);

    if (isScreenSizeForced)
    {
        chosenWidth = width;
        chosenHeight = height;
        forcedWidth = mi.rcMonitor.right - mi.rcMonitor.left;
        forcedHeight = mi.rcMonitor.bottom - mi.rcMonitor.top;

        // The display keeps the size of the fullscreen mode until the device is reset
        DEVMODEA current{};
        DEVMODEA desktop{};
        current.dmSize = desktop.dmSize = sizeof(DEVMODEA);
        if (GetRendererDevice() && !g_State.isWindowed && EnumDisplaySettingsA(mi.szDevice, ENUM_CURRENT_SETTINGS, &current) && EnumDisplaySettingsA(mi.szDevice, ENUM_REGISTRY_SETTINGS, &desktop))
        {
            forcedWidth = MulDiv(forcedWidth, desktop.dmPelsWidth, current.dmPelsWidth);
            forcedHeight = MulDiv(forcedHeight, desktop.dmPelsHeight, current.dmPelsHeight);
        }

        width = forcedWidth;
        height = forcedHeight;
    }

    isScreenSizeListed = true;
    int result = InitRender(rMode);

    if (CrashFixes && result != 0)
    {
        isWaitingForRenderer = true;
        result = WaitForRenderer(rMode, result);
        isWaitingForRenderer = false;
    }

    return result;
}

// The engine sets the variables to the size it renders at
static int __cdecl WriteConfigFileFields_Hook(const char* fileName, unsigned int count, const char** names)
{
    if (!isScreenSizeForced)
        return WriteConfigFileFields(fileName, count, names);

    SetConsoleVariableFloat("ScreenWidth", static_cast<float>(chosenWidth));
    SetConsoleVariableFloat("ScreenHeight", static_cast<float>(chosenHeight));

    int result = WriteConfigFileFields(fileName, count, names);

    SetConsoleVariableFloat("ScreenWidth", static_cast<float>(forcedWidth));
    SetConsoleVariableFloat("ScreenHeight", static_cast<float>(forcedHeight));
    return result;
}

static void ApplyInitRenderHook()
{
    if (!DisplayModeMenuOption && !ForceBorderlessFullscreen && !CrashFixes) return;

    HookHelper::ApplyHook((void*)GetAddress(Addr::InitRender), &InitRender_Hook, (LPVOID*)&InitRender);

    if (DisplayModeMenuOption || ForceBorderlessFullscreen)
    {
        HookHelper::ApplyHook((void*)GetAddress(Addr::WriteConfigFileFields), &WriteConfigFileFields_Hook, (LPVOID*)&WriteConfigFileFields);
    }
}
