#pragma once

#include "../../Globals.cpp"
#include "../../Core/EngineInterface.cpp"

void(__thiscall* PolyGridReadProp)(int, int) = nullptr;
void(__thiscall* PolyGridInitialUpdate)(int, const DWORD*) = nullptr;
uint32_t(__thiscall* PolyGridEngineMessageFn)(int, uint32_t, void*, float) = nullptr;

// ===================
// FixWaterReflections
// ===================

static void __fastcall PolyGridReadProp_Hook(int thisPtr, int, int pProps)
{
    PolyGridReadProp(thisPtr, pProps);

    // Some levels turn off 'm_bReflectionMap' but keep 'm_sReflectionRTGroup' (length at 0x1A4), the water then has nothing to reflect
    if (*(DWORD*)(thisPtr + 0x1A4) != 0)
    {
        *(bool*)(thisPtr + 0x170) = true;
    }
}

static void CreateMissingMirror(int polyGrid)
{
    std::string mirrorName = EngineInterface::GetObjectName(*(DWORD*)(polyGrid + 0x8)) + ".Reflection";
    DWORD hMirror = 0;
    DWORD objects[3] = { (DWORD)&hMirror, 1, 0 };
    uint32_t objectCount = 0;
    EngineInterface::Call<int>(EngineInterface::GetServer(), EngineInterface::Slot::FindNamedObjects, mirrorName.c_str(), objects, &objectCount);

    if (objectCount != 0)
        return;

    // Saves of levels started without the fix have no mirror, 'm_sReflectionRTGroup' isn't saved and has this name in those levels
    strcpy_s((char*)(polyGrid + 0x194), 16, "ReflectGroup");
    *(DWORD*)(polyGrid + 0x1A4) = 12;
    *(bool*)(polyGrid + 0x170) = true;

    DWORD emptyProperties[4] = {};
    PolyGridInitialUpdate(polyGrid, emptyProperties);
}

static uint32_t __fastcall PolyGridEngineMessageFn_Hook(int thisPtr, int, uint32_t messageID, void* pData, float fData)
{
    // MID_ALLOBJECTSCREATED, 'm_bCreatedFromSave'
    if (messageID == 14 && *(bool*)(thisPtr + 0x1E8))
    {
        CreateMissingMirror(thisPtr);
    }

    return PolyGridEngineMessageFn(thisPtr, messageID, pData, fData);
}

static void ApplyFixWaterReflectionsServerPatch()
{
    if (!FixWaterReflections || g_State.CurrentFEARGame != FEARXP) return;

    DWORD addr_PolyGridReadProp = ScanModuleSignature(g_State.GameServer, "83 EC 58 56 57 8B 7C 24 64 85 FF 8B F1 0F 84", "PolyGridReadProp");
    DWORD addr_PolyGridInitialUpdate = ScanModuleSignature(g_State.GameServer, "B8 2C 11 00 00 E8 ?? ?? ?? ?? 53 56 8B F1 8B 46 74 BB 02 00 00 00", "PolyGridInitialUpdate");
    DWORD addr_PolyGridEngineMessageFn = ScanModuleSignature(g_State.GameServer, "53 8B 5C 24 08 83 FB 0E 56 57 8B 7C 24 14 8B F1 0F 87 27 01 00 00", "PolyGridEngineMessageFn");

    if (addr_PolyGridReadProp == 0 || addr_PolyGridInitialUpdate == 0 || addr_PolyGridEngineMessageFn == 0)
        return;

    PolyGridInitialUpdate = reinterpret_cast<decltype(PolyGridInitialUpdate)>(addr_PolyGridInitialUpdate);

    HookHelper::ApplyHookReplaceable((void*)addr_PolyGridReadProp, &PolyGridReadProp_Hook, (LPVOID*)&PolyGridReadProp);
    HookHelper::ApplyHookReplaceable((void*)addr_PolyGridEngineMessageFn, &PolyGridEngineMessageFn_Hook, (LPVOID*)&PolyGridEngineMessageFn);
}
