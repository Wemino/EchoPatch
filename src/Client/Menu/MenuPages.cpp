#pragma once

#include "../../Globals.cpp"
#include "../../Engine/Extra/ExpansionsMenu.cpp"
#include "../../Controller/Controller.hpp"
#include "LAAPatcher.hpp"
#include "MenuOptions.cpp"

namespace MenuPages
{
    using namespace MenuOptions;

    struct MenuPage
    {
        const wchar_t* title;
        const wchar_t* label;
        const char* helpId;
        int gap = 270;
        int width = 180;
        int firstBinding = 0;
        int bindingCount = 0;

        int* screen = nullptr;
        uintptr_t* gameVtable = nullptr;
        uintptr_t vtable[SCREEN_VTABLE_SIZE] = {};
    };

    // Same order as Page, the bindings index ControllerBindings::s_bindings
    static MenuPage s_pages[] =
    {
        { L"ECHOPATCH",             L"EchoPatch",             "IDS_HELP_ECHOPATCH" },
        { L"GRAPHICS",              L"Graphics",              "IDS_HELP_ECHOPATCH_GRAPHICS" },
        { L"DISPLAY",               L"Display",               "IDS_HELP_ECHOPATCH_DISPLAY" },
        { L"MOUSE",                 L"Mouse",                 "IDS_HELP_ECHOPATCH_MOUSE" },
        { L"MEMORY",                L"Memory",                "IDS_HELP_ECHOPATCH_MEMORY" },
        { L"EXTRA",                 L"Extra",                 "IDS_HELP_ECHOPATCH_EXTRA" },
        { L"CONTROLLER",            nullptr,                  nullptr,                       200, 200 },
        { L"BUTTON MAPPING",        L"Button Mapping",        "IDS_HELP_BUTTON_MAPPING",     200, 200 },
        { L"FACE BUTTONS",          L"Face Buttons",          "IDS_HELP_BINDINGS_FACE",      240, 200, 0,  4 },
        { L"SHOULDERS & TRIGGERS",  L"Shoulders & Triggers",  "IDS_HELP_BINDINGS_SHOULDERS", 240, 200, 4,  4 },
        { L"D-PAD",                 L"D-Pad",                 "IDS_HELP_BINDINGS_DPAD",      240, 200, 8,  4 },
        { L"STICKS & MENU BUTTONS", L"Sticks & Menu Buttons", "IDS_HELP_BINDINGS_STICKS",    240, 200, 12, 4 },
        { L"EXTRA BUTTONS",         L"Extra Buttons",         "IDS_HELP_BINDINGS_EXTRA",     240, 200, 16, 5 },
        { L"EXPANSIONS",            L"Expansions",            "IDS_HELP_EXPANSIONS",         180, 200 },
    };

    static_assert(std::size(s_pages) == PAGE_COUNT);

    // Outside of the screen IDs of the game
    static constexpr int PAGE_SCREEN_ID_BASE = 0x4B00;
    static constexpr int FONT_SIZE = 16;

    static constexpr uint32_t CMD_OPEN_PAGE = 0x4B00;
    static constexpr uint32_t CMD_TOGGLE_CHANGED = 0x4B01;
    static constexpr uint32_t CMD_APPLY_LAA_PATCH = 0x4B02;
    static constexpr uint32_t CMD_RESTORE_BINDINGS = 0x4B03;
    static constexpr uint32_t CMD_SWITCH_GAME = 0x4B04;

    // CScreenMgr::m_screenArray
    static constexpr int SCREENMGR_SCREENS_OFFSET = 0x68;
    static constexpr int SCREENMGR_SCREENS_END_OFFSET = 0x6C;

    static uintptr_t CScreenOptions_Build_Addr = 0;
    static void(__thiscall* AddScreen)(int*, int) = nullptr;
    static bool(__thiscall* BaseScreenBuild)(int*) = nullptr;
    static bool(__thiscall* CScreenJoystick_Build)(int*) = nullptr;
    static uint32_t(__thiscall* CScreenOptions_OnCommand)(int*, uint32_t, uint32_t, uint32_t) = nullptr;

    static uint32_t(__thiscall* CScreenMain_OnCommand)(int*, uint32_t, uint32_t, uint32_t) = nullptr;
    static int* (__thiscall* CreateTextItem)(int*, const wchar_t*, ControlCreate, bool, const char*, uint32_t) = nullptr;

    static int s_optionsScreenId = -1;

    static uint8_t s_selections[ControllerBindings::BINDING_COUNT][2] = {};
    static uint8_t s_shownSelections[ControllerBindings::BINDING_COUNT][2] = {};
    static std::vector<int> s_actions[ControllerBindings::BINDING_COUNT][2];

    static int GetPage(const int* screen)
    {
        int page = screen[SCREEN_ID_INDEX] - PAGE_SCREEN_ID_BASE;
        return (page >= 0 && page < PAGE_COUNT) ? page : PAGE_CONTROLLER;
    }

    // =========================================================================
    // Building
    // =========================================================================

    static void AddPageItem(int* screen, int page, int width, int fontSize)
    {
        AddTextItem(screen, s_pages[page].label, s_pages[page].helpId, CMD_OPEN_PAGE, page, width, fontSize);
    }

    static void AddOption(int* screen, Option& option, int gap, int width)
    {
        // Toggles and lists only write the first byte of the position
        switch (option.range.type)
        {
            case TOGGLE:
            {
                ToggleCreate create = {};
                create.nCommandID = CMD_TOGGLE_CHANGED;
                create.szHelpID = option.helpId;
                create.pCommandHandler = screen;
                create.nParam1 = static_cast<uint32_t>(&option - s_options);
                create.rnBaseRect = { 0, 0, gap + width, FONT_SIZE };
                create.nHeaderWidth = gap;
                create.pbValue = &option.position;

                option.control = AddToggleByName(screen, option.label, create, false, nullptr, FONT_SIZE);
                AddControl(screen, option.control);
                SetOnString(option.control, L"On");
                SetOffString(option.control, L"Off");
                break;
            }

            case SLIDER:
            {
                SliderCreate create = {};
                create.szHelpID = option.helpId;
                create.rnBaseRect = { 0, 0, gap + width, FONT_SIZE };
                create.nBarOffset = gap;
                create.nMin = option.range.min;
                create.nMax = option.range.max;
                create.nIncrement = option.range.step;
                create.pnValue = &option.position;
                create.nDisplayWidth = option.range.text ? option.range.textWidth : 0;
                create.pnTextCallback = option.range.text;

                // LoadGameString_Hook returns the label for the key
                option.control = AddSlider(screen, option.key, create, false, nullptr, FONT_SIZE);
                break;
            }

            case CYCLE:
                option.control = AddCycle(screen, option.label, option.helpId, &option.position, option.strings, gap, width, FONT_SIZE);
                break;
        }
    }

    static void AddBinding(int* screen, int index, bool isHold, int gap, int width)
    {
        const ControllerBindings::Binding& binding = ControllerBindings::s_bindings[index];
        std::vector<int>& actions = s_actions[index][isHold];
        int commandId = isHold ? binding.hold : binding.tap;

        actions = ControllerBindings::GetActionList();
        if (std::find(actions.begin(), actions.end(), commandId) == actions.end())
        {
            actions.push_back(commandId);
        }

        std::vector<std::wstring> names;
        for (int action : actions)
        {
            names.push_back(ControllerBindings::GetActionName(action));
        }

        uint8_t selection = static_cast<uint8_t>(std::find(actions.begin(), actions.end(), commandId) - actions.begin());
        s_selections[index][isHold] = selection;
        s_shownSelections[index][isHold] = selection;

        std::wstring label = GetGamepadInputName(binding.input, false);
        if (isHold)
        {
            label += L" (Hold)";
        }

        AddCycle(screen, label.c_str(), isHold ? "IDS_HELP_BINDING_HOLD" : "IDS_HELP_BINDING_PRESS", &s_selections[index][isHold], names, gap, width, FONT_SIZE);
    }

    static bool BuildPage(int* screen, int page)
    {
        const MenuPage& menuPage = s_pages[page];
        int left = screen[SCREEN_RECT_LEFT_INDEX];
        int top = screen[SCREEN_RECT_TOP_INDEX];
        int itemSpacing = screen[SCREEN_ITEM_SPACING_INDEX];
        int rowHeight = FONT_SIZE + itemSpacing;
        int rowCount = menuPage.bindingCount * 2;

        CreateTitleByName(screen, menuPage.title);
        SetNextPosition(screen, left, top);

        if (page == PAGE_ECHOPATCH)
        {
            int width = screen[SCREEN_RECT_RIGHT_INDEX] - left;
            int fontSize = GetLayoutInt32(screen[SCREEN_LAYOUT_INDEX], "FontSize");

            for (int i = PAGE_GRAPHICS; i <= PAGE_EXTRA; i++)
            {
                AddPageItem(screen, i, width, fontSize);
            }
        }

        if (page == PAGE_GRAPHICS)
        {
            GetOption("OverrideMaxFPS").range.max = static_cast<int>(GetHighestRefreshRate());
        }

        if (page == PAGE_BUTTON_MAPPING)
        {
            for (int i = PAGE_FACE_BUTTONS; i <= PAGE_EXTRA_BUTTONS; i++)
            {
                AddPageItem(screen, i, menuPage.gap, FONT_SIZE);
                top += rowHeight;
            }

            top += rowHeight / 2;
        }

        if (page == PAGE_EXPANSIONS)
        {
            static const struct { FEARGAME game; const wchar_t* label; const char* helpId; } games[] =
            {
                { FEAR, L"F.E.A.R.", "IDS_HELP_PLAY_FEAR" },
                { FEARXP, L"Extraction Point", "IDS_HELP_PLAY_FEARXP" },
                { FEARXP2, L"Perseus Mandate", "IDS_HELP_PLAY_FEARXP2" },
            };

            int width = screen[SCREEN_RECT_RIGHT_INDEX] - left;
            int fontSize = GetLayoutInt32(screen[SCREEN_LAYOUT_INDEX], "FontSize");
            for (const auto& entry : games)
            {
                if (entry.game != g_State.CurrentFEARGame && Expansions::IsInstalled(entry.game))
                {
                    AddTextItem(screen, entry.label, entry.helpId, CMD_SWITCH_GAME, entry.game, width, fontSize);
                    top += fontSize + itemSpacing;
                }
            }

            top += rowHeight;
        }

        for (const Option& option : s_options)
        {
            if (IsOptionShown(option, page))
            {
                rowCount++;
            }
        }

        if (rowCount != 0)
        {
            int frameBottom = top + rowHeight * rowCount - itemSpacing + 8;
            CreateFrame(screen, left + menuPage.gap - 5, top - 5, left + menuPage.gap + menuPage.width + 10, frameBottom);
            SetNextPosition(screen, left, top);

            for (Option& option : s_options)
            {
                if (IsOptionShown(option, page))
                {
                    AddOption(screen, option, menuPage.gap, menuPage.width);
                }
            }

            for (int i = 0; i < menuPage.bindingCount; i++)
            {
                AddBinding(screen, menuPage.firstBinding + i, false, menuPage.gap, menuPage.width);
                AddBinding(screen, menuPage.firstBinding + i, true, menuPage.gap, menuPage.width);
            }

            SetNextPosition(screen, left, frameBottom + itemSpacing);
        }

        // Only if the game can't use 4GB of memory yet
        if (page == PAGE_MEMORY && LAAPatcher::IsPatchNeeded())
        {
            AddTextItem(screen, L"Apply 4GB Patch", "IDS_HELP_4GB_PATCH", CMD_APPLY_LAA_PATCH, 0, menuPage.gap, FONT_SIZE);
        }

        if (page == PAGE_CONTROLLER && s_optionsScreenId >= 0)
        {
            AddPageItem(screen, PAGE_BUTTON_MAPPING, menuPage.gap, FONT_SIZE);
        }

        if (page == PAGE_BUTTON_MAPPING)
        {
            AddTextItem(screen, L"Restore Defaults", "IDS_HELP_RESTORE_BINDINGS", CMD_RESTORE_BINDINGS, 0, menuPage.gap, FONT_SIZE);
        }

        if (!ScreenHelper::BaseScreenBuild(screen))
            return false;

        UseBack(screen, true, true, false);

        // OnFocus only scales the frame if the resolution changed
        CallVirtual<void>(screen, VTBL_SCREEN_DIMS_CHANGED);
        return true;
    }

    // =========================================================================
    // Saving
    // =========================================================================

    static void RestartGame()
    {
        // The next instance starts in the current folder
        if (Expansions::s_isGameSelected)
        {
            SetCurrentDirectoryW(Expansions::s_gameFolder.c_str());
        }

        // Not closed normally, the game doesn't expect it in the middle of a frame
        if (LAAPatcher::StartNewInstance())
        {
            // The next instance waits for this one to end
            if (EnableDX12)
            {
                DX12::EndSession();
            }

            TerminateProcess(GetCurrentProcess(), 0);
        }

        if (Expansions::s_isGameSelected)
        {
            SetCurrentDirectoryW(Expansions::GetGameFolder(g_State.CurrentFEARGame).c_str());
        }

        ShowMessageBox(L"The game could not be restarted, please restart it manually.");
    }

    static void __cdecl RestartConfirm_Callback(bool bReturn, void*, void*)
    {
        if (bReturn)
        {
            RestartGame();
        }
    }

    static void SaveBindings(int page)
    {
        bool isChanged = false;

        for (int i = s_pages[page].firstBinding; i < s_pages[page].firstBinding + s_pages[page].bindingCount; i++)
        {
            for (int isHold = 0; isHold < 2; isHold++)
            {
                uint8_t selection = s_selections[i][isHold];
                if (selection == s_shownSelections[i][isHold])
                    continue;

                s_shownSelections[i][isHold] = selection;
                ControllerBindings::SetCommand(i, isHold != 0, s_actions[i][isHold][selection]);
                isChanged = true;
            }
        }

        if (isChanged)
        {
            IniHelper::Save();
            RefreshGamepadPrompts();
        }
    }

    static void SavePage(int* screen)
    {
        int page = GetPage(screen);

        CallVirtual<void>(screen, VTBL_SCREEN_UPDATE_DATA, true);
        SaveBindings(page);

        if (SaveOptions(page) && IsRestartPending())
        {
            ShowMessageBox(L"Some changes require a restart. Unsaved progress will be lost.\n\nRestart the game now?", &RestartConfirm_Callback);
        }
    }

    static void __cdecl LAAPatchConfirm_Callback(bool bReturn, void*, void* pUserData)
    {
        if (!bReturn)
            return;

        LAAPatcher::PatchResult result = LAAPatcher::PerformLAAPatch(GetModuleHandleA(NULL), false, g_State.ExecutableGame == FEAR);
        std::wstring error(LAAPatcher::lastError.begin(), LAAPatcher::lastError.end());

        if (result == LAAPatcher::PatchResult::Failed)
        {
            ShowMessageBox(error.c_str());
            return;
        }

        // An expansion could not be patched, shown first as a second box is ignored
        if (!error.empty())
        {
            ShowMessageBox((error + L"\n\nRestart the game now?").c_str(), &RestartConfirm_Callback);
        }

        // The page is still open, its changes are only saved when it closes
        SavePage(static_cast<int*>(pUserData));

        if (error.empty())
        {
            RestartGame();
        }
    }

    static void ShowLAAPatchConfirm(int* screen)
    {
        std::string question = LAAPatcher::GetPatchQuestion(LAAPatcher::GetExecutablePath().filename(), g_State.ExecutableGame == FEAR) + " Unsaved progress will be lost.";
        ShowMessageBox(std::wstring(question.begin(), question.end()).c_str(), &LAAPatchConfirm_Callback, screen);
    }

    static void __cdecl RestoreBindingsConfirm_Callback(bool bReturn, void*, void* pUserData)
    {
        if (!bReturn)
            return;

        ControllerBindings::RestoreDefaults();
        IniHelper::Save();
        RefreshGamepadPrompts();
        LoadOptions(PAGE_BUTTON_MAPPING);
        CallVirtual<void>(pUserData, VTBL_SCREEN_UPDATE_DATA, false);
    }

    static void ShowRestoreBindingsConfirm(int* screen)
    {
        if (!ShowMessageBox(L"Restore the default controller button mapping?", &RestoreBindingsConfirm_Callback, screen))
        {
            RestoreBindingsConfirm_Callback(true, nullptr, screen);
        }
    }

    // =========================================================================
    // Pages
    // =========================================================================

    static void AttachPage(int page, int* screen);

    static void OpenPage(int* currentScreen, int page)
    {
        MenuPage& menuPage = s_pages[page];
        int* screenMgr = reinterpret_cast<int*>(currentScreen[SCREEN_MGR_INDEX]);

        // Not known before the options are opened
        int** screens = MemoryHelper::ReadMemory<int**>(reinterpret_cast<uintptr_t>(screenMgr) + SCREENMGR_SCREENS_OFFSET);
        int** screensEnd = MemoryHelper::ReadMemory<int**>(reinterpret_cast<uintptr_t>(screenMgr) + SCREENMGR_SCREENS_END_OFFSET);
        for (int** entry = screens; entry != screensEnd && s_optionsScreenId < 0; entry++)
        {
            if (*entry && GetVirtualFunction(*entry, VTBL_SCREEN_BUILD) == CScreenOptions_Build_Addr)
            {
                s_optionsScreenId = (*entry)[SCREEN_ID_INDEX];
            }
        }

        if (!menuPage.screen)
        {
            // Created by CScreenMgr, which also frees it like its own screens
            AddScreen(screenMgr, s_optionsScreenId);

            int* screen = MemoryHelper::ReadMemory<int**>(reinterpret_cast<uintptr_t>(screenMgr) + SCREENMGR_SCREENS_END_OFFSET)[-1];
            if (GetVirtualFunction(screen, VTBL_SCREEN_BUILD) != CScreenOptions_Build_Addr)
                return;

            AttachPage(page, screen);
        }
        else if (menuPage.bindingCount != 0)
        {
            // Built again, another type of controller may be connected
            ResetScreen(menuPage.screen, s_optionsScreenId);
        }

        // The layout record of the options was already used by Init
        menuPage.screen[SCREEN_ID_INDEX] = PAGE_SCREEN_ID_BASE + page;
        CallVirtual<bool>(screenMgr, VTBL_SCREENMGR_SET_CURRENT_SCREEN, PAGE_SCREEN_ID_BASE + page);
    }

    static bool HandleCommand(int* screen, uint32_t command, uint32_t param)
    {
        switch (command)
        {
            case CMD_OPEN_PAGE:
                OpenPage(screen, param);
                return true;

            case CMD_TOGGLE_CHANGED:
                CallVirtual<void>(s_options[param].control, VTBL_CTRL_UPDATE_DATA, true);
                UpdateRequiredOptions(s_options[param].page);
                return true;

            case CMD_APPLY_LAA_PATCH:
                ShowLAAPatchConfirm(screen);
                return true;

            case CMD_RESTORE_BINDINGS:
                ShowRestoreBindingsConfirm(screen);
                return true;

            case CMD_SWITCH_GAME:
                SavePage(screen);
                Expansions::RequestGame(static_cast<FEARGAME>(param));
                return true;
        }

        return false;
    }

    static uint32_t __fastcall Page_OnCommand(int* thisPtr, int, uint32_t command, uint32_t param1, uint32_t param2)
    {
        if (HandleCommand(thisPtr, command, param1))
            return 1;

        uintptr_t gameOnCommand = s_pages[GetPage(thisPtr)].gameVtable[VTBL_SCREEN_ON_COMMAND];
        return reinterpret_cast<decltype(CScreenOptions_OnCommand)>(gameOnCommand)(thisPtr, command, param1, param2);
    }

    static bool __fastcall Page_Build(int* thisPtr, int)
    {
        return BuildPage(thisPtr, GetPage(thisPtr));
    }

    static void __fastcall Page_OnFocus(int* thisPtr, int, bool bFocus)
    {
        int page = GetPage(thisPtr);
        s_isRestartRenderNeeded = false;

        if (bFocus)
        {
            LoadOptions(page);
            UpdateRequiredOptions(page);
        }
        else
        {
            SavePage(thisPtr);
        }

        uintptr_t gameOnFocus = s_pages[page].gameVtable[VTBL_SCREEN_ON_FOCUS];
        reinterpret_cast<void(__thiscall*)(int*, bool)>(gameOnFocus)(thisPtr, bFocus);

        // Same as the display options
        if (s_isRestartRenderNeeded)
        {
            RestartRender();
        }
    }

    static void AttachPage(int page, int* screen)
    {
        MenuPage& menuPage = s_pages[page];
        menuPage.screen = screen;
        menuPage.gameVtable = *reinterpret_cast<uintptr_t**>(screen);

        memcpy(menuPage.vtable, menuPage.gameVtable, sizeof(menuPage.vtable));
        menuPage.vtable[VTBL_SCREEN_ON_COMMAND] = reinterpret_cast<uintptr_t>(&Page_OnCommand);
        menuPage.vtable[VTBL_SCREEN_BUILD] = reinterpret_cast<uintptr_t>(&Page_Build);
        menuPage.vtable[VTBL_SCREEN_ON_FOCUS] = reinterpret_cast<uintptr_t>(&Page_OnFocus);
        *reinterpret_cast<uintptr_t**>(screen) = menuPage.vtable;
    }

    // =========================================================================
    // Hooks
    // =========================================================================

    static bool HookOnCommand(int* screen, LPVOID hook, LPVOID* original)
    {
        if (*original)
            return true;

        HookHelper::BeginBatch(true);
        bool isHooked = HookHelper::ApplyHook((void*)GetVirtualFunction(screen, VTBL_SCREEN_ON_COMMAND), hook, original);
        HookHelper::EndBatch();
        return isHooked;
    }

    static uint32_t __fastcall CScreenOptions_OnCommand_Hook(int* thisPtr, int, uint32_t command, uint32_t param1, uint32_t param2)
    {
        return HandleCommand(thisPtr, command, param1) ? 1 : CScreenOptions_OnCommand(thisPtr, command, param1, param2);
    }

    static uint32_t __fastcall CScreenMain_OnCommand_Hook(int* thisPtr, int, uint32_t command, uint32_t param1, uint32_t param2)
    {
        return HandleCommand(thisPtr, command, param1) ? 1 : CScreenMain_OnCommand(thisPtr, command, param1, param2);
    }

    static int* __fastcall CreateTextItem_Hook(int* thisPtr, int, const wchar_t* text, ControlCreate create, bool isFixed, const char* font, uint32_t fontHeight)
    {
        // Only used by CScreenMain::Build
        if (create.szHelpID && strcmp(create.szHelpID, "IDS_HELP_MULTIPLAYER") == 0)
        {
            if (HookOnCommand(thisPtr, &CScreenMain_OnCommand_Hook, (LPVOID*)&CScreenMain_OnCommand))
            {
                int width = thisPtr[SCREEN_RECT_RIGHT_INDEX] - thisPtr[SCREEN_RECT_LEFT_INDEX];
                int fontSize = GetLayoutInt32(thisPtr[SCREEN_LAYOUT_INDEX], "FontSize");
                AddPageItem(thisPtr, PAGE_EXPANSIONS, width, fontSize);
            }
        }

        return CreateTextItem(thisPtr, text, create, isFixed, font, fontHeight);
    }

    static bool __fastcall BaseScreenBuild_Hook(int* thisPtr, int)
    {
        // CScreenOptions::Build, before the back button is added
        if (GetVirtualFunction(thisPtr, VTBL_SCREEN_BUILD) != CScreenOptions_Build_Addr)
            return BaseScreenBuild(thisPtr);

        s_optionsScreenId = thisPtr[SCREEN_ID_INDEX];

        // CScreenOptions::OnCommand, taken from the vtable of the screen
        if (EchoPatchMenu && HookOnCommand(thisPtr, &CScreenOptions_OnCommand_Hook, (LPVOID*)&CScreenOptions_OnCommand))
        {
            // Same size as the other items
            int width = thisPtr[SCREEN_RECT_RIGHT_INDEX] - thisPtr[SCREEN_RECT_LEFT_INDEX];
            int fontSize = GetLayoutInt32(thisPtr[SCREEN_LAYOUT_INDEX], "FontSize");
            AddPageItem(thisPtr, PAGE_ECHOPATCH, width, fontSize);
        }

        return BaseScreenBuild(thisPtr);
    }

    static bool __fastcall CScreenJoystick_Build_Hook(int* thisPtr, int)
    {
        AttachPage(PAGE_CONTROLLER, thisPtr);
        return BuildPage(thisPtr, PAGE_CONTROLLER);
    }

    // =========================================================================
    // Initialization
    // =========================================================================

    static void InstallHook()
    {
        if (!ScreenHelper::Initialize())
            return;

        DWORD addr_CScreenOptions_Build = ScanModuleSignature(g_State.GameClient, "83 EC 34 53 55 56 57 68 ?? ?? ?? ?? 8B D9 E8 ?? ?? ?? ?? 8B BB F0 00 00 00 8B B3 F8 00 00 00 8B 0D", "CScreenOptions_Build");
        DWORD addr_AddScreen = ScanModuleSignature(g_State.GameClient, "56 57 8B 7C 24 0C 8D 47 FF 83 F8 ?? 8B F1 0F 87", "AddScreen");

        if (addr_CScreenOptions_Build == 0 ||
            addr_AddScreen == 0)
        {
            return;
        }

        CScreenOptions_Build_Addr = addr_CScreenOptions_Build;
        AddScreen = reinterpret_cast<decltype(AddScreen)>(addr_AddScreen);
        LTDatabase_Addr = MemoryHelper::ReadMemory<uintptr_t>(addr_CScreenOptions_Build + 0x21);
        InitOptions();

        HookHelper::ApplyHook((void*)ScreenHelper::BaseScreenBuild, &BaseScreenBuild_Hook, (LPVOID*)&BaseScreenBuild);

        if (Expansions::IsMenuAvailable())
        {
            HookHelper::ApplyHook((void*)ScreenHelper::CreateTextItem, &CreateTextItem_Hook, (LPVOID*)&CreateTextItem);
        }

        if (SDLGamepadSupport)
        {
            DWORD addr_CScreenJoystick_Build = ScanModuleSignature(g_State.GameClient, "81 EC 6C 04 00 00 53 55 56 57", "CScreenJoystick_Build");

            if (addr_CScreenJoystick_Build != 0)
            {
                HookHelper::ApplyHook((void*)addr_CScreenJoystick_Build, &CScreenJoystick_Build_Hook, (LPVOID*)&CScreenJoystick_Build);
            }
        }
    }
}
