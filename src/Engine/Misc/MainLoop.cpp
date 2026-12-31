#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"
#include "../Console/ConsoleMgr.cpp"
#include "../../Controller/Controller.hpp"
#include "../Graphics/MaxFPS.cpp"
#include "../Fixes/HighFPSFixes.cpp"
#include "../Fixes/KeepRendererOnFocusLoss.cpp"
#include "../Fixes/WindowedFixes.cpp"
#include "../Extra/ExpansionsMenu.cpp"

// Alt+Enter of DisplayModeMenuOption, in DisplayMenu.cpp
namespace ScreenDisplayHook { void ApplyPendingDisplayMode(); }

static LARGE_INTEGER performanceFrequency{};
static LARGE_INTEGER lastFrameCounter{};
static double longestFrameTime = 0.0;

int(__thiscall* MainGameLoop)(int) = nullptr;

// ============================================================================
// MaxFPS & SDLGamepadSupport & ConsoleEnabled & WindowedFixes & ExpansionsMenu
// ============================================================================

static int __fastcall MainGameLoop_Hook(int thisPtr, int)
{
    if (isUsingFpsLimiter)
    {
        fpsLimiter.Limit();
    }

    if (SDLGamepadSupport)
    {
        PollController();
    }

    if (ConsoleEnabled)
    {
        g_State.isConsoleOpen = Console::Update();
    }

    if (KeepRendererOnFocusLoss)
    {
        RecoverLostDevice();
    }

    if (DisplayModeMenuOption)
    {
        ScreenDisplayHook::ApplyPendingDisplayMode();
    }

    if (WindowedFixes)
    {
        KeepCursorInWindow();
    }

    if (HighFPSFixes)
    {
        clientTimerMgr = thisPtr + 0x5D4;

        if (auto* pTimingStruct = *reinterpret_cast<void**>(thisPtr + 0x5D0))
        {
            g_State.simulationFrameTime = *reinterpret_cast<float*>(static_cast<char*>(pTimingStruct) + 0x2C);
            g_State.simulationTimeScale = static_cast<double>(*reinterpret_cast<unsigned int*>(static_cast<char*>(pTimingStruct) + 0x48)) / *reinterpret_cast<unsigned int*>(static_cast<char*>(pTimingStruct) + 0x4C);
            g_State.totalGameTime += g_State.simulationFrameTime;
        }

        // The simulation frame time is scaled by slow-mo, things done once per frame follow the real time
        LARGE_INTEGER frameCounter;
        QueryPerformanceCounter(&frameCounter);
        if (lastFrameCounter.QuadPart != 0)
        {
            g_State.realFrameTime = static_cast<double>(frameCounter.QuadPart - lastFrameCounter.QuadPart) / performanceFrequency.QuadPart;
            g_State.totalRealTime += g_State.realFrameTime;
        }
        lastFrameCounter = frameCounter;
        g_State.frameCount++;

        longestFrameTime = std::max(g_State.realFrameTime, longestFrameTime * 0.95);
        shadowOutlineStep = longestFrameTime < 0.0125 && g_State.simulationTimeScale >= 1.0 ? 0.0295 : 0.025;
    }

    int result = MainGameLoop(thisPtr);
    if (result == 0 && Expansions::IsSwitchDue())
    {
        FEARGAME game = static_cast<FEARGAME>(Expansions::s_pendingGame);
        Expansions::s_pendingGame = -1;
        return Expansions::SwitchGame(game) ? 0 : 1;
    }

    return result;
}

static void HookMainLoop()
{
    QueryPerformanceFrequency(&performanceFrequency);

    HookHelper::ApplyHook((void*)GetAddress(Addr::MainGameLoop), &MainGameLoop_Hook, (LPVOID*)&MainGameLoop);
}
