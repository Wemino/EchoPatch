#pragma once

#include <set>

#include "../../Globals.cpp"
#include "../../Controller/ControllerBindings.cpp"
#include "../../Core/EngineInterface.cpp"
#include "../../Engine/DX12/DX12Mode.cpp"
#include "../../Engine/Misc/ConsoleVariableHook.cpp"
#include "../Display/HUDScaling.cpp"
#include "DisplayMenu.cpp"
#include "ScreenHelper.cpp"

namespace MenuOptions
{
    using namespace ScreenHelper;

    enum Page
    {
        PAGE_ECHOPATCH,
        PAGE_GRAPHICS,
        PAGE_DISPLAY,
        PAGE_MOUSE,
        PAGE_MEMORY,
        PAGE_EXTRA,
        PAGE_CONTROLLER,
        PAGE_BUTTON_MAPPING,
        PAGE_FACE_BUTTONS,
        PAGE_SHOULDERS,
        PAGE_DPAD,
        PAGE_STICKS,
        PAGE_EXTRA_BUTTONS,
        PAGE_EXPANSIONS,
        PAGE_COUNT
    };

    enum ControlType
    {
        TOGGLE,
        SLIDER,
        CYCLE
    };

    static constexpr int ALL_GAMES = 0xF;

    struct SettingPointer
    {
        bool* toggle = nullptr;
        int* integer = nullptr;
        float* number = nullptr;

        SettingPointer(bool* setting) : toggle(setting) {}
        SettingPointer(int* setting) : integer(setting) {}
        SettingPointer(float* setting) : number(setting) {}
    };

    // position = (value - base) * scale
    struct Range
    {
        ControlType type;
        int min = 0;
        int max = 1;
        int step = 1;
        float scale = 1.0f;
        float base = 0.0f;
        SliderText_t text = nullptr;
        int textWidth = 80;
    };

    struct Option
    {
        int page;
        const char* section;
        const char* key;
        SettingPointer setting;
        const wchar_t* label;
        const char* helpId;
        Range range;
        bool requiresRestart = false;
        void(*apply)() = nullptr;
        const char* requiredKey = nullptr;
        int games = ALL_GAMES;
        std::vector<std::wstring> strings;

        int* control = nullptr;
        int position = 0;
        int shownPosition = 0;
        float startupValue = 0.0f;
    };

    static constexpr Range SWITCH = { TOGGLE };
    static constexpr Range INVERTED_SWITCH = { TOGGLE, 0, 1, 1, -1.0f, 1.0f };

    // Multiplied by MouseAimMultiplier
    static constexpr float MOUSE_AIM_SENSITIVITY = 0.25f;

    static float s_mouseAimSensitivity = MOUSE_AIM_SENSITIVITY;
    static int s_holdDuration = ControllerBindings::DEFAULT_HOLD_TIME;

    static bool s_isDX12Changed = false;

    static bool s_isSSAAEnabled = false;
    static bool s_isRestartRenderNeeded = false;

    // =========================================================================
    // Slider texts
    // =========================================================================

    static const wchar_t* __cdecl NumberText(int position, void*)
    {
        static wchar_t s_text[16];
        swprintf_s(s_text, L"%d", position);
        return s_text;
    }

    static const wchar_t* __cdecl MultiplierText(int position, void*)
    {
        static wchar_t s_text[16];
        swprintf_s(s_text, L"%.2fx", position / 100.0f);
        return s_text;
    }

    static const wchar_t* __cdecl FPSLimiterText(int position, void*)
    {
        static wchar_t s_text[16];
        swprintf_s(s_text, L"%d FPS", position);
        return position < static_cast<int>(MIN_REFRESH_RATE) ? L"Off" : s_text;
    }

    static const wchar_t* __cdecl HoldDurationText(int position, void*)
    {
        static wchar_t s_text[16];
        swprintf_s(s_text, L"%d ms", position);
        return s_text;
    }

    static const wchar_t* __cdecl SSAAScaleText(int position, void*)
    {
        return position == 100 ? L"Off" : MultiplierText(position, nullptr);
    }

    static const wchar_t* __cdecl CustomFOVText(int position, void*)
    {
        return position == static_cast<int>(DEFAULT_FOV) ? L"Default" : NumberText(position, nullptr);
    }

    static const wchar_t* __cdecl HUDSizeText(int position, void*)
    {
        // Limited by UpdateHUDScaling at this resolution
        bool isLimited = g_State.currentWidth != 0 && position / 100.0f > GetMaxHUDCustomScalingFactor();
        return isLimited ? L"Max" : MultiplierText(position, nullptr);
    }

    // =========================================================================
    // Changes while the game runs
    // =========================================================================

    static void ApplyEnableDX12()
    {
        if (EnableDX12)
            return;

        // The failures of the last sessions are forgotten, so DX12 mode is tried again at the next start
        ForgetDX12Failures();
        s_isDX12Changed = true;
    }

    static void ApplyOverrideMaxFPS()
    {
        UpdateFpsLimiter();
        ScreenDisplayHook::ResetScreenDisplay();

        s_isRestartRenderNeeded |= IsRefreshRateOutdated();
    }

    // Value asked by the game, kept by the console unless EchoPatch changed it to 0
    static float GetGameValue(const char* varName, float lastValue)
    {
        float value = EngineInterface::GetVariableFloat(EngineInterface::GetClient(), varName);
        return (value != 0.0f) ? value : lastValue;
    }

    static void ApplySSAAScale()
    {
        bool wasEnabled = s_isSSAAEnabled;
        s_isSSAAEnabled = SSAAScale != 1.0f;

        // FSAA is off while supersampling
        s_isRestartRenderNeeded |= s_isSSAAEnabled != wasEnabled && EngineInterface::GetVariableFloat(EngineInterface::GetClient(), "AntiAliasFSOverSample") != 0.0f;
    }

    static void ApplyNoLODBias()
    {
        // Values asked by the game, changed while the setting is on
        SetConsoleVariableFloat_Hook("ModelLODDistanceScale", g_State.modelLODDistanceScale);
        SetConsoleVariableFloat_Hook("CameraFirstPersonLODBias", g_State.cameraFirstPersonLODBias);
    }

    static void ApplyCustomFOV()
    {
        float fovY = (CustomFOV != 0.0f) ? CustomFOV : DEFAULT_FOV;
        SetConsoleVariableFloat("FovY", fovY);
        SetConsoleVariableFloat("FovYWidescreen", fovY);
        SetConsoleVariableFloat("CameraAttachedOffsetZ", 0.0f);
        SetConsoleVariableFloat("NearZ", GetNearZ());
        SetConsoleVariableFloat_Hook("PerturbScale", g_State.perturbScale);
    }

    static void ApplyHUDScaling()
    {
        // Turned off while scaling the HUD
        SetConsoleVariableFloat_Hook("UseTextScaling", GetGameValue("UseTextScaling", g_State.useTextScaling));

        // Once calculated for the resolution
        if (g_State.currentWidth != 0)
        {
            UpdateHUDScaling();
        }

        ScreenDisplayHook::ResetScreenDisplay();
    }

    static void ApplyDisableLetterbox()
    {
        SetConsoleVariableFloat("LetterBoxDisabled", DisableLetterbox ? 1.0f : 0.0f);
    }

    static void ApplyInfiniteFlashlight()
    {
        SetConsoleVariableFloat("FlashlightBattery", InfiniteFlashlight ? 0.0f : 1.0f);

        if (g_State.flashlightBarAddr != 0)
        {
            MemoryHelper::WriteMemory<uint8_t>(g_State.flashlightBarAddr, InfiniteFlashlight ? 0xC3 : 0x56);
        }
    }

    static void ApplyMouseAimMultiplier()
    {
        s_mouseAimSensitivity = MOUSE_AIM_SENSITIVITY * MouseAimMultiplier;
    }

    // =========================================================================
    // Options
    // =========================================================================

    static Option s_options[] =
    {
        // Graphics
        { PAGE_GRAPHICS, "Graphics", "EnableDX12", &EnableDX12, L"DirectX 12", "IDS_HELP_DIRECTX_12", SWITCH, true, &ApplyEnableDX12 },
        { PAGE_GRAPHICS, "Graphics", "OverrideMaxFPS", &OverrideMaxFPS, L"FPS Limiter", "IDS_HELP_FPS_LIMITER", { SLIDER, MIN_REFRESH_RATE - 1, DEFAULT_MAX_FPS, 1, 1.0f, 0.0f, &FPSLimiterText }, false, &ApplyOverrideMaxFPS },
        { PAGE_GRAPHICS, "Graphics", "HighResolutionReflections", &HighResolutionReflections, L"High Resolution Reflections", "IDS_HELP_HIGH_RESOLUTION_REFLECTIONS", SWITCH },
        { PAGE_GRAPHICS, "Graphics", "SSAAScale", &SSAAScale, L"Supersampling", "IDS_HELP_SUPERSAMPLING", { SLIDER, 100, 400, 25, 100.0f, 0.0f, &SSAAScaleText }, false, &ApplySSAAScale },
        { PAGE_GRAPHICS, "Graphics", "NoLODBias", &NoLODBias, L"Maximum Model Detail", "IDS_HELP_MAXIMUM_MODEL_DETAIL", SWITCH, false, &ApplyNoLODBias },
        { PAGE_GRAPHICS, "Graphics", "EnablePersistentWorldState", &EnablePersistentWorldState, L"Persistent World", "IDS_HELP_PERSISTENT_WORLD", SWITCH, true },
        { PAGE_GRAPHICS, "Graphics", "SavePersistentWorldState", &SavePersistentWorldState, L"Save Persistent World", "IDS_HELP_SAVE_PERSISTENT_WORLD", SWITCH, true, nullptr, "EnablePersistentWorldState" },

        // Display
        { PAGE_DISPLAY, "Display", "CustomFOV", &CustomFOV, L"Field of View", "IDS_HELP_FIELD_OF_VIEW", { SLIDER, static_cast<int>(DEFAULT_FOV), static_cast<int>(MAX_CUSTOM_FOV), 1, 1.0f, 0.0f, &CustomFOVText }, false, &ApplyCustomFOV },
        { PAGE_DISPLAY, "Display", "HUDScaling", &HUDScaling, L"HUD Scaling", "IDS_HELP_HUD_SCALING", SWITCH, false, &ApplyHUDScaling },
        { PAGE_DISPLAY, "Display", "HUDCustomScalingFactor", &HUDCustomScalingFactor, L"HUD Size", "IDS_HELP_HUD_SIZE", { SLIDER, 50, 200, 5, 100.0f, 0.0f, &HUDSizeText }, false, &ApplyHUDScaling, "HUDScaling" },
        { PAGE_DISPLAY, "Display", "SmallTextCustomScalingFactor", &SmallTextCustomScalingFactor, L"Small Text Size", "IDS_HELP_SMALL_TEXT_SIZE", { SLIDER, 50, 200, 5, 100.0f, 0.0f, &MultiplierText }, false, &ApplyHUDScaling },
        { PAGE_DISPLAY, "Display", "DisableLetterbox", &DisableLetterbox, L"Letterbox", "IDS_HELP_LETTERBOX", INVERTED_SWITCH, false, &ApplyDisableLetterbox },

        // Mouse
        { PAGE_MOUSE, "Controller", "MouseAimMultiplier", &MouseAimMultiplier, L"Sensitivity Multiplier", "IDS_HELP_SENSITIVITY_MULTIPLIER", { SLIDER, 5, 200, 5, 100.0f, 0.0f, &MultiplierText }, false, &ApplyMouseAimMultiplier },

        // Memory
        { PAGE_MEMORY, "Fixes", "ReduceTextureMemory", &ReduceTextureMemory, L"Reduce Texture Memory", "IDS_HELP_REDUCE_TEXTURE_MEMORY", SWITCH, true },

        // Extra
        { PAGE_EXTRA, "Extra", "InfiniteFlashlight", &InfiniteFlashlight, L"Infinite Flashlight", "IDS_HELP_INFINITE_FLASHLIGHT", SWITCH, false, &ApplyInfiniteFlashlight },
        { PAGE_EXTRA, "Extra", "EnableCustomMaxWeaponCapacity", &EnableCustomMaxWeaponCapacity, L"Custom Weapon Capacity", "IDS_HELP_CUSTOM_WEAPON_CAPACITY", SWITCH, true },
        { PAGE_EXTRA, "Extra", "MaxWeaponCapacity", &MaxWeaponCapacity, L"Weapon Capacity", "IDS_HELP_WEAPON_CAPACITY", { SLIDER, 1, 10, 1, 1.0f, 0.0f, &NumberText }, true, nullptr, "EnableCustomMaxWeaponCapacity" },
        // Extraction Point and Perseus Mandate already have it
        { PAGE_EXTRA, "Extra", "DoorBashing", &DoorBashing, L"Door Bashing", "IDS_HELP_DOOR_BASHING", SWITCH, false, nullptr, nullptr, 1 << FEAR },
        { PAGE_EXTRA, "Extra", "UncapDismemberment", &UncapDismemberment, L"Uncap Dismemberment", "IDS_HELP_UNCAP_DISMEMBERMENT", SWITCH },
        { PAGE_EXTRA, "Extra", "GibFrequencyCap", &GibFrequencyCap, L"Gib Frequency Cap", "IDS_HELP_GIB_FREQUENCY_CAP", { SLIDER, 0, 10, 1, 1.0f, 0.0f, &NumberText }, false, nullptr, "UncapDismemberment" },
        { PAGE_EXTRA, "Extra", "DisableHipFireAccuracyPenalty", &DisableHipFireAccuracyPenalty, L"Accuracy Penalty", "IDS_HELP_ACCURACY_PENALTY", INVERTED_SWITCH },
        // Not installed in multiplayer
        { PAGE_EXTRA, "Extra", "MissionStatistics", &MissionStatistics, L"Mission Statistics", "IDS_HELP_MISSION_STATISTICS", SWITCH, false, nullptr, nullptr, ALL_GAMES & ~(1 << FEARMP) },

        // Controller
        { PAGE_CONTROLLER, "Controller", "GPadAimSensitivity", &GPadAimSensitivity, L"Controller Sensitivity", "IDS_HELP_CONTROLLER_SENSITIVITY", { SLIDER, 0, 100, 2, 25.0f }, false, [] { SetConsoleVariableFloat("GPadAimSensitivity", GPadAimSensitivity); } },
        { PAGE_CONTROLLER, "Controller", "GPadAimEdgeMultiplier", &GPadAimEdgeMultiplier, L"Edge Acceleration", "IDS_HELP_EDGE_ACCELERATION", { SLIDER, 0, 100, 2, 100.0f / 1.4f, 1.0f }, false, [] { SetConsoleVariableFloat("GPadAimEdgeMultiplier", GPadAimEdgeMultiplier); } },
        { PAGE_CONTROLLER, "Controller", "RumbleEnabled", &RumbleEnabled, L"Rumble", "IDS_HELP_RUMBLE", SWITCH, false, [] { SetRumbleEnabled(RumbleEnabled); } },
        { PAGE_CONTROLLER, "Controller", "GyroEnabled", &GyroEnabled, L"Gyro", "IDS_HELP_GYRO_ENABLED", SWITCH, false, [] { SetGyroEnabled(GyroEnabled); } },
        { PAGE_CONTROLLER, "Controller", "GyroAimingMode", &GyroAimingMode, L"Gyro Type", "IDS_HELP_GYRO_TYPE", { CYCLE, 0, 2 }, false, nullptr, nullptr, ALL_GAMES, { L"Always On", L"Aiming Only", L"Hip Fire Only" } },
        { PAGE_CONTROLLER, "Controller", "GyroCalibrationPersistence", &GyroCalibrationPersistence, L"Gyro Cal Persistence", "IDS_HELP_GYRO_PERSISTENCE_ENABLED", SWITCH, false, [] { SetGyroCalibrationPersistence(GyroCalibrationPersistence); } },
        { PAGE_CONTROLLER, "Controller", "GyroSensitivity", &GyroSensitivity, L"Gyro Sensitivity", "IDS_HELP_GYRO_SENSITIVITY", { SLIDER, 0, 100, 2, 50.0f }, false, [] { SetGyroSensitivity(GyroSensitivity); } },
        { PAGE_CONTROLLER, "Controller", "GyroSmoothing", &GyroSmoothing, L"Gyro Smoothing", "IDS_HELP_GYRO_SMOOTHING", { SLIDER, 0, 100, 2, 1000.0f }, false, [] { SetGyroSmoothing(GyroSmoothing); } },
        { PAGE_CONTROLLER, "Controller", "TouchpadEnabled", &TouchpadEnabled, L"Touchpad", "IDS_HELP_TOUCHPAD", SWITCH },

        // Expansions
        { PAGE_EXPANSIONS, "Extra", "StartupGame", &StartupGame, L"Startup Game", "IDS_HELP_STARTUP_GAME", { CYCLE, 0, 2 }, false, nullptr, nullptr, ALL_GAMES, { L"F.E.A.R.", L"Extraction Point", L"Perseus Mandate" } },
        { PAGE_EXPANSIONS, "Extra", "SkipIntroOnGameSwitch", &SkipIntroOnGameSwitch, L"Skip Intro Videos", "IDS_HELP_SKIP_INTRO_ON_GAME_SWITCH", SWITCH },

        // Without a section, SetAllHoldTimes writes it for every button
        { PAGE_BUTTON_MAPPING, nullptr, "HoldDuration", &s_holdDuration, L"Hold Duration", "IDS_HELP_HOLD_DURATION", { SLIDER, ControllerBindings::MIN_HOLD_TIME, ControllerBindings::MAX_HOLD_TIME, 50, 1.0f, 0.0f, &HoldDurationText, 88 }, false, [] { ControllerBindings::SetAllHoldTimes(s_holdDuration); } },
    };

    static Option& GetOption(const char* key)
    {
        return *std::find_if(std::begin(s_options), std::end(s_options), [key](const Option& option) { return strcmp(option.key, key) == 0; });
    }

    static const wchar_t* GetSliderLabel(const char* key)
    {
        for (const Option& option : s_options)
        {
            if (option.range.type == SLIDER && strcmp(option.key, key) == 0)
                return option.label;
        }

        return nullptr;
    }

    static bool IsOptionShown(const Option& option, int page)
    {
        return option.page == page && (option.games & (1 << g_State.CurrentFEARGame)) != 0;
    }

    static float GetValue(const Option& option)
    {
        if (option.setting.toggle)
            return *option.setting.toggle ? 1.0f : 0.0f;

        return option.setting.integer ? static_cast<float>(*option.setting.integer) : *option.setting.number;
    }

    static void SetValue(const Option& option, float value)
    {
        if (option.setting.toggle)
        {
            *option.setting.toggle = value != 0.0f;
        }
        else if (option.setting.integer)
        {
            *option.setting.integer = static_cast<int>(value);
        }
        else
        {
            *option.setting.number = value;
        }
    }

    // Options that need a restart keep their value until then, the new one is only in the ini
    static float GetSavedValue(const Option& option)
    {
        if (!option.requiresRestart)
            return GetValue(option);

        // Off while the game runs on Direct3D 9, also when DX12 mode failed or couldn't be used
        if (option.setting.toggle == &EnableDX12 && !EnableDX12 && !s_isDX12Changed)
            return 0.0f;

        // Forced off by DX12 mode, its textures have no copy in the memory of the game
        if (option.setting.toggle == &ReduceTextureMemory && EnableDX12)
            return 0.0f;

        int value = IniHelper::ReadInteger(option.section, option.key, static_cast<int>(GetValue(option)));
        return static_cast<float>(option.setting.toggle ? value == 1 : value);
    }

    static float PositionToValue(const Option& option)
    {
        // 0 = Disabled
        if ((option.setting.number == &CustomFOV || option.setting.number == &OverrideMaxFPS) && option.position == option.range.min)
            return 0.0f;

        return option.position / option.range.scale + option.range.base;
    }

    static int ValueToPosition(const Option& option, float value)
    {
        const Range& range = option.range;

        int step = option.setting.number ? range.step : 1;
        int position = static_cast<int>(std::lround((value - range.base) * range.scale / step)) * step;
        return std::clamp(position, range.min, range.max);
    }

    static bool IsRestartPending()
    {
        for (const Option& option : s_options)
        {
            if (option.requiresRestart && GetSavedValue(option) != option.startupValue)
                return true;
        }

        return false;
    }

    static void InitOptions()
    {
        s_isSSAAEnabled = SSAAScale != 1.0f;

        static bool isInitialized = false;
        if (isInitialized)
            return;

        isInitialized = true;

        for (Option& option : s_options)
        {
            option.startupValue = GetSavedValue(option);
        }
    }

    static void LoadOptions(int page)
    {
        s_holdDuration = ControllerBindings::GetCommonHoldTime();

        for (Option& option : s_options)
        {
            if (option.page != page)
                continue;

            // Only saved if changed, a value outside of the range of the slider is kept otherwise
            option.position = ValueToPosition(option, GetSavedValue(option));
            option.shownPosition = option.position;
        }
    }

    static void UpdateRequiredOptions(int page)
    {
        for (const Option& option : s_options)
        {
            if (option.page != page || !option.control)
                continue;

            bool isForcedOff = option.setting.toggle == &ReduceTextureMemory && EnableDX12;
            bool isEnabled = !option.requiredKey || GetOption(option.requiredKey).position != 0;
            CallVirtual<void>(option.control, VTBL_CTRL_ENABLE, isEnabled && !isForcedOff);
        }
    }

    static bool SaveOptions(int page)
    {
        std::set<void(*)()> applyFunctions;
        bool isChanged = false;
        bool isRestartNeeded = false;

        for (Option& option : s_options)
        {
            if (option.page != page || option.position == option.shownPosition)
                continue;

            float value = PositionToValue(option);
            option.shownPosition = option.position;
            isChanged = true;

            if (option.requiresRestart)
            {
                isRestartNeeded = true;
            }
            else
            {
                SetValue(option, value);
            }

            if (option.apply)
            {
                applyFunctions.insert(option.apply);
            }

            if (option.section)
            {
                char text[32];
                sprintf_s(text, "%g", value);
                IniHelper::iniReader[option.section][option.key] = text;
            }
        }

        if (!isChanged)
            return false;

        for (auto apply : applyFunctions)
        {
            apply();
        }

        IniHelper::Save();
        return isRestartNeeded;
    }
}
