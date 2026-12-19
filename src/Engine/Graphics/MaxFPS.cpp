#pragma once

#include <algorithm>
#include <climits>
#include <vector>
#include "../../Globals.cpp"
#include "../../Addresses.cpp"
#include "SSAAResolve.cpp"
#include "WindowedGamma.cpp"

// DX12 mode's fullscreen, in DX12Device.cpp
namespace DX12 { bool GetFullscreenSize(UINT& width, UINT& height); }

int(__thiscall* InitializePresentationParameters)(DWORD*, DWORD*, unsigned __int8) = nullptr;

static IDirect3D9* const* s_direct3D = nullptr;
static const int* antiAliasFSOverSample = nullptr;
static const int* lockableBackBuffer = nullptr;
static FpsLimiter fpsLimiter;
static bool isUsingFpsLimiter = false;

static constexpr UINT DEFAULT_MAX_FPS = 240;

static constexpr UINT MIN_MODE_WIDTH = 640;
static constexpr UINT MIN_MODE_HEIGHT = 480;
static constexpr UINT MIN_REFRESH_RATE = 60;

// ====================================
// MaxFPS
// ====================================

static std::vector<UINT> GetSupportedRefreshRates(UINT width, UINT height)
{
    std::vector<UINT> refreshRates;

    IDirect3D9* d3d = *s_direct3D;
    if (!d3d) return refreshRates;

    UINT modeCount = d3d->GetAdapterModeCount(g_State.displayAdapter, D3DFMT_X8R8G8B8);
    for (UINT i = 0; i < modeCount; i++)
    {
        D3DDISPLAYMODE mode{};
        if (FAILED(d3d->EnumAdapterModes(g_State.displayAdapter, D3DFMT_X8R8G8B8, i, &mode)))
            continue;

        if (mode.Width < MIN_MODE_WIDTH || mode.Height < MIN_MODE_HEIGHT || mode.RefreshRate < MIN_REFRESH_RATE)
            continue;

        if (width != 0 && (mode.Width != width || mode.Height != height))
            continue;

        if (std::find(refreshRates.begin(), refreshRates.end(), mode.RefreshRate) == refreshRates.end())
        {
            refreshRates.push_back(mode.RefreshRate);
        }
    }

    std::sort(refreshRates.begin(), refreshRates.end());
    return refreshRates;
}

// DX12 mode keeps the desktop resolution in fullscreen, only its refresh rates can be set
static std::vector<UINT> GetResolutionRefreshRates()
{
    UINT width = g_State.displayWidth;
    UINT height = g_State.displayHeight;
    if (EnableDX12 && !g_State.isWindowed)
    {
        DX12::GetFullscreenSize(width, height);
    }

    return GetSupportedRefreshRates(width, height);
}

static std::vector<UINT> GetDisplayRefreshRates()
{
    std::vector<UINT> refreshRates = GetResolutionRefreshRates();

    if (refreshRates.empty())
    {
        refreshRates = GetSupportedRefreshRates(0, 0);
    }

    if (refreshRates.empty())
    {
        UINT displayFrequency = SystemHelper::GetCurrentDisplayFrequency();
        refreshRates.push_back(displayFrequency >= MIN_REFRESH_RATE ? displayFrequency : DEFAULT_MAX_FPS);
    }

    return refreshRates;
}

// MaxFPS is -1 until a limit is chosen, it is also treated as -1 if it isn't a refresh rate of the display
static UINT GetMaxFPS()
{
    std::vector<UINT> refreshRates = GetDisplayRefreshRates();

    UINT maxFPS = refreshRates.front();
    UINT maxFPSDistance = UINT_MAX;
    for (UINT refreshRate : refreshRates)
    {
        if (static_cast<float>(refreshRate) == MaxFPS)
            return refreshRate;

        UINT distance = refreshRate > DEFAULT_MAX_FPS ? refreshRate - DEFAULT_MAX_FPS : DEFAULT_MAX_FPS - refreshRate;
        if (distance < maxFPSDistance)
        {
            maxFPS = refreshRate;
            maxFPSDistance = distance;
        }
    }

    return maxFPS;
}

static UINT GetFullscreenRefreshRate()
{
    if (g_State.isWindowed || !g_State.isVsyncEnabled) return D3DPRESENT_RATE_DEFAULT;

    UINT maxFPS = GetMaxFPS();
    std::vector<UINT> refreshRates = GetResolutionRefreshRates();

    return std::find(refreshRates.begin(), refreshRates.end(), maxFPS) != refreshRates.end() ? maxFPS : D3DPRESENT_RATE_DEFAULT;
}

static bool IsRefreshRateOutdated()
{
    return GetFullscreenRefreshRate() != g_State.refreshRate;
}

static void UpdateFpsLimiter()
{
    // Replaces the limit of MaxFPS, with or without VSync
    if (OverrideMaxFPS > 0.0f)
    {
        isUsingFpsLimiter = true;
        fpsLimiter.SetTargetFps(OverrideMaxFPS);
        return;
    }

    if (!g_State.isVsyncEnabled)
    {
        isUsingFpsLimiter = false;
        return;
    }

    UINT maxFPS = GetMaxFPS();

    UINT refreshRate = g_State.refreshRate != D3DPRESENT_RATE_DEFAULT ? g_State.refreshRate : SystemHelper::GetCurrentDisplayFrequency();
    isUsingFpsLimiter = refreshRate < MIN_REFRESH_RATE || maxFPS < refreshRate;
    fpsLimiter.SetTargetFps(maxFPS);
}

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
    antiAliasFSOverSample = MemoryHelper::ReadMemory<const int*>(addr_InitializePresentationParameters + 0x63);
    lockableBackBuffer = MemoryHelper::ReadMemory<const int*>(addr_InitializePresentationParameters + 0x48);

    HookHelper::ApplyHook((void*)addr_InitializePresentationParameters, &InitializePresentationParameters_Hook, (LPVOID*)&InitializePresentationParameters, g_State.CurrentFEARGame == FEAR);
}
