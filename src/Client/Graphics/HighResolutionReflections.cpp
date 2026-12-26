#pragma once

#include "../../Globals.cpp"
#include "../Client.cpp"

// =========================
// HighResolutionReflections
// =========================

// Render target groups whose render target was created in high resolution
static std::unordered_set<int> highResolutionRenderTargetGroups;

static bool __fastcall RenderTargetGroupFXCreateRenderTarget_Hook(int thisPtr, int, uint32_t nLOD)
{
	if (!HighResolutionReflections)
	{
		highResolutionRenderTargetGroups.erase(thisPtr);
		return RenderTargetGroupFXCreateRenderTarget(thisPtr, nLOD);
	}

	highResolutionRenderTargetGroups.insert(thisPtr);

	// 'm_nDimensions' of the LOD
	DWORD* dimensions = (DWORD*)(thisPtr + 0x50) + nLOD * 2;
	bool result = false;

	for (DWORD scale = 4; scale != 0 && !result; scale /= 2)
	{
		dimensions[0] *= scale;
		dimensions[1] *= scale;
		result = RenderTargetGroupFXCreateRenderTarget(thisPtr, nLOD);
		dimensions[0] /= scale;
		dimensions[1] /= scale;
	}

	return result;
}

static bool __fastcall RenderTargetGroupFXUpdate_Hook(int thisPtr, int)
{
	// Created again like when RenderTargetLOD changes
	if (highResolutionRenderTargetGroups.contains(thisPtr) != HighResolutionReflections)
	{
		*(DWORD*)(thisPtr + 0x44) = -1;
	}

	return RenderTargetGroupFXUpdate(thisPtr);
}
