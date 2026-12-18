#pragma once

#include "../../Globals.cpp"
#include "../../Controller/Controller.hpp"
#include "../../Controller/ScreenJoystickHook.hpp"
#include "../../ClientFX/ClientFX.hpp"
#include "../../Server/Server.hpp"

// CPlayerCamera::m_SmoothPitchTimer
static constexpr int SmoothPitchTimerOffset = 0x1C0;

// CalcLocalRotationOffset skips an offset of exactly zero
static constexpr float PITCH_NUDGE_OFFSET[3] = { 1e-6f, 0.0f, 0.0f };

// ===============================
//  FixCameraPitchSnap & CustomFOV
// ===============================

// Positive looking down
static float GetLocalPitch(const float* rotation)
{
	return asinf(std::clamp(2.0f * (rotation[3] * rotation[0] - rotation[1] * rotation[2]), -1.0f, 1.0f));
}

static bool GetEasedPitch(int playerCamera, float& pitch)
{
	int timer = playerCamera + SmoothPitchTimerOffset;
	if (TimerIsTimedOut(timer))
		return false;

	// StopWatchTimer: m_fStartTime, m_fDuration, m_fTimeOfPause, m_bTimerIsPaused, m_EngineTimer
	double now = *(bool*)(timer + 0x18) ? *(double*)(timer + 0x10) : GetTimerAccumulatedS(timer + 0x1C);
	float t = std::clamp(static_cast<float>((now - *(double*)timer) / *(double*)(timer + 0x8)), 0.0f, 1.0f);

	// CPlayerCamera::m_fSnapShotSmoothPitch, CPlayerCamera::m_fInterpSmoothPitch
	float from = *(float*)(playerCamera + 0x1B8);
	pitch = from + (*(float*)(playerCamera + 0x1BC) - from) * t;
	return true;
}

// The input clamps the pitch to a new posture's limit at once, UpdateSmoothPitchClamping eases it there later
static float __cdecl ClampPitch(float pitch, float lookUp, float lookDown, int playerCamera)
{
	if (g_State.ladderLookDown > 0.0f)
	{
		lookDown = std::min(lookDown, g_State.ladderLookDown);
	}

	float easedPitch;
	if (FixCameraPitchSnap && GetEasedPitch(playerCamera, easedPitch))
		return easedPitch;

	return std::clamp(pitch, lookUp, lookDown);
}

// Replaces the call of Clamp in CalcLocalRotationOffset, the camera is in edi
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

// ApplyLocalRotationOffset returns before the clamp without input
static bool ClampLocalRotation(int playerCamera, const float* vPYROffset)
{
	if (!CalcLocalRotationOffset || vPYROffset[0] != 0.0f || vPYROffset[1] != 0.0f || vPYROffset[2] != 0.0f)
		return false;

	// CPlayerCamera::m_rLocalRotation
	float* localRotation = (float*)(playerCamera + 0x1C);
	bool isPastLadderLimit = g_State.ladderLookDown > 0.0f && GetLocalPitch(localRotation) > g_State.ladderLookDown + 1e-4f;
	bool isPitchEasing = FixCameraPitchSnap && !TimerIsTimedOut(playerCamera + SmoothPitchTimerOffset);
	if (!isPastLadderLimit && !isPitchEasing)
		return false;

	float rotation[4];
	CalcLocalRotationOffset(playerCamera, localRotation, PITCH_NUDGE_OFFSET, rotation);
	memcpy(localRotation, rotation, sizeof(rotation));
	return true;
}
