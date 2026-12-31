#pragma once

#include "../../Globals.cpp"
#include "../Client.cpp"

static DWORD simulationTimeFXMgrOffset = 0;
static DWORD realTimeFXMgrOffset = 0;

// ===========================
// CrashFixes & ExpansionsMenu
// ===========================

static void __fastcall OnExitWorld_Hook(int thisPtr, int)
{
	OnExitWorld(thisPtr);

	TermClientFXMgr(thisPtr + simulationTimeFXMgrOffset);
	TermClientFXMgr(thisPtr + realTimeFXMgrOffset);
}

// ===========================
// CrashFixes
// ===========================

static void __fastcall InterfaceMgrLoadFailed_Hook(int thisPtr, int, int screen, const wchar_t*, bool showMessage)
{
	// Without a text the message is 'Disconnected from server'
	InterfaceMgrLoadFailed(thisPtr, screen, LoadStringByID("IDS_SAVEGAMEFAILED"), showMessage);
}

static void __cdecl GetRendererData_Hook(int rendererData, bool isFiltered, bool isWidescreen)
{
	GetRendererData(rendererData, isFiltered, isWidescreen);

	// Number of resolutions, a portrait screen has none in 4:3
	if (*(int*)(rendererData + 0xD0) != 0)
		return;

	// The switch 'ScreenDisplay_Widescreen' of CScreenDisplay
	int toggle = *(int*)(rendererData - 0x14);

	// 'm_bOn' and 'm_nSelIndex', 'SetOn' would send the command of the switch again
	*(bool*)(toggle + 0x13C) = !isWidescreen;
	*(uint8_t*)(toggle + 0x120) = !isWidescreen;

	GetRendererData(rendererData, isFiltered, !isWidescreen);
}
