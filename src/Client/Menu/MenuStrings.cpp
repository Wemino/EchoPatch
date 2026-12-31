#pragma once

#include "../../Globals.cpp"
#include "../Client.cpp"
#include "../Display/HUDScaling.cpp"
#include "../../Controller/Controller.hpp"
#include "MenuOptions.cpp"

// ===================================================================================================
//  SDLGamepadSupport & FPSLimitMenuOption & EchoPatchMenu & DisplayModeMenuOption & ExpansionsMenu
// ===================================================================================================

static int stringDatabase = 0;
static const char* const inputStrings[] = { "IDS_QUICKSAVE", "ScreenFailure_PressAnyKey" };

struct MenuString
{
	const char* id;
	const wchar_t* text;
};

static constexpr MenuString MenuStrings[] =
{
	{ "IDS_HELP_CONTROLLER_SENSITIVITY", L"Adjust the sensitivity of the analog sticks." },
	{ "IDS_HELP_EDGE_ACCELERATION", L"Adjust the turn rate multiplier when the stick is pushed to the edge." },
	{ "IDS_HELP_RUMBLE", L"Enable or disable controller vibration feedback." },
	{ "IDS_HELP_GYRO_ENABLED", L"Enable or disable gyroscope aiming." },
	{ "IDS_HELP_GYRO_TYPE", L"Choose when gyro aiming is active." },
	{ "IDS_HELP_GYRO_PERSISTENCE_ENABLED", L"Automatically save and load gyro calibration data upon reconnection." },
	{ "IDS_HELP_GYRO_SENSITIVITY", L"Adjust the sensitivity of the gyroscope." },
	{ "IDS_HELP_GYRO_SMOOTHING", L"Adjust smoothing applied to gyroscope input." },
	{ "IDS_HELP_TOUCHPAD", L"Enable or disable touchpad functionality." },
	{ "IDS_HELP_BUTTON_MAPPING", L"Change the actions assigned to the controller buttons." },
	{ "IDS_HELP_BINDINGS_FACE", L"Change the actions assigned to the face buttons." },
	{ "IDS_HELP_BINDINGS_SHOULDERS", L"Change the actions assigned to the shoulder buttons and triggers." },
	{ "IDS_HELP_BINDINGS_DPAD", L"Change the actions assigned to the directional pad." },
	{ "IDS_HELP_BINDINGS_STICKS", L"Change the actions assigned to the stick buttons and menu buttons." },
	{ "IDS_HELP_BINDINGS_EXTRA", L"Change the actions assigned to the share/capture button and the back paddles." },
	{ "IDS_HELP_BINDING_PRESS", L"Action performed when the button is pressed." },
	{ "IDS_HELP_BINDING_HOLD", L"Action performed when the button is held. A button with a hold action performs its press action on release." },
	{ "IDS_HELP_HOLD_DURATION", L"How long a button must be held to perform its hold action. Applies to every button." },
	{ "IDS_HELP_RESTORE_BINDINGS", L"Restore the default controller button mapping." },
	{ "IDS_HELP_FPS_LIMIT", L"Maximum framerate when V Sync is on." },
	{ "IDS_HELP_DISPLAY_MODE", L"Fullscreen, fullscreen borderless or windowed. Alt+Enter toggles windowed mode." },

	{ "IDS_HELP_ECHOPATCH", L"Change the settings of EchoPatch." },
	{ "IDS_HELP_ECHOPATCH_GRAPHICS", L"DirectX 12, FPS limiter, reflections, supersampling, model detail and persistent world." },
	{ "IDS_HELP_ECHOPATCH_DISPLAY", L"Field of view, HUD scaling and cutscene letterbox." },
	{ "IDS_HELP_ECHOPATCH_MOUSE", L"Mouse sensitivity multiplier." },
	{ "IDS_HELP_ECHOPATCH_MEMORY", L"Memory usage of the game." },
	{ "IDS_HELP_HIGH_RESOLUTION_REFLECTIONS", L"Sharper reflections and security camera screens." },
	{ "IDS_HELP_DIRECTX_12", L"Renders the game with DirectX 12. The game stays on DirectX 9 when DirectX 12 cannot be used. Requires a restart." },
	{ "IDS_HELP_FPS_LIMITER", L"Caps the framerate whether V Sync is on or off. Replaces the FPS Limit of the display options." },
	{ "IDS_HELP_SUPERSAMPLING", L"Renders the 3D scene at a higher resolution. Turns off FSAA." },
	{ "IDS_HELP_MAXIMUM_MODEL_DETAIL", L"Always uses the most detailed models." },
	{ "IDS_HELP_PERSISTENT_WORLD", L"Blood stains, bullet holes, debris and shell casings no longer disappear. Requires a restart." },
	{ "IDS_HELP_SAVE_PERSISTENT_WORLD", L"Keeps the persistent world when loading a save. Requires a restart." },
	{ "IDS_HELP_FIELD_OF_VIEW", L"Field of view of the player." },
	{ "IDS_HELP_HUD_SCALING", L"Scales the HUD with the resolution." },
	{ "IDS_HELP_SMALL_TEXT_SIZE", L"Size of the subtitles and other small texts when HUD Scaling is on." },
	{ "IDS_HELP_LETTERBOX", L"Black bars during cutscenes." },
	{ "IDS_HELP_SENSITIVITY_MULTIPLIER", L"Multiplies the mouse sensitivity of the game." },
	{ "IDS_HELP_REDUCE_TEXTURE_MEMORY", L"Experimental and potentially unstable. Keeps textures in video memory only. Requires a restart." },
	{ "IDS_HELP_4GB_PATCH", L"Lets the game use 4GB of memory instead of 2GB. Requires a restart." },
	{ "IDS_HELP_INFINITE_FLASHLIGHT", L"The flashlight never runs out of battery." },
	{ "IDS_HELP_CUSTOM_WEAPON_CAPACITY", L"Lets Weapon Capacity change how many weapons can be carried. Requires a restart." },
	{ "IDS_HELP_WEAPON_CAPACITY", L"How many weapons can be carried. Lowering it needs a new save from a new game. Requires a restart." },
	{ "IDS_HELP_DOOR_BASHING", L"Melee attacks and explosions bash doors open, like in the expansions." },
	{ "IDS_HELP_UNCAP_DISMEMBERMENT", L"Removes the limits on how often bodies get dismembered and how many dismembered bodies a level can have." },
	{ "IDS_HELP_GIB_FREQUENCY_CAP", L"How many kills have to pass after a body gibs before another body can gib. 0 removes the limit, the game uses 5." },
	{ "IDS_HELP_ACCURACY_PENALTY", L"Off removes the spread from moving, turning and recoil, as if zoomed in and standing still." },
	{ "IDS_HELP_MISSION_STATISTICS", L"Shows the accuracy, kills, head shots and times hit of the finished mission on the loading screen of the next one." },

	{ "IDS_HELP_EXPANSIONS", L"Play F.E.A.R., Extraction Point or Perseus Mandate." },
	{ "IDS_HELP_PLAY_FEAR", L"Go back to F.E.A.R." },
	{ "IDS_HELP_PLAY_FEARXP", L"Play F.E.A.R. Extraction Point." },
	{ "IDS_HELP_PLAY_FEARXP2", L"Play F.E.A.R. Perseus Mandate." },
	{ "IDS_HELP_STARTUP_GAME", L"What to start when starting the game." },
	{ "IDS_HELP_SKIP_INTRO_ON_GAME_SWITCH", L"Goes straight to the main menu when changing the game from this menu." },

	{ "IDS_SELECT", L"Select" },
	{ "IDS_CATEGORY", L"Category" },
};

static const wchar_t* GetControllerString(const char* id)
{
	if (strcmp(id, "IDS_QUICKSAVE") == 0)
		return L"Quick save";

	if (strcmp(id, "ScreenFailure_PressAnyKey") == 0)
	{
		if (wchar_t glyph = GetGamepadButtonGlyph(GetGamepadMenuButton(false)))
		{
			static wchar_t text[96];
			swprintf_s(text, L"Press %c to return to the main menu.\nPress any other button to continue.", glyph);
			return text;
		}

		switch (GetGamepadStyle())
		{
			case GamepadStyle::PlayStation:
				return L"Press Circle to return to the main menu.\nPress any other button to continue.";
			case GamepadStyle::Nintendo:
				return L"Press B to return to the main menu.\nPress any other button to continue.";
			case GamepadStyle::Xbox:
			default:
				return L"Press B to return to the main menu.\nPress any other button to continue.";
		}
	}

	return nullptr;
}

static const wchar_t* __stdcall LoadGameString_Hook(int ptr, char* String)
{
	stringDatabase = ptr;

	for (const MenuString& menuString : MenuStrings)
	{
		if (strcmp(String, menuString.id) == 0)
			return menuString.text;
	}

	if (const wchar_t* label = MenuOptions::GetSliderLabel(String))
		return label;

	if (strcmp(String, "IDS_HELP_ECHOPATCH_EXTRA") == 0)
	{
		if (g_State.CurrentFEARGame == FEAR)
			return L"Flashlight, weapon capacity, door bashing, dismemberment, accuracy and mission statistics.";

		return (g_State.CurrentFEARGame == FEARMP) ? L"Flashlight, weapon capacity, dismemberment and accuracy." : L"Flashlight, weapon capacity, dismemberment, accuracy and mission statistics.";
	}

	if (strcmp(String, "IDS_HELP_HUD_SIZE") == 0)
	{
		static wchar_t text[128];
		swprintf_s(text, L"Size of the HUD when HUD Scaling is on, up to %.2fx at this resolution. Some texts can touch each other above 1.50x.", std::floor(GetMaxHUDCustomScalingFactor() * 100.0f) / 100.0f);
		return (g_State.currentWidth != 0) ? text : L"Size of the HUD when HUD Scaling is on.";
	}

	if (strcmp(String, "IDS_QUICKSAVE") == 0 || strcmp(String, "ScreenFailure_PressAnyKey") == 0)
	{
		if (g_State.hasButtonGlyphs)
		{
			static wchar_t s_inputStringChars[std::size(inputStrings)][2];

			for (int i = 0; i < (int)std::size(inputStrings); i++)
			{
				if (strcmp(inputStrings[i], String) == 0)
				{
					s_inputStringChars[i][0] = INPUT_STRING_CHAR + i;
					return s_inputStringChars[i];
				}
			}
		}

		if (ShouldShowControllerPrompts())
		{
			return GetControllerString(String);
		}
	}

	return LoadGameString(ptr, String);
}

static bool __stdcall DEditLoadModule_Hook(const char* pszProjectPath)
{
	// Load StringEditRuntime.dll
	bool res = DEditLoadModule(pszProjectPath);

	// Get and hook 'LoadString'
	DWORD addr = ScanModuleSignature(g_State.GameClient, "8B 4C 24 18 03 C1 8B 0D ?? ?? ?? ?? 03 F7 85 C9", "LoadString", -1, false);

	if (addr != 0)
	{
		int StringEditRuntimePtr = MemoryHelper::ReadMemory<int>(addr + 0x8);
		int StringEditRuntime = MemoryHelper::ReadMemory<int>(StringEditRuntimePtr);
		int vTable = MemoryHelper::ReadMemory<int>(StringEditRuntime);
		int pLoadString = MemoryHelper::ReadMemory<int>(vTable + 0x1C);

		HookHelper::BeginBatch(true);
		HookHelper::ApplyHook((void*)pLoadString, &LoadGameString_Hook, (LPVOID*)&LoadGameString);
		HookHelper::EndBatch();
	}

	return res;
}
