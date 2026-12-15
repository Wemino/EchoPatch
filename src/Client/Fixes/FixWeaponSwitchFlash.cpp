#pragma once

#include "../../Globals.cpp"

// ====================
// FixWeaponSwitchFlash
// ====================

// CClientWeaponMgr: current weapon. CClientWeapon: state, visible. CPlayerBodyMgr: enabled
static constexpr int ClientWeaponMgr_CurrentWeapon = 0x0C;
static constexpr int ClientWeapon_State = 0x1E8;
static constexpr int ClientWeapon_Visible = 0x224;
static constexpr int PlayerBodyMgr_Enabled = 0x59E;
static constexpr int WeaponState_Select = 8;
static constexpr int AnimPropGroup_Action = 0;
static constexpr int AnimPropGroup_Weapon = 14;

// The engine applies the select animation to the pose the frame after the body asks for it
static constexpr int kSelectUpdates = 2;
static constexpr DWORD kMaxHiddenMs = 1000;

int(__thiscall* ClientWeaponMgrUpdate)(int, const void*, const void*) = nullptr;
void(__thiscall* ClientWeaponSetVisible)(int, bool, bool) = nullptr;
int(__cdecl* PlayerBodyMgrInstance)() = nullptr;
int(__thiscall* GetWeaponContext)(int) = nullptr;
int(__thiscall* GetCurrentAnimProp)(int, int, int) = nullptr;
static DWORD weaponAnimPropSlot = 0;
static int animPropSelect = 0;

static int hiddenWeapon = 0;
static bool hiddenShadow = true;
static int selectUpdates = 0;
static DWORD hiddenTime = 0;

// CustomFOV hides the arms too
static bool IsWeaponSwitchHidden()
{
	return hiddenWeapon != 0;
}

// The body is playing this weapon's select animation, or has no animation to wait for
static bool IsBodySelecting(int weapon)
{
	int body = PlayerBodyMgrInstance();
	if (!*reinterpret_cast<bool*>(body + PlayerBodyMgr_Enabled))
		return true;

	// The old weapon's draw is a select animation too, so the weapon has to match
	int context = GetWeaponContext(body);
	if (GetCurrentAnimProp(body, context, AnimPropGroup_Action) != animPropSelect)
		return false;

	int weaponProp = reinterpret_cast<int(__thiscall*)(int)>((*reinterpret_cast<DWORD**>(weapon))[weaponAnimPropSlot / 4])(weapon);
	return GetCurrentAnimProp(body, context, AnimPropGroup_Weapon) == weaponProp;
}

static void RevealWeapon()
{
	int weapon = hiddenWeapon;
	hiddenWeapon = 0;
	ClientWeaponSetVisible(weapon, *reinterpret_cast<bool*>(weapon + ClientWeapon_Visible), hiddenShadow);
}

// On a fast switch the new weapon is drawn in the old weapon's pose for two frames, so it's hidden until the body plays
// its select animation
static int __fastcall ClientWeaponMgrUpdate_Hook(int thisPtr, int, const void* rotation, const void* position)
{
	int state = ClientWeaponMgrUpdate(thisPtr, rotation, position);
	int weapon = *reinterpret_cast<int*>(thisPtr + ClientWeaponMgr_CurrentWeapon);

	if (hiddenWeapon)
	{
		bool isSelecting = weapon == hiddenWeapon && *reinterpret_cast<int*>(weapon + ClientWeapon_State) == WeaponState_Select;
		selectUpdates = isSelecting && IsBodySelecting(weapon) ? selectUpdates + 1 : 0;

		// Switched away, the game deactivated it
		if (weapon != hiddenWeapon)
			hiddenWeapon = 0;
		else if (!isSelecting || selectUpdates >= kSelectUpdates || GetTickCount() - hiddenTime > kMaxHiddenMs)
			RevealWeapon();
	}

	if (!hiddenWeapon && weapon && *reinterpret_cast<int*>(weapon + ClientWeapon_State) == WeaponState_Select &&
		*reinterpret_cast<bool*>(weapon + ClientWeapon_Visible) && !IsBodySelecting(weapon))
	{
		// Like CClientWeapon::SetDisable, keeping 'm_bVisible'
		ClientWeaponSetVisible(weapon, false, true);
		*reinterpret_cast<bool*>(weapon + ClientWeapon_Visible) = true;
		hiddenWeapon = weapon;
		hiddenShadow = true;
		selectUpdates = 0;
		hiddenTime = GetTickCount();
	}

	return state;
}

// Applied when shown
static void __fastcall ClientWeaponSetVisible_Hook(int thisPtr, int, bool bVis, bool bShadow)
{
	if (thisPtr == hiddenWeapon)
	{
		*reinterpret_cast<bool*>(thisPtr + ClientWeapon_Visible) = bVis;
		hiddenShadow = bShadow;
		return;
	}

	ClientWeaponSetVisible(thisPtr, bVis, bShadow);
}
