#pragma once

#include "../../Globals.cpp"

#include <ShellScalingApi.h>

// ===========================
// FixDPIScaling
// ===========================

static void ApplyFixDPIScaling()
{
    if (!FixDPIScaling) return;

    HMODULE user32 = GetModuleHandleA("user32.dll");

    // Per monitor V2 needs Windows 10 1703
    auto pSetProcessDpiAwarenessContext = reinterpret_cast<decltype(&SetProcessDpiAwarenessContext)>(GetProcAddress(user32, "SetProcessDpiAwarenessContext"));
    if (pSetProcessDpiAwarenessContext && pSetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) return;

    // Windows 8.1 has per monitor awareness in 'shcore.dll'
    HMODULE shcore = LoadLibraryA("shcore.dll");
    if (shcore)
    {
        auto pSetProcessDpiAwareness = reinterpret_cast<decltype(&SetProcessDpiAwareness)>(GetProcAddress(shcore, "SetProcessDpiAwareness"));
        bool isAware = pSetProcessDpiAwareness && SUCCEEDED(pSetProcessDpiAwareness(PROCESS_PER_MONITOR_DPI_AWARE));
        FreeLibrary(shcore);

        if (isAware) return;
    }

    auto pSetProcessDPIAware = reinterpret_cast<decltype(&SetProcessDPIAware)>(GetProcAddress(user32, "SetProcessDPIAware"));
    if (pSetProcessDPIAware) pSetProcessDPIAware();
}
