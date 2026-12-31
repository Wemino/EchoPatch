#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"

int(__thiscall* FindSector)(int, const float*) = nullptr;
void(__cdecl* CollectVisibleSectors)(int, int, int, int, int*) = nullptr;

static int mirrorCameraSector = 0;

// ===========================
// FixWaterReflections
// ===========================

static int __fastcall FindSector_Hook(int thisPtr, int, const float* pos)
{
    mirrorCameraSector = g_State.mirrorCameraPos ? FindSector(thisPtr, g_State.mirrorCameraPos) : 0;

    g_State.mirrorCameraPos = nullptr;

    return FindSector(thisPtr, pos);
}

static void __cdecl CollectVisibleSectors_Hook(int sector, int firstPlane, int planeCount, int depth, int* context)
{
    int cameraSector = std::exchange(mirrorCameraSector, 0);

    CollectVisibleSectors(sector, firstPlane, planeCount, depth, context);

    if (cameraSector != 0 && cameraSector != sector && *(bool*)(cameraSector + 0x38))
    {
        // The planes of the view are removed at the end of the call
        *(int*)(context[4] + 0x8) = planeCount;
        CollectVisibleSectors(cameraSector, firstPlane, planeCount, depth, context);
    }
}

static void ApplyFixWaterReflections()
{
    if (!FixWaterReflections || g_State.ExecutableGame == FEARMP || g_State.ExecutableGame == FEARXP2) return;

    HookHelper::ApplyHook((void*)GetAddress(Addr::FindSector), &FindSector_Hook, (LPVOID*)&FindSector);
    HookHelper::ApplyHook((void*)GetAddress(Addr::CollectVisibleSectors), &CollectVisibleSectors_Hook, (LPVOID*)&CollectVisibleSectors);
}
