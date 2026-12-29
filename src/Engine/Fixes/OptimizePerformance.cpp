#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"

void(__cdecl* RenderListRotate)(char*, char*, char*) = nullptr;
bool(__thiscall* EffectBeginPass)(int, int) = nullptr;
int(__thiscall* EffectCommitChanges)(int) = nullptr;
bool(__thiscall* LoadWorldModel)(int, int, int, int) = nullptr;
bool(__cdecl* IntersectWorldModel)(int, int, bool) = nullptr;
int(__thiscall* DrawShadowVolumes)(int, int, int, int, int, int, int, int) = nullptr;
int(__thiscall* DrawShadowBuffer)(int, int, int, int, int) = nullptr;
void(__thiscall* IntersectLightBounds)(int, int) = nullptr;
bool(__thiscall* CopyPreviousFrame)(int, int) = nullptr;

// ===========================
// OptimizePerformance
// ===========================

static int deferredPass = -1;
static std::unordered_set<int> nonSolidWorldModels;
static float lightBounds[6] = {};
static bool hasLightBounds = false;
static RECT lightRect = {};
static int previousFrameTarget = 0;

// Light on animated models can reach past the radius of the light
static constexpr float LIGHT_MARGIN = 1.25f;

static bool CanLimitLights()
{
    // Without supersampling the original slow motion shader reads the alpha left by the lights
    return g_State.isRenderingSSAAScene || FixAspectRatioBlur;
}

static void UpdateLightRect()
{
    IDirect3DDevice9* device = GetRendererDevice();
    device->GetScissorRect(&lightRect);
    if (!hasLightBounds) return;

    hasLightBounds = false;

    D3DVIEWPORT9 viewport;
    device->GetViewport(&viewport);
    float screen[2] = { (float)(viewport.X + viewport.Width), (float)(viewport.Y + viewport.Height) };

    RECT rect;
    for (int i = 0; i < 2; i++)
    {
        float center = (lightBounds[i] + lightBounds[i + 3]) * 0.5f;
        float extent = (lightBounds[i + 3] - lightBounds[i]) * 0.5f * LIGHT_MARGIN;
        (&rect.left)[i] = (LONG)std::clamp(center - extent, 0.0f, screen[i]);
        (&rect.right)[i] = (LONG)std::clamp(center + extent + 1.0f, 0.0f, screen[i]);
    }

    UnionRect(&lightRect, &lightRect, &rect);
}

static void SwapPreviousFrame()
{
    if (!previousFrameTarget) return;

    // The scene is cleared before the next frame
    std::swap(*(int*)(previousFrameTarget + 0xC), *(int*)(previousFrameTarget + 0x18));
    previousFrameTarget = 0;
}

// std::rotate
static void __cdecl RenderListRotate_Hook(char* first, char* middle, char* last)
{
    char entry[0x2C];
    size_t size = last - middle;
    if (size > sizeof(entry))
    {
        RenderListRotate(first, middle, last);
        return;
    }

    memcpy(entry, middle, size);
    memmove(first + size, first, middle - first);
    memcpy(first, entry, size);
}

static bool __fastcall EffectBeginPass_Hook(int, int, int pass)
{
    // 'BeginPass' uploads every parameter, the first 'CommitChanges' uploads the changed ones again
    deferredPass = pass;
    return true;
}

static int __fastcall EffectCommitChanges_Hook(int thisPtr, int)
{
    if (deferredPass == -1)
        return EffectCommitChanges(thisPtr);

    int pass = deferredPass;
    deferredPass = -1;
    return EffectBeginPass(thisPtr, pass);
}

static bool __fastcall LoadWorldModel_Hook(int thisPtr, int, int stream, int normals, int memoryBlock)
{
    bool isLoaded = LoadWorldModel(thisPtr, stream, normals, memoryBlock);

    int polygonCount = *(int*)(thisPtr + 0x8);
    int* polygons = *(int**)(thisPtr + 0xC);
    bool isSolid = !isLoaded;
    for (int i = 0; i < polygonCount && !isSolid; i++)
    {
        isSolid = (*(uint8_t*)(polygons[i] + 0x7) & 1) != 0;
    }

    if (isSolid)
    {
        nonSolidWorldModels.erase(thisPtr);
    }
    else
    {
        nonSolidWorldModels.insert(thisPtr);
    }

    return isLoaded;
}

static bool __cdecl IntersectWorldModel_Hook(int object, int box, bool isContainer)
{
    // The polygon test only accepts solid polygons
    if (!isContainer && nonSolidWorldModels.contains(*(int*)(object + 0xF0)))
        return false;

    return IntersectWorldModel(object, box, isContainer);
}

static void __fastcall IntersectLightBounds_Hook(int thisPtr, int, int objectBounds)
{
    memcpy(lightBounds, (float*)thisPtr, sizeof(lightBounds));
    hasLightBounds = true;
    IntersectLightBounds(thisPtr, objectBounds);
}

static int __fastcall DrawShadowVolumes_Hook(int thisPtr, int, int view, int volumes, int callback, int data, int technique, int techniqueAlt, int renderer)
{
    if (!CanLimitLights())
        return DrawShadowVolumes(thisPtr, view, volumes, callback, data, technique, techniqueAlt, renderer);

    IDirect3DDevice9* device = GetRendererDevice();
    RECT gameRect, rect;
    device->GetScissorRect(&gameRect);
    UpdateLightRect();
    int result = DrawShadowVolumes(thisPtr, view, volumes, callback, data, technique, techniqueAlt, renderer);

    // Changing the render target for soft shadows resets the scissor rectangle
    device->GetScissorRect(&rect);
    if (g_State.isRenderingSSAAScene || !EqualRect(&rect, &gameRect))
    {
        device->SetScissorRect(&lightRect);
    }

    return result;
}

static int __fastcall DrawShadowBuffer_Hook(int thisPtr, int, int view, int material, int technique, int renderer)
{
    if (!CanLimitLights())
        return DrawShadowBuffer(thisPtr, view, material, technique, renderer);

    IDirect3DDevice9* device = GetRendererDevice();
    RECT target;
    device->GetScissorRect(&target);

    RECT rect = lightRect;
    InflateRect(&rect, target.right / 200 + 2, target.bottom / 150 + 2);
    IntersectRect(&rect, &rect, &target);
    device->SetScissorRect(&rect);
    return DrawShadowBuffer(thisPtr, view, material, technique, renderer);
}

static bool __fastcall CopyPreviousFrame_Hook(int thisPtr, int, int face)
{
    if (thisPtr != g_State.ssaaRenderTarget)
        return CopyPreviousFrame(thisPtr, face);

    previousFrameTarget = thisPtr;
    return true;
}

static void ApplyOptimizePerformance()
{
    if (!OptimizePerformance) return;

    DWORD addr_EffectBeginPassCall = GetAddress(Addr::EffectBeginPassCall);
    DWORD addr_EffectCommitChangesCall1 = GetAddress(Addr::EffectCommitChangesCall1);
    EffectBeginPass = reinterpret_cast<decltype(EffectBeginPass)>(MemoryHelper::ResolveRelativeAddress(addr_EffectBeginPassCall, 0x1));
    EffectCommitChanges = reinterpret_cast<decltype(EffectCommitChanges)>(MemoryHelper::ResolveRelativeAddress(addr_EffectCommitChangesCall1, 0x1));
    MemoryHelper::MakeCALL(addr_EffectBeginPassCall, reinterpret_cast<uintptr_t>(&EffectBeginPass_Hook));
    MemoryHelper::MakeCALL(addr_EffectCommitChangesCall1, reinterpret_cast<uintptr_t>(&EffectCommitChanges_Hook));
    MemoryHelper::MakeCALL(GetAddress(Addr::EffectCommitChangesCall2), reinterpret_cast<uintptr_t>(&EffectCommitChanges_Hook));

    HookHelper::ApplyHook((void*)GetAddress(Addr::RenderListRotate), &RenderListRotate_Hook, (LPVOID*)&RenderListRotate);
    HookHelper::ApplyHook((void*)GetAddress(Addr::LoadWorldModel), &LoadWorldModel_Hook, (LPVOID*)&LoadWorldModel);
    HookHelper::ApplyHook((void*)GetAddress(Addr::IntersectWorldModel), &IntersectWorldModel_Hook, (LPVOID*)&IntersectWorldModel);

    HookHelper::ApplyHook((void*)GetAddress(Addr::DrawShadowVolumes), &DrawShadowVolumes_Hook, (LPVOID*)&DrawShadowVolumes);
    HookHelper::ApplyHook((void*)GetAddress(Addr::DrawShadowBuffer), &DrawShadowBuffer_Hook, (LPVOID*)&DrawShadowBuffer);
    HookHelper::ApplyHook((void*)GetAddress(Addr::IntersectLightBounds), &IntersectLightBounds_Hook, (LPVOID*)&IntersectLightBounds);
    HookHelper::ApplyHook((void*)GetAddress(Addr::CopyPreviousFrame), &CopyPreviousFrame_Hook, (LPVOID*)&CopyPreviousFrame);
}
