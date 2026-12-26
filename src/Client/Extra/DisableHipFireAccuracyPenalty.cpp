#pragma once

#include "../../Globals.cpp"
#include "../Client.cpp"

// =============================
// DisableHipFireAccuracyPenalty
// =============================

static void __fastcall AccuracyMgrUpdate_Hook(float* thisPtr, int)
{
	AccuracyMgrUpdate(thisPtr);

	if (DisableHipFireAccuracyPenalty)
	{
		*thisPtr = 0.0f;
	}
}
