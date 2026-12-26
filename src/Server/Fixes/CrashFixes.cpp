#pragma once

#include "../../Globals.cpp"

bool(__thiscall* SwitchLevels)(int, const char*, bool) = nullptr;
bool(__thiscall* SaveKeepAlives)(int, const char*) = nullptr;
bool(__thiscall* RestoreObjectsFromSaveFile)(int, const char*, bool) = nullptr;
void(__thiscall* HandleSaveFailed)(int) = nullptr;
bool(__thiscall* GetNeighborOffsetEntryPos)(int, int, const float*, float*) = nullptr;

// ===========================
// CrashFixes
// ===========================

static void AbortSwitchLevels(int thisPtr)
{
    // 'HandleSaveFailed' only tells the client to leave the loading screen in this state
    *(int*)(thisPtr + 0x28) = 1; // eSaveDataStateSwitchLevels
    HandleSaveFailed(thisPtr);
}

static bool __fastcall SwitchLevels_Hook(int thisPtr, int, const char* newLevel, bool doKeepAliveSave)
{
    bool result = SwitchLevels(thisPtr, newLevel, doKeepAliveSave);

    if (!result && doKeepAliveSave)
    {
        AbortSwitchLevels(thisPtr);
    }

    return result;
}

static bool __fastcall SaveKeepAlives_Hook(int thisPtr, int, const char* fileName)
{
    bool result = SaveKeepAlives(thisPtr, fileName);

    if (!result)
    {
        AbortSwitchLevels(thisPtr);
    }

    return result;
}

static bool __fastcall RestoreObjectsFromSaveFile_Hook(int thisPtr, int, const char* fileName, bool keepAlives)
{
    bool result = RestoreObjectsFromSaveFile(thisPtr, fileName, keepAlives);

    if (!result)
    {
        AbortSwitchLevels(thisPtr);
    }

    return result;
}

static bool __fastcall GetNeighborOffsetEntryPos_Hook(int thisPtr, int, int neighbor, const float* sourcePos, float* offset)
{
    // The direction is never set for a single edge, a NaN there hangs the path search
    if (*(float*)(thisPtr + 0xD8) == 0.0f) // 'm_fLinkDistXZ'
        return false;

    return GetNeighborOffsetEntryPos(thisPtr, neighbor, sourcePos, offset);
}

static void ApplyCrashFixesServerPatch()
{
    if (!CrashFixes || g_State.CurrentFEARGame == FEARMP) return;

    DWORD addr_SwitchLevels = ScanModuleSignature(g_State.GameServer, "55 8B 6C 24 08 85 ED 57 8B F9 75 07 5F 32 C0 5D C2 08 00 53", "SwitchLevels");
    DWORD addr_FinishSwitchLevels = ScanModuleSignature(g_State.GameServer, "50 8B CE E8 ?? ?? ?? ?? 84 C0 75 03 5E 5B C3 57 8D 7E 44", "FinishSwitchLevels");
    DWORD addr_HandleSaveFailed = ScanModuleSignature(g_State.GameServer, "51 55 8B E9 83 7D 28 05 0F 84", "HandleSaveFailed");
    DWORD addr_GetNeighborOffsetEntryPos = ScanModuleSignature(g_State.GameServer, "83 EC 48 56 8B F1 8B 06 FF 90 E4 00 00 00 D9 05", "GetNeighborOffsetEntryPos");

    if (addr_SwitchLevels == 0 ||
        addr_FinishSwitchLevels == 0 ||
        addr_HandleSaveFailed == 0 ||
        addr_GetNeighborOffsetEntryPos == 0)
        return;

    HandleSaveFailed = reinterpret_cast<decltype(HandleSaveFailed)>(addr_HandleSaveFailed);
    SaveKeepAlives = reinterpret_cast<decltype(SaveKeepAlives)>(MemoryHelper::ResolveRelativeAddress(addr_FinishSwitchLevels, 0x4));
    RestoreObjectsFromSaveFile = reinterpret_cast<decltype(RestoreObjectsFromSaveFile)>(MemoryHelper::ResolveRelativeAddress(addr_FinishSwitchLevels, 0x45));
    HookHelper::ApplyHookReplaceable((void*)addr_SwitchLevels, &SwitchLevels_Hook, (LPVOID*)&SwitchLevels);
    HookHelper::ApplyHookReplaceable((void*)addr_GetNeighborOffsetEntryPos, &GetNeighborOffsetEntryPos_Hook, (LPVOID*)&GetNeighborOffsetEntryPos);
    MemoryHelper::MakeCALL(addr_FinishSwitchLevels + 0x3, reinterpret_cast<uintptr_t>(&SaveKeepAlives_Hook));
    MemoryHelper::MakeCALL(addr_FinishSwitchLevels + 0x44, reinterpret_cast<uintptr_t>(&RestoreObjectsFromSaveFile_Hook));
}
