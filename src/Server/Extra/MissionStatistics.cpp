#pragma once

#include "../../Globals.cpp"
#include "../../Core/EngineInterface.cpp"
#include "../Misc/LocalPlayer.cpp"

// MissionStats
static constexpr int MissionStatsBodiesOffset = 0x10;
static constexpr int MissionStatsEnemyKillsOffset = 0x14;

static int missionStatsOffset = 0;
static int lastDamageTypeOffset = 0;
static int damageTypeMelee = 0;
static int damageTypeRifleButt = 0;

bool(__cdecl* IsAccuracyType)(int) = nullptr;
void(__thiscall* DestructibleHandleDestruction)(int, int) = nullptr;

// ===================
// MissionStatistics
// ===================

static bool IsMeleeDamage(int damageType)
{
    return damageType == damageTypeMelee || damageType == damageTypeRifleButt;
}

static bool __cdecl IsAccuracyType_Hook(int damageType)
{
    return !IsMeleeDamage(damageType) && IsAccuracyType(damageType);
}

static void __fastcall DestructibleHandleDestruction_Hook(int thisPtr, int, int hDamager)
{
    int player = hDamager ? EngineInterface::HandleToObject(hDamager) : 0;

    if (!IsLocalPlayer(player))
    {
        DestructibleHandleDestruction(thisPtr, hDamager);
        return;
    }

    int missionStats = player + missionStatsOffset;
    int enemyKills = *reinterpret_cast<int*>(missionStats + MissionStatsEnemyKillsOffset);
    int lastDamageType = *reinterpret_cast<int*>(thisPtr + lastDamageTypeOffset);

    // A melee attack kills an unaware armored soldier without setting the last damage type
    bool isMelee = lastDamageType == 0 || IsMeleeDamage(lastDamageType);

    DestructibleHandleDestruction(thisPtr, hDamager);

    // The game never uses the bodies, but it saves them and sends them to the client
    if (isMelee && *reinterpret_cast<int*>(missionStats + MissionStatsEnemyKillsOffset) != enemyKills)
    {
        (*reinterpret_cast<int*>(missionStats + MissionStatsBodiesOffset))++;
    }
}

static void ApplyMissionStatisticsServerPatch()
{
    if ((!MissionStatistics && !EchoPatchMenu) || g_State.CurrentFEARGame == FEARMP) return;

    DWORD addr_UpdateShotsFired = ScanModuleSignature(g_State.GameServer, "50 E8 ?? ?? ?? ?? 83 C4 04 84 C0 74 1F 8B 4C 24 1C 6A 00 6A 00 68", "MissionStatistics_UpdateShotsFired");
    DWORD addr_HandleDestruction = ScanModuleSignature(g_State.GameServer, "51 56 8B F1 8A 86 ?? 00 00 00 A8 02 0F 85 10 01 00 00 0C 02 53", "MissionStatistics_HandleDestruction");

    if (addr_UpdateShotsFired == 0 || addr_HandleDestruction == 0 || pPlayerObjListBegin == 0)
        return;

    missionStatsOffset = MemoryHelper::ReadMemory<int>(addr_UpdateShotsFired + 0x28);

    // 'm_eLastDamageType' is 0x18 after 'm_hObject'
    lastDamageTypeOffset = MemoryHelper::ReadMemory<uint8_t>(addr_HandleDestruction + 0x1D) + 0x18;

    // The expansions add damage types before the melee ones
    damageTypeMelee = g_State.CurrentFEARGame == FEARXP2 ? 11 : g_State.CurrentFEARGame == FEARXP ? 10 : 8;
    damageTypeRifleButt = damageTypeMelee + 2;

    HookHelper::ApplyHookReplaceable((void*)MemoryHelper::ResolveRelativeAddress(addr_UpdateShotsFired, 0x2), &IsAccuracyType_Hook, (LPVOID*)&IsAccuracyType);
    HookHelper::ApplyHookReplaceable((void*)addr_HandleDestruction, &DestructibleHandleDestruction_Hook, (LPVOID*)&DestructibleHandleDestruction);
}
