#pragma once

#include "../../Globals.cpp"
#include "../../Controller/Controller.hpp"
#include "../../Controller/ScreenJoystickHook.hpp"
#include "../../ClientFX/ClientFX.hpp"
#include "../../Server/Server.hpp"

static std::unordered_set<int> unlockedContexts;
static DWORD normalMotionOnGroundReturn = 0;
static int kAP_MOV_Fall_Id = 0;

// eStatePostLock, eStateClearLock, eStateNormal, MS_PLAYDONE
static constexpr int AnimationStatePostLock = 1;
static constexpr int AnimationStateClearLock = 2;
static constexpr int AnimationStateNormal = 5;
static constexpr uint32_t ModelPlayDone = 1;

// sizeof(CAnimationProps), kAPG_Movement
static constexpr int AnimationPropsSize = 0x90;
static constexpr int AnimPropGroupMovement = 9;

// W_RELOADING, MAIN_TRACKER
static constexpr int WeaponStateReloading = 6;
static constexpr int MainTracker = 255;

// ===========================
// PlayerAnimationFixes
// ===========================

// 'Unlock' clears 'm_CachedAnimation', and the update after it starts the animation without looping
static void __fastcall AnimationUpdate_Hook(int thisPtr, int)
{
	// CAnimationContext::m_eState, CAnimationContext::m_bLocked
	int state = *(int*)(thisPtr + 0x158);
	bool isLocked = *(bool*)(thisPtr + 0x2C);
	bool isAfterUnlock = unlockedContexts.erase(thisPtr) != 0;

	if (state == AnimationStatePostLock || state == AnimationStateClearLock)
	{
		unlockedContexts.insert(thisPtr);
	}

	DWORD modelLT = GetModelLT();
	if (state == AnimationStateNormal && !isLocked && modelLT)
	{
		// CAnimationContext::m_hObject, CAnimationContext::m_AnimTrackerID
		DWORD hObject = *(DWORD*)(thisPtr + 0xC);
		DWORD trackerID = *(uint8_t*)(thisPtr + 0x224);

		// The body manager clears 'm_CachedAnimation' every update when several animations fit, so they play once
		if (isAfterUnlock && *(int*)(thisPtr + 0x178) != -1)
		{
			EngineInterface::CallOffset<int>(modelLT, EngineInterface::Model_SetLooping, hObject, trackerID, true);
		}

		// CAnimationContext::m_Props, CAnimationContext::m_SelectedAnimationProps
		void* props = (void*)(thisPtr + 0x38);
		void* selectedProps = (void*)(thisPtr + 0xC8);

		// An animation that ended only plays again when the properties are still the ones it was picked with
		if (memcmp(props, selectedProps, AnimationPropsSize) != 0)
		{
			uint32_t playbackState = 0;
			EngineInterface::CallOffset<int>(modelLT, EngineInterface::Model_GetPlaybackState, hObject, trackerID, &playbackState);

			if (playbackState & ModelPlayDone)
			{
				memcpy(selectedProps, props, AnimationPropsSize);
			}
		}
	}

	AnimationUpdate(thisPtr);
}

// Only a jump sets the fall animation, running off a ledge keeps the run animation in the air
static void UpdateFallAnimation(int moveMgr, DWORD returnAddress)
{
	// Only from 'UpdateNormalMotion', 'm_bFalling' is still set on a ladder climbed out of water
	if (returnAddress != normalMotionOnGroundReturn)
		return;

	// CMoveMgr::m_bOnGround, CMoveMgr::m_bFalling, CMoveMgr::m_bJumped, CMoveMgr::m_bBodyInLiquid
	if (*(bool*)(moveMgr + 0x64) || !*(bool*)(moveMgr + 0x66) || *(bool*)(moveMgr + 0x78) || *(bool*)(moveMgr + 0x30))
		return;

	PlayerBodyMgrSetAnimProp(PlayerBodyMgrInstance(), AnimPropGroupMovement, kAP_MOV_Fall_Id, 1); // 'kUnlocked'
}

// Full-auto weapons loop the weapon model animation, its reload ends before the one of the arms
static void __fastcall SetWeaponModelAnimation_Hook(int thisPtr, int, const char* animationName)
{
	SetWeaponModelAnimation(thisPtr, animationName);

	// CClientWeapon::m_eState
	DWORD modelLT = GetModelLT();
	if (*(int*)(thisPtr + 0x1E8) != WeaponStateReloading || !modelLT)
		return;

	// CClientWeapon::m_RightHandWeapon, CClientWeapon::m_LeftHandWeapon
	DWORD rightHandObject = *(DWORD*)(thisPtr + 0x1C);
	DWORD leftHandObject = *(DWORD*)(thisPtr + 0xD4);

	if (rightHandObject)
	{
		EngineInterface::CallOffset<int>(modelLT, EngineInterface::Model_SetLooping, rightHandObject, MainTracker, false);
	}

	if (leftHandObject)
	{
		EngineInterface::CallOffset<int>(modelLT, EngineInterface::Model_SetLooping, leftHandObject, MainTracker, false);
	}
}
