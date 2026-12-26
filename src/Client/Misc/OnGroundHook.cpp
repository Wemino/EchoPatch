#pragma once

#include "../../Globals.cpp"
#include "../Client.cpp"
#include "../Fixes/HighFPSFixes.cpp"
#include "../Fixes/PlayerAnimationFixes.cpp"

// ====================================
//  HighFPSFixes & PlayerAnimationFixes
// ====================================

static void __fastcall UpdateOnGround_Hook(int thisPtr, int)
{
	bool* pJumped = reinterpret_cast<bool*>(thisPtr + 0x78);
	bool* pOnGround = reinterpret_cast<bool*>(thisPtr + 0x64);

	// Detect jump start
	if (HighFPSFixes && !previousJumpState && *pJumped)
	{
		jumpElapsedTime = 0.0;
	}

	if (*pOnGround)
	{
		lastGroundTime = g_State.totalRealTime - g_State.realFrameTime;
	}

	UpdateOnGround(thisPtr);

	if (HighFPSFixes && g_State.CurrentFEARGame != FEARMP)
	{
		UpdateSteepGround(thisPtr);
	}

	// Maintain jump state for a few frames
	if (jumpElapsedTime >= 0.0)
	{
		if (jumpElapsedTime < TARGET_FRAME_TIME)
		{
			*pJumped = true;
			*pOnGround = false;
			jumpElapsedTime += g_State.realFrameTime;
		}
		else
		{
			jumpElapsedTime = -1.0; // Mark as inactive
		}
	}

	// Update tracking state
	previousJumpState = *pJumped;

	if (PlayerAnimationFixes)
	{
		UpdateFallAnimation(thisPtr, reinterpret_cast<DWORD>(_ReturnAddress()));
	}
}
