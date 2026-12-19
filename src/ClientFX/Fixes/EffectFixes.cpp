#pragma once

#include "../../Globals.cpp"

void(__thiscall* UpdateExistingBolts)(int, int, float) = nullptr;
void(__thiscall* UpdateExistingBoltsXP2)(int, float) = nullptr;
void(__thiscall* UpdateForkedBolts)(int, float) = nullptr;

static int boltNextOffset = 0;

// ===========================
// EffectFixes
// ===========================

// The originals set the list head instead of the previous link when a bolt dies, so each call gets a list of one bolt
static void UpdateBoltsOneByOne(int thisPtr, int headOffset, void(__thiscall* updateBolts)(int, float), int vEmitter, float fUpdateTime)
{
    int bolt = *(int*)(thisPtr + headOffset);
    int head = 0;
    int* link = &head;

    while (bolt)
    {
        int next = *(int*)(bolt + boltNextOffset);
        *(int*)(bolt + boltNextOffset) = 0;
        *(int*)(thisPtr + headOffset) = bolt;

        if (updateBolts)
            updateBolts(thisPtr, fUpdateTime);
        else
            UpdateExistingBolts(thisPtr, vEmitter, fUpdateTime);

        // A bolt that survived is still the head
        if (*(int*)(thisPtr + headOffset) == bolt)
        {
            *link = bolt;
            link = (int*)(bolt + boltNextOffset);
        }

        bolt = next;
    }

    *(int*)(thisPtr + headOffset) = head;
}

static void __fastcall UpdateExistingBolts_Hook(int thisPtr, int, int vEmitter, float fUpdateTime)
{
    UpdateBoltsOneByOne(thisPtr, 0x100, nullptr, vEmitter, fUpdateTime);
}

static void __fastcall UpdateExistingBoltsXP2_Hook(int thisPtr, int, float fUpdateTime)
{
    UpdateBoltsOneByOne(thisPtr, 0x100, UpdateExistingBoltsXP2, 0, fUpdateTime);
}

static void __fastcall UpdateForkedBolts_Hook(int thisPtr, int, float fUpdateTime)
{
    UpdateBoltsOneByOne(thisPtr, 0x124, UpdateForkedBolts, 0, fUpdateTime);
}

static void ApplyEffectFixesClientFXPatch()
{
    if (!EffectFixes) return;

    DWORD addr_CreateDebrisEmission = ScanModuleSignature(g_State.GameClientFX, g_State.IsOriginalGame() ? "8B A9 74 01 00 00 FF 15 ?? ?? ?? ?? 45 33 D2 F7 F5" : "8B 91 74 01 00 00 52 6A 00 E8", "CreateDebrisEmission");
    DWORD addr_UpdateExistingBolts = ScanModuleSignature(g_State.GameClientFX, g_State.IsOriginalGame() ? "83 EC 08 53 8B D9 56 8B B3 00 01 00 00 85 F6 0F 84 ?? ?? ?? ?? 55 8B 6C 24 1C 57 EB 03 8D 49 00 8B 4C 24 1C 8B 7E 78" : g_State.CurrentFEARGame == FEARXP ? "53 8B D9 56 8B B3 00 01 00 00 85 F6 74 ?? 55 8B 6C 24 14 57 8B 4C 24 14 8B 7E 78 33 C0 8A 83 FE 00 00 00" : "83 EC 0C 53 8B D9 56 8B B3 00 01 00 00 85 F6 74 ?? 55 8B 6C 24 1C 57 EB 07 8D A4 24 00 00 00 00 8B 16 8B BE 88 00 00 00", "UpdateExistingBolts");
    DWORD addr_UpdateForkedBolts = 0;

    // 'CForkedLightningFX' only exists in Perseus Mandate
    if (g_State.CurrentFEARGame == FEARXP2)
    {
        addr_UpdateForkedBolts = ScanModuleSignature(g_State.GameClientFX, "83 EC 10 56 8B F1 8B 8E 24 01 00 00 85 C9 89 4C 24 04 74", "UpdateForkedBolts");
    }

    if (addr_CreateDebrisEmission == 0 ||
        addr_UpdateExistingBolts == 0 ||
        (addr_UpdateForkedBolts == 0 && g_State.CurrentFEARGame == FEARXP2))
        return;

    if (g_State.IsOriginalGame())
    {
        // 'rand() % (m_nNumTypes + 1)' -> 'rand() % m_nNumTypes'
        MemoryHelper::MakeNOP(addr_CreateDebrisEmission + 0xC, 1);
    }
    else
    {
        // 'GetRandom(0, m_nNumTypes)' -> 'GetRandom(0, m_nNumTypes - 1)', esi is 0 here
        MemoryHelper::WriteMemory<uint16_t>(addr_CreateDebrisEmission + 0x6, 0x524A);
        MemoryHelper::WriteMemory<uint8_t>(addr_CreateDebrisEmission + 0x8, 0x56);
    }

    // Offset of 'm_pNextBolt', Perseus Mandate bolts are larger
    boltNextOffset = g_State.CurrentFEARGame == FEARXP2 ? 0x88 : 0x78;

    if (g_State.CurrentFEARGame == FEARXP2)
    {
        HookHelper::ApplyHookReplaceable((void*)addr_UpdateExistingBolts, &UpdateExistingBoltsXP2_Hook, (LPVOID*)&UpdateExistingBoltsXP2);
        HookHelper::ApplyHookReplaceable((void*)addr_UpdateForkedBolts, &UpdateForkedBolts_Hook, (LPVOID*)&UpdateForkedBolts);
    }
    else
    {
        HookHelper::ApplyHookReplaceable((void*)addr_UpdateExistingBolts, &UpdateExistingBolts_Hook, (LPVOID*)&UpdateExistingBolts);
    }
}
