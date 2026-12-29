#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"
#include "../Client.cpp"

// =====================
// SSAAScale
// =====================

static DWORD cameraRenderTargetCheckAddr = 0;
static uint8_t cameraRenderTargetCheck[6] = {};
static float cameraRenderTargetScale = 1.0f;

static void __fastcall Camera_UpdateRenderTarget_Hook(int thisPtr, int)
{
	// Created again when SSAAScale is changed in the EchoPatch menu
	if (cameraRenderTargetScale != SSAAScale)
	{
		cameraRenderTargetScale = SSAAScale;
		*(int*)(thisPtr + g_State.cameraRenderTargetOffset + 4) = 0;

		// Also used without the screen effects of the game
		if (SSAAScale != 1.0f)
		{
			// Jump over the check of 'AntiAliasFSOverSample' too
			MemoryHelper::WriteMemory<uint16_t>(cameraRenderTargetCheckAddr, 0x26EB);
		}
		else
		{
			MemoryHelper::WriteMemoryRaw(cameraRenderTargetCheckAddr, cameraRenderTargetCheck, 6);
		}
	}

	if (SSAAScale == 1.0f)
	{
		Camera_UpdateRenderTarget(thisPtr);
		g_State.ssaaRenderTarget = 0;
		g_State.isRenderingSSAAScene = false;
		return;
	}

	g_State.isInCameraUpdateRenderTarget = true;
	Camera_UpdateRenderTarget(thisPtr);
	g_State.isInCameraUpdateRenderTarget = false;

	// The scene is rendered into this target until it's copied to the screen
	g_State.ssaaRenderTarget = *(int*)(thisPtr + g_State.cameraRenderTargetOffset);
	g_State.isRenderingSSAAScene = g_State.ssaaRenderTarget != 0;

	// Only soft shadows need 'eRTO_DepthBufferTexture' and 'eRTO_ShadowBuffer'
	if (OptimizePerformance && g_State.ssaaRenderTarget)
	{
		int& flags = *(int*)g_State.ssaaRenderTarget;
		flags = *(int*)GetAddress(Addr::LightShadowBlur) != 0 ? flags | 0x300 : flags & ~0x300;
	}
}
