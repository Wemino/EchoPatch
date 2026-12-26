#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"
#include "../Display/WindowStylePerMode.cpp"
#include "../Fixes/WindowedFixes.cpp"
#include "../Graphics/MaxFPS.cpp"
#include "../Graphics/SSAAResolve.cpp"
#include "ConsoleVariableHook.cpp"

int(__thiscall* InitializePresentationParameters)(DWORD*, DWORD*, unsigned __int8) = nullptr;
static int* antiAliasFSOverSample = nullptr;
static const int* lockableBackBuffer = nullptr;

// ====================================
// MaxFPS & WindowStylePerMode & WindowedFixes & HighResolutionVolumetricLights
// ====================================

static int __fastcall InitializePresentationParameters_Hook(DWORD* thisPtr, int, DWORD* a2, unsigned __int8 a3)
{
    // Called before the device is created or reset, a2 = resolution and a3 = windowed mode
    if (WindowStylePerMode)
    {
        UpdateWindowStyle(g_State.hWnd, a2[0], a2[1], a3 != 0);
    }

    // The SSAA resolve resources can't outlive the device or survive a reset
    if (SSAAScale != 1.0f || EchoPatchMenu)
    {
        ReleaseSSAAResolve();
    }

    // The gamma copy of the back buffer is a default pool texture, it can't survive a reset
    if (WindowedFixes)
    {
        ReleaseWindowedGamma();
    }

    // No FSAA while supersampling, the game saves the variable
    int fsaaSamples = *antiAliasFSOverSample;
    if (SSAAScale != 1.0f)
    {
        *antiAliasFSOverSample = 0;
    }

    int res = InitializePresentationParameters(thisPtr, a2, a3);

    // The engine sets no anti-aliasing in windowed mode, thisPtr[90] = back buffer format, thisPtr[92] = multisample type, thisPtr[94] = swap effect and thisPtr[98] = depth format
    if (WindowedFixes && a3 && thisPtr[81] && *s_direct3D && *antiAliasFSOverSample > 0 && !*lockableBackBuffer)
    {
        UINT adapter = *reinterpret_cast<UINT*>(thisPtr[81]);
        D3DDEVTYPE deviceType = *reinterpret_cast<D3DDEVTYPE*>(thisPtr[82]);

        // Lowered until supported, like the engine does in fullscreen
        for (int samples = *antiAliasFSOverSample; samples > 0; samples--)
        {
            if (SUCCEEDED((*s_direct3D)->CheckDeviceMultiSampleType(adapter, deviceType, (D3DFORMAT)thisPtr[90], TRUE, (D3DMULTISAMPLE_TYPE)samples, nullptr)) &&
                SUCCEEDED((*s_direct3D)->CheckDeviceMultiSampleType(adapter, deviceType, (D3DFORMAT)thisPtr[98], TRUE, (D3DMULTISAMPLE_TYPE)samples, nullptr)))
            {
                thisPtr[92] = samples;
                thisPtr[93] = 0;
                thisPtr[94] = D3DSWAPEFFECT_DISCARD;
                break;
            }
        }
    }

    *antiAliasFSOverSample = fsaaSamples;

    // thisPtr[81] = adapter of the device, thisPtr[100] = refresh rate and thisPtr[101] = presentation interval
    if (thisPtr[81])
    {
        g_State.displayAdapter = *reinterpret_cast<UINT*>(thisPtr[81]);
    }

    g_State.displayWidth = a2[0];
    g_State.displayHeight = a2[1];
    g_State.isWindowed = a3 != 0;
    g_State.isVsyncEnabled = thisPtr[101] != D3DPRESENT_INTERVAL_IMMEDIATE;
    g_State.refreshRate = GetFullscreenRefreshRate();
    thisPtr[100] = g_State.refreshRate;

    UpdateFpsLimiter();

    // The game sets its stock values only for variables that don't exist yet
    if (HighResolutionVolumetricLights)
    {
        if (g_State.volumetricLightSliceRes != 0.0f) SetConsoleVariableFloat_Hook("VolumetricLightSliceRes", g_State.volumetricLightSliceRes);
        if (g_State.volumetricLightShadowSize != 0.0f) SetConsoleVariableFloat_Hook("VolumetricLightShadowSize", g_State.volumetricLightShadowSize);
    }

    return res;
}

static void HookPresentationParameters()
{
    uintptr_t addr_InitializePresentationParameters = GetAddress(Addr::InitializePresentationParameters);
    s_direct3D = reinterpret_cast<IDirect3D9* const*>(GetAddress(Addr::Direct3D));

    // The 'AntiAliasFSOverSample' and 'LockableBackBuffer' variables it reads
    antiAliasFSOverSample = MemoryHelper::ReadMemory<int*>(addr_InitializePresentationParameters + 0x63);
    lockableBackBuffer = MemoryHelper::ReadMemory<const int*>(addr_InitializePresentationParameters + 0x48);

    HookHelper::ApplyHook((void*)addr_InitializePresentationParameters, &InitializePresentationParameters_Hook, (LPVOID*)&InitializePresentationParameters);
}
