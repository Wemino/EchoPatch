#pragma once

#include "../../Globals.cpp"
#include "../Client.cpp"

static DWORD screenResMgrAddr = 0;

// ======================
// FixAspectRatioBlur
// ======================

// The 12 parts of the glow are on a circle, scaled only by the X ratio
static void __fastcall HUDDamageDirScaleChanged_Hook(int thisPtr, int)
{
	HUDDamageDirScaleChanged(thisPtr);

	int interfaceResMgr = MemoryHelper::ReadMemory<int>(screenResMgrAddr);
	float ratio = *(float*)(interfaceResMgr + 0x14) / *(float*)(interfaceResMgr + 0x10);
	float centerY = static_cast<float>(*(int*)(interfaceResMgr + 0x1C) / 2);

	for (int i = 0; i < 12 * 4; i++)
	{
		float& y = *(float*)(thisPtr + 0x1D8 + i * 0x18);
		y = centerY + (y - centerY) * ratio;
	}
}

static float GetWideFovScale(float tangent, float defaultTangent, float scale)
{
	return atanf(tangent / defaultTangent * tanf(atanf(defaultTangent) * scale)) / atanf(tangent);
}

// The game multiplies the angles, on wide screens the horizontal one gets close to 180 degrees
static void __fastcall GetCameraModifier_Hook(int thisPtr, int, const float* cameraTransform, float* relativeTransform, float* fovScale)
{
	GetCameraModifier(thisPtr, cameraTransform, relativeTransform, fovScale);

	if (fovScale[0] == 1.0f && fovScale[1] == 1.0f)
		return;

	int interfaceResMgr = MemoryHelper::ReadMemory<int>(screenResMgrAddr);
	float aspectRatio = static_cast<float>(*(int*)(interfaceResMgr + 0x18)) / *(int*)(interfaceResMgr + 0x1C);
	float defaultTangent = tanf(DEFAULT_FOV * 0.5f * DEGREES_TO_RADIANS);
	float tangent = tanf((CustomFOV != 0.0f ? CustomFOV : DEFAULT_FOV) * 0.5f * DEGREES_TO_RADIANS);

	fovScale[0] = GetWideFovScale(tangent * aspectRatio, defaultTangent * 4.0f / 3.0f, fovScale[0]);
	fovScale[1] = GetWideFovScale(tangent, defaultTangent, fovScale[1]);
}
