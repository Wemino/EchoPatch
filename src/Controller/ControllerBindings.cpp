#pragma once

#include <algorithm>
#include <string>
#include <vector>

#include "../Globals.cpp"
#include "Controller.hpp"

namespace ControllerBindings
{
    struct Binding
    {
        const char* iniKey;
        int input;
        int defaultTap;
        int defaultHold;
        int tap;
        int hold;
        int holdTime;
        int command;
        bool isPressed;
        bool isTriggered;
        ULONGLONG pressTime;
    };

    // Ordered as displayed in the button mapping menu, see s_pages in MenuPages
    static Binding s_bindings[] =
    {
        // Face buttons
        { "GAMEPAD_SOUTH",          SDL_GAMEPAD_BUTTON_SOUTH,          15,  -1 },
        { "GAMEPAD_EAST",           SDL_GAMEPAD_BUTTON_EAST,           14,  -1 },
        { "GAMEPAD_WEST",           SDL_GAMEPAD_BUTTON_WEST,           88,  -1 },
        { "GAMEPAD_NORTH",          SDL_GAMEPAD_BUTTON_NORTH,          106, -1 },

        // Shoulders & triggers
        { "GAMEPAD_LEFT_SHOULDER",  SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,  81,  -1 },
        { "GAMEPAD_RIGHT_SHOULDER", SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, 19,  -1 },
        { "GAMEPAD_LEFT_TRIGGER",   INPUT_LEFT_TRIGGER,                71,  -1 },
        { "GAMEPAD_RIGHT_TRIGGER",  INPUT_RIGHT_TRIGGER,               17,  -1 },

        // D-Pad
        { "GAMEPAD_DPAD_UP",        SDL_GAMEPAD_BUTTON_DPAD_UP,        77,  102 },
        { "GAMEPAD_DPAD_DOWN",      SDL_GAMEPAD_BUTTON_DPAD_DOWN,      73,  50 },
        { "GAMEPAD_DPAD_LEFT",      SDL_GAMEPAD_BUTTON_DPAD_LEFT,      20,  -1 },
        { "GAMEPAD_DPAD_RIGHT",     SDL_GAMEPAD_BUTTON_DPAD_RIGHT,     21,  -1 },

        // Sticks & menu buttons
        { "GAMEPAD_LEFT_STICK",     SDL_GAMEPAD_BUTTON_LEFT_STICK,     70,  -1 },
        { "GAMEPAD_RIGHT_STICK",    SDL_GAMEPAD_BUTTON_RIGHT_STICK,    114, -1 },
        { "GAMEPAD_BACK",           SDL_GAMEPAD_BUTTON_BACK,           78,  74 },
        { "GAMEPAD_START",          SDL_GAMEPAD_BUTTON_START,          13,  75 },

        // Extra buttons
        { "GAMEPAD_MISC1",          SDL_GAMEPAD_BUTTON_MISC1,          50,  -1 },
        { "GAMEPAD_RIGHT_PADDLE1",  SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1,  82,  -1 },
        { "GAMEPAD_RIGHT_PADDLE2",  SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2,  -1,  -1 },
        { "GAMEPAD_LEFT_PADDLE1",   SDL_GAMEPAD_BUTTON_LEFT_PADDLE1,   -1,  -1 },
        { "GAMEPAD_LEFT_PADDLE2",   SDL_GAMEPAD_BUTTON_LEFT_PADDLE2,   -1,  -1 },
    };

    static constexpr int BINDING_COUNT = static_cast<int>(std::size(s_bindings));

    static constexpr int DEFAULT_HOLD_TIME = 500;
    static constexpr int MIN_HOLD_TIME = 100;
    static constexpr int MAX_HOLD_TIME = 2000;

    // ========================================
    // Action Catalog
    // ========================================

    struct GamepadAction
    {
        int commandId;
        const wchar_t* name;
    };

    static constexpr int COMMAND_NONE = -1;
    static constexpr int COMMAND_WEAPON_SLOT_FIRST = 30;
    static constexpr int COMMAND_WEAPON_SLOT_LAST = 39;
    static constexpr int COMMAND_DEPLOYABLE_TURRET = 43;

    // Display order of the action cycle in the menu
    static const GamepadAction s_actions[] =
    {
        { COMMAND_NONE, L"None" },

        // Combat
        { 17,  L"Fire" },
        { 71,  L"Aim / Zoom" },
        { 19,  L"Melee Attack" },
        { 81,  L"Throw Grenade" },
        { 106, L"Slow Motion" },

        // Movement
        { 15,  L"Jump" },
        { 14,  L"Crouch" },
        { 16,  L"Hold to Walk" },
        { 18,  L"Toggle Walk/Run" },
        { 20,  L"Lean Left" },
        { 21,  L"Lean Right" },
        { 82,  L"Center View" },

        // Weapons
        { 88,  L"Reload / Activate" },
        { 77,  L"Next Weapon" },
        { 76,  L"Previous Weapon" },
        { 103, L"Last Weapon" },
        { 102, L"Drop Weapon" },
        { 50,  L"Holster Weapon" },
        { 30,  L"Weapon Slot 1" },
        { 31,  L"Weapon Slot 2" },
        { 32,  L"Weapon Slot 3" },
        { 33,  L"Weapon Slot 4" },
        { 34,  L"Weapon Slot 5" },
        { 35,  L"Weapon Slot 6" },
        { 36,  L"Weapon Slot 7" },
        { 37,  L"Weapon Slot 8" },
        { 38,  L"Weapon Slot 9" },
        { 39,  L"Weapon Slot 10" },

        // Grenades and equipment
        { 73,  L"Next Grenade" },
        { 40,  L"Frag Grenade" },
        { 41,  L"Proximity Mine" },
        { 42,  L"Remote Bomb" },
        { 43,  L"Deployable Turret" },

        // Items
        { 70,  L"Use Medkit" },
        { 114, L"Flashlight" },

        // System
        { 13,  L"Pause Menu" },
        { 78,  L"Mission Status" },
        { 74,  L"Quick Save" },
        { 75,  L"Quick Load" },
    };

    // 0 is COMMAND_ID_FORWARD, it is treated as unbound like -1
    static int NormalizeCommand(int commandId)
    {
        return (commandId <= 0 || commandId > MAX_COMMAND_ID) ? COMMAND_NONE : commandId;
    }

    static int GetWeaponSlotCount()
    {
        int capacity = EnableCustomMaxWeaponCapacity ? MaxWeaponCapacity : 3;
        return std::clamp(capacity, 1, COMMAND_WEAPON_SLOT_LAST - COMMAND_WEAPON_SLOT_FIRST + 1);
    }

    static bool IsActionAvailable(int commandId)
    {
        if (commandId >= COMMAND_WEAPON_SLOT_FIRST && commandId <= COMMAND_WEAPON_SLOT_LAST)
            return commandId - COMMAND_WEAPON_SLOT_FIRST < GetWeaponSlotCount();

        // The deployable turret was added by Extraction Point
        if (commandId == COMMAND_DEPLOYABLE_TURRET)
            return g_State.IsExpansion();

        return true;
    }

    // Name of any command, including the ones hidden from the menu or set manually in the ini
    static const wchar_t* GetActionName(int commandId)
    {
        commandId = NormalizeCommand(commandId);

        for (const auto& action : s_actions)
        {
            if (action.commandId == commandId)
                return action.name;
        }

        static wchar_t s_unknownName[32];
        swprintf_s(s_unknownName, L"Command %d", commandId);
        return s_unknownName;
    }

    // Commands listed in the action cycle of the menu, index 0 is "None"
    static const std::vector<int>& GetActionList()
    {
        static std::vector<int> s_actionList;

        if (s_actionList.empty())
        {
            for (const auto& action : s_actions)
            {
                if (IsActionAvailable(action.commandId))
                    s_actionList.push_back(action.commandId);
            }
        }

        return s_actionList;
    }

    // ==========================================================
    // Ini / Runtime
    // ==========================================================

    static std::string HoldKey(const Binding& binding)
    {
        return std::string(binding.iniKey) + "_HOLD";
    }

    static std::string HoldTimeKey(const Binding& binding)
    {
        return std::string(binding.iniKey) + "_HOLD_TIME";
    }

    static void LoadFromIni()
    {
        for (Binding& binding : s_bindings)
        {
            binding.tap = NormalizeCommand(IniHelper::ReadInteger("Controller", binding.iniKey, binding.defaultTap));
            binding.hold = NormalizeCommand(IniHelper::ReadInteger("Controller", HoldKey(binding).c_str(), binding.defaultHold));
            binding.holdTime = IniHelper::ReadInteger("Controller", HoldTimeKey(binding).c_str(), DEFAULT_HOLD_TIME);
        }
    }

    // Updates the ini structure
    static void WriteToIni(const Binding& binding)
    {
        auto& section = IniHelper::iniReader["Controller"];
        section[binding.iniKey] = std::to_string(binding.tap);
        section[HoldKey(binding)] = std::to_string(binding.hold);
        section[HoldTimeKey(binding)] = std::to_string(binding.holdTime);
    }

    static void SetCommand(int index, bool isHold, int commandId)
    {
        Binding& binding = s_bindings[index];
        (isHold ? binding.hold : binding.tap) = commandId;
        WriteToIni(binding);
    }

    // The value used by most buttons, shown by the hold duration slider
    static int GetCommonHoldTime()
    {
        int bestTime = DEFAULT_HOLD_TIME;
        int bestCount = 0;

        for (const Binding& candidate : s_bindings)
        {
            int count = 0;
            for (const Binding& binding : s_bindings)
            {
                if (binding.holdTime == candidate.holdTime)
                {
                    count++;
                }
            }

            if (count > bestCount)
            {
                bestCount = count;
                bestTime = candidate.holdTime;
            }
        }

        return bestTime;
    }

    static void SetAllHoldTimes(int holdTimeMs)
    {
        for (Binding& binding : s_bindings)
        {
            binding.holdTime = holdTimeMs;
            WriteToIni(binding);
        }
    }

    static void RestoreDefaults()
    {
        for (Binding& binding : s_bindings)
        {
            binding.tap = binding.defaultTap;
            binding.hold = binding.defaultHold;
            binding.holdTime = DEFAULT_HOLD_TIME;
            WriteToIni(binding);
        }
    }
}
