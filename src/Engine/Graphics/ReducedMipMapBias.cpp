#pragma once

#include <cmath>

#include "../../Globals.cpp"
#include "../../Addresses.cpp"

static bool isLoadingWorld = false;

static constexpr float DEFAULT_MIPMAP_BIAS = -0.25f;

static std::vector<std::string> sharpTexturePaths;

struct SharpTextureFolder
{
    const char* folder;
    std::vector<const char*> names; // empty = whole folder
};

static const SharpTextureFolder sharpTextureFolders[] =
{
    { "attachments\\" },
    { "chars\\skins\\" },
    { "FX\\" },
    { "guns\\" },
    { "Interface\\" },
    { "charsxp\\" },
    { "fx-xp\\" },
    { "guns-xp\\" },
    { "Attachments-XP\\" },
    { "Prefabs\\Systemic\\Elevators\\" },
    { "Prefabs\\Systemic\\Security\\" },
    { "Prefabs\\Systemic\\Vehicles\\" },
    { "Prefabs\\Industrial\\Spillway\\" },
    { "Prefabs\\Industrial\\Interactive\\" },
    { "Prefabs\\Industrial\\", { "Barrel", "box", "Bucket", "Cargo", "control_unit", "Door", "hammer", "generator", "Garage_Gate", "Dumpster", "Fan", "Machine", "Phone", "rack_pallet", "power_", "shelf_metal", "spray_", "tool_chest", "workbench", "wrench" } },
    { "Prefabs\\Office\\", { "Book", "Cactus", "Copier", "Kiosk", "mouse_" } },
    { "Prefabs\\Tech\\", { "alma", "barrel_tech_" } },
    { "Prefabs\\Test\\", { "chair02", "desk_", "DeskMonitor" } },
    { "Materials\\Industrial\\", { "Cabinet", "Elevator" } },
    { "Tex\\Office\\", { "CorporateART01", "Painting01", "Painting03" } },
    { "Tex\\Industrial\\", { "Fence" } },
};

HRESULT(WINAPI* D3D9_SetTexture)(IDirect3DDevice9*, DWORD, IDirect3DBaseTexture9*) = nullptr;
int(__thiscall* LoadWorld)(BYTE*, int, int) = nullptr;

// ===========================
// ReducedMipMapBias
// ===========================

static int __fastcall LoadWorld_Hook(BYTE* thisPtr, int, int a2, int a3)
{
    isLoadingWorld = true;
    int result = LoadWorld(thisPtr, a2, a3);
    isLoadingWorld = false;
    return result;
}

static bool ShouldKeepSharp(const char* path)
{
    for (const SharpTextureFolder& sharp : sharpTextureFolders)
    {
        if (_strnicmp(path, sharp.folder, strlen(sharp.folder)) != 0) continue;
        if (sharp.names.empty())
            return true;

        for (const char* name : sharp.names)
        {
            if (StrStrIA(path, name))
                return true;
        }
    }

    return false;
}

static bool IsSharpTexturePath(const char* path)
{
    return std::binary_search(sharpTexturePaths.begin(), sharpTexturePaths.end(), path);
}

static void MarkSharpTexture(void* d3dTexture, const char* path)
{
    if (!d3dTexture) return;

    auto it = std::lower_bound(g_State.sharpTextures.begin(), g_State.sharpTextures.end(), d3dTexture);
    if (it == g_State.sharpTextures.end() || *it != d3dTexture)
    {
        g_State.sharpTextures.insert(it, d3dTexture);
    }

    auto itPath = std::lower_bound(sharpTexturePaths.begin(), sharpTexturePaths.end(), path);
    if (itPath == sharpTexturePaths.end() || *itPath != path)
    {
        sharpTexturePaths.insert(itPath, path);
    }
}

static void UnmarkSharpTexture(void* d3dTexture)
{
    if (!d3dTexture) return;

    auto it = std::lower_bound(g_State.sharpTextures.begin(), g_State.sharpTextures.end(), d3dTexture);
    if (it != g_State.sharpTextures.end() && *it == d3dTexture)
    {
        g_State.sharpTextures.erase(it);
    }
}

static HRESULT WINAPI SetTexture_Hook(IDirect3DDevice9* device, DWORD Stage, IDirect3DBaseTexture9* pTexture)
{
    HRESULT hr = D3D9_SetTexture(device, Stage, pTexture);

    if (Stage >= std::size(g_State.stageIsDirty))
        return hr;

    bool isSharp = pTexture && std::binary_search(g_State.sharpTextures.begin(), g_State.sharpTextures.end(), pTexture);

    if (isSharp)
    {
        static float ssaaBiasScale = 0.0f;
        static float ssaaBiasOffset = 0.0f;

        if (ssaaBiasScale != SSAAScale)
        {
            ssaaBiasScale = SSAAScale;
            ssaaBiasOffset = SSAAScale > 1.0f ? std::log2(SSAAScale) : 0.0f;
        }

        float sharpBias = g_State.isRenderingSSAAScene ? std::min(-1.5f + ssaaBiasOffset, 0.0f) : -1.5f;

        // The engine writes its own bias to all stages when a scene starts
        device->SetSamplerState(Stage, D3DSAMP_MIPMAPLODBIAS, *reinterpret_cast<DWORD*>(&sharpBias));
        g_State.stageIsDirty[Stage] = true;
    }
    else if (g_State.stageIsDirty[Stage])
    {
        float defaultBias = DEFAULT_MIPMAP_BIAS;
        device->SetSamplerState(Stage, D3DSAMP_MIPMAPLODBIAS, *reinterpret_cast<DWORD*>(&defaultBias));
        g_State.stageIsDirty[Stage] = false;
    }

    return hr;
}

static void ApplyReducedMipMapBias()
{
    if (!ReducedMipMapBias) return;

    MemoryHelper::WriteMemory<float>(GetAddress(Addr::MipMapBias), DEFAULT_MIPMAP_BIAS, false);
    HookHelper::ApplyHook((void*)GetAddress(Addr::LoadWorld), &LoadWorld_Hook, (LPVOID*)&LoadWorld);
}