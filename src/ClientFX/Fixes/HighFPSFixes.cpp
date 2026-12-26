#pragma once

#include "../../Globals.cpp"

int(__cdecl* DynaLightRand)() = nullptr;
void(__thiscall* EmitForkedBolts)(int) = nullptr;

// ========================
// HighFPSFixes
// ========================

static int __cdecl DynaLightFlicker(int dynaLight)
{
    static std::unordered_map<int, int> rolls;
    static double lastTime = 0.0;

    if (IsTargetFrameDue(lastTime))
    {
        rolls.clear();
    }

    auto [entry, isNew] = rolls.try_emplace(dynaLight, 0);
    if (isNew)
    {
        entry->second = DynaLightRand();
    }

    return entry->second;
}

// Replaces the rand call of the dynamic light flicker, the light is in esi
static __declspec(naked) void DynaLightRand_Hook()
{
    __asm
    {
        push esi
        call DynaLightFlicker
        add esp, 4
        ret
    }
}

static void __fastcall EmitForkedBolts_Hook(int thisPtr, int)
{
    // 'ChildEmissionProbability' is a chance per update for every main bolt
    if (IsUpdateDue(thisPtr))
    {
        EmitForkedBolts(thisPtr);
    }
}

static void ApplyHighFPSFixesClientFXPatch()
{
    if (!HighFPSFixes) return;

    DWORD addr_ParticleUpdateThreshold = ScanModuleSignature(g_State.GameClientFX, "D9 44 24 04 ?? D8 1D", "FixParticleUpdateThreshold");
    DWORD addr_AddParticleBatchMarker = ScanModuleSignature(g_State.GameClientFX, "C7 40 18 00 00 80 BF C2 08 00", "FixParticleLifetime_AddParticleBatchMarker");
    DWORD addr_EmitParticleBatch = ScanModuleSignature(g_State.GameClientFX, "C7 40 18 00 00 80 BF ?? ?? ?? 81 C4 C0", "FixParticleLifetime_EmitParticleBatch");
    DWORD addr_DynaLightRand = ScanModuleSignature(g_State.GameClientFX, "FF 15 ?? ?? ?? ?? 89 44 24 ?? DB 44 24 ?? D8 0D ?? ?? ?? ?? D9 05 ?? ?? ?? ?? D8 64 24", "DynaLightRand");
    DWORD addr_EmitForkedBolts = 0;

    // 'CForkedLightningFX' only exists in Perseus Mandate
    if (g_State.CurrentFEARGame == FEARXP2)
    {
        addr_EmitForkedBolts = ScanModuleSignature(g_State.GameClientFX, "8A 86 FE 00 00 00 84 C0 74 07 8B CE E8 ?? ?? ?? ?? 8B 8E 24 01 00 00", "EmitForkedBolts");
    }

    if (addr_ParticleUpdateThreshold == 0 ||
        addr_AddParticleBatchMarker == 0 ||
        addr_EmitParticleBatch == 0 ||
        addr_DynaLightRand == 0 ||
        (addr_EmitForkedBolts == 0 && g_State.CurrentFEARGame == FEARXP2)) {
        return;
    }

    // Disable frametime check for FX updates
    MemoryHelper::MakeNOP(addr_ParticleUpdateThreshold, 4);
    MemoryHelper::MakeNOP(addr_ParticleUpdateThreshold + 0x5, 6);
    MemoryHelper::MakeNOP(addr_ParticleUpdateThreshold + 0xD, 7);

    // m_fLifetime: -1 -> 0 (prevent issue inside GetParticleSizeAndColor)
    MemoryHelper::WriteMemory<float>(addr_AddParticleBatchMarker + 0x3, 0.0f);
    MemoryHelper::WriteMemory<float>(addr_EmitParticleBatch + 0x3, 0.0f);

    // Dynamic light flicker rolls once per 60 FPS frame instead of every frame
    DynaLightRand = reinterpret_cast<decltype(DynaLightRand)>(MemoryHelper::ReadMemory<DWORD>(MemoryHelper::ReadMemory<DWORD>(addr_DynaLightRand + 0x2)));
    MemoryHelper::MakeCALL(addr_DynaLightRand, reinterpret_cast<uintptr_t>(&DynaLightRand_Hook));
    MemoryHelper::MakeNOP(addr_DynaLightRand + 0x5, 1);

    if (g_State.CurrentFEARGame == FEARXP2)
    {
        EmitForkedBolts = reinterpret_cast<decltype(EmitForkedBolts)>(MemoryHelper::ResolveRelativeAddress(addr_EmitForkedBolts, 0xD));
        MemoryHelper::MakeCALL(addr_EmitForkedBolts + 0xC, reinterpret_cast<uintptr_t>(&EmitForkedBolts_Hook));
    }
}
