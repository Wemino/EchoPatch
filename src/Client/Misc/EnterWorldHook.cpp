#pragma once

#include "../../Globals.cpp"
#include "../Client.cpp"
#include "../Graphics/SavePersistentWorldState.cpp"
#include "../../Server/Server.hpp"

// =====================================================================
//  EnableCustomMaxWeaponCapacity & WeaponFixes & SavePersistentWorldState
// =====================================================================

static void __fastcall OnEnterWorld_Hook(int thisPtr, int)
{
	OnEnterWorld(thisPtr);

	// Restore the persistent world state of the loaded save
	if (SavePersistentWorldState)
	{
		RestorePersistentWorldState();
	}

	// Set the flag to allow aiming (can be 0 if loading a save during a cutscene)
	if (WeaponFixes && g_State.pAimMgr != 0)
	{
		g_State.isEnteringWorld = true;
		g_State.pAimMgr[1] = 1;
	}

	// Update the weapon capacity
	if (EnableCustomMaxWeaponCapacity && g_State.CurrentFEARGame != FEARMP && SetWeaponCapacityServer && g_State.CPlayerInventory)
	{
		SetWeaponCapacityServer(g_State.CPlayerInventory, MaxWeaponCapacity);
	}
}
