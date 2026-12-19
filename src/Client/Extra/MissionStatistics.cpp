#pragma once

#include "../../Globals.cpp"
#include "../../Controller/Controller.hpp"
#include "../../Controller/ScreenJoystickHook.hpp"
#include "../../ClientFX/ClientFX.hpp"
#include "../../Server/Server.hpp"

struct MissionStats
{
	uint32_t dwNumShotsFired;
	uint32_t dwNumHits;
	uint32_t dwNumTimesSeen;
	uint32_t dwNumEvasions;
	uint32_t dwNumBodies;
	uint32_t dwNumEnemyKills;
	uint32_t dwNumFriendKills;
	uint32_t dwNumNeutralKills;
	uint32_t dwNumTimesKilled;
	uint32_t dwNumTimesHit;
	uint32_t dwHitLocations[7];
};

// Right edge mirrors 'TitlePos' x 30, top is 'LevelPos' y 40 of the load screen layouts, in 640x480 units
static constexpr float STATISTICS_RIGHT = 610.0f;
static constexpr float STATISTICS_TOP = 40.0f;

static DWORD playerStatsAddr = 0;
static std::wstring statisticsLines[2];
static int statisticsStrings[2] = {};
static BYTE statisticsFont[0x28] = {};
static bool hasStatisticsChanged = false;
static bool isStatisticsPending = false;
static bool isStatisticsVisible = false;
static uint32_t lastLoadingScreenFrame = 0;

// =======================
// MissionStatistics
// =======================

static std::wstring FormatStatistic(const char* id, uint32_t value)
{
	wchar_t text[128];
	DWORD_PTR arguments[] = { value };

	// The game's strings use FormatMessage inserts like '%1!d!'
	if (FormatMessageW(FORMAT_MESSAGE_FROM_STRING | FORMAT_MESSAGE_ARGUMENT_ARRAY, LoadStringByID(id), 0, 0, text, static_cast<DWORD>(std::size(text)), reinterpret_cast<va_list*>(arguments)) == 0)
		return L"";

	return text;
}

static bool SetStatisticsLines(const MissionStats& stats)
{
	if (stats.dwNumHits == 0 && stats.dwNumEnemyKills == 0 && stats.dwNumTimesHit == 0)
		return false;

	wchar_t line[128];
	std::wstring timesHit = stats.dwNumTimesHit != 0 ? FormatStatistic("IDS_M_STAT_TIMES_HIT", stats.dwNumTimesHit) : LoadStringByID("IDS_M_STAT_UNDAMAGED");

	if (stats.dwNumShotsFired == 0)
	{
		swprintf_s(line, L"%ls: %u", LoadStringByID("IDS_COOP_STAT_KILLS"), stats.dwNumEnemyKills);
		statisticsLines[0] = line;
		statisticsLines[1] = timesHit;
		return true;
	}

	uint32_t accuracy = std::min(stats.dwNumHits, stats.dwNumShotsFired) * 100 / stats.dwNumShotsFired;
	swprintf_s(line, L"%ls: %u%%   %ls: %u", LoadStringByID("IDS_COOP_STAT_ACCURACY"), accuracy, LoadStringByID("IDS_COOP_STAT_KILLS"), stats.dwNumEnemyKills);
	statisticsLines[0] = line;
	statisticsLines[1] = FormatStatistic("IDS_M_STAT_MARKSMANSHIP", stats.dwHitLocations[1]) + L"   " + timesHit; // HL_HEAD
	return true;
}

static void RenderMissionStatistics(int levelName)
{
	int textureString = MemoryHelper::ReadMemory<int>(g_State.textureStringAddr);
	int drawPrim = MemoryHelper::ReadMemory<int>(g_State.drawPrimAddr);

	if (!textureString || !drawPrim)
		return;

	// 'm_Text' of the 'CLTGUITextCtrl', it starts with its 'CFontInfo'
	BYTE* guiString = (BYTE*)(levelName + 0x54);
	bool hasFontChanged = memcmp(statisticsFont, guiString, sizeof(statisticsFont)) != 0;
	memcpy(statisticsFont, guiString, sizeof(statisticsFont));

	float* scale = (float*)(levelName + 0x28);
	uint32_t fontHeight = *(uint32_t*)(guiString + 0x20);
	uint8_t dropShadow = *(uint8_t*)(guiString + 0x54);
	const float anchorScale[2] = { 1.0f, 0.0f };
	const float ground[2] = { 1.0f, 0.0f };
	const float down[2] = { 0.0f, 1.0f };
	const float stretch[2] = { 1.0f, 1.0f };

	TextureStringSetupTextRendering(textureString, drawPrim);

	for (int i = 0; i < 2; i++)
	{
		int& hString = statisticsStrings[i];

		if (!hString)
		{
			hString = TextureStringCreate(textureString, statisticsLines[i].c_str(), (int)statisticsFont);
		}
		else if (hasStatisticsChanged || hasFontChanged)
		{
			TextureStringRecreate(textureString, hString, statisticsLines[i].c_str(), (int)statisticsFont);
		}

		if (!hString)
			continue;

		float anchor[2] = { STATISTICS_RIGHT * scale[0], STATISTICS_TOP * scale[1] + i * fontHeight };

		if (dropShadow != 0)
		{
			float shadowAnchor[2] = { anchor[0] + dropShadow, anchor[1] + dropShadow };
			TextureStringRender(textureString, hString, drawPrim, shadowAnchor, *(uint32_t*)(guiString + 0x5C), anchorScale, ground, down, stretch, true);
		}

		TextureStringRender(textureString, hString, drawPrim, anchor, *(uint32_t*)(guiString + 0x58), anchorScale, ground, down, stretch, true);
	}

	hasStatisticsChanged = false;
}

static bool __fastcall WorldExists_Hook(int thisPtr, int, const char* pszWorldName)
{
	bool result = WorldExists(thisPtr, pszWorldName);
	bool isNewMission = *(bool*)(thisPtr + 0x58); // 'm_bNewMission'
	int playerStats = MemoryHelper::ReadMemory<int>(playerStatsAddr);

	// 'SetCurrentWorld' clears 'CPlayerStats::m_MissionStats' after this check when the next level starts a mission
	isStatisticsPending = MissionStatistics && result && isNewMission && playerStats != 0 && SetStatisticsLines(*(MissionStats*)(playerStats + 0x44));
	hasStatisticsChanged = true;

	// 'CLoadingScreen::Update' also counts frames in which 'Start3D' fails
	lastLoadingScreenFrame = UINT_MAX;
	return result;
}

static void __fastcall HUDBarRender_Hook(int thisPtr, int)
{
	HUDBarRender(thisPtr);

	int loadingScreen = thisPtr - 0x6B0; // 'm_LoadProgress'
	uint32_t frameCounter = *(uint32_t*)(loadingScreen + 0x1744);

	// 'CLoadingScreen::Init' sets 'm_nFrameCounter' to 0 for each loading screen
	if (frameCounter <= lastLoadingScreenFrame)
	{
		isStatisticsVisible = isStatisticsPending;
		isStatisticsPending = false;
	}

	lastLoadingScreenFrame = frameCounter;

	if (isStatisticsVisible)
	{
		RenderMissionStatistics(loadingScreen + 0x128);
	}
}

static void __fastcall ScreenPostloadHelpRender_Hook(int thisPtr, int)
{
	int help = thisPtr + 0x484;

	// CLTGUITextCtrl::Render
	reinterpret_cast<void(__thiscall*)(int)>(*(DWORD*)(*(DWORD*)help + 0x10))(help);

	if (isStatisticsVisible)
	{
		RenderMissionStatistics(thisPtr + 0x2AC);
	}
}
