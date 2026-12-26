#pragma once

#include "../../Globals.cpp"
#include "../../Core/EngineInterface.cpp"
#include "../../Engine/Fixes/FixZFighting.cpp"

// CSpriteFX objects are stored next to each other in banks of 32
static constexpr int SpriteSize = 0x9C;
static constexpr int SPRITE_LAYERS = 32;
static constexpr float SPRITE_LAYER_DISTANCE = 0.0003f;

// ======================
// FixZFighting
// ======================

static int __fastcall SetSpriteTransform_Hook(DWORD client, int, DWORD sprite, float* transform)
{
    // 'Solid' of the effect, the other sprites are translucent
    bool isSolid = *(bool*)(*(int*)(sprite + 0x14) + 0x4C);
    if (isSolid)
    {
        // Moved toward the camera, the place on the screen stays the same
        float offset = (sprite / SpriteSize) % SPRITE_LAYERS * SPRITE_LAYER_DISTANCE;

        for (int i = 0; i < 3; i++)
        {
            transform[i] += (sceneCameraPos[i] - transform[i]) * offset;
        }
    }

    DWORD hObject = *(DWORD*)(sprite + 0x8C);
    return EngineInterface::Call<int>(client, EngineInterface::Slot::SetObjectTransform, hObject, transform);
}

static void ApplyFixZFightingClientFXPatch()
{
    if (!FixZFighting) return;

    DWORD addr = ScanModuleSignature(g_State.GameClientFX, "8B 86 8C 00 00 00 50 FF 52 38 D9 44 24 28 8B 4E 14 D8 49 48", "SetSpriteTransform");

    if (addr != 0)
    {
        // esi = sprite, the transform is already on the stack
        MemoryHelper::WriteMemory<uint8_t>(addr, 0x56);
        MemoryHelper::MakeCALL(addr + 1, reinterpret_cast<uintptr_t>(&SetSpriteTransform_Hook));
        MemoryHelper::MakeNOP(addr + 6, 4);
    }
}
