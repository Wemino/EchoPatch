#pragma once

#include "../../Globals.cpp"
#include "../Client.cpp"
#include "../../Core/EngineInterface.cpp"

static int actionAnimationThreshold = 0;
static int pUpperAnimationContext = 0;
static bool fireAnimationInterceptionDisabled = false;
static bool isFireHeldFromTurret = false;
static DWORD getAnimationPropertyOffset = 0;
static int kAP_ACT_Select_Id = 0;
static int hiddenWeapon = 0;
static bool hiddenShadow = false;
static int selectUpdates = 0;
static ULONGLONG hiddenTime = 0;

// CClientWeapon::m_eState, CClientWeapon::m_bVisible
static constexpr int WeaponStateOffset = 0x1E8;
static constexpr int WeaponVisibleOffset = 0x224;

// W_SELECT, kAPG_Action, kAPG_Weapon
static constexpr int WeaponStateSelect = 8;
static constexpr int AnimPropGroupAction = 0;
static constexpr int AnimPropGroupWeapon = 14;

// The engine poses the body with a new animation one update after it is set
static constexpr int SELECT_UPDATES = 2;
static constexpr ULONGLONG MAX_HIDDEN_TIME = 1000;

// ======================
// WeaponFixes
// ======================

static BYTE* __fastcall AimMgrCtor_Hook(BYTE* thisPtr, int)
{
	g_State.pAimMgr = thisPtr;
	return AimMgrCtor(thisPtr);
}

static void __fastcall UpdateWeaponModel_Hook(DWORD* thisPtr, int)
{
	if (g_State.isEnteringWorld)
	{
		// Set 'm_dwLastWeaponContextAnim' to -1 to force an update of the weapon model
		thisPtr[11] = -1;
		g_State.isEnteringWorld = false;
	}

	UpdateWeaponModel(thisPtr);
}

static void __fastcall SetAnimProp_Hook(DWORD* thisPtr, int, int eAnimPropGroup, int eAnimProp)
{
	// Skip if not an action
	if (fireAnimationInterceptionDisabled || eAnimPropGroup != 0)
	{
		SetAnimProp(thisPtr, eAnimPropGroup, eAnimProp);
		return;
	}

	actionAnimationThreshold++;

	// For the first 10 action animations after loading a map
	if (actionAnimationThreshold <= 10)
	{
		// Check if the fire animation is playing
		if (eAnimProp == g_State.kAP_ACT_Fire_Id && pUpperAnimationContext != 0)
		{
			// Unblock the player
			AnimationClearLock(pUpperAnimationContext);
			fireAnimationInterceptionDisabled = true;
		}
	}
	else
	{
		fireAnimationInterceptionDisabled = true;
	}

	SetAnimProp(thisPtr, eAnimPropGroup, eAnimProp);
}

static bool __fastcall InitAnimations_Hook(DWORD* thisPtr, int)
{
	actionAnimationThreshold = 0;
	fireAnimationInterceptionDisabled = false;
	bool res = InitAnimations(thisPtr);
	pUpperAnimationContext = thisPtr[2];
	return res;
}

static uint8_t __fastcall GetNextWeaponSlot(int playerStats, int, int hWeapon)
{
	int slotCount = *reinterpret_cast<uint8_t*>(playerStats + 0x40);
	const int* slots = *reinterpret_cast<const int**>(playerStats + 0xB4);

	int currentSlot = hWeapon ? static_cast<int>(std::find(slots, slots + slotCount, hWeapon) - slots) : slotCount;
	int offset = currentSlot < slotCount ? currentSlot : -1;

	for (int i = 1; i <= slotCount; i++)
	{
		int slot = (offset + i) % slotCount;
		if (slots[slot])
			return static_cast<uint8_t>((slot + slotCount - 1) % slotCount);
	}

	return 0xFF;
}

static uint8_t __fastcall GetPreviousWeaponSlot(int playerStats, int, int hWeapon)
{
	int slotCount = *reinterpret_cast<uint8_t*>(playerStats + 0x40);
	const int* slots = *reinterpret_cast<const int**>(playerStats + 0xB4);

	int currentSlot = hWeapon ? static_cast<int>(std::find(slots, slots + slotCount, hWeapon) - slots) : slotCount;
	int offset = currentSlot < slotCount ? currentSlot : 0;

	for (int i = 1; i <= slotCount; i++)
	{
		int slot = (offset + slotCount - i) % slotCount;
		if (slots[slot])
			return static_cast<uint8_t>(slot + 1);
	}

	return 0xFF;
}

static bool __fastcall CanFireWeapon_Hook(int thisPtr, int)
{
	// BC_CFLG_FIRING in the control flags of m_pMoveMgr, set by the button itself
	int moveMgr = *(int*)(thisPtr + 0x14);
	bool isFireHeld = (*(uint32_t*)(moveMgr + 0x28) & 0x400) != 0;

	// m_pTurretFX
	if (*(int*)(thisPtr + 0x5F4) != 0)
	{
		isFireHeldFromTurret = isFireHeld;
	}
	else if (isFireHeldFromTurret)
	{
		if (isFireHeld)
			return false;

		isFireHeldFromTurret = false;
	}

	return CanFireWeapon(thisPtr);
}

bool IsWeaponSwitchHidden()
{
	return hiddenWeapon != 0;
}

// The draw of the old weapon is a select animation too
static bool IsBodySelecting(int weapon)
{
	// CPlayerBodyMgr::m_bEnabled
	int bodyMgr = PlayerBodyMgrInstance();
	if (!*(bool*)(bodyMgr + 0x59E))
		return true;

	int context = GetWeaponContext(bodyMgr);
	if (GetCurrentAnimProp(bodyMgr, context, AnimPropGroupAction) != kAP_ACT_Select_Id)
		return false;

	// CClientWeapon::GetAnimationProperty
	int weaponProp = reinterpret_cast<int(__thiscall*)(int)>(*(DWORD*)(*(DWORD*)weapon + getAnimationPropertyOffset))(weapon);
	return GetCurrentAnimProp(bodyMgr, context, AnimPropGroupWeapon) == weaponProp;
}

static void RevealWeapon()
{
	int weapon = hiddenWeapon;
	hiddenWeapon = 0;
	ClientWeaponSetVisible(weapon, *(bool*)(weapon + WeaponVisibleOffset), hiddenShadow);
}

// On a quick switch the new weapon is drawn in the pose of the old one until the body plays its select animation
static int __fastcall ClientWeaponMgrUpdate_Hook(int thisPtr, int, const void* rRot, const void* vPos)
{
	int state = ClientWeaponMgrUpdate(thisPtr, rRot, vPos);

	// CClientWeaponMgr::m_pCurrentWeapon
	int weapon = *(int*)(thisPtr + 0xC);
	if (hiddenWeapon)
	{
		bool isSelecting = weapon == hiddenWeapon && *(int*)(weapon + WeaponStateOffset) == WeaponStateSelect;
		selectUpdates = isSelecting && IsBodySelecting(weapon) ? selectUpdates + 1 : 0;

		// The game deactivates the weapon it switches away from
		if (weapon != hiddenWeapon)
		{
			hiddenWeapon = 0;
		}
		else if (!isSelecting || selectUpdates >= SELECT_UPDATES || GetTickCount64() - hiddenTime > MAX_HIDDEN_TIME)
		{
			RevealWeapon();
		}
	}

	if (!hiddenWeapon &&
		weapon &&
		*(int*)(weapon + WeaponStateOffset) == WeaponStateSelect &&
		*(bool*)(weapon + WeaponVisibleOffset) &&
		!IsBodySelecting(weapon))
	{
		// Like CClientWeapon::SetDisable, 'm_bVisible' stays set
		ClientWeaponSetVisible(weapon, false, true);
		*(bool*)(weapon + WeaponVisibleOffset) = true;
		hiddenWeapon = weapon;
		hiddenShadow = true;
		selectUpdates = 0;
		hiddenTime = GetTickCount64();
	}

	return state;
}

// Applied to the hidden weapon when it is shown
static void __fastcall ClientWeaponSetVisible_Hook(int thisPtr, int, bool bVis, bool bShadow)
{
	if (thisPtr == hiddenWeapon)
	{
		*(bool*)(thisPtr + WeaponVisibleOffset) = bVis;
		hiddenShadow = bShadow;
		return;
	}

	ClientWeaponSetVisible(thisPtr, bVis, bShadow);
}

// 'Update' resizes only the icons of the new and previous weapon, loading a save changes the slots
static void __fastcall HUDWeaponListUpdate_Hook(int thisPtr, int)
{
	HUDWeaponListUpdate(thisPtr);

	// CHUDInventoryList::m_Items, CHUDWeaponList::m_hSelectedWeapon
	int* itemsBegin = *(int**)(thisPtr + 0x1C4);
	int* itemsEnd = *(int**)(thisPtr + 0x1C8);
	int selectedWeapon = *(int*)(thisPtr + 0x1E0);
	bool isChanged = false;

	for (int* item = itemsBegin; item < itemsEnd; item++)
	{
		// CHUDWeapon::m_hWeapon, CHUDWeapon::m_bSelected
		int weapon = *(int*)(*item + 0x1D0);
		bool isCurrent = weapon == selectedWeapon;
		if (weapon && *(bool*)(*item + 0x294) != isCurrent)
		{
			HUDWeaponSelect(*item, isCurrent);
			isChanged = true;
		}
	}

	if (isChanged)
	{
		// CHUDWeaponList::UpdatePos
		EngineInterface::CallOffset<void>(thisPtr, 0x6C);
	}
}
