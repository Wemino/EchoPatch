#pragma once

#include "../../Globals.cpp"
#include "../../Controller/Controller.hpp"
#include "../../Controller/ScreenJoystickHook.hpp"
#include "../../ClientFX/ClientFX.hpp"
#include "../../Server/Server.hpp"

static DWORD localClientFiredOffset = 0;

// =======================
// CustomFOV
// =======================

static void __fastcall GetBreachTransform_Hook(int thisPtr, int, float* rBreachTransform)
{
	GetBreachTransform(thisPtr, rBreachTransform);

	if (CustomFOV > DEFAULT_FOV)
	{
		MapPoint(rBreachTransform);
	}
}

static float* __fastcall CalcFirePos_Hook(int thisPtr, int, float* result, const float* vFirePos, bool bLeftHand)
{
	float* firePos = CalcFirePos(thisPtr, result, vFirePos, bLeftHand);

	// CWeaponFX::m_bLocalClientFired
	if (CustomFOV > DEFAULT_FOV && *(bool*)(thisPtr + localClientFiredOffset))
	{
		MapPoint(firePos);
	}

	return firePos;
}
