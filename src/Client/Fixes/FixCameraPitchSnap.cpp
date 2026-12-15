#pragma once

#include "../../Globals.cpp"

// ==================
// FixCameraPitchSnap
// ==================

// CPlayerCamera: local rotation, and the pitch ease of a new posture's look limits (from, to, timer)
static constexpr int PlayerCamera_LocalRotation = 0x1C;
static constexpr int PlayerCamera_SmoothPitchFrom = 0x1B8;
static constexpr int PlayerCamera_SmoothPitchTo = 0x1BC;
static constexpr int PlayerCamera_SmoothPitchTimer = 0x1C0;

// StopWatchTimer: start, duration, time paused, paused, engine timer
static constexpr int Timer_Start = 0x0;
static constexpr int Timer_Duration = 0x8;
static constexpr int Timer_TimeOfPause = 0x10;
static constexpr int Timer_Paused = 0x18;
static constexpr int Timer_EngineTimer = 0x1C;

// Set by CustomFOV above FOV 70 without a weapon in hand, in radians
static float ladderLookDown = 0.0f;

// Down positive
static float GetLocalPitch(const float* rotation)
{
	return asinf(std::clamp(2.0f * (rotation[3] * rotation[0] - rotation[1] * rotation[2]), -1.0f, 1.0f));
}

// The ease to a new posture's look limit runs after the body aims, while mouse input clamps the pitch at once, so the
// view snaps or goes back and forth. While it eases, mouse input and the body get the eased pitch
static bool GetEasedPitch(int playerCamera, float& pitch)
{
	int timer = playerCamera + PlayerCamera_SmoothPitchTimer;
	if (TimerIsTimedOut(timer))
		return false;

	double now = *reinterpret_cast<bool*>(timer + Timer_Paused) ? *reinterpret_cast<double*>(timer + Timer_TimeOfPause) : GetTimerAccumulatedS(timer + Timer_EngineTimer);
	float t = std::clamp(static_cast<float>((now - *reinterpret_cast<double*>(timer + Timer_Start)) / *reinterpret_cast<double*>(timer + Timer_Duration)), 0.0f, 1.0f);
	float from = *reinterpret_cast<float*>(playerCamera + PlayerCamera_SmoothPitchFrom);
	pitch = from + (*reinterpret_cast<float*>(playerCamera + PlayerCamera_SmoothPitchTo) - from) * t;
	return true;
}

static float __cdecl ClampPitch(float pitch, float lookUp, float lookDown, int playerCamera)
{
	float eased;
	if (ladderLookDown > 0.0f)
		lookDown = std::min(lookDown, ladderLookDown);
	return FixCameraPitchSnap && GetEasedPitch(playerCamera, eased) ? eased : std::clamp(pitch, lookUp, lookDown);
}

// CalcLocalRotationOffset's clamp, the camera is in edi
static __declspec(naked) void ClampPitch_Hook()
{
	__asm
	{
		push edi
		push dword ptr [esp + 0x10]
		push dword ptr [esp + 0x10]
		push dword ptr [esp + 0x10]
		call ClampPitch
		add esp, 16
		ret
	}
}

// ApplyLocalRotationOffset returns early without mouse input, also used by the gyro of SDLGamepadSupport
static void ApplyLocalRotationOffsetEased(int playerCamera, float* offset)
{
	// Without mouse input too, a pitch past the ladder limit is clamped
	float* rotation = reinterpret_cast<float*>(playerCamera + PlayerCamera_LocalRotation);
	bool still = offset[0] == 0.0f && offset[1] == 0.0f && offset[2] == 0.0f;
	bool ladderClamp = still && ladderLookDown > 0.0f && GetLocalPitch(rotation) > ladderLookDown + 1e-4f;
	if (!CalcLocalRotationOffset || (!ladderClamp && (!still || !FixCameraPitchSnap || TimerIsTimedOut(playerCamera + PlayerCamera_SmoothPitchTimer))))
	{
		ApplyLocalRotationOffset(playerCamera, offset);
		return;
	}

	// CalcLocalRotationOffset skips a zero offset
	const float pitchOnly[3] = { 1e-6f, 0.0f, 0.0f };
	float eased[4];
	CalcLocalRotationOffset(playerCamera, rotation, pitchOnly, eased);
	std::copy(eased, eased + 4, rotation);
}

static void __fastcall CameraApplyLocalRotationOffset_Hook(int playerCamera, int, float* offset)
{
	ApplyLocalRotationOffsetEased(playerCamera, offset);
}
