#pragma once

#include "../../Globals.cpp"
#include "../../Controller/Controller.hpp"
#include "../Client.cpp"
#include "../Fixes/FixCameraPitchSnap.cpp"
#include "RumbleEnabled.cpp"

static double zoomMag = 0;
static bool updateGyroCamera = false;
static int bindMgr = 0;
static bool isAiming = false;

// =======================
// SDLGamepadSupport
// =======================

static bool __fastcall IsCommandOn_Hook(int thisPtr, int, int commandId)
{
	return (commandId < MAX_COMMAND_ID + 1 && g_Controller.commandActive[commandId] && IsGameplayInputActive()) || IsCommandOn(thisPtr, commandId);
}

static double __fastcall GetExtremalCommandValue_Hook(int thisPtr, int, int commandId)
{
	bindMgr = thisPtr;
	g_State.pBindMgr = thisPtr;

	SDL_Gamepad* pGamepad = GetGamepad();
	if (!pGamepad || !IsGameplayInputActive())
		return GetExtremalCommandValue(thisPtr, commandId);

	static constexpr double DEAD_ZONE = 7849.0 / 32767.0;

	// Radial dead zone, rescaled so the value starts from 0 at its edge
	auto ReadStickAxis = [&](SDL_GamepadAxis axis, SDL_GamepadAxis otherAxis) -> double
	{
		double value = std::max(SDL_GetGamepadAxis(pGamepad, axis) / 32767.0, -1.0);
		double otherValue = std::max(SDL_GetGamepadAxis(pGamepad, otherAxis) / 32767.0, -1.0);

		double magnitude = std::sqrt(value * value + otherValue * otherValue);
		if (magnitude <= DEAD_ZONE)
			return 0.0;

		return value * std::min((magnitude - DEAD_ZONE) / (1.0 - DEAD_ZONE), 1.0) / magnitude;
	};

	auto ReadMovementAxis = [&](SDL_GamepadAxis axis, SDL_GamepadAxis otherAxis) -> double
	{
		if (std::abs(SDL_GetGamepadAxis(pGamepad, axis) / 32767.0) < DEAD_ZONE)
			return 0.0;

		return ReadStickAxis(axis, otherAxis);
	};

	auto ApplyZoomScale = [](double value) -> double
	{
		if (zoomMag > GPadZoomMagThreshold)
			return value * std::sqrt(zoomMag / GPadZoomMagThreshold);
		return value;
	};

	switch (commandId)
	{
		case 2:  return -ReadMovementAxis(SDL_GAMEPAD_AXIS_LEFTY, SDL_GAMEPAD_AXIS_LEFTX);                   // Forward
		case 5:  return  ReadMovementAxis(SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_LEFTY);                   // Strafe
		case 22: return  ApplyZoomScale(ReadStickAxis(SDL_GAMEPAD_AXIS_RIGHTY, SDL_GAMEPAD_AXIS_RIGHTX));     // Pitch
		case 23: return  ApplyZoomScale(ReadStickAxis(SDL_GAMEPAD_AXIS_RIGHTX, SDL_GAMEPAD_AXIS_RIGHTY));     // Yaw
		default: return  GetExtremalCommandValue(thisPtr, commandId);
	}
}

static double __fastcall GetZoomMag_Hook(int thisPtr)
{
	zoomMag = GetZoomMag(thisPtr);
	return zoomMag;
}

static __declspec(naked) void HUDActivateObjectSetObject_Hook()
{
	__asm
	{
		// If we can open a door or pick up an item (nNewType is after the return address and the LTObjRef)
		cmp dword ptr [esp + 0x14], -1
		setne al
		mov g_State.canActivate, al
		jmp HUDActivateObjectSetObject
	}
}

static int __fastcall SetOperatingTurret_Hook(int thisPtr, int, int pTurret)
{
	// Operating a turret?
	g_State.isOperatingTurret = pTurret != 0;

	if (!pTurret)
	{
		turretPrevDamageState = 0;
	}

	return SetOperatingTurret(thisPtr, pTurret);
}

static void __fastcall HUDSwapUpdate_Hook(int thisPtr, int)
{
	HUDSwapUpdate(thisPtr);
	g_State.canSwap = *(BYTE*)(thisPtr + 0x1C0) != 0;
}

static void __fastcall SwitchToScreen_Hook(int thisPtr, int, int pNewScreen)
{
	int currentScreenID = *(DWORD*)(pNewScreen + 0x10);

	if (currentScreenID == g_State.screenPerformanceCPU)
	{
		g_State.maxCurrentType = 3;
		g_State.currentType = 0;
	}
	else if (currentScreenID == g_State.screenPerformanceGPU)
	{
		g_State.maxCurrentType = 2;
		g_State.currentType = 0;
	}
	else
	{
		g_State.maxCurrentType = -1;
	}

	SwitchToScreen(thisPtr, pNewScreen);
}

static void __fastcall SetCurrentType_Hook(int thisPtr, int, int type)
{
	g_State.pCurrentType = thisPtr;
	SetCurrentType(thisPtr, type);
}

static void __fastcall UpdatePlayerMovement_Hook(int thisPtr, int)
{
	updateGyroCamera = true;
	UpdatePlayerMovement(thisPtr);
	updateGyroCamera = false;
}

static void __fastcall BeginAim_Hook(BYTE* thisPtr, int)
{
	BeginAim(thisPtr);
	isAiming = *thisPtr;
}

static void __fastcall EndAim_Hook(BYTE* thisPtr, int)
{
	EndAim(thisPtr);
	isAiming = *thisPtr;
}

// ====================================================
//  SDLGamepadSupport & FixCameraPitchSnap & CustomFOV
// ====================================================

static void __fastcall ApplyLocalRotationOffset_Hook(int thisPtr, int, float* vPYROffset)
{
	// Input lock of the bind manager
	bool isInputEnabled = bindMgr == 0 || *(bool*)(bindMgr + 0x4C);

	if (SDLGamepadSupport && updateGyroCamera && isInputEnabled && g_Controller.isConnected && IsGyroEnabled() && !g_State.isConsoleOpen)
	{
		bool shouldApplyGyro = (GyroAimingMode == 0) 
			|| (GyroAimingMode == 1 && isAiming) 
			|| (GyroAimingMode == 2 && !isAiming);

		if (shouldApplyGyro)
		{
			float gyroYaw = 0.0f;
			float gyroPitch = 0.0f;

			GetProcessedGyroDelta(gyroYaw, gyroPitch);
			vPYROffset[0] += gyroPitch;
			vPYROffset[1] += gyroYaw;
		}
	}

	if (ClampLocalRotation(thisPtr, vPYROffset))
		return;

	ApplyLocalRotationOffset(thisPtr, vPYROffset);
}
