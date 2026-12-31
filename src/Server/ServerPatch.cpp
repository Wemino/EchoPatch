#pragma once

#include "../Globals.cpp"
#include "Console/DebugLines.cpp"
#include "Controller/RumbleEnabled.cpp"
#include "Extra/DoorBashing.cpp"
#include "Extra/EnableCustomMaxWeaponCapacity.cpp"
#include "Extra/MissionStatistics.cpp"
#include "Extra/UncapDismemberment.cpp"
#include "Fixes/AIFixes.cpp"
#include "Fixes/CrashFixes.cpp"
#include "Fixes/FixDoorCollision.cpp"
#include "Fixes/FixWaterReflections.cpp"
#include "Fixes/HighFPSFixes.cpp"
#include "Fixes/SoundFixes.cpp"
#include "Fixes/WeaponFixes.cpp"
#include "Graphics/EnablePersistentWorldState.cpp"
#include "Graphics/SavePersistentWorldState.cpp"
#include "Misc/LocalPlayer.cpp"

void ApplyServerPatch()
{
    HookHelper::BeginBatch(true);
    ApplyLocalPlayerServerPatch();
    ApplyEnablePersistentWorldStateServerPatch();
    ApplySavePersistentWorldStateServerPatch();
    ApplyEnableCustomMaxWeaponCapacityServerPatch();
    ApplyDoorBashingServerPatch();
    ApplyUncapDismembermentServerPatch();
    ApplyMissionStatisticsServerPatch();
    ApplyHighFPSFixesServerPatch();
    ApplyFixWaterReflectionsServerPatch();
    ApplyFixDoorCollisionServerPatch();
    ApplyAIFixesServerPatch();
    ApplyWeaponFixesServerPatch();
    ApplySoundFixesServerPatch();
    ApplyCrashFixesServerPatch();
    ApplyRumbleEnabledServerPatch();
    ApplyConsoleDebugLinesServerPatch();
    HookHelper::EndBatch();
    ShowMissingSignatures("GameServer.dll");
}
