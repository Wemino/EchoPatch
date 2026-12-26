#pragma once

#include "../../Globals.cpp"
#include "../Client.cpp"
#include "../../Engine/Misc/ConsoleVariableHook.cpp"

static float scalingFactorText = 0.0f;
static float scalingFactorScores = 0.0f;
static float scalingFactorMessages = 1.0f;
static bool updateHUD = false;
static bool isRenderingHUD = false;
static DWORD gameDatabaseAddr = 0;
static DWORD crosshairLockedDotAddr = 0;
static DWORD crosshairPreviewAddr = 0;
static int CHUDMgr = 0;
static int CHUDPaused = 0;
static int CHUDNavMarkerMgr = 0;

struct HudScalingRule
{
	std::unordered_set<std::string_view> attributes;
	float* scalingFactorPtr;
};

static const std::unordered_map<std::string_view, HudScalingRule> hudScalingRules =
{
	{"HUDHealth",            {{"AdditionalPoint", "IconSize", "IconOffset", "TextOffset"}, &g_State.scalingFactor}},
	{"HUDDialogue",          {{"AdditionalPoint", "IconSize", "TextOffset"}, &g_State.scalingFactor}},
	{"HUDGrenadeList",       {{"AdditionalPoint", "IconSize", "TextOffset"}, &g_State.scalingFactor}},
	{"HUDWeapon",            {{"AdditionalPoint", "IconSize", "TextOffset"}, &g_State.scalingFactor}},
	{"HUDArmor",             {{"IconSize", "IconOffset", "TextOffset"}, &g_State.scalingFactor}},
	{"HUDSwap",              {{"IconSize", "IconOffset", "TextOffset"}, &scalingFactorText}},
	{"HUDGear",              {{"AdditionalPoint", "IconSize", "IconOffset", "TextOffset"}, &g_State.scalingFactor}},
	{"HUDGrenade",           {{"IconSize", "IconOffset", "TextOffset"}, &g_State.scalingFactor}},
	{"HUDAmmo",              {{"IconSize", "IconOffset", "TextOffset"}, &g_State.scalingFactor}},
	{"HUDFlashlight",        {{"IconSize", "IconOffset"}, &g_State.scalingFactor}},
	{"HUDSlowMo2",           {{"IconSize", "IconOffset"}, &g_State.scalingFactor}},
	{"HUDActivateObject",    {{"IconSize", "IconOffset", "TextOffset"}, &g_State.scalingFactor}},
	{"HUDDecision",          {{"IconSize", "TextOffset"}, &g_State.scalingFactor}},
	{"HUDRadio",             {{"IconSize", "TextOffset"}, &g_State.scalingFactor}},
	{"HUDCrosshair",         {{"TextOffset"}, &scalingFactorText}},
	{"HUDCTFFlag",           {{"IconSize", "IconOffset"}, &g_State.scalingFactor}},
	{"HUDCTFBaseFriendly",   {{"IconSize", "IconOffset"}, &g_State.scalingFactor}},
	{"HUDCTFBaseEnemy",      {{"IconSize", "IconOffset"}, &g_State.scalingFactor}},
	{"HUDControlPoint",      {{"IconSize", "IconOffset", "TextOffset"}, &g_State.scalingFactor}},
	{"HUDControlPointBar",   {{"TextOffset"}, &g_State.scalingFactor}},
	{"HUDRespawn",           {{"AdditionalPoint", "IconSize", "TextOffset"}, &g_State.scalingFactor}},
	{"HUDVote",              {{"TextOffset"}, &g_State.scalingFactor}},
	{"HUDDistance",          {{"IconSize", "IconOffset"}, &g_State.scalingFactor}},
};

struct LayoutScale
{
	const char* record;
	const char* attribute;
	int valueIndex;
	const float* scalingFactor;
};

static const LayoutScale layoutScales[] =
{
	{ "HUDChatInput", "TextSize", -1, &scalingFactorText },
	{ "HUDChatMessage", "TextSize", -1, &scalingFactorText },
	{ "HUDCrosshair", "TextSize", -1, &scalingFactorText },
	{ "HUDGameMessage", "TextSize", -1, &scalingFactorText },
	{ "HUDPlayerList", "TextSize", -1, &scalingFactorText },
	{ "HUDSubtitle", "TextSize", -1, &scalingFactorText },
	{ "HUDSwap", "TextSize", -1, &scalingFactorText },
	{ "HUDScores", "TextSize", -1, &scalingFactorScores },

	// Column widths and header text size
	{ "HUDScores", "AdditionalInt", -1, &scalingFactorScores },

	// Medkit prompt, timer and penalty text sizes
	{ "HUDHealth", "AdditionalInt", 2, &g_State.scalingFactor },
	{ "HUDRespawn", "AdditionalInt", -1, &g_State.scalingFactor },

	// Bars, insignia, meters and icon
	{ "HUDSlowMo2", "AdditionalFloat", 0, &g_State.scalingFactor },
	{ "HUDSlowMo2", "AdditionalRect", -1, &g_State.scalingFactor },
	{ "HUDFlashlight", "AdditionalFloat", 0, &g_State.scalingFactor },
	{ "HUDFlashlight", "AdditionalRect", -1, &g_State.scalingFactor },
	{ "HUDDialogue", "AdditionalRect", -1, &g_State.scalingFactor },
	{ "HUDControlPointBar", "AdditionalRect", -1, &g_State.scalingFactor },

	// Width of the lines
	{ "HUDChatMessage", "AdditionalInt", 0, &scalingFactorMessages },
	{ "HUDGameMessage", "AdditionalInt", 0, &scalingFactorMessages }
};

static constexpr float DialogueFrameRight = 170.0f / 256.0f;

struct DialogueTextFit
{
	std::wstring text;
	uint32_t fontHeight = 0;
	int maxWidth = 0;
	uint32_t fittedHeight = 0;
	float offsetY = 0.0f;
};

static DialogueTextFit dialogueTextFits[2];

static int ScaleValue(int value, float scalingFactor)
{
	return static_cast<int>(std::lround(value * scalingFactor));
}

// ======================
// Layout
// ======================

enum class DatabaseSlot
{
	OpenExistingDatabase = 0,
	ReleaseDatabase = 6,
	GetCategory = 7,
	GetRecord = 14,
	GetNumRecords = 15,
	GetRecordByIndex = 16,
	GetAttribute = 22,
	GetNumAttributes = 23,
	GetAttributeByIndex = 24
};

enum class AttributeType : BYTE
{
	Float = 2,
	Int32 = 3,
	Vector2 = 6,
	Vector4 = 8
};

// In GameDatabase.dll, the values of the vectors are pointers
struct DatabaseAttribute
{
	const char* name;
	int hRecord;
	uint16_t numValues;
	AttributeType type;
	BYTE usage;
	int* values;
};

struct LayoutValue
{
	int original;
	float vector[4];
};

static std::unordered_map<int*, LayoutValue> layoutValues;

template <typename T, typename... Args>
static T CallDatabase(DatabaseSlot slot, Args... args)
{
	int database = MemoryHelper::ReadMemory<int>(gameDatabaseAddr);
	int function = *(int*)(*(int*)database + static_cast<int>(slot) * 4);
	return reinterpret_cast<T(__thiscall*)(int, Args...)>(function)(database, args...);
}

static int OpenLayoutDatabase()
{
	return CallDatabase<int>(DatabaseSlot::OpenExistingDatabase, g_State.IsExpansion() ? "DatabaseLocalized\\FEARXPL.Gamdb00p" : "DatabaseLocalized\\FEARL.Gamdb00p");
}

static void ScaleLayoutAttribute(const DatabaseAttribute* attribute, int valueIndex, float scalingFactor)
{
	if (!attribute)
		return;

	for (int i = 0; i < attribute->numValues; i++)
	{
		if (valueIndex != -1 && valueIndex != i)
			continue;

		int* value = &attribute->values[i];
		LayoutValue& layoutValue = layoutValues.try_emplace(value, LayoutValue{ *value }).first->second;

		if (attribute->type == AttributeType::Int32)
		{
			*value = ScaleValue(layoutValue.original, scalingFactor);
		}
		else if (attribute->type == AttributeType::Float)
		{
			*(float*)value = *(float*)&layoutValue.original * scalingFactor;
		}
		else if (attribute->type == AttributeType::Vector2 || attribute->type == AttributeType::Vector4)
		{
			// Equal vectors are only stored once, each attribute gets its own
			const float* vector = (const float*)layoutValue.original;
			bool isRounded = strcmp(attribute->name, "AdditionalRect") != 0;
			for (int j = 0; j < (attribute->type == AttributeType::Vector2 ? 2 : 4); j++)
			{
				layoutValue.vector[j] = isRounded ? std::round(vector[j] * scalingFactor) : vector[j] * scalingFactor;
			}

			*value = (int)layoutValue.vector;
		}
	}
}

static void ScaleHUDAttribute(const char* record, const DatabaseAttribute* attribute)
{
	for (const LayoutScale& scale : layoutScales)
	{
		if (strcmp(scale.record, record) == 0 && strcmp(scale.attribute, attribute->name) == 0)
		{
			ScaleLayoutAttribute(attribute, scale.valueIndex, *scale.scalingFactor);
			return;
		}
	}

	std::string_view name(attribute->name);
	auto hudEntry = hudScalingRules.find(record);

	if (hudEntry != hudScalingRules.end() && hudEntry->second.attributes.contains(name))
	{
		ScaleLayoutAttribute(attribute, -1, *hudEntry->second.scalingFactorPtr);
	}
	else if (name == "TextSize" || name.ends_with(".ImageRect"))
	{
		ScaleLayoutAttribute(attribute, -1, g_State.scalingFactor);
	}
}

static void ScaleLayoutTexts(const char* category, const char* textSize, float scalingFactor)
{
	int hDatabase = OpenLayoutDatabase();
	if (!hDatabase)
		return;

	int hCategory = CallDatabase<int>(DatabaseSlot::GetCategory, hDatabase, category);
	for (int i = 0; i < CallDatabase<int>(DatabaseSlot::GetNumRecords, hCategory); i++)
	{
		int hRecord = CallDatabase<int>(DatabaseSlot::GetRecordByIndex, hCategory, i);
		ScaleLayoutAttribute(CallDatabase<const DatabaseAttribute*>(DatabaseSlot::GetAttribute, hRecord, textSize), -1, scalingFactor);
	}

	CallDatabase<void>(DatabaseSlot::ReleaseDatabase, hDatabase);
}

static float* GetHUDPosition(int hCategory, const char* record)
{
	int hRecord = CallDatabase<int>(DatabaseSlot::GetRecord, hCategory, record);
	const DatabaseAttribute* attribute = CallDatabase<const DatabaseAttribute*>(DatabaseSlot::GetAttribute, hRecord, "BasePos");

	ScaleLayoutAttribute(attribute, 0, 1.0f);
	return attribute ? (float*)attribute->values[0] : nullptr;
}

static void MoveHUDItems(int hCategory)
{
	float* flashlight = GetHUDPosition(hCategory, "HUDFlashlight");
	float* grenadeList = GetHUDPosition(hCategory, "HUDGrenadeList");

	if (!HUDScaling || !flashlight || !grenadeList)
		return;

	float scale = g_State.scalingFactor * 480.0f / g_State.currentHeight;

	// Between the health with its hint and the first line of the subtitles
	flashlight[1] = std::min(flashlight[1], std::max(415.0f, 480.0f - 59.0f * scale));

	// Between the weapon list and the flashlight, the expansions have one more type of grenade
	if (EnableCustomMaxWeaponCapacity)
	{
		float weaponListEnd = 66.0f + ((MaxWeaponCapacity - 2) * 25 + 74) * scale;
		grenadeList[1] = std::max(grenadeList[1], std::min(weaponListEnd, flashlight[1] - (g_State.IsExpansion() ? 154.0f : 129.0f) * scale));
	}
}

static void ScaleLayout()
{
	int hDatabase = OpenLayoutDatabase();
	if (!hDatabase)
		return;

	int hCategory = CallDatabase<int>(DatabaseSlot::GetCategory, hDatabase, "Interface/HUD");
	for (int i = 0; i < CallDatabase<int>(DatabaseSlot::GetNumRecords, hCategory); i++)
	{
		int hRecord = CallDatabase<int>(DatabaseSlot::GetRecordByIndex, hCategory, i);
		for (int j = 0; j < CallDatabase<int>(DatabaseSlot::GetNumAttributes, hRecord); j++)
		{
			ScaleHUDAttribute(*(const char**)hRecord, CallDatabase<const DatabaseAttribute*>(DatabaseSlot::GetAttributeByIndex, hRecord, j));
		}
	}

	MoveHUDItems(hCategory);
	CallDatabase<void>(DatabaseSlot::ReleaseDatabase, hDatabase);

	ScaleLayoutTexts("Interface/Credits/LineLayout", "TextSize", g_State.scalingFactor);
}

// ======================
// HUDScaling
// ======================

// Initialize the HUD
static bool __fastcall HUDInit_Hook(int thisPtr, int)
{
	CHUDMgr = thisPtr;
	ScaleLayout();
	return HUDInit(thisPtr);
}

static void __fastcall HUDRender_Hook(int thisPtr, int, int eHUDRenderLayer)
{
	isRenderingHUD = true;
	HUDRender(thisPtr, eHUDRenderLayer);
	isRenderingHUD = false;

	if (updateHUD)
	{
		*(DWORD*)(thisPtr + 0x14) = -1;  // Force full HUD refresh (update health bar)
		updateHUD = false;
	}
}

static bool __fastcall HUDWeaponListInit_Hook(int thisPtr, int)
{
	g_State.CHUDWeaponList = thisPtr;
	return HUDWeaponListInit(thisPtr);
}

static bool __fastcall HUDGrenadeListInit_Hook(int thisPtr, int)
{
	g_State.CHUDGrenadeList = thisPtr;
	return HUDGrenadeListInit(thisPtr);
}

static void __fastcall HUDPausedInit_Hook(int thisPtr, int)
{
	CHUDPaused = thisPtr;
	HUDPausedInit(thisPtr);
}

// Scale the drop shadow offset of the HUD texts
static int __fastcall GUIStringRender_Hook(int thisPtr, int)
{
	BYTE dropShadow = *(BYTE*)(thisPtr + 0x54);

	if (!isRenderingHUD || dropShadow == 0)
		return GUIStringRender(thisPtr);

	*(BYTE*)(thisPtr + 0x54) = static_cast<BYTE>(std::clamp(ScaleValue(dropShadow, g_State.scalingFactor), 1, 255));
	int result = GUIStringRender(thisPtr);
	*(BYTE*)(thisPtr + 0x54) = dropShadow;
	return result;
}

static bool MeasureString(int textureString, const wchar_t* text, const BYTE* fontInfo, uint32_t fontHeight, int* extents)
{
	// CFontInfo, the height is after the typeface
	BYTE font[0x28];
	memcpy(font, fontInfo, sizeof(font));
	*(uint32_t*)(font + 0x20) = fontHeight;

	int hString = TextureStringCreate(textureString, text, (int)font);
	if (!hString)
		return false;

	bool result = TextureStringGetStringExtents(textureString, hString, extents) == 0;
	TextureStringRelease(textureString, hString);
	return result;
}

static int GetStringWidth(int textureString, const wchar_t* text, const BYTE* fontInfo, uint32_t fontHeight)
{
	int extents[4];
	return MeasureString(textureString, text, fontInfo, fontHeight, extents) ? extents[2] - extents[0] : -1;
}

static uint32_t FindFittingFontHeight(int textureString, const wchar_t* text, const BYTE* fontInfo, uint32_t fontHeight, int width, int maxWidth)
{
	uint32_t minHeight = std::max(fontHeight / 2, 1u);
	if (fontHeight <= minHeight)
		return fontHeight;

	uint32_t height = std::clamp((uint32_t)(fontHeight * (float)maxWidth / width), minHeight, fontHeight - 1);
	width = GetStringWidth(textureString, text, fontInfo, height);

	while (width > maxWidth && height > minHeight)
	{
		width = GetStringWidth(textureString, text, fontInfo, --height);
	}

	while (width >= 0 && width <= maxWidth && height + 1 < fontHeight)
	{
		int nextWidth = GetStringWidth(textureString, text, fontInfo, height + 1);
		if (nextWidth < 0 || nextWidth > maxWidth)
			break;

		height++;
		width = nextWidth;
	}

	return height;
}

static float FitDialogueString(int textureString, int guiString, uint32_t fontHeight, float textRight, DialogueTextFit& fit)
{
	if (*(int*)(guiString + 0x2C) != 0 || *(uint32_t*)(guiString + 0x44) == 0)
		return 0.0f;

	const wchar_t* text = *(uint32_t*)(guiString + 0x48) < 8 ? (const wchar_t*)(guiString + 0x34) : *(const wchar_t**)(guiString + 0x34);
	int maxWidth = (int)(textRight - *(float*)(guiString + 0x60));
	if (maxWidth <= 0)
		return 0.0f;

	if (fit.text != text || fit.fontHeight != fontHeight || fit.maxWidth != maxWidth)
	{
		const BYTE* fontInfo = (const BYTE*)guiString;
		int extents[4];
		bool isMeasured = MeasureString(textureString, text, fontInfo, fontHeight, extents);

		fit.text = text;
		fit.fontHeight = fontHeight;
		fit.maxWidth = maxWidth;
		fit.fittedHeight = fontHeight;
		fit.offsetY = 0.0f;

		if (isMeasured && extents[2] - extents[0] > maxWidth)
		{
			int fittedExtents[4];
			fit.fittedHeight = FindFittingFontHeight(textureString, text, fontInfo, fontHeight, extents[2] - extents[0], maxWidth);

			if (MeasureString(textureString, text, fontInfo, fit.fittedHeight, fittedExtents))
				fit.offsetY = floorf(((extents[3] - extents[1]) - (fittedExtents[3] - fittedExtents[1])) / 2.0f + 0.5f);
		}
	}

	// Like CLTGUIString::SetFont, the texture is made again at the new height when it renders
	if (*(uint32_t*)(guiString + 0x20) != fit.fittedHeight)
	{
		*(uint32_t*)(guiString + 0x20) = fit.fittedHeight;

		int& hString = *(int*)(guiString + 0x28);
		if (hString)
		{
			TextureStringRelease(textureString, hString);
			hString = 0;
		}
	}

	return fit.offsetY;
}

static void __fastcall HUDDialogueRender_Hook(int thisPtr, int)
{
	int textureString = MemoryHelper::ReadMemory<int>(g_State.textureStringAddr);
	uint32_t fontHeight = *(uint32_t*)(thisPtr + 0x14C);

	if (!HUDScaling || !textureString || fontHeight == 0)
	{
		HUDDialogueRender(thisPtr);
		return;
	}

	// Top left and top right corners of the box
	float boxLeft = *(float*)(thisPtr + 0xA0);
	float boxRight = *(float*)(thisPtr + 0xB8);
	float textRight = boxLeft + (boxRight - boxLeft) * DialogueFrameRight;

	int text = thisPtr + 0x14;
	int name = thisPtr + 0x214;
	float textOffsetY = FitDialogueString(textureString, text, fontHeight, textRight, dialogueTextFits[0]);
	float nameOffsetY = FitDialogueString(textureString, name, fontHeight, textRight, dialogueTextFits[1]);

	// Only while it renders, the positions are set by the layout
	float textY = *(float*)(text + 0x64);
	float nameY = *(float*)(name + 0x64);
	*(float*)(text + 0x64) += textOffsetY;
	*(float*)(name + 0x64) += nameOffsetY;

	HUDDialogueRender(thisPtr);

	*(float*)(text + 0x64) = textY;
	*(float*)(name + 0x64) = nameY;
}

// The nav markers sizes are in pixels, those of the teammates are scaled by the X and Y ratios
static float GetNavMarkerScalingFactor(int thisPtr)
{
	// Only the games scaling the teammates have the flag
	if (g_State.interfaceResMgrAddr == 0 || !*(bool*)(thisPtr + 0x2D4))
		return g_State.scalingFactor;

	// The size they have in 4:3, with the custom scaling
	int interfaceResMgr = MemoryHelper::ReadMemory<int>(g_State.interfaceResMgrAddr);
	float ratio = std::min(*(float*)(interfaceResMgr + 0x10), *(float*)(interfaceResMgr + 0x14));
	return ratio * g_State.scalingFactor / std::max(1.0f, std::min(g_State.currentWidth / BASE_WIDTH, g_State.currentHeight / BASE_HEIGHT));
}

// Scale the icon, arrow, range and text offsets of a nav marker while it renders
static void RenderScaledNavMarker(void(__thiscall* render)(int), int thisPtr)
{
	float* vectors = reinterpret_cast<float*>(thisPtr + 0x25C);
	float defaultVectors[10];
	memcpy(defaultVectors, vectors, sizeof(defaultVectors));

	float scalingFactor = GetNavMarkerScalingFactor(thisPtr);
	for (int i = 0; i < 10; i++)
	{
		vectors[i] *= scalingFactor;
	}

	// Already scaled, the ratios aren't applied
	bool* isScaled = reinterpret_cast<bool*>(thisPtr + 0x2D4);
	bool wasScaled = false;
	if (g_State.interfaceResMgrAddr != 0)
	{
		wasScaled = *isScaled;
		*isScaled = false;
	}

	render(thisPtr);

	if (g_State.interfaceResMgrAddr != 0) *isScaled = wasScaled;
	memcpy(vectors, defaultVectors, sizeof(defaultVectors));
}

static void __fastcall HUDNavMarkerRender_Hook(int thisPtr, int)
{
	if (!HUDScaling)
	{
		HUDNavMarkerRender(thisPtr);
		return;
	}

	RenderScaledNavMarker(HUDNavMarkerRender, thisPtr);
}

static void __fastcall HUDNavMarkerRenderArrow_Hook(int thisPtr, int)
{
	if (!HUDScaling)
	{
		HUDNavMarkerRenderArrow(thisPtr);
		return;
	}

	RenderScaledNavMarker(HUDNavMarkerRenderArrow, thisPtr);
}

// Scale the text of the nav markers, it is only sized by the Y ratio for those of the teammates
static void __fastcall HUDNavMarkerScaleChanged_Hook(int thisPtr, int)
{
	if (!HUDScaling)
	{
		HUDNavMarkerScaleChanged(thisPtr);
		return;
	}

	float* yRatio = reinterpret_cast<float*>(MemoryHelper::ReadMemory<int>(g_State.interfaceResMgrAddr) + 0x14);
	bool* isScaled = reinterpret_cast<bool*>(thisPtr + 0x2D4);
	const float defaultYRatio = *yRatio;
	const bool wasScaled = *isScaled;

	*yRatio = GetNavMarkerScalingFactor(thisPtr);
	*isScaled = true;
	HUDNavMarkerScaleChanged(thisPtr);
	*yRatio = defaultYRatio;
	*isScaled = wasScaled;
}

static bool __fastcall HUDNavMarkerMgrInit_Hook(int thisPtr, int)
{
	CHUDNavMarkerMgr = thisPtr;

	// Only for the range, its texture is made at this size
	ScaleLayoutTexts("Interface/NavMarkerLayouts", "Text Size", g_State.scalingFactor);
	bool result = HUDNavMarkerMgrInit(thisPtr);
	ScaleLayoutTexts("Interface/NavMarkerLayouts", "Text Size", 1.0f);
	return result;
}

// ======================
// HUD Reinitialization
// ======================

// What the game gave to the HUD items, they are made again when the HUD is reinitialized
struct HUDItemsState
{
	std::vector<int> navMarkers;
	std::vector<std::array<BYTE, 0x12>> timers;
	std::vector<bool> ctfFlags;
	bool isPausedVisible = false;
	bool isCrosshairEnabled = true;
};

// The HUD items made by this Init, in the order of CHUDMgr::Init
static std::vector<int> FindHUDItems(DWORD init)
{
	std::vector<int> items;
	int* item = *reinterpret_cast<int**>(CHUDMgr + 0x47C);
	int* end = *reinterpret_cast<int**>(CHUDMgr + 0x480);

	for (; item != end; item++)
	{
		if (init != 0 && MemoryHelper::ReadMemory<DWORD>(*reinterpret_cast<int*>(*item) + 0x4) == init)
			items.push_back(*item);
	}

	return items;
}

// The second item made by CHUDMgr::Init
static int GetHUDCrosshair()
{
	return (*reinterpret_cast<int**>(CHUDMgr + 0x47C))[1];
}

static HUDItemsState SaveHUDItemsState()
{
	HUDItemsState state;

	if (CHUDNavMarkerMgr != 0)
	{
		int* begin = *reinterpret_cast<int**>(CHUDNavMarkerMgr + 0x1C4);
		int* end = *reinterpret_cast<int**>(CHUDNavMarkerMgr + 0x1C8);
		state.navMarkers.assign(begin, end);
	}

	// Time, time left, paused and drawn, set by the server
	for (int timer : FindHUDItems(reinterpret_cast<DWORD>(HUDTimerInit)))
	{
		std::array<BYTE, 0x12> timerState;
		memcpy(timerState.data(), reinterpret_cast<void*>(timer + 0x1C0), timerState.size());
		state.timers.push_back(timerState);
	}

	// Carrying the flag
	for (int ctfFlag : FindHUDItems(reinterpret_cast<DWORD>(HUDCTFFlagInit)))
	{
		state.ctfFlags.push_back(*(bool*)(ctfFlag + 0x1C1));
	}

	if (CHUDPaused != 0)
	{
		state.isPausedVisible = *(bool*)(CHUDPaused + 0x202);
	}

	// Turned off by the server in some scenes
	state.isCrosshairEnabled = *(bool*)(GetHUDCrosshair() + 0x248);

	return state;
}

static void RestoreHUDItemsState(const HUDItemsState& state)
{
	if (CHUDNavMarkerMgr != 0 && HUDNavMarkerMgrAddMarker && GUIStringSetSourceString)
	{
		int rangeTexture = *(int*)(CHUDNavMarkerMgr + 0x1D4);
		for (int navMarker : state.navMarkers)
		{
			HUDNavMarkerMgrAddMarker(CHUDNavMarkerMgr, navMarker);
			GUIStringSetSourceString(navMarker + 0xF4, rangeTexture);
		}

		// ScaleChanged of the markers
		auto scaleChanged = reinterpret_cast<void(__thiscall*)(int)>(MemoryHelper::ReadMemory<DWORD>(*(int*)CHUDNavMarkerMgr + 0x18));
		scaleChanged(CHUDNavMarkerMgr);
	}

	std::vector<int> timers = FindHUDItems(reinterpret_cast<DWORD>(HUDTimerInit));
	for (size_t i = 0; i < timers.size() && i < state.timers.size(); i++)
	{
		memcpy(reinterpret_cast<void*>(timers[i] + 0x1C0), state.timers[i].data(), state.timers[i].size());

		// UpdateLayout, like CHUDTimer::SetTime
		auto updateLayout = reinterpret_cast<void(__thiscall*)(int)>(MemoryHelper::ReadMemory<DWORD>(*(int*)timers[i] + 0x20));
		updateLayout(timers[i]);
	}

	std::vector<int> ctfFlags = FindHUDItems(reinterpret_cast<DWORD>(HUDCTFFlagInit));
	for (size_t i = 0; i < ctfFlags.size() && i < state.ctfFlags.size(); i++)
	{
		*(bool*)(ctfFlags[i] + 0x1C1) = state.ctfFlags[i];

		// Update, like CHUDCTFFlag::SetHasFlag
		auto update = reinterpret_cast<void(__thiscall*)(int)>(MemoryHelper::ReadMemory<DWORD>(*(int*)ctfFlags[i] + 0x14));
		update(ctfFlags[i]);
	}

	// Shown by its Init, only hidden once the game is unpaused
	if (CHUDPaused != 0)
	{
		*(bool*)(CHUDPaused + 0x202) = state.isPausedVisible;
	}

	*(bool*)(GetHUDCrosshair() + 0x248) = state.isCrosshairEnabled;
}

static float GetMaxHUDCustomScalingFactor()
{
	float scalingFactor = std::max(1.0f, std::min(g_State.currentWidth / BASE_WIDTH, g_State.currentHeight / BASE_HEIGHT));

	// Armor next to the slow-mo bar and flashlight above the health, in the 640x480 layout
	return std::min(g_State.currentWidth / 640.0f * 1.07f, g_State.currentHeight / 480.0f * 1.38f) / scalingFactor;
}

static void UpdateHUDScaling()
{
	if (!HUDScaling && !EchoPatchMenu) return;

	// Calculate the new scaling factor
	g_State.scalingFactor = std::min(g_State.currentWidth / BASE_WIDTH, g_State.currentHeight / BASE_HEIGHT);

	// Don't downscale the HUD
	if (g_State.scalingFactor < 1.0f) g_State.scalingFactor = 1.0f;

	// Do not change the scaling of the crosshair
	g_State.scalingFactorCrosshair = g_State.scalingFactor;

	// Apply custom scaling for the text
	scalingFactorText = g_State.scalingFactor * SmallTextCustomScalingFactor;

	// Apply custom scaling to calculated scaling
	g_State.scalingFactor *= std::min(HUDCustomScalingFactor, GetMaxHUDCustomScalingFactor());

	// Turned off in the EchoPatch menu
	if (!HUDScaling)
	{
		g_State.scalingFactor = 1.0f;
		g_State.scalingFactorCrosshair = 1.0f;
		scalingFactorText = 1.0f;
	}

	// The scoreboard is sized in pixels, at most as large as it is at 640x480 so it stays on the screen
	scalingFactorScores = std::min(scalingFactorText, std::min(g_State.currentWidth / 640.0f, g_State.currentHeight / 480.0f));

	// Extraction Point doesn't scale the width of the messages by the X ratio
	scalingFactorMessages = HUDScaling && g_State.CurrentFEARGame == FEARXP ? g_State.currentWidth / 640.0f : 1.0f;

	// Scale the crosshair lines thickness, its dot on a locked target, the gap of its preview and the width of the pause message
	if (g_State.crosshairThicknessAddr != 0 && g_State.pausedWidthAddr != 0)
	{
		float crosshairThickness = std::max(1.0f, std::round(g_State.scalingFactorCrosshair));
		MemoryHelper::WriteMemory<float>(g_State.crosshairThicknessAddr, crosshairThickness);
		MemoryHelper::WriteMemory<float>(crosshairLockedDotAddr, crosshairThickness);
		MemoryHelper::WriteMemory<float>(crosshairLockedDotAddr + 5, crosshairThickness);
		MemoryHelper::WriteMemory<float>(crosshairPreviewAddr, 8.0f * g_State.scalingFactorCrosshair);
		MemoryHelper::WriteMemory<int>(g_State.pausedWidthAddr, static_cast<int>(std::lround(640 * g_State.scalingFactor)));
	}

	// Scale the bottom padding of the scoreboard frames, it holds the rows once their text is scaled
	if (g_State.scoresPaddingAddr != 0)
	{
		MemoryHelper::WriteMemory<BYTE>(g_State.scoresPaddingAddr, static_cast<BYTE>(std::min(std::lround(16 * scalingFactorScores), 127L)));
	}

	// If the resolution is updated
	if (CHUDMgr != 0)
	{
		bool isHUDVisible = *(bool*)(CHUDMgr + 0x8);
		HUDItemsState hudItemsState = SaveHUDItemsState();

		// Reinitialize the HUD
		HUDTerminate(CHUDMgr);
		HUDInit_Hook(CHUDMgr, 0);
		HUDWeaponListReset(g_State.CHUDWeaponList);
		HUDWeaponListUpdateTriggerNames(g_State.CHUDWeaponList);
		HUDGrenadeListUpdateTriggerNames(g_State.CHUDGrenadeList);
		HUDPausedInit(CHUDPaused);
		updateHUD = true;

		*(bool*)(CHUDMgr + 0x8) = isHUDVisible;
		RestoreHUDItemsState(hudItemsState);

		// Update the size of the crosshair
		SetConsoleVariableFloat("CrosshairSize", g_State.crosshairSize * g_State.scalingFactorCrosshair);
		SetConsoleVariableFloat("PerturbScale", GetPerturbScale());
	}
}
