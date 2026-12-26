#pragma once

#include "../../Globals.cpp"
#include "../Client.cpp"
#include "../Display/HUDScaling.cpp"
#include "../../Controller/Controller.hpp"

static void __fastcall ScreenDimsChanged_Hook(int thisPtr, int)
{
	ScreenDimsChanged(thisPtr);

	// Get the current resolution
	g_State.currentWidth = *(DWORD*)(thisPtr + 0x18);
	g_State.currentHeight = *(DWORD*)(thisPtr + 0x1C);

	g_TouchpadConfig.currentWidth = g_State.currentWidth;
	g_TouchpadConfig.currentHeight = g_State.currentHeight;

	UpdateHUDScaling();
}
