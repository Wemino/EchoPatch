#pragma once

#include "../../Globals.cpp"
#include "../Client.cpp"
#include "../../Controller/Controller.hpp"

static int turretPrevDamageState = 0;
static int slowMoStateOffset = 0;
static int slowMoPlayerOffset = 0;
static DWORD interfaceMgrAddr = 0;
static int playerStatsOffset = 0;
static uint16_t healthReceived = 0;
static bool isDoingMeleeAttack = false;
static ULONGLONG fallDamageTime = 0;
static ULONGLONG slowMoCommandTime = 0;

struct WeaponRumble
{
	const char* ammo;
	uint16_t lowFreq;
	uint16_t highFreq;
	uint32_t duration;
	int priority;
};

static constexpr WeaponRumble WEAPON_RUMBLES[] =
{
	{ "Frag",                    15000, 5000,  100, 2 },
	{ "Proximity",               15000, 5000,  100, 2 },
	{ "Remote Charge",           15000, 5000,  100, 2 },
	{ "DeployableTurretGrenade", 15000, 5000,  100, 2 },
	{ "SMG",                     18000, 25000, 70,  3 },
	{ "Laser",                   10000, 30000, 80,  3 },
	{ "AssaultRifle",            30000, 20000, 80,  3 },
	{ "Rifle",                   45000, 25000, 100, 3 },
	{ "AdvancedRifle",           45000, 25000, 100, 3 },
	{ "Pistol",                  35000, 35000, 110, 3 },
	{ "NailGun",                 40000, 50000, 110, 3 },
	{ "Minigun",                 40000, 45000, 110, 3 },
	{ "Turret_Ceiling",          40000, 45000, 110, 3 },
	{ "Plasma",                  55000, 55000, 220, 3 },
	{ "ChainLightningGun",       55000, 55000, 220, 3 },
	{ "Shotgun",                 45000, 45000, 250, 3 },
	{ "Missile",                 50000, 50000, 250, 3 },
	{ "GrenadeLauncher",         60000, 60000, 250, 3 },
	{ "Cannon",                  60000, 60000, 250, 3 },
};

// Share of the low and high frequency motor for each damage sector, counterclockwise
static constexpr float SECTOR_RUMBLES[12][2] =
{
	{ 0.0f, 1.0f }, // Right
	{ 0.1f, 1.0f },
	{ 0.6f, 0.6f },
	{ 0.6f, 0.6f }, // Front
	{ 0.6f, 0.6f },
	{ 1.0f, 0.1f },
	{ 1.0f, 0.0f }, // Left
	{ 1.0f, 0.1f },
	{ 0.8f, 0.2f },
	{ 0.8f, 0.2f }, // Back
	{ 0.8f, 0.2f },
	{ 0.1f, 1.0f },
};

// Low frequency, high frequency and duration for the damage states 1 to 4
static constexpr uint16_t TURRET_RUMBLES[4][3] =
{
	{ 58000, 48000, 600 },
	{ 62000, 52000, 650 },
	{ 65000, 65000, 700 },
	{ 65535, 65535, 2000 },
};

// ===============
// RumbleEnabled
// ===============

static void __fastcall CClientWeaponFire_Hook(DWORD* thisPtr, int)
{
	const char** pAmmo = reinterpret_cast<const char**>(thisPtr[106]);
	const char* ammo = RumbleEnabled && pAmmo && *pAmmo ? *pAmmo : "";

	isDoingMeleeAttack = strncmp(ammo, "Melee_", 6) == 0;
	g_State.isUsingRemoteDetonator = strcmp(ammo, "Remote Detonator") == 0;

	for (const WeaponRumble& rumble : WEAPON_RUMBLES)
	{
		if (strcmp(ammo, rumble.ammo) == 0)
		{
			SetGamepadRumble(rumble.lowFreq, rumble.highFreq, rumble.duration, rumble.priority);
		}
	}

	CClientWeaponFire(thisPtr);
}

static unsigned int __fastcall UpdateHealth_Hook(DWORD* thisPtr, int, unsigned int newHealth)
{
	// Before the clamp to the maximum
	healthReceived = static_cast<uint16_t>(newHealth);

	return UpdateHealth(thisPtr, newHealth);
}

static void __fastcall HandleMsgPlayerDamage_Hook(DWORD* thisPtr, int, int* a2)
{
	if (!RumbleEnabled)
	{
		HandleMsgPlayerDamage(thisPtr, a2);
		return;
	}

	auto isDeadHealth = [](uint16_t health) { return health == 0 || health == SHRT_MAX; };
	bool wasPlayerDead = isDeadHealth(healthReceived);

	float damageBefore[12];
	float* damageArray = (float*)((BYTE*)thisPtr + 428);
	memcpy(damageBefore, damageArray, sizeof(damageBefore));
	memset(damageArray, 0, sizeof(damageBefore));

	// CPlayerStats::m_nHealth and CPlayerStats::m_nArmor
	const DWORD* playerStats = reinterpret_cast<DWORD*>(MemoryHelper::ReadMemory<int>(interfaceMgrAddr) + playerStatsOffset);
	uint16_t healthBefore = static_cast<uint16_t>(playerStats[1]);
	uint16_t armorBefore = static_cast<uint16_t>(playerStats[2]);

	HandleMsgPlayerDamage(thisPtr, a2);

	uint16_t healthAfter = static_cast<uint16_t>(playerStats[1]);
	uint16_t armorAfter = static_cast<uint16_t>(playerStats[2]);

	float maxDamage = 0.0f;
	int damageSector = -1;

	for (int i = 0; i < 12; i++)
	{
		if (damageArray[i] > maxDamage)
		{
			maxDamage = damageArray[i];
			damageSector = i;
		}

		damageArray[i] = std::min(damageBefore[i] + damageArray[i], 1.0f);
	}

	if (fallDamageTime != 0)
	{
		bool isFallDamage = GetTickCount64() - fallDamageTime < 1000;
		fallDamageTime = 0;

		if (isFallDamage)
			return;
	}

	bool playerDied = !wasPlayerDead && isDeadHealth(healthReceived);

	uint16_t healthLost = 0;
	uint16_t armorLost = 0;

	if (!playerDied && healthBefore > healthAfter)
		healthLost = healthBefore - healthAfter;

	if (armorBefore > armorAfter)
		armorLost = armorBefore - armorAfter;

	uint16_t totalLost = healthLost + armorLost;

	if (totalLost == 0 && !playerDied)
		return;

	float damageScale;
	uint32_t duration;

	if (playerDied)
	{
		damageScale = 1.0f;
		duration = 400;
	}
	else
	{
		damageScale = static_cast<float>(totalLost) / 50.0f;
		if (damageScale > 1.0f) damageScale = 1.0f;
		if (damageScale < 0.15f) damageScale = 0.15f;
		duration = static_cast<uint32_t>(80 + damageScale * 170);
	}

	float healthPenalty = (healthLost > 0 || playerDied) ? 1.2f : 1.0f;

	uint32_t rawIntensity = static_cast<uint32_t>((25000 + damageScale * 40000) * healthPenalty);

	bool isRightSide = (damageSector == 0 || damageSector == 1 || damageSector == 11);
	if (isRightSide)
		rawIntensity = static_cast<uint32_t>(rawIntensity * 1.3f);

	if (rawIntensity > 65535) rawIntensity = 65535;
	uint16_t baseIntensity = static_cast<uint16_t>(rawIntensity);

	uint16_t lowFreq = baseIntensity;
	uint16_t highFreq = baseIntensity;

	if (damageSector >= 0)
	{
		lowFreq = static_cast<uint16_t>(baseIntensity * SECTOR_RUMBLES[damageSector][0]);
		highFreq = static_cast<uint16_t>(baseIntensity * SECTOR_RUMBLES[damageSector][1]);
	}

	SetGamepadRumble(lowFreq, highFreq, duration, playerDied ? 6 : 5);
}

static void __fastcall CHUDMgr_StartFlicker_Hook(DWORD* thisPtr, int, float fDuration)
{
	CHUDMgr_StartFlicker(thisPtr, fDuration);

	uint32_t durationMs;

	if (fDuration <= 0.0f)
	{
		durationMs = 1000;
	}
	else
	{
		durationMs = static_cast<uint32_t>(fDuration * 1000.0f);
	}

	SetGamepadRumble(0, 8000, durationMs, 1);
}

static bool __cdecl CClientWeapon_WeaponPath_OnImpactCB_Hook(DWORD* rImpactData, int a2)
{
	if (isDoingMeleeAttack && *rImpactData)
	{
		SetGamepadRumble(52000, 42000, 120, 3);
		isDoingMeleeAttack = false;
	}

	return CClientWeapon_WeaponPath_OnImpactCB(rImpactData, a2);
}

static void __fastcall HandleFallLand_Hook(DWORD* thisPtr, int, float fDistFell, int surfaceType)
{
	HandleFallLand(thisPtr, fDistFell, surfaceType);

	if (!RumbleEnabled || fDistFell < 275.0f)
		return;

	int liquidState = *(int*)((char*)thisPtr + 192);
	if (liquidState > 0 && liquidState <= 3)
		return;

	uint16_t lowFreq, highFreq;
	uint32_t duration;
	int priority;

	if (fDistFell < 500.0f)
	{
		float t = (fDistFell - 275.0f) / 225.0f;
		lowFreq = static_cast<uint16_t>(2000 + t * 3000);
		highFreq = 0;
		duration = static_cast<uint32_t>(60 + t * 40);
		priority = 4;
	}
	else
	{
		// 500+: Damage territory
		float t = (fDistFell - 500.0f) / 900.0f;
		if (t > 1.0f) t = 1.0f;

		float scaled = t * t;

		lowFreq = static_cast<uint16_t>(25000 + scaled * 40535);
		highFreq = static_cast<uint16_t>(15000 + scaled * 50535);
		duration = static_cast<uint32_t>(250 + scaled * 350);
		priority = 5;
		fallDamageTime = GetTickCount64();
	}

	SetGamepadRumble(lowFreq, highFreq, duration, priority);
}

void __fastcall CTurretFX_SetDamageState_Hook(DWORD* thisPtr, int)
{
	uint32_t newDamageState = *(uint32_t*)((char*)thisPtr + 124);

	CTurretFX_SetDamageState(thisPtr);

	if (!RumbleEnabled || !g_State.isOperatingTurret)
		return;

	if (newDamageState > turretPrevDamageState)
	{
		const uint16_t* rumble = TURRET_RUMBLES[newDamageState <= 4 ? newDamageState - 1 : 0];
		SetGamepadRumble(rumble[0], rumble[1], rumble[2], 6);
	}
	else
	{
		SetGamepadRumble(12000, 8000, 120, 3);
	}

	turretPrevDamageState = newDamageState;
}

static bool __fastcall OnCommandOn_Hook(int thisPtr, int, int command)
{
	// COMMAND_ID_SLOWMO
	if (command == 106)
		slowMoCommandTime = GetTickCount64();

	return ClientShellOnCommandOn(thisPtr, command);
}

// The server answers within a few frames, scripted slowmo and the one ended by a cutscene or a level change have no command
static bool IsSlowMoToggledByPlayer()
{
	bool isToggled = slowMoCommandTime != 0 && GetTickCount64() - slowMoCommandTime < 3000;
	slowMoCommandTime = 0;
	return isToggled;
}

static void __fastcall EnterSlowMo_Hook(int thisPtr, int, int hSlowMoRecord, bool bTransition, double fSlowMoPeriod, bool bPlayer)
{
	EnterSlowMo(thisPtr, hSlowMoRecord, bTransition, fSlowMoPeriod, bPlayer);

	if (RumbleEnabled && hSlowMoRecord && bPlayer && IsSlowMoToggledByPlayer())
		SetGamepadRumble(40000, 10000, 350, 2);
}

static void __fastcall ExitingSlowMo_Hook(int thisPtr, int)
{
	// Entering or in slowmo
	bool isInSlowMo = *(uint32_t*)(thisPtr + slowMoStateOffset) <= 1;

	bool isPlayerSlowMo = *(bool*)(thisPtr + slowMoPlayerOffset);

	ExitingSlowMo(thisPtr);

	if (RumbleEnabled && isInSlowMo && isPlayerSlowMo && IsSlowMoToggledByPlayer())
		SetGamepadRumble(12000, 20000, 200, 2);
}
