#pragma once

#include "../../Globals.cpp"

// ====================
// PlayerAnimationFixes
// ====================

// CAnimationContext: object, locked, current properties, properties of the selected animation, state, cached animation, tracker
static constexpr int AnimationContext_Object = 0x0C;
static constexpr int AnimationContext_Locked = 0x2C;
static constexpr int AnimationContext_Props = 0x38;
static constexpr int AnimationContext_SelectedProps = 0xC8;
static constexpr int AnimationContext_State = 0x158;
static constexpr int AnimationContext_CachedAnimation = 0x178;
static constexpr int AnimationContext_Tracker = 0x224;
static constexpr int AnimationProps_Size = 0x90;
static constexpr int AnimationState_Normal = 5;
static constexpr uint32_t PlaybackState_Done = 1;
static constexpr int LTResult_Yes = 86;

// CMoveMgr: body in liquid, falling, jumped
static constexpr int MoveMgr_BodyInLiquid = 0x30;
static constexpr int MoveMgr_Falling = 0x66;
static constexpr int MoveMgr_Jumped = 0x78;

void(__thiscall* AnimationContextUpdate)(int) = nullptr;
void(__thiscall* NormalMotionUpdateOnGround)(int) = nullptr;
int(__cdecl* PlayerBodyInstance)() = nullptr;
void(__thiscall* PlayerBodySetAnimProp)(int, int, int, int) = nullptr;
static int animPropGroupMovement = 0;
static int animPropFall = 0;

// An animation started while the cached animation is cleared plays once, so another one can be picked when it ends.
// Clearing a lock clears it too, so the run started the frame a kick ends doesn't loop
static void __fastcall AnimationContextUpdate_Hook(int thisPtr, int)
{
	DWORD client = EngineInterface::GetClient();
	if (client && *(int*)(thisPtr + AnimationContext_State) == AnimationState_Normal && !*(bool*)(thisPtr + AnimationContext_Locked))
	{
		DWORD model = EngineInterface::Call<DWORD>(client, EngineInterface::Slot::GetModelLT);
		DWORD object = *(DWORD*)(thisPtr + AnimationContext_Object);
		DWORD tracker = *(uint8_t*)(thisPtr + AnimationContext_Tracker);

		// Cached again, it loops as it would if it started now
		if (*(int*)(thisPtr + AnimationContext_CachedAnimation) != -1)
		{
			if (EngineInterface::CallOffset<int>(model, EngineInterface::Model_GetLooping, object, tracker) != LTResult_Yes)
			{
				EngineInterface::CallOffset<int>(model, EngineInterface::Model_SetLooping, object, tracker, (DWORD)true);
			}
		}
		// Played once, it's only found again at its end if the properties didn't change since it was selected. When they
		// changed but still select it, it isn't played again and the model holds its last frame
		else if (memcmp((void*)(thisPtr + AnimationContext_Props), (void*)(thisPtr + AnimationContext_SelectedProps), AnimationProps_Size) != 0)
		{
			uint32_t playbackState = 0;
			EngineInterface::CallOffset<int>(model, EngineInterface::Model_GetPlaybackState, object, tracker, &playbackState);

			// Selected with the current properties, the update then finds the animation again as it does when it ends
			if (playbackState & PlaybackState_Done)
			{
				memcpy((void*)(thisPtr + AnimationContext_SelectedProps), (void*)(thisPtr + AnimationContext_Props), AnimationProps_Size);
			}
		}
	}

	AnimationContextUpdate(thisPtr);
}

static void __fastcall NormalMotionUpdateOnGround_Hook(int thisPtr, int)
{
	NormalMotionUpdateOnGround(thisPtr);

	// Only a jump sets the fall animations, falling off a ledge keeps running or walking in the air
	if (*(bool*)(thisPtr + MoveMgr_Falling) && !*(bool*)(thisPtr + MoveMgr_Jumped) && !*(bool*)(thisPtr + MoveMgr_BodyInLiquid))
	{
		PlayerBodySetAnimProp(PlayerBodyInstance(), animPropGroupMovement, animPropFall, 1);
	}
}
