#pragma once

#include "../../Globals.cpp"
#include "../../Engine/Graphics/MaxFPS.cpp"
#include "ScreenHelper.cpp"
#include "../../Engine/Misc/InitRenderHook.cpp"

// "Display Mode" and "FPS Limit" options of the display options, added between Resolution and V Sync
namespace ScreenDisplayHook
{
    using namespace ScreenHelper;

    // Local settings
    static uint8_t g_FPSLimitSelection = 0;
    static uint8_t g_DisplayModeSelection = 0;

    static bool(__thiscall* CScreenDisplay_Build)(int*) = nullptr;
    static void(__thiscall* CScreenDisplay_OnFocus)(int*, bool) = nullptr;
    static int* (__thiscall* AddToggleByName)(int*, const wchar_t*, ToggleCreate, bool, const char*, uint32_t) = nullptr;
    static DWORD* (__stdcall* LayoutDBGetRect)(DWORD*, int, const char*, uint32_t) = nullptr;
    static void(__thiscall* InterfaceMgrScreenDimsChanged)(int) = nullptr;

    // CScreenDisplay::m_bEscape
    static constexpr int SCREEN_DISPLAY_ESCAPE_OFFSET = 0x1C4;

    // CInterfaceMgr::m_eGameState
    static constexpr int INTERFACE_MGR_GAME_STATE_OFFSET = 0x8;

    // 'GameState' values
    static constexpr int GS_PLAYING = 1;
    static constexpr int GS_MENU = 5;
    static constexpr int GS_SCREEN = 6;
    static constexpr int GS_PAUSED = 7;

    // Entries of the "Display Mode" cycle
    static constexpr uint8_t DISPLAY_MODE_FULLSCREEN = 0;
    static constexpr uint8_t DISPLAY_MODE_BORDERLESS = 1;
    static constexpr uint8_t DISPLAY_MODE_WINDOWED = 2;

    // 'FrameRect' of the display options
    static constexpr uint32_t FRAME_RECT_FRAME = 0;
    static constexpr uint32_t FRAME_RECT_GAMMA_IMAGE = 1;

    static int* s_screenDisplay = nullptr;
    static bool s_isBuildingScreenDisplay = false;
    static int s_addedHeight = 0;
    static int s_frameBottom = 0;
    static int* s_fpsLimitCycle = nullptr;
    static int* s_displayModeCycle = nullptr;
    static bool s_isScreenFocused = false;
    static bool s_isDisplayModeSwitchPending = false;

    // Refresh rates listed by the cycle
    static std::vector<UINT> s_refreshRates;

    // Index shown by the cycle when the screen got the focus
    static uint8_t s_focusSelection = 0;

    // =========================================================================
    // FPS Limit
    // =========================================================================

    static bool IsFPSLimitShown()
    {
        return FPSLimitMenuOption && OverrideMaxFPS == 0.0f;
    }

    static bool IsTextScalingHidden()
    {
        // Extraction Point doesn't have "HUD Text Scaling"
        return HUDScaling && g_State.CurrentFEARGame != FEARXP;
    }

    static UINT SelectionToMaxFPS(uint8_t selection)
    {
        return selection < s_refreshRates.size() ? s_refreshRates[selection] : GetMaxFPS();
    }

    static uint8_t MaxFPSToSelection(UINT maxFPS)
    {
        auto it = std::find(s_refreshRates.begin(), s_refreshRates.end(), maxFPS);
        return static_cast<uint8_t>(it - s_refreshRates.begin());
    }

    static void ApplyFPSLimit(UINT maxFPS)
    {
        // Keeps MaxFPS at -1 if the limit used until now is left selected
        if (maxFPS == GetMaxFPS())
            return;

        MaxFPS = static_cast<float>(maxFPS);
        UpdateFpsLimiter();

        IniHelper::iniReader["Graphics"]["MaxFPS"] = std::to_string(maxFPS);
        IniHelper::Save();
    }

    static std::vector<std::wstring> GetFPSLimitStrings()
    {
        std::vector<std::wstring> strings;
        for (UINT refreshRate : s_refreshRates)
        {
            strings.push_back(std::to_wstring(refreshRate) + L" FPS");
        }

        return strings;
    }

    // The screen is only built once, the refresh rates change with the resolution and the windowed mode
    static void UpdateFPSLimitStrings()
    {
        std::vector<UINT> refreshRates = GetDisplayRefreshRates();
        if (refreshRates == s_refreshRates)
            return;

        s_refreshRates = refreshRates;

        CallVirtual<void>(s_fpsLimitCycle, VTBL_CTRL_DESTROY);
        AddCycleStrings(s_fpsLimitCycle, GetFPSLimitStrings());
    }

    // =========================================================================
    // Display Mode
    // =========================================================================

    static bool CanSwitchDisplayMode()
    {
        int interfaceMgr = reinterpret_cast<int>(ReadObject(InterfaceMgr_Addr));
        if (!interfaceMgr || !LTClient_Addr || !InterfaceMgrScreenDimsChanged || g_State.isConsoleOpen)
            return false;

        int gameState = *reinterpret_cast<int*>(interfaceMgr + INTERFACE_MGR_GAME_STATE_OFFSET);
        return gameState == GS_PLAYING || gameState == GS_MENU || gameState == GS_SCREEN || gameState == GS_PAUSED;
    }

    // Borderless fullscreen is a windowed device in a window covering the screen
    static uint8_t GetDisplayMode()
    {
        if (!g_State.isWindowed)
            return DISPLAY_MODE_FULLSCREEN;

        return g_State.isBorderless ? DISPLAY_MODE_BORDERLESS : DISPLAY_MODE_WINDOWED;
    }

    // Alt+Enter switches between windowed mode and the last fullscreen mode
    static uint8_t GetSwitchedDisplayMode(uint8_t displayMode)
    {
        if (displayMode != DISPLAY_MODE_WINDOWED)
            return DISPLAY_MODE_WINDOWED;

        return ForceBorderlessFullscreen ? DISPLAY_MODE_BORDERLESS : DISPLAY_MODE_FULLSCREEN;
    }

    static void OnDisplayModeChanged()
    {
        // The interface keeps the screen size of the previous mode, borderless fullscreen renders at the screen size
        InterfaceMgrScreenDimsChanged(MemoryHelper::ReadMemory<int>(InterfaceMgr_Addr));

        // The display keeps the refresh rate of the fullscreen mode until the device is reset
        UpdateFpsLimiter();

        // The game clips the cursor to the window in fullscreen and never releases the clip
        if (g_State.isWindowed)
        {
            ClipCursor(NULL);
        }

        uint8_t displayMode = GetDisplayMode();
        if (displayMode != DISPLAY_MODE_WINDOWED)
        {
            ForceBorderlessFullscreen = displayMode == DISPLAY_MODE_BORDERLESS;
            IniHelper::iniReader["Display"]["ForceBorderlessFullscreen"] = ForceBorderlessFullscreen ? "1" : "0";
        }

        IniHelper::iniReader["Display"]["ForceWindowed"] = displayMode == DISPLAY_MODE_WINDOWED ? "1" : "0";
        IniHelper::Save();
    }

    static void ApplyDisplayMode(uint8_t displayMode)
    {
        g_State.isBorderless = displayMode == DISPLAY_MODE_BORDERLESS;
        SetConsoleVariableFloat("Windowed", displayMode != DISPLAY_MODE_FULLSCREEN ? 1.0f : 0.0f);
        RestartRender();
        OnDisplayModeChanged();
    }

    static void RequestDisplayModeSwitch()
    {
        if (CanSwitchDisplayMode())
        {
            s_isDisplayModeSwitchPending = true;
        }
    }

    void ApplyPendingDisplayMode()
    {
        if (!s_isDisplayModeSwitchPending)
            return;

        s_isDisplayModeSwitchPending = false;

        if (!CanSwitchDisplayMode())
            return;

        // 'CScreenDisplay' applies its controls in 'OnFocus(false)'
        if (s_isScreenFocused)
        {
            CallVirtual<void>(s_displayModeCycle, VTBL_CTRL_UPDATE_DATA, true);
            g_DisplayModeSelection = GetSwitchedDisplayMode(g_DisplayModeSelection);
            CallVirtual<void>(s_displayModeCycle, VTBL_CTRL_UPDATE_DATA, false);
            return;
        }

        ApplyDisplayMode(GetSwitchedDisplayMode(GetDisplayMode()));
    }

    // =========================================================================
    // Logic & Hooks
    // =========================================================================

    static void ResetScreenDisplay()
    {
        if (s_screenDisplay)
        {
            ResetScreen(s_screenDisplay, s_screenDisplay[SCREEN_ID_INDEX]);
        }
    }

    static DWORD* __stdcall LayoutDBGetRect_Hook(DWORD* pRect, int hRecord, const char* pszAttribute, uint32_t nIndex)
    {
        DWORD* result = LayoutDBGetRect(pRect, hRecord, pszAttribute, nIndex);

        if (!s_isBuildingScreenDisplay || strcmp(pszAttribute, "FrameRect") != 0)
            return result;

        // Left, top, right, bottom
        int* rect = reinterpret_cast<int*>(result);

        if (nIndex == FRAME_RECT_FRAME)
        {
            s_frameBottom = rect[3];
            rect[3] += s_addedHeight;
        }
        else if (rect[1] >= s_frameBottom)
        {
            int width = rect[2] - rect[0];
            int height = rect[3] - rect[1];

            if (nIndex == FRAME_RECT_GAMMA_IMAGE && s_addedHeight > 0 && height > s_addedHeight * 2)
            {
                int newWidth = width * (height - s_addedHeight) / height;

                rect[0] += (width - newWidth) / 2;
                rect[1] += s_addedHeight;
                rect[2] = rect[0] + newWidth;
            }
            else
            {
                rect[1] += s_addedHeight;
                rect[3] += s_addedHeight;
            }
        }

        return result;
    }

    static int* __fastcall AddToggleByName_Hook(int* thisPtr, int, const wchar_t* pString, ToggleCreate cs, bool bFixed, const char* szFont, uint32_t nFontHeight)
    {
        if (s_isBuildingScreenDisplay && cs.szHelpID && strcmp(cs.szHelpID, "IDS_HELP_VSYNC") == 0)
        {
            // Same size as the V Sync toggle that follows
            int gap = cs.nHeaderWidth;
            int width = cs.rnBaseRect.right - gap;

            if (DisplayModeMenuOption)
            {
                g_DisplayModeSelection = GetDisplayMode();
                s_displayModeCycle = AddCycle(thisPtr, L"Display Mode", "IDS_HELP_DISPLAY_MODE", &g_DisplayModeSelection, { L"Fullscreen", L"Fullscreen borderless", L"Windowed" }, gap, width, cs.rnBaseRect.bottom);
            }

            if (IsFPSLimitShown())
            {
                s_refreshRates = GetDisplayRefreshRates();
                g_FPSLimitSelection = MaxFPSToSelection(GetMaxFPS());
                s_fpsLimitCycle = AddCycle(thisPtr, L"FPS Limit", "IDS_HELP_FPS_LIMIT", &g_FPSLimitSelection, GetFPSLimitStrings(), gap, width, cs.rnBaseRect.bottom);
            }
        }

        if (s_isBuildingScreenDisplay && IsTextScalingHidden() && cs.szHelpID && strcmp(cs.szHelpID, "ScreenDisplay_TextScaling_Help") == 0)
        {
            SetNextPosition(thisPtr, thisPtr[SCREEN_DEFAULT_POS_X_INDEX], thisPtr[SCREEN_DEFAULT_POS_Y_INDEX] - cs.rnBaseRect.bottom - thisPtr[SCREEN_ITEM_SPACING_INDEX]);

            int* toggle = AddToggleByName(thisPtr, pString, cs, bFixed, szFont, nFontHeight);
            CallVirtual<void>(toggle, VTBL_CTRL_SHOW, false);
            return toggle;
        }

        return AddToggleByName(thisPtr, pString, cs, bFixed, szFont, nFontHeight);
    }

    static void __fastcall CScreenDisplay_OnFocus_Hook(int* thisPtr, int, bool bFocus)
    {
        if (!s_fpsLimitCycle && !s_displayModeCycle)
        {
            CScreenDisplay_OnFocus(thisPtr, bFocus);
            return;
        }

        if (bFocus)
        {
            if (s_fpsLimitCycle)
            {
                UpdateFPSLimitStrings();
                g_FPSLimitSelection = MaxFPSToSelection(GetMaxFPS());
            }

            if (s_displayModeCycle)
            {
                g_DisplayModeSelection = GetDisplayMode();
            }

            CScreenDisplay_OnFocus(thisPtr, bFocus);

            if (s_fpsLimitCycle)
            {
                CallVirtual<void>(s_fpsLimitCycle, VTBL_CTRL_UPDATE_DATA, true);
                s_focusSelection = g_FPSLimitSelection;
            }

            s_isScreenFocused = s_displayModeCycle != nullptr;
            return;
        }

        s_isScreenFocused = false;

        bool isApplying = *reinterpret_cast<bool*>(reinterpret_cast<uintptr_t>(thisPtr) + SCREEN_DISPLAY_ESCAPE_OFFSET);
        bool isDisplayModeChanged = false;

        if (isApplying)
        {
            CallVirtual<void>(thisPtr, VTBL_SCREEN_UPDATE_DATA, true);

            // MaxFPS is left alone unless another limit was picked
            if (s_fpsLimitCycle && g_FPSLimitSelection != s_focusSelection)
            {
                ApplyFPSLimit(SelectionToMaxFPS(g_FPSLimitSelection));
            }

            // The renderer reads 'Windowed' when 'OnFocus' restarts it for a new resolution, V Sync or gamma
            if (s_displayModeCycle && g_DisplayModeSelection != GetDisplayMode())
            {
                SetConsoleVariableFloat("Windowed", g_DisplayModeSelection != DISPLAY_MODE_FULLSCREEN ? 1.0f : 0.0f);
                g_State.isBorderless = g_DisplayModeSelection == DISPLAY_MODE_BORDERLESS;
                isDisplayModeChanged = true;
            }
        }

        CScreenDisplay_OnFocus(thisPtr, bFocus);

        if (!isApplying)
            return;

        // A borderless fullscreen change also changes the size of the renderer
        bool isWindowedSelected = g_DisplayModeSelection != DISPLAY_MODE_FULLSCREEN;
        if ((s_fpsLimitCycle && IsRefreshRateOutdated()) || (isDisplayModeChanged && (g_State.isWindowed != isWindowedSelected || isScreenSizeForced != g_State.isBorderless)))
        {
            RestartRender();
        }

        if (isDisplayModeChanged)
        {
            OnDisplayModeChanged();
        }
    }

    static bool __fastcall CScreenDisplay_Build_Hook(int* thisPtr, int)
    {
        // CScreenDisplay::OnFocus, taken from the vtable of the screen
        if (!CScreenDisplay_OnFocus)
        {
            HookHelper::BeginBatch(true);
            bool isHooked = HookHelper::ApplyHook((void*)GetVirtualFunction(thisPtr, VTBL_SCREEN_ON_FOCUS), &CScreenDisplay_OnFocus_Hook, (LPVOID*)&CScreenDisplay_OnFocus);
            HookHelper::EndBatch();

            if (!isHooked)
                return CScreenDisplay_Build(thisPtr);
        }

        int fontSize = GetLayoutInt32(thisPtr[SCREEN_LAYOUT_INDEX], "FontSize");
        if (fontSize <= 0)
            return CScreenDisplay_Build(thisPtr);

        int rowCount = (DisplayModeMenuOption ? 1 : 0) + (IsFPSLimitShown() ? 1 : 0) - (IsTextScalingHidden() ? 1 : 0);
        s_addedHeight = (fontSize + thisPtr[SCREEN_ITEM_SPACING_INDEX]) * rowCount;
        s_fpsLimitCycle = nullptr;
        s_displayModeCycle = nullptr;
        s_screenDisplay = thisPtr;

        s_isBuildingScreenDisplay = true;
        bool result = CScreenDisplay_Build(thisPtr);
        s_isBuildingScreenDisplay = false;

        // OnFocus only scales the frame if the resolution changed
        CallVirtual<void>(thisPtr, VTBL_SCREEN_DIMS_CHANGED);
        return result;
    }

    // =========================================================================
    // Initialization
    // =========================================================================

    static void InstallHook()
    {
        if (!ScreenHelper::Initialize())
            return;

        DWORD addr_CScreenDisplay_Build = ScanModuleSignature(g_State.GameClient, "81 EC 24 01 00 00 53 55 56 57 68 ?? ?? ?? ?? 8B E9 E8 ?? ?? ?? ?? 8B 45 08 8B 0D ?? ?? ?? ?? 8B 31 33 DB 53 53 68", "CScreenDisplay_Build");
        DWORD addr_LayoutDBGetRect = ScanModuleSignature(g_State.GameClient, "8B 31 52 FF 56 58 8B 0D ?? ?? ?? ?? 50 8D 44 24 20 50 FF 96 94 00 00 00 D9 44 24 14 E8", "LayoutDBGetRect");
        DWORD addr_InterfaceMgrScreenDimsChanged = ScanModuleSignature(g_State.GameClient, "83 EC 10 56 8B F1 8D 4E 10 E8 ?? ?? ?? ?? 8B 86 ?? ?? 00 00 8D 8E ?? ?? 00 00 FF 50", "InterfaceMgrScreenDimsChanged");

        if (addr_CScreenDisplay_Build == 0 ||
            addr_LayoutDBGetRect == 0 ||
            addr_InterfaceMgrScreenDimsChanged == 0 ||
            LTClient_Addr == 0)
        {
            return;
        }

        LTDatabase_Addr = MemoryHelper::ReadMemory<uintptr_t>(addr_CScreenDisplay_Build + 0x1B);
        InterfaceMgrScreenDimsChanged = reinterpret_cast<decltype(InterfaceMgrScreenDimsChanged)>(addr_InterfaceMgrScreenDimsChanged);

        HookHelper::ApplyHook((void*)(addr_LayoutDBGetRect - 0x3D), &LayoutDBGetRect_Hook, (LPVOID*)&LayoutDBGetRect);
        HookHelper::ApplyHook((void*)ScreenHelper::AddToggleByName, &AddToggleByName_Hook, (LPVOID*)&AddToggleByName);
        HookHelper::ApplyHook((void*)addr_CScreenDisplay_Build, &CScreenDisplay_Build_Hook, (LPVOID*)&CScreenDisplay_Build);
    }
}