#pragma once

#include "../../Globals.cpp"

namespace ScreenHelper
{
    using MsgBoxCallback_t = void(__cdecl*)(bool, void*, void*);
    using SliderText_t = const wchar_t* (__cdecl*)(int, void*);

    // CLTGUICtrl_create
    struct ControlCreate
    {
        uint32_t nCommandID;
        const char* szHelpID;
        int* pCommandHandler;
        uint32_t nParam1;
        uint32_t nParam2;
        RECT rnBaseRect;
        int bGlowEnable;
        float fGlowAlpha;
        float vGlowSize[2];
    };

    // CLTGUICycleCtrl_create
    struct CycleCreate : ControlCreate
    {
        uint32_t nHeaderWidth;
        void* pnValue;
    };

    // CLTGUIToggle_create
    struct ToggleCreate : CycleCreate
    {
        void* pbValue;
    };

    // CLTGUISlider_create
    struct SliderCreate : ControlCreate
    {
        int hBarTexture;
        int hBarTextureDisabled;
        uint32_t nBarOffset;
        uint32_t nBarHeight;
        int nMin;
        int nMax;
        int nIncrement;
        int* pnValue;
        uint32_t nDisplayWidth;
        int bNumericDisplay;
        SliderText_t pnTextCallback;
        void* pUserData;
    };

    static_assert(sizeof(ControlCreate) == 13 * 4 && sizeof(CycleCreate) == 15 * 4 && sizeof(ToggleCreate) == 16 * 4 && sizeof(SliderCreate) == 25 * 4);

    // MBCreate
    struct MessageBoxCreate
    {
        int eType;
        MsgBoxCallback_t pFn;
        int nHotKey;
        void* pUserData;
        void* pData;
        const wchar_t* pString;
        uint32_t nMaxChars;
        int eInput;
        void* pFilterFn;
        uint32_t nFlags;
        bool bPreventEmptyString;
    };

    static void(__thiscall* CreateTitleByName)(int*, const wchar_t*) = nullptr;
    static uint16_t(__thiscall* AddControl)(int*, int*) = nullptr;
    static int* (__thiscall* AddToggleByName)(int*, const wchar_t*, ToggleCreate, bool, const char*, uint32_t) = nullptr;
    static int* (__thiscall* AddSlider)(int*, const char*, SliderCreate, bool, const char*, uint32_t) = nullptr;
    static int* (__thiscall* AddCycleByName)(int*, const wchar_t*, CycleCreate, bool, const char*, uint32_t) = nullptr;
    static int* (__thiscall* CreateTextItem)(int*, const wchar_t*, ControlCreate, bool, const char*, uint32_t) = nullptr;
    static bool(__thiscall* BaseScreenBuild)(int*) = nullptr;
    static void(__thiscall* UseBack)(int*, bool, bool, bool) = nullptr;
    static int* (__thiscall* FrameConstructor)(void*) = nullptr;
    static bool(__thiscall* FrameCreate)(int*, int, const ControlCreate*, bool) = nullptr;
    static void* (__cdecl* OperatorNew)(size_t) = nullptr;
    static void(__thiscall* SetOnString)(int*, const wchar_t*) = nullptr;
    static void(__thiscall* SetOffString)(int*, const wchar_t*) = nullptr;
    static void(__thiscall* MsgBoxShow)(int, const wchar_t*, MessageBoxCreate*, uint32_t, bool) = nullptr;

    // Address storage
    static uintptr_t TextureMgr_Addr = 0;
    static uintptr_t LTDatabase_Addr = 0;
    static uintptr_t InterfaceMgr_Addr = 0;
    static uintptr_t MessageBoxOffset = 0;
    static uintptr_t LTClient_Addr = 0;
    static uintptr_t SwitchingRenderModesOffset = 0;
    static uintptr_t RunConsoleCommandOffset = 0;
    static const char* defaultHelpId = nullptr;

    // CBaseScreen virtual functions
    static constexpr int VTBL_SCREEN_ON_COMMAND = 1;
    static constexpr int VTBL_SCREEN_INIT = 2;
    static constexpr int VTBL_SCREEN_TERM = 3;
    static constexpr int VTBL_SCREEN_BUILD = 4;
    static constexpr int VTBL_SCREEN_ON_FOCUS = 8;
    static constexpr int VTBL_SCREEN_DIMS_CHANGED = 24;
    static constexpr int VTBL_SCREEN_UPDATE_DATA = 26;
    static constexpr int SCREEN_VTABLE_SIZE = 34;

    // CScreenMgr virtual functions
    static constexpr int VTBL_SCREENMGR_SET_CURRENT_SCREEN = 17;

    // CLTGUICtrl virtual functions
    static constexpr int VTBL_CTRL_DESTROY = 3;
    static constexpr int VTBL_CTRL_ENABLE = 40;
    static constexpr int VTBL_CTRL_SHOW = 41;
    static constexpr int VTBL_CTRL_UPDATE_DATA = 42;
    static constexpr int VTBL_CTRL_ADD_STRING = 55;

    // ILTDatabase virtual functions
    static constexpr int VTBL_DATABASE_GET_ATTRIBUTE = 22;
    static constexpr int VTBL_DATABASE_GET_INT32 = 31;

    // CBaseScreen members
    static constexpr int SCREEN_BUILT_OFFSET = 0x5;
    static constexpr int SCREEN_LAYOUT_INDEX = 2;
    static constexpr int SCREEN_MGR_INDEX = 3;
    static constexpr int SCREEN_ID_INDEX = 4;
    static constexpr int SCREEN_ITEM_SPACING_INDEX = 57;
    static constexpr int SCREEN_RECT_LEFT_INDEX = 60;
    static constexpr int SCREEN_RECT_TOP_INDEX = 61;
    static constexpr int SCREEN_RECT_RIGHT_INDEX = 62;
    static constexpr int SCREEN_DEFAULT_POS_X_INDEX = 69;
    static constexpr int SCREEN_DEFAULT_POS_Y_INDEX = 70;

    // CMessageBox types
    static constexpr int LTMB_OK = 0;
    static constexpr int LTMB_YESNO = 1;

    // CLTGUIFrame
    static constexpr size_t FRAME_SIZE = 0x4C8;

    // =========================================================================
    // Game objects
    // =========================================================================

    static uintptr_t GetVirtualFunction(const void* object, int index)
    {
        return (*reinterpret_cast<uintptr_t* const*>(object))[index];
    }

    template <typename Result, typename... Args>
    static Result CallVirtual(void* object, int index, Args... args)
    {
        return reinterpret_cast<Result(__thiscall*)(void*, Args...)>(GetVirtualFunction(object, index))(object, args...);
    }

    static void* ReadObject(uintptr_t address)
    {
        return address ? MemoryHelper::ReadMemory<void*>(address) : nullptr;
    }

    static int GetLayoutInt32(int hRecord, const char* pszAttribute)
    {
        void* database = ReadObject(LTDatabase_Addr);
        if (!database)
            return 0;

        int hAttribute = CallVirtual<int>(database, VTBL_DATABASE_GET_ATTRIBUTE, hRecord, pszAttribute);
        return CallVirtual<int>(database, VTBL_DATABASE_GET_INT32, hAttribute, 0u, 0);
    }

    // Yes/No message box when there is a callback, OK message box otherwise
    static bool ShowMessageBox(const wchar_t* text, MsgBoxCallback_t callback = nullptr, void* userData = nullptr)
    {
        int interfaceMgr = reinterpret_cast<int>(ReadObject(InterfaceMgr_Addr));
        if (!interfaceMgr || !MsgBoxShow)
            return false;

        MessageBoxCreate mb = {};
        mb.eType = callback ? LTMB_YESNO : LTMB_OK;
        mb.pFn = callback;
        mb.nHotKey = -1;
        mb.pUserData = userData;

        MsgBoxShow(interfaceMgr + (int)MessageBoxOffset, text, &mb, 0, !callback);
        return true;
    }

    static void RestartRender()
    {
        int interfaceMgr = reinterpret_cast<int>(ReadObject(InterfaceMgr_Addr));
        void* ltClient = ReadObject(LTClient_Addr);
        if (!interfaceMgr || !ltClient)
            return;

        // Same as the display options when VSync is changed
        *reinterpret_cast<bool*>(interfaceMgr + SwitchingRenderModesOffset) = true;
        CallVirtual<int>(ltClient, RunConsoleCommandOffset / sizeof(uintptr_t), "RestartRender");
        *reinterpret_cast<bool*>(interfaceMgr + SwitchingRenderModesOffset) = false;
    }

    static void ResetScreen(int* screen, int layoutScreenId)
    {
        // The game builds it again at its next opening
        CallVirtual<void>(screen, VTBL_SCREEN_TERM);
        CallVirtual<bool>(screen, VTBL_SCREEN_INIT, layoutScreenId);
        *(reinterpret_cast<bool*>(screen) + SCREEN_BUILT_OFFSET) = false;
    }

    // =========================================================================
    // Controls
    // =========================================================================

    static void SetNextPosition(int* screen, int left, int top)
    {
        screen[SCREEN_DEFAULT_POS_X_INDEX] = left;
        screen[SCREEN_DEFAULT_POS_Y_INDEX] = top;
    }

    static void CreateFrame(int* screen, int left, int top, int right, int bottom)
    {
        void* textureMgr = ReadObject(TextureMgr_Addr);
        if (!textureMgr)
            return;

        int texture = 0;
        CallVirtual<void>(textureMgr, 1, &texture, "Interface\\menu\\frame_n.dds");
        if (!texture)
            return;

        ControlCreate create = {};
        create.szHelpID = defaultHelpId;
        create.rnBaseRect = { left, top, right, bottom };

        int* frame = FrameConstructor(OperatorNew(FRAME_SIZE));
        FrameCreate(frame, texture, &create, false);
        AddControl(screen, frame);

        // The frame keeps its own reference
        CallVirtual<void>(textureMgr, g_State.CurrentFEARGame == FEARXP ? 3 : 4, texture);
    }

    static void AddTextItem(int* screen, const wchar_t* label, const char* helpId, uint32_t commandId, uint32_t param, int width, int fontSize)
    {
        ControlCreate create = {};
        create.nCommandID = commandId;
        create.szHelpID = helpId;
        create.nParam1 = param;
        create.rnBaseRect = { 0, 0, width, fontSize };

        AddControl(screen, CreateTextItem(screen, label, create, false, nullptr, fontSize));
    }

    static void AddCycleStrings(int* cycle, const std::vector<std::wstring>& strings)
    {
        for (const std::wstring& string : strings)
        {
            CallVirtual<void>(cycle, VTBL_CTRL_ADD_STRING, string.c_str());
        }
    }

    // 'gap' is the width of the label, 'width' the one of the value
    static int* AddCycle(int* screen, const wchar_t* label, const char* helpId, void* selection, const std::vector<std::wstring>& strings, int gap, int width, int fontSize)
    {
        CycleCreate create = {};
        create.szHelpID = helpId;
        create.rnBaseRect = { 0, 0, gap + width, fontSize };
        create.nHeaderWidth = gap;
        create.pnValue = selection;

        int* cycle = AddCycleByName(screen, label, create, false, nullptr, fontSize);
        AddControl(screen, cycle);
        AddCycleStrings(cycle, strings);
        return cycle;
    }

    // =========================================================================
    // Initialization
    // =========================================================================

    static bool s_isInitialized = false;
    static bool s_isAvailable = false;

    // Shared by the menus, the signatures are only scanned once
    static bool Initialize()
    {
        if (s_isInitialized)
            return s_isAvailable;

        s_isInitialized = true;

        DWORD addr_CreateTitleByName = ScanModuleSignature(g_State.GameClient, "83 EC 30 56 8B F1 8B 86 C8 00 00 00 DB 86 C8 00 00 00 85 C0", "CreateTitleByName");
        DWORD addr_AddControl = ScanModuleSignature(g_State.GameClient, "83 EC 08 53 55 56 8B F1 57 8D 44 24 1C", "AddControl");
        DWORD addr_AddToggleByName = ScanModuleSignature(g_State.GameClient, "68 44 01 00 00 8B E9 E8", "AddToggleByName", 2);
        DWORD addr_AddSlider = ScanModuleSignature(g_State.GameClient, "8B 44 24 74 8B 54 24 6C 56 57 50 8B F9", "AddSlider");
        DWORD addr_AddCycleByName = ScanModuleSignature(g_State.GameClient, "68 3C 01 00 00 8B E9 E8", "AddCycleByName", 2);
        DWORD addr_SetOnString = ScanModuleSignature(g_State.GameClient, "8B 81 E4 00 00 00 8B 4C 24 04 6A 00 83 C0 04", "SetOnString");
        DWORD addr_SetOffString = ScanModuleSignature(g_State.GameClient, "8B 89 E4 00 00 00 8B 44 24 04 8B 09 6A 00", "SetOffString");
        DWORD addr_CreateTextItem = ScanModuleSignature(g_State.GameClient, "83 EC 30 56 57 68 EC 00 00 00 8B F1 E8", "CreateTextItem");
        DWORD addr_BaseScreenBuild = ScanModuleSignature(g_State.GameClient, "55 56 57 6A 00 8B F1 6A 00 C6 46 05 01 E8 ", "BaseScreenBuild");
        DWORD addr_UseBack = ScanModuleSignature(g_State.GameClient, "53 8A 5C 24 08 84 DB 56 8B F1 74 56 8B 44 24 14", "UseBack");
        DWORD addr_FrameConstructor = ScanModuleSignature(g_State.GameClient, "53 56 57 8B F9 E8 ?? ?? ?? ?? C7 07 ?? ?? ?? ?? 8D 77 54", "FrameConstructor");
        DWORD addr_FrameCreate = ScanModuleSignature(g_State.GameClient, "56 57 8B 7C 24 0C 85 FF 8B F1 75 07 5F 32 C0 5E C2 0C 00 8B 86 B4 03 00 00", "FrameCreate");
        DWORD addr_DefaultAddr = ScanModuleSignature(g_State.GameClient, "C7 84 24 8C 00 00 00 ?? ?? ?? ?? 89 9C 24 90 00 00 00", "DefaultAddr");
        DWORD addr_OperatorNew = ScanModuleSignature(g_State.GameClient, "56 8B 74 24 08 EB 11", "OperatorNew", -1, false);

        if (addr_CreateTitleByName == 0 ||
            addr_AddControl == 0 ||
            addr_AddToggleByName == 0 ||
            addr_AddSlider == 0 ||
            addr_AddCycleByName == 0 ||
            addr_SetOnString == 0 ||
            addr_SetOffString == 0 ||
            addr_CreateTextItem == 0 ||
            addr_BaseScreenBuild == 0 ||
            addr_UseBack == 0 ||
            addr_FrameConstructor == 0 ||
            addr_FrameCreate == 0 ||
            addr_DefaultAddr == 0 ||
            addr_OperatorNew == 0)
        {
            return false;
        }

        CreateTitleByName = reinterpret_cast<decltype(CreateTitleByName)>(addr_CreateTitleByName);
        AddControl = reinterpret_cast<decltype(AddControl)>(addr_AddControl);
        AddToggleByName = reinterpret_cast<decltype(AddToggleByName)>(addr_AddToggleByName);
        AddSlider = reinterpret_cast<decltype(AddSlider)>(addr_AddSlider);
        AddCycleByName = reinterpret_cast<decltype(AddCycleByName)>(addr_AddCycleByName);
        SetOnString = reinterpret_cast<decltype(SetOnString)>(addr_SetOnString);
        SetOffString = reinterpret_cast<decltype(SetOffString)>(addr_SetOffString);
        CreateTextItem = reinterpret_cast<decltype(CreateTextItem)>(addr_CreateTextItem);
        BaseScreenBuild = reinterpret_cast<decltype(BaseScreenBuild)>(addr_BaseScreenBuild);
        UseBack = reinterpret_cast<decltype(UseBack)>(addr_UseBack);
        FrameConstructor = reinterpret_cast<decltype(FrameConstructor)>(addr_FrameConstructor);
        FrameCreate = reinterpret_cast<decltype(FrameCreate)>(addr_FrameCreate);
        OperatorNew = reinterpret_cast<decltype(OperatorNew)>(addr_OperatorNew);
        defaultHelpId = MemoryHelper::ReadMemory<const char*>(addr_DefaultAddr + 0x7);
        TextureMgr_Addr = MemoryHelper::ReadMemory<uintptr_t>(addr_AddSlider + 0x49);

        // Only needed by the menus asking for confirmation
        DWORD addr_MsgBoxShow = ScanModuleSignature(g_State.GameClient, "83 EC 70 56 8B F1 8A 86 78 05 00 00 84 C0 0F 85", "MsgBoxShow", -1, false);
        DWORD addr_ConfirmRestore = ScanModuleSignature(g_State.GameClient, "8B 0D ?? ?? ?? ?? 50 68 ?? ?? ?? ?? 81 C1 ?? ?? ?? ?? C7 44 24 ?? 01 00 00 00 C7 44 24 ?? ?? ?? ?? ?? 89 74 24 ?? E8", "ConfirmRestore", -1, false);

        if (addr_MsgBoxShow != 0 && addr_ConfirmRestore != 0)
        {
            MsgBoxShow = reinterpret_cast<decltype(MsgBoxShow)>(addr_MsgBoxShow);
            InterfaceMgr_Addr = MemoryHelper::ReadMemory<uintptr_t>(addr_ConfirmRestore + 0x2);
            MessageBoxOffset = MemoryHelper::ReadMemory<uintptr_t>(addr_ConfirmRestore + 0xE);
        }

        // Only needed by the menus restarting the renderer
        DWORD addr_RestartRender = ScanModuleSignature(g_State.GameClient, "A1 ?? ?? ?? ?? C6 80 ?? ?? 00 00 01 8B 0D ?? ?? ?? ?? 8B 11 68 ?? ?? ?? ?? FF 92", "RestartRender", -1, false);

        if (addr_RestartRender != 0)
        {
            InterfaceMgr_Addr = MemoryHelper::ReadMemory<uintptr_t>(addr_RestartRender + 0x1);
            SwitchingRenderModesOffset = MemoryHelper::ReadMemory<uintptr_t>(addr_RestartRender + 0x7);
            LTClient_Addr = MemoryHelper::ReadMemory<uintptr_t>(addr_RestartRender + 0xE);
            RunConsoleCommandOffset = MemoryHelper::ReadMemory<uintptr_t>(addr_RestartRender + 0x1B);
        }

        s_isAvailable = true;
        return true;
    }
}