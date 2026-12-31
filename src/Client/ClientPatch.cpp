#pragma once

#include "../Globals.cpp"
#include "Client.cpp"
#include "Console/ConsoleEnabled.cpp"
#include "Console/DebugTools.cpp"
#include "Controller/ButtonGlyphs.cpp"
#include "Controller/HideMouseCursor.cpp"
#include "Controller/RumbleEnabled.cpp"
#include "Controller/SDLGamepadSupport.cpp"
#include "Display/AutoResolution.cpp"
#include "Display/CustomFOV.cpp"
#include "Display/HUDScaling.cpp"
#include "Display/UnifyWeaponCameraPosition.cpp"
#include "Extra/DisableHipFireAccuracyPenalty.cpp"
#include "Extra/EnableCustomMaxWeaponCapacity.cpp"
#include "Extra/MissionStatistics.cpp"
#include "Fixes/CrashFixes.cpp"
#include "Fixes/FixAspectRatioBlur.cpp"
#include "Fixes/FixCameraPitchSnap.cpp"
#include "Fixes/FixKeyboardInputLanguage.cpp"
#include "Fixes/FixWaterReflections.cpp"
#include "Fixes/FixYear2038.cpp"
#include "Fixes/HighFPSFixes.cpp"
#include "Fixes/PlayerAnimationFixes.cpp"
#include "Fixes/SoundFixes.cpp"
#include "Fixes/WeaponFixes.cpp"
#include "Graphics/EnablePersistentWorldState.cpp"
#include "Graphics/HighResolutionReflections.cpp"
#include "Graphics/SavePersistentWorldState.cpp"
#include "Graphics/SSAAScale.cpp"
#include "Menu/DisplayMenu.cpp"
#include "Menu/MenuPages.cpp"
#include "Menu/MenuStrings.cpp"
#include "Misc/ClientFXHook.cpp"
#include "Misc/EnterWorldHook.cpp"
#include "Misc/OnGroundHook.cpp"
#include "Misc/ScreenDimsHook.cpp"
#include "Misc/SliderHook.cpp"
#include "Misc/WindowProcHook.cpp"
#include "../Engine/Console/ConsoleMgr.cpp"
#include "../Engine/Display/CustomFOV.cpp"
#include "../Engine/SkipIntro/SkipIntro.cpp"

static void ApplyHighFPSFixesClientPatch()
{
    if (!HighFPSFixes) return;

    DWORD addr_SurfaceJumpImpulse = ScanModuleSignature(g_State.GameClient, "C7 44 24 1C 00 00 00 00 C7 44 24 10 00 00 00 00 EB", "SurfaceJumpImpulse");
    DWORD addr_HeightOffset = ScanModuleSignature(g_State.GameClient, "D9 E1 D9 54 24 1C D8 1D ?? ?? ?? ?? DF E0 F6 C4 41 0F 85", "HeightOffset");
    DWORD addr_UpdateWaveProp = ScanModuleSignature(g_State.GameClient, "D9 44 24 04 83 EC ?? D8 1D", "UpdateWaveProp");
    DWORD addr_UpdateNormalFriction = ScanModuleSignature(g_State.GameClient, "83 EC 3C 56 8B F1 8B 46 28 F6 C4 08 C7 44 24 34", "UpdateNormalFriction");
    DWORD addr_GetMaxRecentVelocityMag = ScanModuleSignature(g_State.GameClient, "F6 C4 41 75 2F 8D 8E 34 04 00 00 E8", "GetMaxRecentVelocityMag");
    DWORD addr_PolyGridFXCollisionHandlerCB = ScanModuleSignature(g_State.GameClient, "83 EC 54 53 33 DB 3B CB ?? 74 05", "PolyGridFXCollisionHandlerCB");
	DWORD addr_HandleMsgSlowMo = ScanModuleSignature(g_State.GameClient, "55 8B EC 83 E4 F8 81 EC 34 01 00 00 53 56 8B 75 08", "HandleMsgSlowMo");
	DWORD addr_MoveLocalSolidObject = ScanModuleSignature(g_State.GameClient, "81 EC A4 00 00 00 57 8B F9 8B 8F D8 03 00 00 E8", "MoveLocalSolidObject");
	DWORD addr_UpdateSlowMo = ScanModuleSignature(g_State.GameClient, "83 EC 08 56 8B F1 8B 86 80 02 00 00 83 F8 01", "UpdateSlowMo");
	DWORD addr_UpdateRotation = ScanModuleSignature(g_State.GameClient, "83 EC 54 A1 ?? ?? ?? ?? 8B 40 28 55 56 8B F1 57 8D 48 1C 51", "UpdateRotation");
	DWORD addr_TimerIsTimedOut = ScanModuleSignature(g_State.GameClient, "8D BE 58 04 00 00 8B CF E8 ?? ?? ?? ?? 84 C0 74 18 C6 86 80 04 00 00 00", "TimerIsTimedOut");
	DWORD addr_TurningPerturbRate = ScanModuleSignature(g_State.GameClient, "D8 2D ?? ?? ?? ?? D8 74 24 08 D9 54 24 08 D8 1D", "TurningPerturbRate");
	DWORD addr_MovementEncodingFrameTime = ScanModuleSignature(g_State.GameClient, "FF ?? ?? 01 00 00 D8 15 ?? ?? ?? ?? DF E0 F6 C4 41 75 24 D8 3D", "MovementEncodingFrameTime");
	DWORD addr_UpdatePushers = ScanModuleSignature(g_State.GameClient, "55 8B EC 83 E4 F8 81 EC D0 00 00 00 33 D2 83 C8 FF 53 8B D9 55", "UpdatePushers");
	DWORD addr_UpdateGotoNodeMovement = ScanModuleSignature(g_State.GameClient, "A1 ?? ?? ?? ?? 83 EC 30 56 57 8B B8 20 06 00 00 85 FF 8B F1 0F 84", "UpdateGotoNodeMovement");
	DWORD addr_UpdateDuck = ScanModuleSignature(g_State.GameClient, "51 A1 ?? ?? ?? ?? 53 56 8B F1 8B 48 14 8A 41 30 33 DB 3A C3 0F 85", "UpdateDuck");
	DWORD addr_CameraSmoothingStart = ScanModuleSignature(g_State.GameClient, "D8 4C 24 0C D8 5C 24 18 DF E0 F6 C4 41 7A", "CameraSmoothingStart");
	DWORD addr_NodeTrackerMinAngle = ScanModuleSignature(g_State.GameClient, "D9 04 24 D8 1D ?? ?? ?? ?? DF E0 F6 C4 05 7A 0E 8B 01 89 02 8B 49 04 89 4A 04 8B C2 59 C3", "NodeTrackerMinAngle");
	DWORD addr_DecayWeaponRecoil = ScanModuleSignature(g_State.GameClient, "83 EC 18 57 8B F9 D9 87 84 00 00 00 D8 1D ?? ?? ?? ?? DF E0 F6 C4 41 0F 8B ?? ?? ?? ?? 8D 8F 20 02 00 00 E8 ?? ?? ?? ?? D9 54 24 18 D8 1D", "DecayWeaponRecoil");
	DWORD addr_ScatterFXTicks = ScanModuleSignature(g_State.GameClient, "8B C8 E8 ?? ?? ?? ?? D8 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 01 86 ?? ?? 00 00", "ScatterFXTicks");
	DWORD addr_SnowFXTicks = ScanModuleSignature(g_State.GameClient, "D9 44 24 04 D8 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 8B 96 ?? ?? 00 00 03 D0 8B CE 89 96", "SnowFXTicks");
	DWORD addr_ScatterFXTime = ScanModuleSignature(g_State.GameClient, "85 C9 7D 06 DC 05 ?? ?? ?? ?? DC 0D ?? ?? ?? ?? D8 48", "ScatterFXTime");
	DWORD addr_SnowFXTime = ScanModuleSignature(g_State.GameClient, "85 C0 7D 06 DC 05 ?? ?? ?? ?? DC 0D ?? ?? ?? ?? DD 5C 24", "SnowFXTime");
	DWORD addr_MouseSmoothing = ScanModuleSignature(g_State.GameClient, "FF 90 ?? 01 00 00 D8 25 ?? ?? ?? ?? D8 0D ?? ?? ?? ?? D8 15 ?? ?? ?? ?? DF E0 F6 C4 05 7A 0A DD D8 D9 05", "MouseSmoothing");

    if (addr_SurfaceJumpImpulse == 0 ||
        addr_HeightOffset == 0 ||
        addr_GetMaxRecentVelocityMag == 0 ||
        addr_UpdateNormalFriction == 0 ||
        addr_UpdateWaveProp == 0 ||
		addr_PolyGridFXCollisionHandlerCB == 0 ||
		addr_HandleMsgSlowMo == 0 ||
		addr_UpdateSlowMo == 0 ||
		addr_UpdateRotation == 0 ||
		addr_TimerIsTimedOut == 0 ||
		addr_MoveLocalSolidObject == 0 ||
		addr_TurningPerturbRate == 0 ||
		addr_MovementEncodingFrameTime == 0 ||
		addr_UpdatePushers == 0 ||
		addr_UpdateGotoNodeMovement == 0 ||
		addr_UpdateDuck == 0 ||
		addr_CameraSmoothingStart == 0 ||
		addr_NodeTrackerMinAngle == 0 ||
		addr_DecayWeaponRecoil == 0 ||
		addr_ScatterFXTicks == 0 ||
		addr_SnowFXTicks == 0 ||
		addr_ScatterFXTime == 0 ||
		addr_SnowFXTime == 0 ||
		addr_MouseSmoothing == 0) {
        return;
    }

    g_State.playerMgrAddr = MemoryHelper::ReadMemory<DWORD>(addr_UpdateRotation + 0x4);
    g_State.physicsLTAddr = MemoryHelper::ReadMemory<DWORD>(addr_MoveLocalSolidObject + 0xB5);
    TimerIsTimedOut = reinterpret_cast<decltype(TimerIsTimedOut)>(MemoryHelper::ResolveRelativeAddress(addr_TimerIsTimedOut, 0x9));

    MemoryHelper::MakeNOP(addr_SurfaceJumpImpulse, 0x10);
	MemoryHelper::WriteMemory<float*>(addr_HeightOffset + 0xD5, &stairsBrakeRange);
	MemoryHelper::WriteMemory<float*>(addr_HeightOffset + 0xDD, &stairsBrakeRange);
    GetMaxRecentVelocityMag = reinterpret_cast<decltype(GetMaxRecentVelocityMag)>(MemoryHelper::ResolveRelativeAddress(addr_GetMaxRecentVelocityMag, 0xC));
    MemoryHelper::MakeCALL(addr_GetMaxRecentVelocityMag + 0xB, reinterpret_cast<uintptr_t>(&GetMaxRecentVelocityMag_Hook));
    HookHelper::ApplyHook((void*)addr_UpdateWaveProp, &UpdateWaveProp_Hook, (LPVOID*)&UpdateWaveProp);
    GetTimerElapsedS = reinterpret_cast<decltype(GetTimerElapsedS)>(MemoryHelper::ResolveRelativeAddress(addr_UpdateNormalFriction, 0x17A));
    MemoryHelper::MakeCALL(addr_UpdateNormalFriction + 0x179, reinterpret_cast<uintptr_t>(&GetFrictionElapsedS_Hook));
    HookHelper::ApplyHook((void*)(addr_PolyGridFXCollisionHandlerCB - 0x6), &PolyGridFXCollisionHandlerCB_Hook, (LPVOID*)&PolyGridFXCollisionHandlerCB);
	HookHelper::ApplyHook((void*)addr_UpdateRotation, &UpdateRotation_Hook, (LPVOID*)&UpdateRotation);
	HookHelper::ApplyHook((void*)(addr_MoveLocalSolidObject), &MoveLocalSolidObject_Hook, (LPVOID*)&MoveLocalSolidObject);
	HookHelper::ApplyHook((void*)(addr_HandleMsgSlowMo), &HandleMsgSlowMo_Hook,(LPVOID*)&HandleMsgSlowMo);
	HookHelper::ApplyHook((void*)(addr_UpdateSlowMo),&UpdateSlowMo_Hook,(LPVOID*)&UpdateSlowMo);
	HookHelper::ApplyHook((void*)addr_UpdatePushers, &UpdatePushers_Hook, (LPVOID*)&UpdatePushers);
	HookHelper::ApplyHook((void*)addr_UpdateGotoNodeMovement, &UpdateGotoNodeMovement_Hook, (LPVOID*)&UpdateGotoNodeMovement);
	HookHelper::ApplyHook((void*)addr_UpdateDuck, &UpdateDuck_Hook, (LPVOID*)&UpdateDuck);
    MemoryHelper::MakeCALL(addr_TurningPerturbRate + 0x6, reinterpret_cast<uintptr_t>(&TurningPerturbRate_Hook));
    MemoryHelper::MakeNOP(addr_TurningPerturbRate + 0xB, 3);
	MemoryHelper::MakeCALL(addr_MovementEncodingFrameTime, reinterpret_cast<uintptr_t>(&MovementEncodingFrameTime_Hook));
	MemoryHelper::MakeNOP(addr_MovementEncodingFrameTime + 0x5, 1);
	GetCameraSmoothingDistance = reinterpret_cast<decltype(GetCameraSmoothingDistance)>(MemoryHelper::ResolveRelativeAddress(addr_CameraSmoothingStart, -0x4));
	MemoryHelper::MakeCALL(addr_CameraSmoothingStart - 0x5, reinterpret_cast<uintptr_t>(&GetCameraSmoothingDistance_Hook));
	MemoryHelper::WriteMemory<uint16_t>(addr_CameraSmoothingStart - 0x86, 0x05D9); // fld dword ptr
	MemoryHelper::WriteMemory<float*>(addr_CameraSmoothingStart - 0x84, &cameraSmoothingFrameTime);
	GetElapseTime = reinterpret_cast<decltype(GetElapseTime)>(MemoryHelper::ResolveRelativeAddress(addr_DecayWeaponRecoil, 0x24));
	MemoryHelper::WriteMemory<float*>(addr_DecayWeaponRecoil + 0x2E, &recoilDecayStart);
	HookHelper::ApplyHook((void*)addr_DecayWeaponRecoil, &DecayWeaponRecoil_Hook, (LPVOID*)&DecayWeaponRecoil);
	g_State.isClientSlowMoTracked = true;

	// 'CScatterFX' and 'CSnowFX' count their time in whole ticks, 0.0001 s -> 0.00001 s
	MemoryHelper::WriteMemory<float*>(addr_ScatterFXTicks + 0x9, &effectTicksPerSecond);
	MemoryHelper::WriteMemory<float*>(addr_SnowFXTicks + 0x6, &effectTicksPerSecond);
	MemoryHelper::WriteMemory<double*>(addr_ScatterFXTime + 0xC, &effectTickLength);
	MemoryHelper::WriteMemory<double*>(addr_SnowFXTime + 0xC, &effectTickLength);

	// Less smoothing in a long frame counts a part of the movement twice, 12.5 -> 0.0
	MemoryHelper::WriteMemory<uint32_t>(addr_MouseSmoothing + 0xE, MemoryHelper::ReadMemory<uint32_t>(addr_MouseSmoothing + 0x14));

	MemoryHelper::WriteMemory<DWORD>(addr_NodeTrackerMinAngle + 0x5, (DWORD)&NODE_TRACKER_MIN_ANGLE);
}

static void ApplyMouseAimMultiplierClientPatch()
{
    if (MouseAimMultiplier == 1.0f && !EchoPatchMenu) return;

    DWORD addr_MouseAimMultiplier = ScanModuleSignature(g_State.GameClient, "89 4C 24 14 DB 44 24 14 8D 44 24 20 6A 01 50 D8 0D", "MouseAimMultiplier");

    if (addr_MouseAimMultiplier != 0)
    {
        MenuOptions::ApplyMouseAimMultiplier();
        MemoryHelper::WriteMemory<uint32_t>(addr_MouseAimMultiplier + 0x11, reinterpret_cast<uintptr_t>(&MenuOptions::s_mouseAimSensitivity));
    }
}

static void ApplyDisableXPWidescreenFilteringClientPatch()
{
    if (DisableXPWidescreenFiltering && g_State.CurrentFEARGame == FEARXP)
    {
        // Disable non-4:3 filtering
        MemoryHelper::MakeNOP((DWORD)g_State.GameClient + 0x10DDB0, 24);
    }
}

static void ApplySkipSplashScreenClientPatch()
{
    if (!SkipSplashScreen) return;

    DWORD addr = ScanModuleSignature(g_State.GameClient, "53 8B 5C 24 08 55 8B 6C 24 14 56 8D 43 FF 83 F8", "SkipSplashScreen");

    if (addr != 0)
    {
        MemoryHelper::MakeNOP(addr + 0x13D, 8);
    }
}

static void ApplySkipIntroClientPatch()
{
    if (!CreateVideoTexture) return;

    DWORD addr = ScanModuleSignature(g_State.GameClient, "83 7C 24 04 09 56 8B F1 75 06 32 C0 5E C2 04 00 8B 0D", "PreMovieState");

    if (addr != 0)
    {
        HookHelper::ApplyHook((void*)addr, &PreMovieState_Hook, (LPVOID*)&PreMovieState);
    }
}

static void ApplyEnablePersistentWorldStateClientPatch()
{
    if (!EnablePersistentWorldState) return;

    DWORD addr_DecalSaving = ScanModuleSignature(g_State.GameClient, "FF 52 0C ?? 8D ?? ?? ?? 00 00 E8 ?? ?? ?? FF 8B", "DecalSaving");
    DWORD addr_Decal = ScanModuleSignature(g_State.GameClient, "DF E0 F6 C4 01 75 34 DD 44 24", "Decal");
    DWORD addr_DecalLimit = ScanModuleSignature(g_State.GameClient, "DF E0 F6 C4 01 75 31 8B 47 18", "DecalLimit");
    DWORD addr_FX = ScanModuleSignature(g_State.GameClient, "8B CE FF ?? 04 84 C0 75 ?? 8B ?? 8B CE FF ?? 08 56 E8", "CreateFX", 1);
    DWORD addr_Shatter = ScanModuleSignature(g_State.GameClient, "8B C8 E8 ?? ?? ?? 00 D9 5C 24 ?? D9", "Shatter");
    DWORD addr_SFXMgrInit = ScanModuleSignature(g_State.GameClient, "E8 ?? ?? ?? ?? D8 05 ?? ?? ?? ?? E8 ?? ?? ?? ?? EB ?? 0F B6 C3 8B 04 85", "SFXMgrInit");
    DWORD addr_ShellCasingSFX = ScanModuleSignature(g_State.GameClient, "8B 0D ?? ?? ?? ?? 53 53 8D 44 24 ?? 50 6A ?? 81 C1 ?? ?? 00 00 E8", "ShellCasingSFX");
    DWORD addr_SimulationFXMgr = ScanModuleSignature(g_State.GameClient, "8B 0D ?? ?? ?? ?? 6A 00 6A 01 8D 44 24 34 50 6A 00 81 C1 ?? ?? 00 00 E8 ?? ?? ?? ?? 81 C4 F0 00 00 00 C3", "SimulationFXMgr", -1, g_State.CurrentFEARGame != FEARMP);
    addr_Shatter = MemoryHelper::ResolveRelativeAddress(addr_Shatter, 0x3);

    if (addr_DecalSaving == 0 ||
        addr_Decal == 0 ||
        addr_DecalLimit == 0 ||
        addr_FX == 0 ||
        addr_Shatter == 0 ||
        addr_SFXMgrInit == 0 ||
        addr_ShellCasingSFX == 0) {
        return;
    }

    DWORD addr_DecalMgrSave = MemoryHelper::ResolveRelativeAddress(addr_DecalSaving, 0x18);
    ModelDecalMgrCleanDecalList = reinterpret_cast<decltype(ModelDecalMgrCleanDecalList)>(MemoryHelper::ResolveRelativeAddress(addr_DecalMgrSave, 0x95));

    MemoryHelper::WriteMemory<uint8_t>(addr_Decal + 0x5, 0xEB);
    MemoryHelper::WriteMemory<uint8_t>(addr_DecalLimit + 0x5, 0xEB);
    HookHelper::ApplyHook((void*)addr_DecalMgrSave, &ModelDecalMgrSave_Hook, (LPVOID*)&ModelDecalMgrSave);
    HookHelper::ApplyHook((void*)addr_Shatter, &GetShatterLifetime_Hook, (LPVOID*)&GetShatterLifetime);
    HookHelper::ApplyHook((void*)addr_FX, &CreateFX_Hook, (LPVOID*)&CreateFX);

    // Not found in FEARMP, the persistent effects have no limit there
    if (addr_SimulationFXMgr != 0)
    {
        pGameClientShellAddr = MemoryHelper::ReadMemory<DWORD>(addr_SimulationFXMgr + 0x2);
        simulationFXMgrOffset = MemoryHelper::ReadMemory<DWORD>(addr_SimulationFXMgr + 0x13);
    }

    // Shell casings and bullet holes limits, used when the lists are created
    shellCasingSFXId = MemoryHelper::ReadMemory<uint8_t>(addr_ShellCasingSFX + 0xE);
    bulletHoleCount = 1.0f + std::max(ExtraBulletHoles, 0);
    MemoryHelper::WriteMemory<DWORD>(MemoryHelper::ReadMemory<DWORD>(addr_SFXMgrInit + 0x18) + shellCasingSFXId * 4, std::max(MaxShellCasings, 1));
    MemoryHelper::WriteMemory<DWORD>(addr_SFXMgrInit + 0x7, (DWORD)&bulletHoleCount);
}

static void ApplySavePersistentWorldStateClientPatch()
{
    if (!SavePersistentWorldState || !CreateFX || g_State.CurrentFEARGame == FEARMP)
    {
        SavePersistentWorldState = false;
        return;
    }

    DWORD addr_BuildClientSaveMsg = ScanModuleSignature(g_State.GameClient, "FF 52 0C ?? 8D ?? ?? ?? 00 00 E8 ?? ?? ?? FF 8B", "BuildClientSaveMsg");
    DWORD addr_SimulationFXMgr = ScanModuleSignature(g_State.GameClient, "8B 0D ?? ?? ?? ?? 6A 00 6A 01 8D 44 24 34 50 6A 00 81 C1 ?? ?? 00 00 E8 ?? ?? ?? ?? 81 C4 F0 00 00 00 C3", "SimulationFXMgr");
    DWORD addr_ShellCasingSFX = ScanModuleSignature(g_State.GameClient, "8B 0D ?? ?? ?? ?? 53 53 8D 44 24 ?? 50 6A ?? 81 C1 ?? ?? 00 00 E8", "ShellCasingSFX");
    DWORD addr_ModelDecalMgrUpdate = ScanModuleSignature(g_State.GameClient, "8B 11 FF 92 ?? ?? 00 00 8B 44 24 ?? 85 C0 74 ?? DD 05 ?? ?? ?? ?? 8D 4E 1C 51 DD 5F 48 8B 56 18 52 50 8B CF E8", "ModelDecalMgrUpdate");
    DWORD addr_ShatterWorldModel = ScanModuleSignature(g_State.GameClient, "53 8D 8F ?? ?? 00 00 E8 ?? ?? ?? ?? 5F 5E 5D 5B 83 C4 50 C2 04 00", "ShatterWorldModel");
    DWORD addr_ShatterRand = ScanModuleSignature(g_State.GameClient, "BF 20 00 00 00 FF 15 ?? ?? ?? ?? 2B FB 47 33 D2 F7 F7", "ShatterRand");

    if (addr_BuildClientSaveMsg == 0 ||
        addr_SimulationFXMgr == 0 ||
        addr_ShellCasingSFX == 0 ||
        addr_ModelDecalMgrUpdate == 0 ||
        addr_ShatterWorldModel == 0 ||
        addr_ShatterRand == 0) {
        SavePersistentWorldState = false;
        return;
    }

    DWORD addr_DecalMgrSave = MemoryHelper::ResolveRelativeAddress(addr_BuildClientSaveMsg, 0x18);
    DWORD addr_DecalMgrAddDecal = MemoryHelper::ResolveRelativeAddress(addr_ModelDecalMgrUpdate, 0x25);
    DWORD addr_CreateShatterEffect = MemoryHelper::ResolveRelativeAddress(addr_ShatterWorldModel, 0x8);

    sfxMgrOffset = MemoryHelper::ReadMemory<DWORD>(addr_ShellCasingSFX + 0x11);
    modelDecalMgrOffset = MemoryHelper::ReadMemory<DWORD>(addr_BuildClientSaveMsg + 0x11);
    shatterEffectMgrOffset = MemoryHelper::ReadMemory<DWORD>(addr_ShatterWorldModel + 0x3);
    randImportAddr = MemoryHelper::ReadMemory<DWORD>(addr_ShatterRand + 0x7);
    pLTDatabaseAddr = MemoryHelper::ReadMemory<DWORD>(addr_DecalMgrSave + 0x61);
    pPhysicsLTAddr = MemoryHelper::ReadMemory<DWORD>(addr_DecalMgrSave + 0x107);
    CreateClientFX = reinterpret_cast<decltype(CreateClientFX)>(MemoryHelper::ResolveRelativeAddress(addr_SimulationFXMgr, 0x18));
    CreateSFX = reinterpret_cast<decltype(CreateSFX)>(MemoryHelper::ResolveRelativeAddress(addr_ShellCasingSFX, 0x16));
    ModelDecalMgrLoad = reinterpret_cast<decltype(ModelDecalMgrLoad)>(MemoryHelper::ResolveRelativeAddress(addr_BuildClientSaveMsg, 0x8A));
    GetModelDecalCategory = reinterpret_cast<decltype(GetModelDecalCategory)>(MemoryHelper::ResolveRelativeAddress(addr_DecalMgrSave, 0x58));

    HookHelper::ApplyHook((void*)(addr_BuildClientSaveMsg - 0x40), &BuildClientSaveMsg_Hook, (LPVOID*)&BuildClientSaveMsg);
    HookHelper::ApplyHook((void*)(addr_ModelDecalMgrUpdate - 0x141), &ModelDecalMgrUpdate_Hook, (LPVOID*)&ModelDecalMgrUpdate);
    HookHelper::ApplyHook((void*)addr_DecalMgrAddDecal, &ModelDecalMgrAddDecal_Hook, (LPVOID*)&ModelDecalMgrAddDecal);
    HookHelper::ApplyHook((void*)addr_CreateShatterEffect, &CreateShatterEffect_Hook, (LPVOID*)&CreateShatterEffect);
}

static void ApplyInfiniteFlashlightClientPatch()
{
    if (!InfiniteFlashlight && !EchoPatchMenu) return;

    g_State.flashlightBarAddr = ScanModuleSignature(g_State.GameClient, "56 8B F1 8A 86 24 04 00 00 84 C0 74", "InfiniteFlashlight");

    if (g_State.flashlightBarAddr != 0 && InfiniteFlashlight)
    {
        MemoryHelper::WriteMemory<uint8_t>(g_State.flashlightBarAddr, 0xC3);
    }
}

static void ApplySDLGamepadSupportClientPatch()
{
    if (!SDLGamepadSupport) return;

    DWORD addr_pGameClientShell = ScanModuleSignature(g_State.GameClient, "C1 F8 02 C1 E0 05 2B C2 8B CB BA 01 00 00 00 D3 E2 8B CD 03 C3 50 85 11", "pGameClientShell");
    if (addr_pGameClientShell == 0) return;

    DWORD addr_OnCommandOn = MemoryHelper::ResolveRelativeAddress(addr_pGameClientShell, 0x21);
    DWORD addr_OnCommandOff = MemoryHelper::ResolveRelativeAddress(addr_pGameClientShell, 0x28);
    DWORD addr_GetExtremalCommandValue = ScanModuleSignature(g_State.GameClient, "83 EC 08 56 57 8B F9 8B 77 04 3B 77 08 C7 44 24 08 00 00 00 00", "GetExtremalCommandValue");
    DWORD addr_IsCommandOn = ScanModuleSignature(g_State.GameClient, "8B D1 8A 42 4C 84 C0 56 74 58", "IsCommandOn");
    DWORD addr_HUDActivateObjectSetObject = ScanModuleSignature(g_State.GameClient, "8B 86 D4 02 00 00 3B C3 8D BE C8 02 00 00 74 0F", "HUDActivateObjectSetObject", 1);
    DWORD addr_HUDSwapUpdate = ScanModuleSignature(g_State.GameClient, "55 8B EC 83 E4 F8 81 EC 84 01", "HUDSwapUpdate");
    DWORD addr_SetOperatingTurret = ScanModuleSignature(g_State.GameClient, "8B 44 24 04 89 81 F4 05 00 00 8B 0D ?? ?? ?? ?? 8B 11 FF 52 3C C2 04 00", "SetOperatingTurret");
    DWORD addr_GetTriggerNameFromCommandID = ScanModuleSignature(g_State.GameClient, "81 EC 44 08 00 00", "GetTriggerNameFromCommandID");
    DWORD addr_SwitchToScreen = ScanModuleSignature(g_State.GameClient, "53 55 56 8B F1 8B 6E 60 33 DB 3B EB 57 8B 7C 24 14", "SwitchToScreen");
    DWORD addr_SetCurrentType = ScanModuleSignature(g_State.GameClient, "53 8B 5C 24 08 85 DB 56 57 8B F1 7C 1C 8B BE E4", "SetCurrentType");
    DWORD addr_HUDSwapUpdateTriggerName = ScanModuleSignature(g_State.GameClient, "8B 0D ?? ?? ?? ?? 6A 57 E8 ?? ?? ?? ?? 50 B9", "HUDSwapUpdateTriggerName");
    DWORD addr_GetZoomMag = ScanModuleSignature(g_State.GameClient, "C7 44 24 30 00 00 00 00 8B 4D 28 57 E8", "GetZoomMag");
    DWORD addr_PerformanceScreenId = ScanModuleSignature(g_State.GameClient, "8B C8 E8 ?? ?? ?? ?? 8B 4E 0C 8B 01 6A ?? FF 50 6C 85 C0 74 0A 8B 10 8B C8 FF 92 88 00 00 00 8B 4E 0C 8B 01 6A", "PerformanceScreenId");
    addr_GetZoomMag = MemoryHelper::ResolveRelativeAddress(addr_GetZoomMag, 0xD);

    if (addr_GetExtremalCommandValue == 0 ||
        addr_IsCommandOn == 0 ||
        addr_HUDActivateObjectSetObject == 0 ||
        addr_HUDSwapUpdate == 0 ||
        addr_SetOperatingTurret == 0 ||
        addr_GetTriggerNameFromCommandID == 0 ||
        addr_SwitchToScreen == 0 ||
        addr_SetCurrentType == 0 ||
        addr_HUDSwapUpdateTriggerName == 0 ||
        addr_GetZoomMag == 0 ||
        addr_PerformanceScreenId == 0) {
        return;
    }

    g_State.pGameClientShell = MemoryHelper::ReadMemory<int>(MemoryHelper::ReadMemory<int>(addr_pGameClientShell + 0x1A));

    HookHelper::ApplyHook((void*)(addr_GetExtremalCommandValue), &GetExtremalCommandValue_Hook, (LPVOID*)&GetExtremalCommandValue);
    HookHelper::ApplyHook((void*)addr_IsCommandOn, &IsCommandOn_Hook, (LPVOID*)&IsCommandOn);
    HookHelper::ApplyHook((void*)addr_SetOperatingTurret, &SetOperatingTurret_Hook, (LPVOID*)&SetOperatingTurret);
    HookHelper::ApplyHook((void*)addr_GetTriggerNameFromCommandID, &GetTriggerNameFromCommandID_Hook, (LPVOID*)&GetTriggerNameFromCommandID);
    HookHelper::ApplyHook((void*)addr_HUDActivateObjectSetObject, &HUDActivateObjectSetObject_Hook, (LPVOID*)&HUDActivateObjectSetObject);
    HookHelper::ApplyHook((void*)addr_HUDSwapUpdate, &HUDSwapUpdate_Hook, (LPVOID*)&HUDSwapUpdate);
    HookHelper::ApplyHook((void*)addr_SwitchToScreen, &SwitchToScreen_Hook, (LPVOID*)&SwitchToScreen);
    HookHelper::ApplyHook((void*)addr_SetCurrentType, &SetCurrentType_Hook, (LPVOID*)&SetCurrentType);
    HookHelper::ApplyHook((void*)addr_GetZoomMag, &GetZoomMag_Hook, (LPVOID*)&GetZoomMag);
	OnCommandOn = reinterpret_cast<decltype(OnCommandOn)>(addr_OnCommandOn);
	OnCommandOff = reinterpret_cast<decltype(OnCommandOff)>(addr_OnCommandOff);
	HUDSwapUpdateTriggerName = reinterpret_cast<decltype(HUDSwapUpdateTriggerName)>(addr_HUDSwapUpdateTriggerName);

    g_State.screenPerformanceCPU = MemoryHelper::ReadMemory<uint8_t>(addr_PerformanceScreenId + 0xD);
    g_State.screenPerformanceGPU = MemoryHelper::ReadMemory<uint8_t>(addr_PerformanceScreenId + 0x25);

	// Gyro
	DWORD addr_UpdatePlayerMovement = ScanModuleSignature(g_State.GameClient, "83 EC 0C 56 8B F1 E8 ?? ?? ?? ?? 8A 88 9E 05 00 00", "UpdatePlayerMovement");
	DWORD addr_BeginAim = ScanModuleSignature(g_State.GameClient, "A1 ?? ?? ?? ?? 56 8B F1 8B 48 28 8B 81 5C 01 00 00", "BeginAim");
	DWORD addr_EndAim = ScanModuleSignature(g_State.GameClient, "A1 ?? ?? ?? ?? 56 8B F1 8B 88 F4 05 00 00 85 C9", "EndAim");

	if (addr_UpdatePlayerMovement != 0 && addr_BeginAim != 0 && addr_EndAim != 0)
	{
		HookHelper::ApplyHook((void*)addr_UpdatePlayerMovement, &UpdatePlayerMovement_Hook, (LPVOID*)&UpdatePlayerMovement);
		HookHelper::ApplyHook((void*)addr_BeginAim, &BeginAim_Hook, (LPVOID*)&BeginAim);
		HookHelper::ApplyHook((void*)addr_EndAim, &EndAim_Hook, (LPVOID*)&EndAim);
	}

	// Rumble
	DWORD addr_CClientWeaponFire = ScanModuleSignature(g_State.GameClient, "50 FF 57 7C 83 F8 02", "CClientWeaponFire", 4);
	DWORD addr_HandleMsgPlayerDamage = ScanModuleSignature(g_State.GameClient, "81 EC 4C 01 00 00 55 56 8B B4 24 58 01 00 00", "HandleMsgPlayerDamage");
	DWORD addr_UpdateHealth = ScanModuleSignature(g_State.GameClient, "8B 41 0C 8B 54 24 04 3B D0 76 02 8B D0 8B 41 04", "UpdateHealth");
	DWORD addr_CHUDMgr_StartFlicker = ScanModuleSignature(g_State.GameClient, "FF 50 70 8B B7 7C 04 00 00 3B B7 80 04 00 00", "CHUDMgr_StartFlicker");
	DWORD addr_CClientWeapon_WeaponPath_OnImpactCB = ScanModuleSignature(g_State.GameClient, "8B 4C 24 08 85 C9 75 03 32 C0 C3 8B 44 24 04", "CClientWeapon_WeaponPath_OnImpactCB");
	DWORD addr_HandleFallLand = ScanModuleSignature(g_State.GameClient, "81 EC 38 02 00 00 ?? 8B ?? ?? ?? C0 00 00 00", "HandleFallLand");
	DWORD addr_CTurretFX_SetDamageState = ScanModuleSignature(g_State.GameClient, "81 EC C8 00 00 00 53 56 57 8B F1 8B 46 4C 8B 0D", "CTurretFX_SetDamageState");
    DWORD addr_EnterSlowMo = ScanModuleSignature(g_State.GameClient, "55 8B EC 83 E4 F8 83 EC 0C 8B 45 08 53 56 33 DB 3B C3 57 8B F1 0F 84", "EnterSlowMo");
    DWORD addr_ExitingSlowMo = ScanModuleSignature(g_State.GameClient, "83 EC 10 56 8B F1 DD 86 ?? ?? 00 00 C7 86 ?? ?? 00 00 02 00 00 00", "ExitingSlowMo");
    DWORD addr_UpdateSlowMo = ScanModuleSignature(g_State.GameClient, "83 EC 08 56 8B F1 8B 86 80 02 00 00 83 F8 01", "UpdateSlowMo");

	if (addr_CClientWeaponFire != 0 && addr_HandleMsgPlayerDamage != 0 && addr_UpdateHealth != 0 && addr_CHUDMgr_StartFlicker != 0 && addr_CClientWeapon_WeaponPath_OnImpactCB != 0 && addr_HandleFallLand != 0 && addr_CTurretFX_SetDamageState != 0 && addr_EnterSlowMo != 0 && addr_ExitingSlowMo != 0 && addr_UpdateSlowMo != 0)
	{
		HookHelper::ApplyHook((void*)addr_CClientWeaponFire, &CClientWeaponFire_Hook, (LPVOID*)&CClientWeaponFire);
		HookHelper::ApplyHook((void*)addr_HandleMsgPlayerDamage, &HandleMsgPlayerDamage_Hook, (LPVOID*)&HandleMsgPlayerDamage);
		HookHelper::ApplyHook((void*)addr_UpdateHealth, &UpdateHealth_Hook, (LPVOID*)&UpdateHealth);
		HookHelper::ApplyHook((void*)(addr_CHUDMgr_StartFlicker - 0x32), &CHUDMgr_StartFlicker_Hook, (LPVOID*)&CHUDMgr_StartFlicker);
		HookHelper::ApplyHook((void*)addr_CClientWeapon_WeaponPath_OnImpactCB, &CClientWeapon_WeaponPath_OnImpactCB_Hook, (LPVOID*)&CClientWeapon_WeaponPath_OnImpactCB);
		HookHelper::ApplyHook((void*)addr_HandleFallLand, &HandleFallLand_Hook, (LPVOID*)&HandleFallLand);
		HookHelper::ApplyHook((void*)addr_CTurretFX_SetDamageState, &CTurretFX_SetDamageState_Hook, (LPVOID*)&CTurretFX_SetDamageState);
        HookHelper::ApplyHook((void*)addr_EnterSlowMo, &EnterSlowMo_Hook, (LPVOID*)&EnterSlowMo);
        HookHelper::ApplyHook((void*)addr_ExitingSlowMo, &ExitingSlowMo_Hook, (LPVOID*)&ExitingSlowMo);
        HookHelper::ApplyHook((void*)addr_OnCommandOn, &OnCommandOn_Hook, (LPVOID*)&ClientShellOnCommandOn);

        interfaceMgrAddr = MemoryHelper::ReadMemory<DWORD>(addr_HandleMsgPlayerDamage + 0xB0);
        playerStatsOffset = MemoryHelper::ReadMemory<int>(addr_HandleMsgPlayerDamage + 0xC1);
        slowMoStateOffset = MemoryHelper::ReadMemory<int>(addr_ExitingSlowMo + 0xE);
        slowMoPlayerOffset = MemoryHelper::ReadMemory<int>(addr_UpdateSlowMo + 0x18);
	}

	// Button glyphs
	DWORD addr_GUIStringRenderString = ScanModuleSignature(g_State.GameClient, "56 8B F1 8B 46 28 85 C0 74 ?? 8B 74 24 1C 8B 0D", "GUIStringRenderString");
	DWORD addr_BaseScreenRender = ScanModuleSignature(g_State.GameClient, "83 EC 08 56 8B F1 8B 86 58 01 00 00 85 C0 57 74", "BaseScreenRender");

	if (addr_GUIStringRenderString != 0 && addr_BaseScreenRender != 0)
	{
		g_State.textureStringAddr = MemoryHelper::ReadMemory<int>(addr_GUIStringRenderString + 0x10);
		g_State.drawPrimAddr = MemoryHelper::ReadMemory<int>(addr_GUIStringRenderString + 0x34);
		int pTextureString = MemoryHelper::ReadMemory<int>(g_State.textureStringAddr);

		if (pTextureString != 0)
		{
			int textureStringVtable = *(int*)pTextureString;

			HookHelper::ApplyHook((void*)*(int*)(textureStringVtable + 0x10), &TextureStringCreate_Hook, (LPVOID*)&TextureStringCreate);
			HookHelper::ApplyHook((void*)*(int*)(textureStringVtable + 0x18), &TextureStringWordWrap_Hook, (LPVOID*)&TextureStringWordWrap);
			HookHelper::ApplyHook((void*)*(int*)(textureStringVtable + 0x1C), &TextureStringRecreate_Hook, (LPVOID*)&TextureStringRecreate);
			HookHelper::ApplyHook((void*)*(int*)(textureStringVtable + 0x48), &TextureStringRender_Hook, (LPVOID*)&TextureStringRender);
			HookHelper::ApplyHook((void*)*(int*)(textureStringVtable + 0x4C), &TextureStringRenderClipped_Hook, (LPVOID*)&TextureStringRenderClipped);
			HookHelper::ApplyHook((void*)addr_BaseScreenRender, &BaseScreenRender_Hook, (LPVOID*)&BaseScreenRender);
			TextureStringGetStringExtents = reinterpret_cast<decltype(TextureStringGetStringExtents)>(*(int*)(textureStringVtable + 0x24));
			TextureStringGetStringLength = reinterpret_cast<decltype(TextureStringGetStringLength)>(*(int*)(textureStringVtable + 0x28));
			TextureStringGetString = reinterpret_cast<decltype(TextureStringGetString)>(*(int*)(textureStringVtable + 0x2C));
			TextureStringGetCharRect = reinterpret_cast<decltype(TextureStringGetCharRect)>(*(int*)(textureStringVtable + 0x38));
			TextureStringSetupTextRendering = reinterpret_cast<decltype(TextureStringSetupTextRendering)>(*(int*)(textureStringVtable + 0x44));
			g_State.hasButtonGlyphs = true;
		}
	}

	if (HideMouseCursor)
	{
		DWORD addr_UseCursor = ScanModuleSignature(g_State.GameClient, "8A 44 24 04 84 C0 56 8B F1 88 46 01 74", "UseCursor");
		DWORD addr_OnMouseMove = ScanModuleSignature(g_State.GameClient, "56 8B F1 8A 86 ?? ?? 00 00 84 C0 0F 84 B3", "OnMouseMove");
		DWORD addr_ForceMouseUpdate = ScanModuleSignature(g_State.GameClient, "8B 90 ?? 37 00 00 8B 80 ?? 37 00 00 56", "ForceMouseUpdate", 3);

		if (addr_UseCursor != 0 && addr_OnMouseMove != 0 && addr_ForceMouseUpdate != 0)
		{
			HookHelper::ApplyHook((void*)addr_OnMouseMove, &OnMouseMove_Hook, (LPVOID*)&OnMouseMove);
			HookHelper::ApplyHook((void*)addr_UseCursor, &UseCursor_Hook, (LPVOID*)&UseCursor);
			HookHelper::ApplyHook((void*)addr_ForceMouseUpdate, &ForceMouseUpdate_Hook, (LPVOID*)&ForceMouseUpdate);
		}
	}
}

static void ApplyHUDNavMarkerScaling()
{
	DWORD addr_HUDNavMarkerRender = ScanModuleSignature(g_State.GameClient, "83 EC ?? 56 8B F1 E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? 00 00 A1 ?? ?? ?? ?? 53 8B 58 28", "HUDNavMarkerRender");
	DWORD addr_HUDNavMarkerRenderArrow = ScanModuleSignature(g_State.GameClient, "83 EC 44 56 8B F1 E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? 00 00 8B 86", "HUDNavMarkerRenderArrow");
	DWORD addr_HUDNavMarkerMgrInit = ScanModuleSignature(g_State.GameClient, "83 EC 28 53 56 57 8B F1 6A 08 8D 8E", "HUDNavMarkerMgrInit");
	DWORD addr_HUDNavMarkerMgrAddMarker = ScanModuleSignature(g_State.GameClient, "56 8B F1 8B 4C 24 08 85 C9 74 ?? 8A 86 D8 01 00 00", "HUDNavMarkerMgrAddMarker");
	DWORD addr_GUIStringSetSourceString = ScanModuleSignature(g_State.GameClient, "8B 44 24 04 85 C0 74 ?? 89 41 2C", "GUIStringSetSourceString");
	DWORD addr_HUDNavMarkerScaleChanged = 0;

	// Extraction Point doesn't scale the teammates nav markers
	if (g_State.CurrentFEARGame != FEARXP)
	{
		addr_HUDNavMarkerScaleChanged = ScanModuleSignature(g_State.GameClient, "83 EC 0C 53 8B D9 8B 0D ?? ?? ?? ?? 8B 41 1C 85 C0 56 8D 71 1C", "HUDNavMarkerScaleChanged");
	}

	if (addr_HUDNavMarkerRender == 0 ||
		addr_HUDNavMarkerRenderArrow == 0 ||
		addr_HUDNavMarkerMgrInit == 0 ||
		addr_HUDNavMarkerMgrAddMarker == 0 ||
		addr_GUIStringSetSourceString == 0 ||
		(addr_HUDNavMarkerScaleChanged == 0 && g_State.CurrentFEARGame != FEARXP)) {
		return;
	}

	HookHelper::ApplyHook((void*)addr_HUDNavMarkerRender, &HUDNavMarkerRender_Hook, (LPVOID*)&HUDNavMarkerRender);
	HookHelper::ApplyHook((void*)addr_HUDNavMarkerRenderArrow, &HUDNavMarkerRenderArrow_Hook, (LPVOID*)&HUDNavMarkerRenderArrow);
	HookHelper::ApplyHook((void*)addr_HUDNavMarkerMgrInit, &HUDNavMarkerMgrInit_Hook, (LPVOID*)&HUDNavMarkerMgrInit);
	HUDNavMarkerMgrAddMarker = reinterpret_cast<decltype(HUDNavMarkerMgrAddMarker)>(addr_HUDNavMarkerMgrAddMarker);
	GUIStringSetSourceString = reinterpret_cast<decltype(GUIStringSetSourceString)>(addr_GUIStringSetSourceString);

	if (g_State.CurrentFEARGame != FEARXP)
	{
		g_State.interfaceResMgrAddr = MemoryHelper::ReadMemory<DWORD>(addr_HUDNavMarkerScaleChanged + 8);
		HookHelper::ApplyHook((void*)addr_HUDNavMarkerScaleChanged, &HUDNavMarkerScaleChanged_Hook, (LPVOID*)&HUDNavMarkerScaleChanged);
	}
}

static void ApplyHUDScalingClientPatch()
{
    if (!HUDScaling && !EchoPatchMenu) return;

    DWORD addr_HUDTerminate = ScanModuleSignature(g_State.GameClient, "53 56 8B D9 8B B3 7C 04 00 00 8B 83 80 04 00 00 57 33 FF 3B F0", "HUDTerminate");
    DWORD addr_HUDInit = ScanModuleSignature(g_State.GameClient, "8B ?? ?? 8D ?? 78 04 00 00", "HUDInit", 1);
    DWORD addr_HUDRender = ScanModuleSignature(g_State.GameClient, "53 8B D9 8A 43 08 84 C0 74", "HUDRender");
    DWORD addr_HUDWeaponListReset = ScanModuleSignature(g_State.GameClient, "51 53 55 8B E9 8B 0D", "HUDWeaponListReset");
    DWORD addr_HUDPausedInit = ScanModuleSignature(g_State.GameClient, "56 8B F1 8B 06 57 FF 50 20 8B 0D", "HUDPausedInit");
    DWORD addr_GUIStringRender = ScanModuleSignature(g_State.GameClient, "55 8B EC 83 E4 F8 83 EC 28 56 8B F1 57 8D 4E 30 FF 15", "GUIStringRender");
    DWORD addr_CrosshairThickness = ScanModuleSignature(g_State.GameClient, "7A 3A D9 05 ?? ?? ?? ?? D8 44 24", "CrosshairThickness");
    DWORD addr_CrosshairDot = ScanModuleSignature(g_State.GameClient, "D9 86 F4 02 00 00 8B 8E F8 02 00 00 D9 54 24 ?? D9 05", "CrosshairDot");
    DWORD addr_CrosshairLockedDot = ScanModuleSignature(g_State.GameClient, "68 00 00 80 3F 68 00 00 80 3F 89 44 24 3C 89 44 24 4C 89 44 24 5C 89 44 24 6C 8B 86 F4 02 00 00 52", "CrosshairLockedDot");
    DWORD addr_CrosshairPreview = ScanModuleSignature(g_State.GameClient, "C7 44 24 ?? 00 00 00 41", "CrosshairPreview");
    DWORD addr_PausedWidth = ScanModuleSignature(g_State.GameClient, "C7 83 30 04 00 00 80 02 00 00 89 8B 24 04", "PausedWidth");
    DWORD addr_ScoresPadding = ScanModuleSignature(g_State.GameClient, "83 C1 10 8B C1 89 4C 34 ?? 8B 8D ?? ?? 00 00", "ScoresPadding");
    DWORD addr_HUDTimerInit = ScanModuleSignature(g_State.GameClient, "56 8B F1 8B 06 FF 50 20 8B 16 8B CE FF 52 14", "HUDTimerInit");
    DWORD addr_HUDCTFFlagInit = ScanModuleSignature(g_State.GameClient, "56 8B F1 8B 06 FF 50 20 8B 16 8B CE FF 52 18 8B 06 6A 00 8B CE C6 46 68 02", "HUDCTFFlagInit");
    DWORD addr_HUDDialogueRender = ScanModuleSignature(g_State.GameClient, "56 8B F1 8B 06 FF 50 2C 8B 16 8B CE FF 52 54", "HUDDialogueRender");
    DWORD addr_GUIStringRenderString = ScanModuleSignature(g_State.GameClient, "56 8B F1 8B 46 28 85 C0 74 ?? 8B 74 24 1C 8B 0D", "GUIStringRenderString");
    DWORD addr_GameDatabase = ScanModuleSignature(g_State.GameClient, "8B 5E 08 55 E8 ?? ?? ?? FF 8B 0D ?? ?? ?? ?? 8B 39 68 ?? ?? ?? ?? 6A 00 68 ?? ?? ?? ?? 53 FF 57", "HUDScaling_GameDatabase");

    if (addr_HUDTerminate == 0 ||
        addr_HUDInit == 0 ||
        addr_HUDRender == 0 ||
        addr_HUDWeaponListReset == 0 ||
        addr_HUDPausedInit == 0 ||
        addr_GUIStringRender == 0 ||
        addr_CrosshairThickness == 0 ||
        addr_CrosshairDot == 0 ||
        addr_CrosshairLockedDot == 0 ||
        addr_CrosshairPreview == 0 ||
        addr_PausedWidth == 0 ||
        addr_ScoresPadding == 0 ||
        addr_HUDTimerInit == 0 ||
        addr_HUDCTFFlagInit == 0 ||
        addr_HUDDialogueRender == 0 ||
        addr_GUIStringRenderString == 0 ||
        addr_GameDatabase == 0) {
        return;
    }

    HookHelper::ApplyHook((void*)addr_HUDInit, &HUDInit_Hook, (LPVOID*)&HUDInit);
    HookHelper::ApplyHook((void*)addr_HUDRender, &HUDRender_Hook, (LPVOID*)&HUDRender);
    HookHelper::ApplyHook((void*)addr_HUDPausedInit, &HUDPausedInit_Hook, (LPVOID*)&HUDPausedInit);
    HookHelper::ApplyHook((void*)addr_GUIStringRender, &GUIStringRender_Hook, (LPVOID*)&GUIStringRender);
    g_State.crosshairThicknessAddr = MemoryHelper::ReadMemory<DWORD>(addr_CrosshairThickness + 4);

    // The dot of a dead player or on a ladder is 1.0f, use the thickness instead
    MemoryHelper::WriteMemory<DWORD>(addr_CrosshairDot + 0x12, g_State.crosshairThicknessAddr);
    MemoryHelper::WriteMemory<DWORD>(addr_CrosshairDot + 0x3F, g_State.crosshairThicknessAddr);
    crosshairLockedDotAddr = addr_CrosshairLockedDot + 1;
    crosshairPreviewAddr = addr_CrosshairPreview + 4;
    g_State.pausedWidthAddr = addr_PausedWidth + 6;
    g_State.scoresPaddingAddr = addr_ScoresPadding + 2;
    gameDatabaseAddr = MemoryHelper::ReadMemory<DWORD>(addr_GameDatabase + 0xB);
	HUDTerminate = reinterpret_cast<decltype(HUDTerminate)>(addr_HUDTerminate);
	HUDWeaponListReset = reinterpret_cast<decltype(HUDWeaponListReset)>(addr_HUDWeaponListReset);
	HUDTimerInit = reinterpret_cast<decltype(HUDTimerInit)>(addr_HUDTimerInit);
	HUDCTFFlagInit = reinterpret_cast<decltype(HUDCTFFlagInit)>(addr_HUDCTFFlagInit);

	// Measures the texts of the radio box
	g_State.textureStringAddr = MemoryHelper::ReadMemory<int>(addr_GUIStringRenderString + 0x10);
	int pTextureString = MemoryHelper::ReadMemory<int>(g_State.textureStringAddr);

	if (pTextureString != 0)
	{
		int textureStringVtable = *(int*)pTextureString;

		if (!TextureStringCreate)
		{
			TextureStringCreate = reinterpret_cast<decltype(TextureStringCreate)>(*(int*)(textureStringVtable + 0x10));
			TextureStringGetStringExtents = reinterpret_cast<decltype(TextureStringGetStringExtents)>(*(int*)(textureStringVtable + 0x24));
		}

		TextureStringRelease = reinterpret_cast<decltype(TextureStringRelease)>(*(int*)(textureStringVtable + 0x3C));
		HookHelper::ApplyHook((void*)addr_HUDDialogueRender, &HUDDialogueRender_Hook, (LPVOID*)&HUDDialogueRender);
	}

	ApplyHUDNavMarkerScaling();
}

static void ApplySSAAScaleClientPatch()
{
	if (SSAAScale == 1.0f && !EchoPatchMenu) return;

	DWORD addr_Camera_UpdateRenderTarget = ScanModuleSignature(g_State.GameClient, "83 EC 08 56 8B F1 8B 0D ?? ?? ?? ?? 85 C9 0F 84 E7", "Camera_UpdateRenderTarget");

	if (addr_Camera_UpdateRenderTarget == 0) return;

	HookHelper::ApplyHook((void*)addr_Camera_UpdateRenderTarget, &Camera_UpdateRenderTarget_Hook, (LPVOID*)&Camera_UpdateRenderTarget);
	g_State.cameraRenderTargetOffset = MemoryHelper::ReadMemory<int>(addr_Camera_UpdateRenderTarget + 0x74);

	cameraRenderTargetCheckAddr = addr_Camera_UpdateRenderTarget + 0x32;
	memcpy(cameraRenderTargetCheck, (void*)cameraRenderTargetCheckAddr, sizeof(cameraRenderTargetCheck));
	cameraRenderTargetScale = 1.0f;
}

static void ApplyDisplayMenuClientPatch()
{
	if (!FPSLimitMenuOption && !DisplayModeMenuOption && !HUDScaling && !EchoPatchMenu) return;

	ScreenDisplayHook::InstallHook();
}

static void ApplyMenuPagesClientPatch()
{
	if (!SDLGamepadSupport && !EchoPatchMenu && !Expansions::IsMenuAvailable()) return;

	MenuPages::InstallHook();
}

static void ApplyEnableCustomMaxWeaponCapacityClientPatch()
{
    if (!EnableCustomMaxWeaponCapacity) return;

    DWORD addr_GetWeaponCapacity = ScanModuleSignature(g_State.GameClient, "CC 8B 41 48 8B 0D", "GetWeaponCapacity");
    DWORD addr_InitCommandsFirstWeapon = ScanModuleSignature(g_State.GameClient, "1E 00 00 00 AA 88 5C 24 ?? E8 ?? ?? ?? ?? 84 C0 0F 86", "InitCommandsFirstWeapon");
    DWORD addr_InitCommandsNextWeapon = ScanModuleSignature(g_State.GameClient, "89 7C 24 ?? E8 ?? ?? ?? ?? 38 44 24 ?? 0F 82 ?? FF FF FF", "InitCommandsNextWeapon");

    if (addr_InitCommandsFirstWeapon != 0 && addr_InitCommandsNextWeapon != 0)
    {
        MemoryHelper::MakeCALL(addr_InitCommandsFirstWeapon + 0x9, reinterpret_cast<uintptr_t>(&GetWeaponKeyCount_Hook));
        MemoryHelper::MakeCALL(addr_InitCommandsNextWeapon + 0x4, reinterpret_cast<uintptr_t>(&GetWeaponKeyCount_Hook));
    }

    if (addr_GetWeaponCapacity != 0)
    {
        HookHelper::ApplyHook((void*)(addr_GetWeaponCapacity + 0x1), &GetWeaponCapacity_Hook, (LPVOID*)&GetWeaponCapacity);
        g_State.appliedCustomMaxWeaponCapacity = true;
    }
}

static void ApplyHighResolutionReflectionsClientPatch()
{
    if (!HighResolutionReflections && !EchoPatchMenu) return;

    DWORD addr = ScanModuleSignature(g_State.GameClient, "56 8B F1 8A 46 40 84 C0 74 04 32 C0 5E C3 8B CE E8 ?? ?? ?? ?? 39 46 44 74 08 50 8B CE E8", "RenderTargetGroupFXUpdate");

    if (addr != 0)
    {
        HookHelper::ApplyHook((void*)MemoryHelper::ResolveRelativeAddress(addr, 0x1E), &RenderTargetGroupFXCreateRenderTarget_Hook, (LPVOID*)&RenderTargetGroupFXCreateRenderTarget);
        HookHelper::ApplyHook((void*)addr, &RenderTargetGroupFXUpdate_Hook, (LPVOID*)&RenderTargetGroupFXUpdate);
    }
}

static void ApplyFixWaterReflectionsClientPatch()
{
    if (!FixWaterReflections || g_State.CurrentFEARGame != FEARXP) return;

    DWORD addr_BindToMaterialParam = ScanModuleSignature(g_State.GameClient, "56 8B F1 8A 46 50 84 C0 74 04 B0 01 5E C3 8B 0D ?? ?? ?? ?? 8B 01 53 57 FF 90 ?? ?? ?? ?? 8B F8 8B 1F 8D 4E 70 FF 15", "RenderTargetFXBindToMaterialParam");
    DWORD addr_UnbindMaterialParam = ScanModuleSignature(g_State.GameClient, "53 8B D9 8A 43 50 84 C0 74 75", "RenderTargetFXUnbindMaterialParam");
    DWORD addr_UpdateRenderTarget = ScanModuleSignature(g_State.GameClient, "83 EC 38 56 8B F1 8B 0D ?? ?? ?? ?? 8B 01 FF 90 ?? ?? ?? ?? 8B 10 8B C8 FF 52 14 84 C0", "RenderTargetFXUpdateRenderTarget");
    DWORD addr_MirrorInitialSectorPos = ScanModuleSignature(g_State.GameClient, "8D 4C 24 3C 51 8D 8C 24 9C 00 00 00 51 8B C8 FF 52 40", "RenderTargetFXUpdateRenderTargetMirror");

    if (addr_BindToMaterialParam == 0 || addr_UnbindMaterialParam == 0 || addr_UpdateRenderTarget == 0 || addr_MirrorInitialSectorPos == 0)
        return;

    RenderTargetFXMaterialCStr = reinterpret_cast<decltype(RenderTargetFXMaterialCStr)>(MemoryHelper::ReadMemory<DWORD>(MemoryHelper::ReadMemory<DWORD>(addr_BindToMaterialParam + 0x27)));

    HookHelper::ApplyHook((void*)addr_BindToMaterialParam, &RenderTargetFXBindToMaterialParam_Hook, (LPVOID*)&RenderTargetFXBindToMaterialParam);
    HookHelper::ApplyHook((void*)addr_UnbindMaterialParam, &RenderTargetFXUnbindMaterialParam_Hook, (LPVOID*)&RenderTargetFXUnbindMaterialParam);
    HookHelper::ApplyHook((void*)addr_UpdateRenderTarget, &RenderTargetFXUpdateRenderTarget_Hook, (LPVOID*)&RenderTargetFXUpdateRenderTarget);
    MemoryHelper::MakeCALL(addr_MirrorInitialSectorPos, reinterpret_cast<uintptr_t>(&UpdateRenderTargetMirrorInitialSectorPos_Hook));
}

static void ApplyFixYear2038ClientPatch()
{
    if (!FixYear2038) return;

    DWORD addr_LoadScreenLocalTime = ScanModuleSignature(g_State.GameClient, "8B 84 24 2C 03 00 00 50 FF 15 ?? ?? ?? ?? 8B C8 33 DB 83 C4 04 3B CB", "LoadScreenLocalTime");
    DWORD addr_SaveScreenLocalTime = ScanModuleSignature(g_State.GameClient, "8D 54 24 24 52 FF 15 ?? ?? ?? ?? 8B C8 83 C4 04 3B CB", "SaveScreenLocalTime");

    if (addr_LoadScreenLocalTime == 0 || addr_SaveScreenLocalTime == 0)
        return;

    LocalTime = reinterpret_cast<decltype(LocalTime)>(MemoryHelper::ReadMemory<DWORD>(MemoryHelper::ReadMemory<DWORD>(addr_LoadScreenLocalTime + 0xA)));

    MemoryHelper::MakeCALL(addr_LoadScreenLocalTime + 0x8, reinterpret_cast<uintptr_t>(&SaveLocalTime));
    MemoryHelper::MakeNOP(addr_LoadScreenLocalTime + 0xD, 1);
    MemoryHelper::MakeCALL(addr_SaveScreenLocalTime + 0x5, reinterpret_cast<uintptr_t>(&SaveLocalTime));
    MemoryHelper::MakeNOP(addr_SaveScreenLocalTime + 0xA, 1);
}

static void ApplyAutoResolutionClientPatch()
{
    if (!AutoResolution) return;

    DWORD addr_AutoDetectPerformanceSettings = ScanModuleSignature(g_State.GameClient, "83 C4 10 83 F8 01 75 37", "AutoDetectPerformanceSettings", 2);
    DWORD addr_SetQueuedConsoleVariable = ScanModuleSignature(g_State.GameClient, "83 EC 10 56 8B F1 8B 46 ?? 8B 4E ?? 8D 54 24 18", "SetQueuedConsoleVariable");
    DWORD addr_SetOption = ScanModuleSignature(g_State.GameClient, "51 8B 44 24 14 85 C0 89 0C 24", "SetOption");

    if (addr_AutoDetectPerformanceSettings == 0 ||
        addr_SetQueuedConsoleVariable == 0 ||
        addr_SetOption == 0) {
        return;
    }

    HookHelper::ApplyHook((void*)addr_AutoDetectPerformanceSettings, &AutoDetectPerformanceSettings_Hook, (LPVOID*)&AutoDetectPerformanceSettings);
    HookHelper::ApplyHook((void*)addr_SetQueuedConsoleVariable, &SetQueuedConsoleVariable_Hook, (LPVOID*)&SetQueuedConsoleVariable);
    HookHelper::ApplyHook((void*)addr_SetOption, &SetOption_Hook, (LPVOID*)&SetOption);
}

static void ApplyFixKeyboardInputLanguageClientPatch()
{
    if (!FixKeyboardInputLanguage) return;

    DWORD addr_LoadUserProfile = ScanModuleSignature(g_State.GameClient, "53 8B 5C 24 08 84 DB 55 56 57 8B F9 74 5B", "LoadUserProfile");
    DWORD addr_RestoreDefaults = ScanModuleSignature(g_State.GameClient, "57 8B F9 8B 0D ?? ?? ?? ?? 8B 01 FF 50 4C 8B 10", "RestoreDefaults");
    DWORD addr_SetBinding = ScanModuleSignature(g_State.GameClient, "8A 44 24 08 84 C0 56 57 8B 7C 24 0C 8B F1 74 06 57 E8", "SetBinding");

    if (addr_LoadUserProfile == 0 ||
        addr_RestoreDefaults == 0 ||
        addr_SetBinding == 0) {
        return;
    }

    HookHelper::ApplyHook((void*)addr_SetBinding, &SetBinding_Hook, (LPVOID*)&SetBinding);
    HookHelper::ApplyHook((void*)addr_LoadUserProfile, &LoadUserProfile_Hook, (LPVOID*)&LoadUserProfile);
    HookHelper::ApplyHook((void*)addr_RestoreDefaults, &RestoreDefaults_Hook, (LPVOID*)&RestoreDefaults);
}

static void ApplyWeaponFixesClientPatch()
{
    if (!WeaponFixes) return;

    DWORD addr_AimMgrCtor = ScanModuleSignature(g_State.GameClient, "8B C1 C6 00 00 C6 40 01 01 C3", "AimMgrCtor");
    DWORD addr_UpdateWeaponModel = ScanModuleSignature(g_State.GameClient, "83 EC 44 56 8B F1 57 8B 7E 08 85 FF", "UpdateWeaponModel");
    DWORD addr_AnimationClearLock = ScanModuleSignature(g_State.GameClient, "E8 BB FF FF FF C7 41 34 FF FF FF FF C7 81 58 01", "AnimationClearLock");
    DWORD addr_SetAnimProp = ScanModuleSignature(g_State.GameClient, "8B 44 24 04 83 F8 FF 74 ?? 83 F8 12 7D ?? 8B 54 24 08 89 04", "SetAnimProp");
    DWORD addr_InitAnimations = ScanModuleSignature(g_State.GameClient, "6A 08 6A 7A 8B CF FF ?? 24 8B ?? 6A 08", "InitAnimations", 3);
    DWORD addr_NextWeapon = ScanModuleSignature(g_State.GameClient, "84 C0 0F 84 ?? 00 00 00 8B CE E8", "NextWeapon");
    DWORD addr_PreviousWeapon = ScanModuleSignature(g_State.GameClient, "8D BE ?? 57 00 00 8B CF E8 ?? ?? ?? ?? 84 C0 74 1F 8B CE E8", "PreviousWeapon");
    DWORD addr_kAP_ACT_Fire_Id = ScanModuleSignature(g_State.GameClient, "84 C0 75 1E 6A 00 68 ?? 00 00 00 6A 00 8B CF", "kAP_ACT_Fire_Id");
    DWORD addr_CanFireWeapon = ScanModuleSignature(g_State.GameClient, "8B 51 2C 32 C0 F6 C6 04 74", "CanFireWeapon");
    addr_NextWeapon = MemoryHelper::ResolveRelativeAddress(addr_NextWeapon, 0xB);
    addr_PreviousWeapon = MemoryHelper::ResolveRelativeAddress(addr_PreviousWeapon, 0x14);

    if (addr_AimMgrCtor == 0 ||
        addr_UpdateWeaponModel == 0 ||
        addr_AnimationClearLock == 0 ||
        addr_SetAnimProp == 0 ||
        addr_InitAnimations == 0 ||
        addr_NextWeapon == 0 ||
        addr_PreviousWeapon == 0 ||
        addr_kAP_ACT_Fire_Id == 0 ||
        addr_CanFireWeapon == 0) {
        return;
    }

    HookHelper::ApplyHook((void*)addr_AimMgrCtor, &AimMgrCtor_Hook, (LPVOID*)&AimMgrCtor);
    HookHelper::ApplyHook((void*)addr_UpdateWeaponModel, &UpdateWeaponModel_Hook, (LPVOID*)&UpdateWeaponModel);
    HookHelper::ApplyHook((void*)addr_SetAnimProp, &SetAnimProp_Hook, (LPVOID*)&SetAnimProp);
    HookHelper::ApplyHook((void*)addr_InitAnimations, &InitAnimations_Hook, (LPVOID*)&InitAnimations);
    DWORD slotCallOffset = g_State.IsExpansion() ? 0x43 : 0x3F;
    MemoryHelper::MakeCALL(addr_NextWeapon + slotCallOffset, reinterpret_cast<uintptr_t>(&GetNextWeaponSlot));
    MemoryHelper::MakeCALL(addr_PreviousWeapon + slotCallOffset, reinterpret_cast<uintptr_t>(&GetPreviousWeaponSlot));
    HookHelper::ApplyHook((void*)addr_CanFireWeapon, &CanFireWeapon_Hook, (LPVOID*)&CanFireWeapon);
	AnimationClearLock = reinterpret_cast<decltype(AnimationClearLock)>(addr_AnimationClearLock);
    g_State.kAP_ACT_Fire_Id = MemoryHelper::ReadMemory<int>(addr_kAP_ACT_Fire_Id + 0x7);

    if (g_State.CurrentFEARGame == FEARMP) return;

    DWORD addr_ClientWeaponMgrUpdate = ScanModuleSignature(g_State.GameClient, "56 8B F1 8B 4E 0C 85 C9 57 BF 01 00 00 00 74 ?? 8B 01 57 FF 90 ?? 00 00 00 50 6A 0E E8 ?? ?? ?? ?? 8B C8 E8", "ClientWeaponMgrUpdate");
    DWORD addr_ClientWeaponSetVisible = ScanModuleSignature(g_State.GameClient, "56 8B F1 8B 46 1C 85 C0 75 0E 8B 86 D4 00 00 00 85 C0 0F 84 ?? ?? ?? ?? 8A 86 23 02 00 00 84 C0 53 8B 5C 24 0C 88 9E 24 02 00 00", "ClientWeaponSetVisible");
    DWORD addr_PlaySelectAnimation = ScanModuleSignature(g_State.GameClient, "51 56 57 8B F1 E8 ?? ?? ?? ?? 8B F8 8A 87 ?? ?? 00 00 84 C0 0F 84 ?? ?? 00 00 8B CF E8 ?? ?? ?? ?? 6A 00 50 8B CF E8 ?? ?? ?? ?? 3D ?? ?? 00 00 74", "PlaySelectAnimation");
    DWORD addr_HUDWeaponListUpdate = ScanModuleSignature(g_State.GameClient, "51 A1 ?? ?? ?? ?? 53 8B 58 1C 85 DB 55 8B E9 75 09 8B 0D ?? ?? ?? ?? 8B 59 28 39 9D E0 01 00 00", "HUDWeaponListUpdate");

    if (addr_ClientWeaponMgrUpdate == 0 || addr_ClientWeaponSetVisible == 0 || addr_PlaySelectAnimation == 0 || addr_HUDWeaponListUpdate == 0)
        return;

    PlayerBodyMgrInstance = reinterpret_cast<decltype(PlayerBodyMgrInstance)>(MemoryHelper::ResolveRelativeAddress(addr_PlaySelectAnimation, 0x6));
    GetWeaponContext = reinterpret_cast<decltype(GetWeaponContext)>(MemoryHelper::ResolveRelativeAddress(addr_PlaySelectAnimation, 0x1D));
    GetCurrentAnimProp = reinterpret_cast<decltype(GetCurrentAnimProp)>(MemoryHelper::ResolveRelativeAddress(addr_PlaySelectAnimation, 0x27));
    kAP_ACT_Select_Id = MemoryHelper::ReadMemory<int>(addr_PlaySelectAnimation + 0x2C);
    getAnimationPropertyOffset = MemoryHelper::ReadMemory<DWORD>(addr_ClientWeaponMgrUpdate + 0x15);
    HUDWeaponSelect = reinterpret_cast<decltype(HUDWeaponSelect)>(MemoryHelper::ResolveRelativeAddress(addr_HUDWeaponListUpdate, 0x89));
    HookHelper::ApplyHook((void*)addr_ClientWeaponMgrUpdate, &ClientWeaponMgrUpdate_Hook, (LPVOID*)&ClientWeaponMgrUpdate);
    HookHelper::ApplyHook((void*)addr_ClientWeaponSetVisible, &ClientWeaponSetVisible_Hook, (LPVOID*)&ClientWeaponSetVisible);
    HookHelper::ApplyHook((void*)addr_HUDWeaponListUpdate, &HUDWeaponListUpdate_Hook, (LPVOID*)&HUDWeaponListUpdate);
}

static void ApplyEffectFixesClientPatch()
{
    if (!EffectFixes) return;

    DWORD addr_SpecialFXNotifyUpdate = ScanModuleSignature(g_State.GameClient, "8B 46 0C 85 C0 74 3F 8B 4E 10 51 8B 0D ?? ?? ?? ?? 50 81 C1 ?? ?? 00 00 E8 ?? ?? ?? ?? 8B 7E 18 3B 7E 1C", "SpecialFXNotifyUpdate");
    DWORD addr_SpecialEffectNotify = ScanModuleSignature(g_State.GameClient, "53 8B 5C 24 08 85 DB 56 57 8B F9 74 12 8B 0D ?? ?? ?? ?? 8B 01 6A 01 6A 01 6A 03 53 FF 50 10", "SpecialEffectNotify");

    if (addr_SpecialFXNotifyUpdate == 0 ||
        addr_SpecialEffectNotify == 0)
        return;

    // Dispatch through 'CGameClientShell::SpecialEffectNotify' instead of 'CSFXMgr::HandleSFXMsg'
    MemoryHelper::MakeNOP(addr_SpecialFXNotifyUpdate + 0x12, 6);
    MemoryHelper::MakeCALL(addr_SpecialFXNotifyUpdate + 0x18, addr_SpecialEffectNotify);
}

static void ApplySoundFixesClientPatch()
{
    if (!SoundFixes) return;

    DWORD addr_CollisionActorHandleCollision = ScanModuleSignature(g_State.GameClient, "D9 44 03 50 D8 1F DF E0 F6 C4 05 7A 07", "CollisionActorHandleCollision");

    if (addr_CollisionActorHandleCollision == 0)
        return;

    addr_CollisionActorHandleCollision -= 0x40;
    CollisionResponseIsDone = reinterpret_cast<decltype(CollisionResponseIsDone)>(MemoryHelper::ResolveRelativeAddress(addr_CollisionActorHandleCollision, 0x34));
    CollisionResponseInit = reinterpret_cast<decltype(CollisionResponseInit)>(MemoryHelper::ResolveRelativeAddress(addr_CollisionActorHandleCollision, 0x82));
    MemoryHelper::MakeJMP(addr_CollisionActorHandleCollision, reinterpret_cast<uintptr_t>(&CollisionActorHandleCollision_Hook));
}

static void ApplyExitWorldHook()
{
	if (!CrashFixes && !ExpansionsMenu) return;

	if (g_State.CurrentFEARGame == FEARMP) return;

	DWORD addr_TermClientFXMgr = ScanModuleSignature(g_State.GameClient, "53 56 57 8B F9 8B 77 24 8D 5F 20 3B F3 74 13 90 8B 46 08 8B 76 04 50 8B CF E8 ?? ?? ?? ?? 3B F3 75 EE 8B 77 2C", "TermClientFXMgr");
	DWORD addr_ShutdownWorldFX = ScanModuleSignature(g_State.GameClient, "8D 8E ?? ?? 00 00 E8 ?? ?? ?? ?? 8D 8E ?? ?? 00 00 E8 ?? ?? ?? ?? 8B 8E ?? ?? 00 00 8B 01 3B C1 89 44 24 0C 5F 74 1D 8B 48 14 E8", "ShutdownWorldFX");

	if (addr_TermClientFXMgr != 0 && addr_ShutdownWorldFX != 0)
	{
		TermClientFXMgr = reinterpret_cast<decltype(TermClientFXMgr)>(addr_TermClientFXMgr);
		simulationTimeFXMgrOffset = MemoryHelper::ReadMemory<DWORD>(addr_ShutdownWorldFX + 0x2);
		realTimeFXMgrOffset = MemoryHelper::ReadMemory<DWORD>(addr_ShutdownWorldFX + 0xD);
		MemoryHelper::MakeCALL(addr_ShutdownWorldFX + 0x2A, addr_TermClientFXMgr);
		HookHelper::ApplyHook((void*)(addr_ShutdownWorldFX - 0x9B), &OnExitWorld_Hook, (LPVOID*)&OnExitWorld);
	}
}

static void ApplyCrashFixesClientPatch()
{
	if (!CrashFixes) return;

	if (g_State.CurrentFEARGame == FEARMP) return;

	DWORD addr_HandleSaveGameMsgAbort = ScanModuleSignature(g_State.GameClient, "84 DB 5B 75 62 84 C0 74 16 8B 0D", "HandleSaveGameMsgAbort");
	DWORD addr_LoadStringByID = ScanModuleSignature(g_State.GameClient, "8B 0D ?? ?? ?? ?? 85 C9 74 27 8B 15 ?? ?? ?? ?? 85 D2 74 1D 8B 44 24 04 85 C0 74 0F 80 38 00 74 0A 56 8B 31 50 52 FF 56 1C 5E C3", "LoadStringByID");

	if (addr_HandleSaveGameMsgAbort != 0 && addr_LoadStringByID != 0)
	{
		LoadStringByID = reinterpret_cast<decltype(LoadStringByID)>(addr_LoadStringByID);
		InterfaceMgrLoadFailed = reinterpret_cast<decltype(InterfaceMgrLoadFailed)>(MemoryHelper::ResolveRelativeAddress(addr_HandleSaveGameMsgAbort, 0x16));
		MemoryHelper::MakeCALL(addr_HandleSaveGameMsgAbort + 0x15, reinterpret_cast<uintptr_t>(&InterfaceMgrLoadFailed_Hook));
	}

	// The switch only exists in Perseus Mandate
	if (g_State.CurrentFEARGame == FEARXP2)
	{
		DWORD addr_GetRendererData = ScanModuleSignature(g_State.GameClient, "8D 95 E0 01 00 00 51 6A 01 52 E8 ?? ?? ?? ?? 8B 8D D8 01 00 00", "GetRendererData");

		if (addr_GetRendererData != 0)
		{
			GetRendererData = reinterpret_cast<decltype(GetRendererData)>(MemoryHelper::ResolveRelativeAddress(addr_GetRendererData, 0xB));
			MemoryHelper::MakeCALL(addr_GetRendererData + 0xA, reinterpret_cast<uintptr_t>(&GetRendererData_Hook));
		}
	}
}

static void ApplyFixAspectRatioBlurClientPatch()
{
	if (!FixAspectRatioBlur) return;

	DWORD addr_HUDDamageDirScaleChanged = ScanModuleSignature(g_State.GameClient, "83 EC 30 56 8B F1 8B 86 C4 01 00 00 DB 86 C4 01 00 00 85 C0 57 7D 06", "HUDDamageDirScaleChanged");
	DWORD addr_GetCameraModifier = ScanModuleSignature(g_State.GameClient, "83 EC 40 53 8B 5C 24 50 33 C0 55 56 8B 74 24 54", "GetCameraModifier");

	if (addr_HUDDamageDirScaleChanged == 0 ||
		addr_GetCameraModifier == 0) {
		return;
	}

	screenResMgrAddr = MemoryHelper::ReadMemory<DWORD>(addr_HUDDamageDirScaleChanged + 0x1F);
	HookHelper::ApplyHook((void*)addr_HUDDamageDirScaleChanged, &HUDDamageDirScaleChanged_Hook, (LPVOID*)&HUDDamageDirScaleChanged);
	HookHelper::ApplyHook((void*)addr_GetCameraModifier, &GetCameraModifier_Hook, (LPVOID*)&GetCameraModifier);
}

static void ApplyFixCameraPitchSnapClientPatch()
{
	if (!FixCameraPitchSnap && CustomFOV == 0.0f && !EchoPatchMenu) return;

	DWORD addr_ClampPitch = ScanModuleSignature(g_State.GameClient, "8B ?? 24 3C 8B ?? 24 40 8B ?? 24 08 ?? ?? ?? E8 ?? ?? ?? ?? D9 5C 24 14", "ClampPitch");
	DWORD addr_ApplyLocalRotationOffset = ScanModuleSignature(g_State.GameClient, "DA E9 DF E0 F6 C4 44 7A 24 D9 ?? 04 D9", "ApplyLocalRotationOffset", 2);
	DWORD addr_SmoothPitchTimer = ScanModuleSignature(g_State.GameClient, "8D B5 C0 01 00 00 0F 84 ?? ?? ?? ?? 8A 46 18 84 C0 74 05 DD 46 10 EB 08 8D 4E 1C E8", "SmoothPitchTimer");
	DWORD addr_TimerIsTimedOut = ScanModuleSignature(g_State.GameClient, "8D BE 58 04 00 00 8B CF E8 ?? ?? ?? ?? 84 C0 74 18 C6 86 80 04 00 00 00", "TimerIsTimedOut");

	if (addr_ClampPitch == 0 ||
		addr_ApplyLocalRotationOffset == 0 ||
		addr_SmoothPitchTimer == 0 ||
		addr_TimerIsTimedOut == 0) {
		return;
	}

	TimerIsTimedOut = reinterpret_cast<decltype(TimerIsTimedOut)>(MemoryHelper::ResolveRelativeAddress(addr_TimerIsTimedOut, 0x9));
	GetTimerAccumulatedS = reinterpret_cast<decltype(GetTimerAccumulatedS)>(MemoryHelper::ResolveRelativeAddress(addr_SmoothPitchTimer, 0x1C));
	CalcLocalRotationOffset = reinterpret_cast<decltype(CalcLocalRotationOffset)>(MemoryHelper::ResolveRelativeAddress(addr_ApplyLocalRotationOffset, 0x89));
	MemoryHelper::MakeCALL(addr_ClampPitch + 0xF, reinterpret_cast<uintptr_t>(&ClampPitch_Hook));
}

static void ApplyCustomFOVClientPatch()
{
	if (CustomFOV == 0.0f && !EchoPatchMenu && !WeaponFixes) return;

	// Set by 'ApplyCustomFOV', the exe is patched before the client
	if (!SetObjectTransforms) return;

	DWORD addr_InitHeadBobNodeControl = ScanModuleSignature(g_State.GameClient, "51 56 57 8B F1 E8 ?? ?? ?? ?? 8B 78 10 85 FF 74 49 8B 0D", "InitHeadBobNodeControl");
	DWORD addr_UpdateWeaponModel = ScanModuleSignature(g_State.GameClient, "83 EC 44 56 8B F1 57 8B 7E 08 85 FF 0F 84 ?? ?? ?? ?? 8B 0D ?? ?? ?? ?? 53 E8", "UpdateWeaponModel");
	DWORD addr_ClientFXMgrEnumerateObjects = ScanModuleSignature(g_State.GameClient, "51 8B 44 24 08 85 C0 74 48 53 8B 59 24 83 C1 20 3B D9 89 4C 24 04 74 38 55 8B 6C 24 14 56 57 90 8B 43 08 8B 70 08", "ClientFXMgrEnumerateObjects");
	DWORD addr_SimulationFXMgr = ScanModuleSignature(g_State.GameClient, "0F 84 86 00 00 00 8B 0D ?? ?? ?? ?? 50 81 C1 ?? ?? ?? ?? E8 ?? ?? ?? ?? EB 72", "SimulationFXMgr");
	DWORD addr_UpdateRotation = ScanModuleSignature(g_State.GameClient, "83 EC 54 A1 ?? ?? ?? ?? 8B 40 28 55 56 8B F1 57 8D 48 1C 51", "UpdateRotation");
	DWORD addr_WorldRender = ScanModuleSignature(g_State.GameClient, "FF 50 ?? A1 ?? ?? ?? ?? 83 C4 0C 8D 4C 24 ?? 51 8D 54 24 ?? 40 52 8B CD A3", "WorldRender");
	DWORD addr_SlideKick = ScanModuleSignature(g_State.GameClient, "68 ?? ?? 00 00 6A ?? E8 ?? ?? ?? ?? 8B C8 E8 ?? ?? ?? ?? 8A D8 8A 44 24 ?? 84 C0 74 ?? 84 DB 75 ?? 8A 86 ?? ?? 00 00 84 C0", "SlideKick");
	DWORD addr_GetBreachTransform = ScanModuleSignature(g_State.GameClient, "8A 81 ?? ?? 00 00 84 C0 74 0B 81 C1 ?? 00 00 00 E9 ?? ?? ?? ?? 83 C1 10 E9", "GetBreachTransform");
	DWORD addr_UpdateDuck = ScanModuleSignature(g_State.GameClient, "8B 48 14 8A 41 30 33 DB 3A C3 0F 85 ?? ?? ?? ?? E8 ?? ?? ?? ?? 39 18", "UpdateDuck");
	DWORD addr_CalcFirePos = ScanModuleSignature(g_State.GameClient, "83 EC 1C 8B 44 24 24 56 8B F1 8B 08 8B 50 04 8B 40 08 89 44 24 0C 8A 86 ?? ?? 00 00 84 C0 89 4C 24 04 89 54 24 08 74", "CalcFirePos");

	if (addr_InitHeadBobNodeControl == 0 ||
		addr_UpdateWeaponModel == 0 ||
		addr_ClientFXMgrEnumerateObjects == 0 ||
		addr_SimulationFXMgr == 0 ||
		addr_UpdateRotation == 0 ||
		addr_WorldRender == 0 ||
		addr_SlideKick == 0 ||
		addr_GetBreachTransform == 0 ||
		addr_UpdateDuck == 0 ||
		addr_CalcFirePos == 0) {
		return;
	}

	LadderMgrInstance = reinterpret_cast<decltype(LadderMgrInstance)>(MemoryHelper::ResolveRelativeAddress(addr_UpdateDuck, 0x11));
	PlayerBodyMgrInstance = reinterpret_cast<decltype(PlayerBodyMgrInstance)>(MemoryHelper::ResolveRelativeAddress(addr_InitHeadBobNodeControl, 0x6));
	GetCurrentClientWeapon = reinterpret_cast<decltype(GetCurrentClientWeapon)>(MemoryHelper::ResolveRelativeAddress(addr_UpdateWeaponModel, 0x1A));
	ClientFXMgrEnumerateObjects = reinterpret_cast<decltype(ClientFXMgrEnumerateObjects)>(addr_ClientFXMgrEnumerateObjects);
	PlayerBodyMgrIsLocked = reinterpret_cast<decltype(PlayerBodyMgrIsLocked)>(MemoryHelper::ResolveRelativeAddress(addr_SlideKick, 0xF));
	g_State.clientWeaponMgrAddr = MemoryHelper::ReadMemory<DWORD>(addr_UpdateWeaponModel + 0x14);
	g_State.playerMgrAddr = MemoryHelper::ReadMemory<DWORD>(addr_UpdateRotation + 0x4);
	simulationFXMgr = MemoryHelper::ReadMemory<int>(MemoryHelper::ReadMemory<int>(addr_SimulationFXMgr + 0x8)) + MemoryHelper::ReadMemory<int>(addr_SimulationFXMgr + 0xF);
	slideKickProp = MemoryHelper::ReadMemory<int>(addr_SlideKick + 0x1);
	slideKickGroup = MemoryHelper::ReadMemory<uint8_t>(addr_SlideKick + 0x6);
	localClientFiredOffset = MemoryHelper::ReadMemory<DWORD>(addr_CalcFirePos + 0x18);

	renderCountAddr = MemoryHelper::ReadMemory<DWORD>(addr_WorldRender + 0x4);

	if (CustomFOV == 0.0f && !EchoPatchMenu) return;

	HookHelper::ApplyHook((void*)addr_GetBreachTransform, &GetBreachTransform_Hook, (LPVOID*)&GetBreachTransform);
	HookHelper::ApplyHook((void*)addr_CalcFirePos, &CalcFirePos_Hook, (LPVOID*)&CalcFirePos);
}

static void ApplyUnifyWeaponCameraPositionClientPatch()
{
	if (!UnifyWeaponCameraPosition) return;

	if (g_State.CurrentFEARGame == FEARMP) return;

	DWORD addr_GetTargetSocketPosRot = ScanModuleSignature(g_State.GameClient, "83 EC 40 A1 ?? ?? ?? ?? 56 57 8B F9 C7 44 24 08 FF FF FF FF 83 78 30 01 75 0A 8B B7 E8 00 00 00 85 F6 75 ?? 83 BF 14 01 00 00 05", "GetTargetSocketPosRot");
	DWORD addr_HandleWeaponChanged = ScanModuleSignature(g_State.GameClient, "51 53 56 57 8B F9 E8 ?? ?? ?? ?? 8B C8 E8 ?? ?? ?? ?? 33 DB 88 5F ?? 8B 0D ?? ?? ?? ?? 8B 01 68 00 00 01 00 FF 50 10", "HandleWeaponChanged");
	DWORD addr_InitHeadBobNodeControl = ScanModuleSignature(g_State.GameClient, "51 56 57 8B F1 E8 ?? ?? ?? ?? 8B 78 10 85 FF 74 49 8B 0D", "InitHeadBobNodeControl");
	DWORD addr_UpdateWeaponModel = ScanModuleSignature(g_State.GameClient, "83 EC 44 56 8B F1 57 8B 7E 08 85 FF 0F 84 ?? ?? ?? ?? 8B 0D ?? ?? ?? ?? 53 E8", "UpdateWeaponModel");

	if (addr_GetTargetSocketPosRot == 0 ||
		addr_HandleWeaponChanged == 0 ||
		addr_InitHeadBobNodeControl == 0 ||
		addr_UpdateWeaponModel == 0) {
		return;
	}

	GetCurrentClientWeapon = reinterpret_cast<decltype(GetCurrentClientWeapon)>(MemoryHelper::ResolveRelativeAddress(addr_UpdateWeaponModel, 0x1A));
	g_State.clientWeaponMgrAddr = MemoryHelper::ReadMemory<DWORD>(addr_UpdateWeaponModel + 0x14);
	g_State.playerMgrAddr = MemoryHelper::ReadMemory<DWORD>(addr_GetTargetSocketPosRot + 0x4);
	weaponCameraLTDatabaseAddr = MemoryHelper::ReadMemory<DWORD>(addr_HandleWeaponChanged + 0x61);
	HookHelper::ApplyHook((void*)addr_GetTargetSocketPosRot, &GetTargetSocketPosRot_Hook, (LPVOID*)&GetTargetSocketPosRot);
	HookHelper::ApplyHook((void*)addr_HandleWeaponChanged, &HandleWeaponChanged_Hook, (LPVOID*)&HandleWeaponChanged);

	// AddNodeControlFn of the torso node pushes HeadBobNodeControl
	HookHelper::ApplyHook((void*)MemoryHelper::ReadMemory<DWORD>(addr_InitHeadBobNodeControl + 0x41), &HeadBobNodeControl_Hook, (LPVOID*)&HeadBobNodeControl);
}

static void ApplyMissionStatisticsClientPatch()
{
	if (!MissionStatistics && !EchoPatchMenu) return;

	if (g_State.CurrentFEARGame == FEARMP) return;

	DWORD addr_WorldExists = ScanModuleSignature(g_State.GameClient, "6A 01 68 BA 00 00 00 E8 ?? ?? ?? ?? 83 C4 08 57 8D 4E 34 FF 15 ?? ?? ?? ?? 8B F8 85 FF 74 ?? 80 3F 00 74 ?? 57 8B CE E8", "MissionStatistics_WorldExists");
	DWORD addr_ClearMissionInfo = ScanModuleSignature(g_State.GameClient, "56 8B F1 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 83 C8 FF 89 46 04 89 46 08 89 46 2C 89 46 30", "MissionStatistics_ClearMissionInfo");
	DWORD addr_LoadStringByID = ScanModuleSignature(g_State.GameClient, "8B 0D ?? ?? ?? ?? 85 C9 74 27 8B 15 ?? ?? ?? ?? 85 D2 74 1D 8B 44 24 04 85 C0 74 0F 80 38 00 74 0A 56 8B 31 50 52 FF 56 1C 5E C3", "MissionStatistics_LoadStringByID");
	DWORD addr_HUDBarRender = ScanModuleSignature(g_State.GameClient, "8B 86 C4 05 00 00 8D 8E C4 05 00 00 FF 50 10 8D 8E B0 06 00 00 E8", "MissionStatistics_HUDBarRender");
	DWORD addr_ScreenPostloadHelpRender = ScanModuleSignature(g_State.GameClient, "8B ?? 98 03 00 00 8D 8E 98 03 00 00 FF ?? 10 8B ?? 84 04 00 00 8D 8E 84 04 00 00 FF ?? 10 8A 86 3C 07 00 00 84 C0 74 0F", "MissionStatistics_ScreenPostloadHelpRender");
	DWORD addr_GUIStringRenderString = ScanModuleSignature(g_State.GameClient, "56 8B F1 8B 46 28 85 C0 74 ?? 8B 74 24 1C 8B 0D", "GUIStringRenderString");

	if (addr_WorldExists == 0 ||
		addr_ClearMissionInfo == 0 ||
		addr_LoadStringByID == 0 ||
		addr_HUDBarRender == 0 ||
		addr_ScreenPostloadHelpRender == 0 ||
		addr_GUIStringRenderString == 0) {
		return;
	}

	g_State.textureStringAddr = MemoryHelper::ReadMemory<int>(addr_GUIStringRenderString + 0x10);
	g_State.drawPrimAddr = MemoryHelper::ReadMemory<int>(addr_GUIStringRenderString + 0x34);
	int pTextureString = MemoryHelper::ReadMemory<int>(g_State.textureStringAddr);

	if (pTextureString == 0)
		return;

	int textureStringVtable = *(int*)pTextureString;

	if (!TextureStringCreate)
	{
		TextureStringCreate = reinterpret_cast<decltype(TextureStringCreate)>(*(int*)(textureStringVtable + 0x10));
	}

	if (!TextureStringRender)
	{
		TextureStringRecreate = reinterpret_cast<decltype(TextureStringRecreate)>(*(int*)(textureStringVtable + 0x1C));
		TextureStringSetupTextRendering = reinterpret_cast<decltype(TextureStringSetupTextRendering)>(*(int*)(textureStringVtable + 0x44));
		TextureStringRender = reinterpret_cast<decltype(TextureStringRender)>(*(int*)(textureStringVtable + 0x48));
	}

	playerStatsAddr = MemoryHelper::ReadMemory<DWORD>(addr_ClearMissionInfo + 0x5);
	LoadStringByID = reinterpret_cast<decltype(LoadStringByID)>(addr_LoadStringByID);
	WorldExists = reinterpret_cast<decltype(WorldExists)>(MemoryHelper::ResolveRelativeAddress(addr_WorldExists, 0x28));
	HUDBarRender = reinterpret_cast<decltype(HUDBarRender)>(MemoryHelper::ResolveRelativeAddress(addr_HUDBarRender, 0x16));
	MemoryHelper::MakeCALL(addr_WorldExists + 0x27, reinterpret_cast<uintptr_t>(&WorldExists_Hook));
	MemoryHelper::MakeCALL(addr_HUDBarRender + 0x15, reinterpret_cast<uintptr_t>(&HUDBarRender_Hook));

	// 'm_Help.Render()' -> 'mov ecx, esi' and a call, esi = 'CScreenPostload'
	MemoryHelper::WriteMemory<uint16_t>(addr_ScreenPostloadHelpRender + 0xF, 0xCE8B);
	MemoryHelper::MakeCALL(addr_ScreenPostloadHelpRender + 0x11, reinterpret_cast<uintptr_t>(&ScreenPostloadHelpRender_Hook));
	MemoryHelper::MakeNOP(addr_ScreenPostloadHelpRender + 0x16, 8);
}

static void ApplyPlayerAnimationFixesClientPatch()
{
	if (!PlayerAnimationFixes) return;

	if (g_State.CurrentFEARGame == FEARMP) return;

	DWORD addr_AnimationUpdate = ScanModuleSignature(g_State.GameClient, "55 8B EC 83 E4 F8 81 EC ?? ?? 00 00 53 55 56 57 8B F1 E8 ?? ?? ?? ?? 8D 8C 24 ?? ?? 00 00 E8 ?? ?? ?? ?? 8A 46 2C 84 C0", "AnimationUpdate");
	DWORD addr_UpdateNormalMotion = ScanModuleSignature(g_State.GameClient, "83 EC 0C 56 8B F1 8B 0D ?? ?? ?? ?? 8D 54 24 04 52 8B 56 10", "UpdateNormalMotion");
	DWORD addr_JumpFallAnimProp = ScanModuleSignature(g_State.GameClient, "84 C0 6A 01 75 04 6A ?? EB 02 6A ?? 6A ?? E8 ?? ?? ?? ?? 8B C8 E8", "JumpFallAnimProp");
	DWORD addr_SetWeaponModelAnimation = ScanModuleSignature(g_State.GameClient, "53 8B 5C 24 08 85 DB 56 8B F1 0F 84 ?? ?? ?? ?? 80 3B 00 0F 84 ?? ?? ?? ?? 8B 46 1C 85 C0", "SetWeaponModelAnimation");

	if (addr_AnimationUpdate == 0 || addr_UpdateNormalMotion == 0 || addr_JumpFallAnimProp == 0 || addr_SetWeaponModelAnimation == 0)
		return;

	PlayerBodyMgrInstance = reinterpret_cast<decltype(PlayerBodyMgrInstance)>(MemoryHelper::ResolveRelativeAddress(addr_JumpFallAnimProp, 0xF));
	PlayerBodyMgrSetAnimProp = reinterpret_cast<decltype(PlayerBodyMgrSetAnimProp)>(MemoryHelper::ResolveRelativeAddress(addr_JumpFallAnimProp, 0x16));
	kAP_MOV_Fall_Id = MemoryHelper::ReadMemory<uint8_t>(addr_JumpFallAnimProp + 0x7);

	// Return of its call of 'UpdateOnGround', Perseus Mandate checks one more value before it
	normalMotionOnGroundReturn = addr_UpdateNormalMotion + (g_State.CurrentFEARGame == FEARXP2 ? 0x71 : 0x61);
	HookHelper::ApplyHook((void*)addr_AnimationUpdate, &AnimationUpdate_Hook, (LPVOID*)&AnimationUpdate);
	HookHelper::ApplyHook((void*)addr_SetWeaponModelAnimation, &SetWeaponModelAnimation_Hook, (LPVOID*)&SetWeaponModelAnimation);

	// The expansions start a slide kick only up to 0.8 rad down, below it the weapon melee plays until crouching eases the view up
	if (!g_State.IsExpansion()) return;

	DWORD addr_SlideKickPitch = ScanModuleSignature(g_State.GameClient, "F6 C4 41 75 02 32 DB 6A 0E E8", "SlideKickPitch");

	if (addr_SlideKickPitch == 0)
		return;

	MemoryHelper::WriteMemory<uint8_t>(addr_SlideKickPitch + 0x3, 0xEB);
}

static void ApplyConsoleEnabledClientPatch()
{
	if (!ConsoleEnabled) return;

	DWORD addr = ScanModuleSignature(g_State.GameClient, "E8 ?? ?? ?? ?? 8A 4C 24 04 88 48 4C C2 04 00 CC", "SetInputState");
	DWORD addr_ClearAllCommands = ScanModuleSignature(g_State.GameClient, "51 56 8B F1 8B 56 38 8B 4E 40 33 C0 85 D2 C6 44 24 07 01", "ClearAllCommands");
	DWORD addr_PauseGame = ScanModuleSignature(g_State.GameClient, "E8 ?? ?? ?? ?? 8A 4C 24 0C 84 DB 0F 94 C2 88 48 4C", "PauseGameInputState");

	if (addr != 0)
	{
		if (addr_ClearAllCommands != 0)
		{
			GetBindMgr = reinterpret_cast<decltype(GetBindMgr)>(MemoryHelper::ResolveRelativeAddress(addr, 0x1));
			BindMgrClearAllCommands = reinterpret_cast<decltype(BindMgrClearAllCommands)>(addr_ClearAllCommands);
		}

		HookHelper::ApplyHook((void*)addr, &SetInputState_Hook, (LPVOID*)&SetInputState);
		Console::SetStateCallback(&OnConsoleStateChanged);

		if (addr_PauseGame != 0)
		{
			// Replaces the inlined copy of 'SetInputState' with a call, push [esp + 0xC] is its argument
			MemoryHelper::WriteMemory<DWORD>(addr_PauseGame, 0x0C2474FF);
			MemoryHelper::MakeCALL(addr_PauseGame + 0x4, addr);
			MemoryHelper::MakeNOP(addr_PauseGame + 0xE, 3);
		}
	}
}

static void ApplyDebugToolsClientPatch()
{
	if (!ConsoleEnabled) return;

	DWORD addr_PlayerCamera = ScanModuleSignature(g_State.GameClient, "A1 ?? ?? ?? ?? D9 44 24 20 8B 48 28 8B 40 28 83 C1 10", "DebugTools_PlayerCamera");
	DWORD addr_UpdateRenderLevel = ScanModuleSignature(g_State.GameClient, "A0 ?? ?? ?? ?? 84 C0 56 8B F1 74 09 8B 06 6A 00 FF 50", "DebugTools_UpdateRenderLevel");
	DWORD addr_MarkFXName = ScanModuleSignature(g_State.GameClient, "8B 0D ?? ?? ?? ?? 68 ?? ?? ?? ?? 56 68 ?? ?? ?? ?? 57 E8 ?? ?? ?? ?? 85 C0 74 ?? 80 38 00 74 ?? 8B 8C 24", "DebugTools_MarkFXName");
	DWORD addr_Perturb = ScanModuleSignature(g_State.GameClient, "8B CE E8 ?? ?? ?? ?? D9 5C 24 08 8B CE E8 ?? ?? ?? ?? D9 5C 24 10 8B CE E8 ?? ?? ?? ?? D9 5C 24 14 D9 44 24 08 8B 44 24 08 D8 5C 24 10 89 46 04", "DebugTools_Perturb");
	DWORD addr_WorldRender = ScanModuleSignature(g_State.GameClient, "FF 50 ?? A1 ?? ?? ?? ?? 83 C4 0C 8D 4C 24 ?? 51 8D 54 24 ?? 40 52 8B CD A3", "DebugTools_WorldRender");

	if (addr_PlayerCamera != 0)
	{
		DebugTools::playerMgrAddr = MemoryHelper::ReadMemory<DWORD>(addr_PlayerCamera + 0x1);
	}

	if (addr_WorldRender != 0)
	{
		DebugTools::cameraFovMember = MemoryHelper::ReadMemory<uint8_t>(addr_WorldRender + 0x2);
		DebugTools::renderCountAddr = MemoryHelper::ReadMemory<DWORD>(addr_WorldRender + 0x4);
	}

	if (addr_UpdateRenderLevel != 0)
	{
		DebugTools::screenShotModeFlag = reinterpret_cast<uint8_t*>(MemoryHelper::ReadMemory<DWORD>(addr_UpdateRenderLevel + 0x1));
		HookHelper::ApplyHook((void*)addr_UpdateRenderLevel, &UpdateRenderLevel_Hook, (LPVOID*)&UpdateRenderLevel);
	}

	if (addr_MarkFXName != 0)
	{
		GetMarkFXName = reinterpret_cast<decltype(GetMarkFXName)>(MemoryHelper::ResolveRelativeAddress(addr_MarkFXName, 0x13));
		MemoryHelper::MakeCALL(addr_MarkFXName + 0x12, reinterpret_cast<uintptr_t>(&GetMarkFXName_Hook));
	}

	if (addr_Perturb != 0)
	{
		CalculateMovementPerturb = reinterpret_cast<decltype(CalculateMovementPerturb)>(MemoryHelper::ResolveRelativeAddress(addr_Perturb, 0x3));
		CalculateFiringPerturb = reinterpret_cast<decltype(CalculateFiringPerturb)>(MemoryHelper::ResolveRelativeAddress(addr_Perturb, 0xE));
		CalculateTurningPerturb = reinterpret_cast<decltype(CalculateTurningPerturb)>(MemoryHelper::ResolveRelativeAddress(addr_Perturb, 0x19));
		MemoryHelper::MakeCALL(addr_Perturb + 0x2, reinterpret_cast<uintptr_t>(&CalculateMovementPerturb_Hook));
		MemoryHelper::MakeCALL(addr_Perturb + 0xD, reinterpret_cast<uintptr_t>(&CalculateFiringPerturb_Hook));
		MemoryHelper::MakeCALL(addr_Perturb + 0x18, reinterpret_cast<uintptr_t>(&CalculateTurningPerturb_Hook));
	}

	static bool isRegistered = false;
	if (!isRegistered)
	{
		isRegistered = true;
		Console::AddUpdateCallback(&DebugTools::Update);
		Console::AddOverlay(&DebugTools::IsLineViewActive, &DebugTools::RenderLineView);
		Console::AddOverlay(&DebugTools::IsPerturbPanelActive, &DebugTools::RenderPerturbPanel);
	}
}

static void ApplyClientFXHook()
{
	if (!HighFPSFixes && !SDLGamepadSupport && !FixTranslucentRendering && !FixZFighting && !SavePersistentWorldState && !EffectFixes && !CrashFixes) return;

    DWORD addr = ScanModuleSignature(g_State.GameClient, "83 EC 20 56 57 8B F1 E8 ?? ?? ?? ?? 8A 44 24 30", "LoadFxDll");

    if (addr != 0)
    {
        HookHelper::ApplyHook((void*)addr, &LoadFxDll_Hook, (LPVOID*)&LoadFxDll);
    }
}

static void ApplyDisableHipFireAccuracyPenaltyClientPatch()
{
    if (!DisableHipFireAccuracyPenalty && !EchoPatchMenu) return;

    DWORD addr = ScanModuleSignature(g_State.GameClient, "83 EC ?? A1 ?? ?? ?? ?? 8B 40 28 56 57 6A 00 8B F1", "DisableHipFireAccuracyPenalty");

    if (addr != 0)
    {
        HookHelper::ApplyHook((void*)addr, &AccuracyMgrUpdate_Hook, (LPVOID*)&AccuracyMgrUpdate);
    }
}

static void ApplyScreenDimsHook()
{
	if (!HUDScaling && !SDLGamepadSupport && SSAAScale == 1.0f && !EchoPatchMenu) return;

	DWORD addr_HUDWeaponListUpdateTriggerNames = ScanModuleSignature(g_State.GameClient, "56 32 DB 89 44 24 0C BE 1E 00 00 00", "HUDWeaponListUpdateTriggerNames");
	DWORD addr_HUDGrenadeListUpdateTriggerNames = ScanModuleSignature(g_State.GameClient, "56 32 DB 89 44 24 0C BE 28 00 00 00", "HUDGrenadeListUpdateTriggerNames");
	DWORD addr_HUDWeaponListInit = ScanModuleSignature(g_State.GameClient, "51 53 55 57 8B F9 8B 07 FF 50 20 8B 0D", "HUDWeaponListInit");
	DWORD addr_HUDGrenadeListInit = ScanModuleSignature(g_State.GameClient, "83 EC 08 53 55 57 8B F9 8B 07 FF 50 20 8B 0D", "HUDGrenadeListInit");
	DWORD addr_ScreenDimsChanged = ScanModuleSignature(g_State.GameClient, "A1 ?? ?? ?? ?? 81 EC 98 00 00 00 85 C0 56 8B F1", "ScreenDimsChanged");
	DWORD addr_SliderSetSliderPos = ScanModuleSignature(g_State.GameClient, "56 8B F1 8B 4C 24 08 8B 86 7C 01 00 00 3B C8 89 8E 80 01 00 00", "SliderSetSliderPos");

	if (addr_HUDWeaponListUpdateTriggerNames == 0 ||
		addr_HUDGrenadeListUpdateTriggerNames == 0 ||
		addr_HUDWeaponListInit == 0 ||
		addr_HUDGrenadeListInit == 0 ||
		addr_ScreenDimsChanged == 0 ||
		addr_SliderSetSliderPos == 0) {
		return;
	}

	HUDWeaponListUpdateTriggerNames = reinterpret_cast<decltype(HUDWeaponListUpdateTriggerNames)>(addr_HUDWeaponListUpdateTriggerNames - 0x10);
	HUDGrenadeListUpdateTriggerNames = reinterpret_cast<decltype(HUDGrenadeListUpdateTriggerNames)>(addr_HUDGrenadeListUpdateTriggerNames - 0x10);
	HookHelper::ApplyHook((void*)addr_HUDWeaponListInit, &HUDWeaponListInit_Hook, (LPVOID*)&HUDWeaponListInit);
	HookHelper::ApplyHook((void*)addr_HUDGrenadeListInit, &HUDGrenadeListInit_Hook, (LPVOID*)&HUDGrenadeListInit);
	HookHelper::ApplyHook((void*)addr_ScreenDimsChanged, &ScreenDimsChanged_Hook, (LPVOID*)&ScreenDimsChanged);
	HookHelper::ApplyHook((void*)addr_SliderSetSliderPos, &SliderSetSliderPos_Hook, (LPVOID*)&SliderSetSliderPos);
}

static void ApplyEnterWorldHook()
{
    if (!WeaponFixes && !EnableCustomMaxWeaponCapacity && !SavePersistentWorldState) return;

    DWORD addr_OnEnterWorld = ScanModuleSignature(g_State.GameClient, "8B F1 E8 ?? ?? ?? ?? DD 05 ?? ?? ?? ?? 8B 96", "OnEnterWorld", 1);

    if (addr_OnEnterWorld != 0)
    {
        HookHelper::ApplyHook((void*)addr_OnEnterWorld, &OnEnterWorld_Hook, (LPVOID*)&OnEnterWorld);
    }
}

static void ApplyWindowProcHook()
{
	if (!SDLGamepadSupport && !ConsoleEnabled && !DisplayModeMenuOption && !KeepRendererOnFocusLoss && !WindowStylePerMode) return;

	DWORD addr_HookedWindowProc = ScanModuleSignature(g_State.GameClient, "56 8B 74 24 0C 81 FE 03 02 00 00 57 8B 7C 24 14", "HookedWindowProc");
	DWORD addr_ChangeState = ScanModuleSignature(g_State.GameClient, "8B 44 24 0C 53 8B 5C 24 0C 57 8B 7E 08", "ChangeState");
	DWORD addr_MessageBoxOffset = ScanModuleSignature(g_State.GameClient, "8B 0D ?? ?? ?? ?? 50 68 ?? ?? ?? ?? 81 C1 ?? ?? ?? ?? C7 44 24 ?? 01 00 00 00 C7 44 24 ?? ?? ?? ?? ?? 89 74 24 ?? E8", "MessageBoxOffset");

	if (addr_HookedWindowProc == 0 ||
		addr_ChangeState == 0 ||
		addr_MessageBoxOffset == 0) {
		return;
	}

	messageBoxOffset = MemoryHelper::ReadMemory<int>(addr_MessageBoxOffset + 0xE);

	HookHelper::ApplyHook((void*)addr_HookedWindowProc, &HookedWindowProc_Hook, (LPVOID*)&HookedWindowProc);
	HookHelper::ApplyHook((void*)(addr_ChangeState - 0x13), &ChangeState_Hook, (LPVOID*)&ChangeState);
}

static void ApplyMenuStringsHook()
{
	if (!SDLGamepadSupport && !FPSLimitMenuOption && !EchoPatchMenu && !DisplayModeMenuOption && !Expansions::IsMenuAvailable()) return;

	DWORD addr_DEditLoadModule = ScanModuleSignature(g_State.GameClient, "83 C4 04 84 C0 75 17 8B 4C 24 04", "DEditLoadModule");

	if (addr_DEditLoadModule != 0)
	{
		HookHelper::ApplyHook((void*)(addr_DEditLoadModule - 0xA), &DEditLoadModule_Hook, (LPVOID*)&DEditLoadModule);
	}
}

static void ApplyLocalRotationHook()
{
	if (!SDLGamepadSupport && !FixCameraPitchSnap && CustomFOV == 0.0f && !EchoPatchMenu) return;

	DWORD addr_ApplyLocalRotationOffset = ScanModuleSignature(g_State.GameClient, "DA E9 DF E0 F6 C4 44 7A 24 D9 ?? 04 D9", "ApplyLocalRotationOffset", 2);

	if (addr_ApplyLocalRotationOffset != 0)
	{
		HookHelper::ApplyHook((void*)addr_ApplyLocalRotationOffset, &ApplyLocalRotationOffset_Hook, (LPVOID*)&ApplyLocalRotationOffset);
	}
}

static void ApplyOnGroundHook()
{
	if (!HighFPSFixes && !PlayerAnimationFixes) return;

	DWORD addr_UpdateOnGround = ScanModuleSignature(g_State.GameClient, "83 EC 3C 53 55 56 57 8B F1", "UpdateOnGround");

	if (addr_UpdateOnGround != 0)
	{
		HookHelper::ApplyHook((void*)addr_UpdateOnGround, &UpdateOnGround_Hook, (LPVOID*)&UpdateOnGround);
	}
}

void ResetClientState()
{
	g_State.inputMgr = 0;
	g_State.pBindMgr = 0;
	g_State.pUseCursor = 0;
	g_State.pCurrentType = 0;
	g_State.pIsMsgBoxVisible = nullptr;
	g_State.pAimMgr = nullptr;
	g_State.CHUDWeaponList = 0;
	g_State.CHUDGrenadeList = 0;
	g_State.CPlayerInventory = 0;
	g_State.ssaaRenderTarget = 0;
	g_State.interfaceResMgrAddr = 0;
	g_State.isPlaying = false;
	g_State.isPauseMenuOpen = false;
	g_State.isInLevel = false;
	g_State.isClientSlowMoTracked = false;
	g_State.hasButtonGlyphs = false;
	g_State.appliedCustomMaxWeaponCapacity = false;
	g_State.loadedSaveFilePath.clear();

	layoutValues.clear();
	dialogueTextFits[0] = dialogueTextFits[1] = {};
	updateHUD = false;
	CHUDMgr = 0;
	CHUDPaused = 0;
	CHUDNavMarkerMgr = 0;

	glyphStrings.clear();
	glyphTexture = 0;
	isGlyphTextureCreated = false;
	menuPromptsString = 0;
	isMenuPromptsVisible = false;
	userProfile = 0;
	bindMgr = 0;

	stringDatabase = 0;
	statisticsStrings[0] = statisticsStrings[1] = 0;
	isStatisticsPending = false;
	isStatisticsVisible = false;

	pUpperAnimationContext = 0;
	hiddenWeapon = 0;
	trackedBody = 0;
	unlockedContexts.clear();
	waveUpdateAccumulators.clear();
	materialRenderTargets.clear();
	highResolutionRenderTargetGroups.clear();
	persistentFXInfos.clear();
	persistentShatterInfos.clear();
	persistentDecalMaterials.clear();

	ScreenDisplayHook::s_screenDisplay = nullptr;
	ScreenDisplayHook::s_fpsLimitCycle = nullptr;
	ScreenDisplayHook::s_displayModeCycle = nullptr;
	ScreenDisplayHook::s_isScreenFocused = false;
	ScreenDisplayHook::CScreenDisplay_OnFocus = nullptr;
	ScreenHelper::s_isInitialized = false;
	MenuPages::s_optionsScreenId = -1;
	MenuPages::CScreenOptions_OnCommand = nullptr;
	MenuPages::CScreenMain_OnCommand = nullptr;
	for (MenuPages::MenuPage& page : MenuPages::s_pages)
	{
		page.screen = nullptr;
		page.gameVtable = nullptr;
	}

	for (MenuOptions::Option& option : MenuOptions::s_options)
	{
		option.control = nullptr;
	}

	DebugTools::isInstalled = false;
	DebugTools::isScreenShotMode = false;
	DebugTools::isNoclip = false;
	DebugTools::hudMgr = 0;
	DebugTools::accuracyMgr = 0;
	DebugTools::checkedCamera = 0;
}

void ApplyClientPatch()
{
	HookHelper::BeginBatch(true);
	ApplyHighFPSFixesClientPatch();
	ApplyMouseAimMultiplierClientPatch();
	ApplyDisableXPWidescreenFilteringClientPatch();
	ApplySkipSplashScreenClientPatch();
	ApplySkipIntroClientPatch();
	ApplyEnablePersistentWorldStateClientPatch();
	ApplySavePersistentWorldStateClientPatch();
	ApplyInfiniteFlashlightClientPatch();
	ApplySDLGamepadSupportClientPatch();
	ApplyHUDScalingClientPatch();
	ApplySSAAScaleClientPatch();
	ApplyDisplayMenuClientPatch();
	ApplyMenuPagesClientPatch();
	ApplyEnableCustomMaxWeaponCapacityClientPatch();
	ApplyHighResolutionReflectionsClientPatch();
	ApplyFixWaterReflectionsClientPatch();
	ApplyFixYear2038ClientPatch();
	ApplyAutoResolutionClientPatch();
	ApplyFixKeyboardInputLanguageClientPatch();
	ApplyWeaponFixesClientPatch();
	ApplyEffectFixesClientPatch();
	ApplySoundFixesClientPatch();
	ApplyExitWorldHook();
	ApplyCrashFixesClientPatch();
	ApplyFixAspectRatioBlurClientPatch();
	ApplyFixCameraPitchSnapClientPatch();
	ApplyCustomFOVClientPatch();
	ApplyUnifyWeaponCameraPositionClientPatch();
	ApplyMissionStatisticsClientPatch();
	ApplyPlayerAnimationFixesClientPatch();
	ApplyConsoleEnabledClientPatch();
	ApplyDebugToolsClientPatch();
	ApplyClientFXHook();
	ApplyDisableHipFireAccuracyPenaltyClientPatch();
	ApplyScreenDimsHook();
	ApplyEnterWorldHook();
	ApplyWindowProcHook();
	ApplyMenuStringsHook();
	ApplyLocalRotationHook();
	ApplyOnGroundHook();
	HookHelper::EndBatch();
	ShowMissingSignatures("GameClient.dll");
}
