#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"
#include "../Graphics/ScreenPass.cpp"

static constexpr float FAR_SCENE_DISTANCE = 2000.0f;

// Animations can draw a model away from the position of its object
static constexpr float MODEL_DISTANCE_MARGIN = 1000.0f;

static constexpr int ModelObject = 1;
static constexpr int LightObject = 3;
static constexpr int CustomRenderObject = 6;

static constexpr int AllTechniques = 15;

struct SceneList
{
    int allocator;
    int* begin;
    int* end;
    int* capacity;
};

static float sceneCameraPos[3] = {};
static float sceneClearDepth = 1.0f;
static std::vector<int> nearNodes;
static std::vector<int> farNodes;
static std::vector<int> nearObjects;
static std::vector<int> farObjects;

int(__thiscall* RenderScene)(int, int, SceneList*, SceneList*, SceneList*, int) = nullptr;
char(__thiscall* BuildSceneView)(int, int, float*, float*) = nullptr;
int(__cdecl* SetSceneTransforms)(int) = nullptr;

// ======================
// FixZFighting
// ======================

static void GetDepthRange(const float* viewPlane, const float* bounds, bool isBox, float& minDepth, float& maxDepth)
{
    float depth = -viewPlane[3];
    float extent = isBox ? 0.0f : bounds[3];

    for (int i = 0; i < 3; i++)
    {
        if (isBox)
        {
            depth += viewPlane[i] * (bounds[i] + bounds[i + 3]) * 0.5f;
            extent += fabsf(viewPlane[i]) * (bounds[i + 3] - bounds[i]) * 0.5f;
        }
        else
        {
            depth += viewPlane[i] * bounds[i];
        }
    }

    minDepth = depth - extent;
    maxDepth = depth + extent;
}

static bool IgnoresDepth(int object)
{
    int* material = *(int**)(object + 0xF0);
    if (!material || !*material)
        return false;

    // Null when the shader failed to load
    const char* shader = *(const char**)*material;
    return shader && (strstr(shader, "additive_noz") || strstr(shader, "volshell"));
}

static bool SplitScene(int view, SceneList* nodes, SceneList* objects, float nearSceneEnd)
{
    nearNodes.clear();
    farNodes.clear();
    nearObjects.clear();
    farObjects.clear();

    // Near plane of the view, moved to the camera
    float viewPlane[4];
    memcpy(viewPlane, (float*)(view + 0x1EC), sizeof(viewPlane));
    viewPlane[3] -= *(float*)(view + 0x10);

    bool hasFarScene = false;
    float minDepth, maxDepth;

    for (int* it = nodes->begin; it != nodes->end; it++)
    {
        GetDepthRange(viewPlane, (float*)(*it + 0x8), true, minDepth, maxDepth);

        if (minDepth < nearSceneEnd)
        {
            nearNodes.push_back(*it);
        }

        if (maxDepth > FAR_SCENE_DISTANCE)
        {
            farNodes.push_back(*it);
            hasFarScene = true;
        }
    }

    for (int* it = objects->begin; it != objects->end; it++)
    {
        int object = *it;
        int type = *(uint8_t*)(object + 0x57);

        // First person effects have their position in view space
        if (type == CustomRenderObject && (*(uint8_t*)(object + 0xF4) == 2 || IgnoresDepth(object)))
        {
            nearObjects.push_back(object);
            continue;
        }

        // GetBounds: 0 = sphere, 1 = box, others have no bounds
        float bounds[6] = {};
        int shape = reinterpret_cast<int(__thiscall*)(int, float*)>((*(DWORD**)object)[2])(object, bounds);

        if (shape != 0 && shape != 1)
        {
            nearObjects.push_back(object);
            farObjects.push_back(object);
            hasFarScene |= type != LightObject;
            continue;
        }

        GetDepthRange(viewPlane, bounds, shape == 1, minDepth, maxDepth);

        if (type == ModelObject)
        {
            minDepth -= MODEL_DISTANCE_MARGIN;
            maxDepth += MODEL_DISTANCE_MARGIN;
        }

        if (minDepth < nearSceneEnd)
        {
            nearObjects.push_back(object);
        }

        if (maxDepth > FAR_SCENE_DISTANCE)
        {
            farObjects.push_back(object);
            hasFarScene |= type != LightObject;
        }
    }

    return hasFarScene;
}

static bool IsFogFromNearPlane(IDirect3DDevice9* device)
{
    static IDirect3DDevice9* testedDevice = nullptr;
    static bool isFromNearPlane = false;

    if (device == testedDevice)
        return isFromNearPlane;

    testedDevice = device;
    isFromNearPlane = false;

    // mov oPos, v0
    static const DWORD vertexCode[] = { 0xFFFE0101, 0x0000001F, 0x80000000, 0x900F0000, 0x00000001, 0xC00F0000, 0x90E40000, 0x0000FFFF };
    // def c0, 0, 0, 0, 0 and mov oC0, c0
    static const DWORD pixelCode[] = { 0xFFFF0200, 0x05000051, 0xA00F0000, 0, 0, 0, 0, 0x02000001, 0x800F0800, 0xA0E40000, 0x0000FFFF };

    IDirect3DSurface9* target = nullptr;
    IDirect3DSurface9* result = nullptr;
    IDirect3DVertexShader9* vertexShader = nullptr;
    IDirect3DPixelShader9* pixelShader = nullptr;

    if (SUCCEEDED(device->CreateRenderTarget(1, 1, D3DFMT_A8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &target, nullptr)) &&
        SUCCEEDED(device->CreateOffscreenPlainSurface(1, 1, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &result, nullptr)) &&
        SUCCEEDED(device->CreateVertexShader(vertexCode, &vertexShader)) &&
        SUCCEEDED(device->CreatePixelShader(pixelCode, &pixelShader)))
    {
        D3DSURFACE_DESC desc;
        target->GetDesc(&desc);

        ScreenPass pass;
        BeginScreenPass(device, target, desc, nullptr, pass);

        DWORD fogStates[4][2] =
        {
            { D3DRS_FOGCOLOR, 0xFFFFFFFF }, { D3DRS_FOGTABLEMODE, D3DFOG_LINEAR },
            { D3DRS_FOGSTART, std::bit_cast<DWORD>(0.0f) }, { D3DRS_FOGEND, std::bit_cast<DWORD>(FAR_SCENE_DISTANCE * 2.0f) }
        };

        for (auto& state : fogStates)
        {
            DWORD value = state[1];
            device->GetRenderState((D3DRENDERSTATETYPE)state[0], &state[1]);
            device->SetRenderState((D3DRENDERSTATETYPE)state[0], value);
        }

        device->SetRenderState(D3DRS_FOGENABLE, TRUE);
        device->SetVertexShader(vertexShader);
        device->SetPixelShader(pixelShader);
        device->SetFVF(D3DFVF_XYZW);

        // A surface of the far scene, half fogged when the fog starts at the near plane
        const float w = FAR_SCENE_DISTANCE * 2.0f;
        const float z = w - FAR_SCENE_DISTANCE;
        const float quad[4][4] = { { -w, w, z, w }, { w, w, z, w }, { -w, -w, z, w }, { w, -w, z, w } };
        device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(quad[0]));

        for (const auto& state : fogStates)
        {
            device->SetRenderState((D3DRENDERSTATETYPE)state[0], state[1]);
        }

        EndScreenPass(device, pass);

        D3DLOCKED_RECT rect;
        if (SUCCEEDED(device->GetRenderTargetData(target, result)) && SUCCEEDED(result->LockRect(&rect, nullptr, D3DLOCK_READONLY)))
        {
            uint8_t fog = *(uint8_t*)rect.pBits;
            isFromNearPlane = fog > 64 && fog < 192;
            result->UnlockRect();
        }
    }

    if (pixelShader) pixelShader->Release();
    if (vertexShader) vertexShader->Release();
    if (result) result->Release();
    if (target) target->Release();

    return isFromNearPlane;
}

static SceneList GetSceneList(std::vector<int>& items)
{
    return { 0, items.data(), items.data() + items.size(), items.data() + items.size() };
}

static int __fastcall RenderScene_Hook(int thisPtr, int, int view, SceneList* sectors, SceneList* nodes, SceneList* objects, int variant)
{
    bool isOrthographic = *(bool*)(view + 0x18);
    int technique = *(uint8_t*)(view + 0x2E3);

    // The sky is drawn from other lists
    if ((int)sectors != thisPtr || isOrthographic || technique != AllTechniques)
        return RenderScene(thisPtr, view, sectors, nodes, objects, variant);

    float nearZ = *(float*)(view + 0x10);
    float* cameraPos = (float*)(view + 0x288);
    memcpy(sceneCameraPos, cameraPos, sizeof(sceneCameraPos));

    // The rounding error of the depth grows with the world coordinates
    float depthError = ((fabsf(cameraPos[0]) + fabsf(cameraPos[1]) + fabsf(cameraPos[2])) * 0.25f / FAR_SCENE_DISTANCE + 1.0f) * FLT_EPSILON;
    float nearSceneDepth = 1.0f - nearZ / FAR_SCENE_DISTANCE + depthError;

    if (!SplitScene(view, nodes, objects, nearZ / (1.0f - nearSceneDepth)))
        return RenderScene(thisPtr, view, sectors, nodes, objects, variant);

    char farView[0x32C];
    float frustum[7];
    memcpy(farView, (void*)view, sizeof(farView));
    memcpy(frustum, (void*)view, sizeof(frustum));
    frustum[4] = FAR_SCENE_DISTANCE;

    BuildSceneView((int)farView, view + 0x298, frustum, (float*)(view + 0x1C));
    SetSceneTransforms((int)farView);

    IDirect3DDevice9* device = GetRendererDevice();
    float fogOffset = IsFogFromNearPlane(device) ? FAR_SCENE_DISTANCE - nearZ : 0.0f;
    float fogStart, fogEnd;
    device->GetRenderState(D3DRS_FOGSTART, (DWORD*)&fogStart);
    device->GetRenderState(D3DRS_FOGEND, (DWORD*)&fogEnd);
    device->SetRenderState(D3DRS_FOGSTART, std::bit_cast<DWORD>(fogStart - fogOffset));
    device->SetRenderState(D3DRS_FOGEND, std::bit_cast<DWORD>(fogEnd - fogOffset));

    SceneList farNodeList = GetSceneList(farNodes);
    SceneList farObjectList = GetSceneList(farObjects);
    RenderScene(thisPtr, (int)farView, sectors, &farNodeList, &farObjectList, variant);

    SetSceneTransforms(view);
    device->SetRenderState(D3DRS_FOGSTART, std::bit_cast<DWORD>(fogStart));
    device->SetRenderState(D3DRS_FOGEND, std::bit_cast<DWORD>(fogEnd));

    // Everything behind the near part fails the depth test
    sceneClearDepth = nearSceneDepth;
    device->Clear(0, nullptr, D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, 0, sceneClearDepth, 0);

    SceneList nearNodeList = GetSceneList(nearNodes);
    SceneList nearObjectList = GetSceneList(nearObjects);
    int result = RenderScene(thisPtr, view, sectors, &nearNodeList, &nearObjectList, variant);

    sceneClearDepth = 1.0f;
    return result;
}

static HRESULT __stdcall ClearSceneDepth_Hook(IDirect3DDevice9* device, DWORD count, const D3DRECT* rects, DWORD flags, D3DCOLOR color, float, DWORD stencil)
{
    return device->Clear(count, rects, flags, color, sceneClearDepth, stencil);
}

static void ApplyFixZFighting()
{
    if (!FixZFighting) return;

    BuildSceneView = reinterpret_cast<decltype(BuildSceneView)>(GetAddress(Addr::BuildSceneView));
    SetSceneTransforms = reinterpret_cast<decltype(SetSceneTransforms)>(GetAddress(Addr::SetSceneTransforms));

    // The refraction pass clears the depth again
    DWORD addr_ClearSceneDepth = GetAddress(Addr::ClearSceneDepth);
    MemoryHelper::MakeCALL(addr_ClearSceneDepth, reinterpret_cast<uintptr_t>(&ClearSceneDepth_Hook));
    MemoryHelper::MakeNOP(addr_ClearSceneDepth + 5, 1);

    HookHelper::ApplyHook((void*)GetAddress(Addr::RenderScene), &RenderScene_Hook, (LPVOID*)&RenderScene);
}
