#pragma once

#include "Globals.cpp"
#include "LAAPatcher.hpp"
#include "CrashHandler.hpp"
#include "Controller/Controller.hpp"
#include "Controller/ControllerBindings.hpp"

static bool isInit = false;

// WinAPI function pointers
HWND(WINAPI* ori_CreateWindowExA)(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);

static void ReadConfig()
{
    IniHelper::Init(g_State.IsExpansion());

    // Fixes
    DisableRedundantHIDInit = IniHelper::ReadInteger("Fixes", "DisableRedundantHIDInit", 1) == 1;
    HighFPSFixes = IniHelper::ReadInteger("Fixes", "HighFPSFixes", 1) == 1;
    HavokPhysicsFix = IniHelper::ReadInteger("Fixes", "HavokPhysicsFix", 1) == 1;
    OptimizeSaveSpeed = IniHelper::ReadInteger("Fixes", "OptimizeSaveSpeed", 1) == 1;
    FixNvidiaShadowCorruption = IniHelper::ReadInteger("Fixes", "FixNvidiaShadowCorruption", 1) == 1;
    FixAspectRatioBlur = IniHelper::ReadInteger("Fixes", "FixAspectRatioBlur", 1) == 1;
    FastVRAMDetection = IniHelper::ReadInteger("Fixes", "FastVRAMDetection", 1) == 1;
    FixRAMDetection = IniHelper::ReadInteger("Fixes", "FixRAMDetection", 1) == 1;
    DisableXPWidescreenFiltering = IniHelper::ReadInteger("Fixes", "DisableXPWidescreenFiltering", 1) == 1;
    FixKeyboardInputLanguage = IniHelper::ReadInteger("Fixes", "FixKeyboardInputLanguage", 1) == 1;
    WeaponFixes = IniHelper::ReadInteger("Fixes", "WeaponFixes", 1) == 1;
    PlayerAnimationFixes = IniHelper::ReadInteger("Fixes", "PlayerAnimationFixes", 1) == 1;
    EffectFixes = IniHelper::ReadInteger("Fixes", "EffectFixes", 1) == 1;
    AIFixes = IniHelper::ReadInteger("Fixes", "AIFixes", 1) == 1;
    SoundFixes = IniHelper::ReadInteger("Fixes", "SoundFixes", 1) == 1;
    CrashFixes = IniHelper::ReadInteger("Fixes", "CrashFixes", 1) == 1;
    WindowedFixes = IniHelper::ReadInteger("Fixes", "WindowedFixes", 1) == 1;
    FixSoundWrapperLoading = IniHelper::ReadInteger("Fixes", "FixSoundWrapperLoading", 1) == 1;
    FixHWMixing = IniHelper::ReadInteger("Fixes", "FixHWMixing", 1) == 1;
    FixSoundWindow = IniHelper::ReadInteger("Fixes", "FixSoundWindow", 1) == 1;
    FixMissingMP3Codec = IniHelper::ReadInteger("Fixes", "FixMissingMP3Codec", 1) == 1;
    FixTranslucentRendering = IniHelper::ReadInteger("Fixes", "FixTranslucentRendering", 1) == 1;
    FixZFighting = IniHelper::ReadInteger("Fixes", "FixZFighting", 1) == 1;
    FixWaterReflections = IniHelper::ReadInteger("Fixes", "FixWaterReflections", 1) == 1;
    FixDoorCollision = IniHelper::ReadInteger("Fixes", "FixDoorCollision", 1) == 1;
    KeepRendererOnFocusLoss = IniHelper::ReadInteger("Fixes", "KeepRendererOnFocusLoss", 1) == 1;
    HardwareVertexProcessing = IniHelper::ReadInteger("Fixes", "HardwareVertexProcessing", 1) == 1;
    FixHardwareCursor = IniHelper::ReadInteger("Fixes", "FixHardwareCursor", 1) == 1;
    FixYear2038 = IniHelper::ReadInteger("Fixes", "FixYear2038", 1) == 1;
    CacheShaderValidation = IniHelper::ReadInteger("Fixes", "CacheShaderValidation", 1) == 1;
    FixCameraPitchSnap = IniHelper::ReadInteger("Fixes", "FixCameraPitchSnap", 1) == 1;
    ReduceTextureMemory = IniHelper::ReadInteger("Fixes", "ReduceTextureMemory", 0) == 1;
    CheckLAAPatch = IniHelper::ReadInteger("Fixes", "CheckLAAPatch", 1);

    // Graphics
    MaxFPS = IniHelper::ReadFloat("Graphics", "MaxFPS", -1.0f);
    OverrideMaxFPS = std::max(IniHelper::ReadFloat("Graphics", "OverrideMaxFPS", 0.0f), 0.0f);
    FPSLimitMenuOption = IniHelper::ReadInteger("Graphics", "FPSLimitMenuOption", 1) == 1;
    HighResolutionReflections = IniHelper::ReadInteger("Graphics", "HighResolutionReflections", 1) == 1;
    HighResolutionVolumetricLights = IniHelper::ReadInteger("Graphics", "HighResolutionVolumetricLights", 1) == 1;
    NoLODBias = IniHelper::ReadInteger("Graphics", "NoLODBias", 1) == 1;
    SSAAScale = std::min(IniHelper::ReadFloat("Graphics", "SSAAScale", 1.0f), 4.0f);
    ReducedMipMapBias = IniHelper::ReadInteger("Graphics", "ReducedMipMapBias", 1) == 1;
    EnablePersistentWorldState = IniHelper::ReadInteger("Graphics", "EnablePersistentWorldState", 1) == 1;
    SavePersistentWorldState = IniHelper::ReadInteger("Graphics", "SavePersistentWorldState", 1) == 1;
    MaxShellCasings = IniHelper::ReadInteger("Graphics", "MaxShellCasings", 200);
    ExtraBulletHoles = IniHelper::ReadInteger("Graphics", "ExtraBulletHoles", 0);
    EnableDX12 = IniHelper::ReadInteger("Graphics", "EnableDX12", 0) == 1;

    // Display
    CustomFOV = std::clamp(IniHelper::ReadFloat("Display", "CustomFOV", 0.0f), 0.0f, MAX_CUSTOM_FOV);
    UnifyWeaponCameraPosition = IniHelper::ReadInteger("Display", "UnifyWeaponCameraPosition", 1) == 1;
    HUDScaling = IniHelper::ReadInteger("Display", "HUDScaling", 1) == 1;
    HUDCustomScalingFactor = IniHelper::ReadFloat("Display", "HUDCustomScalingFactor", 1.0f);
    SmallTextCustomScalingFactor = IniHelper::ReadFloat("Display", "SmallTextCustomScalingFactor", 1.4f);
    AutoResolution = IniHelper::ReadInteger("Display", "AutoResolution", 1);
    DisableLetterbox = IniHelper::ReadInteger("Display", "DisableLetterbox", 0) == 1;
    ForceWindowed = IniHelper::ReadInteger("Display", "ForceWindowed", 0) == 1;
    ForceBorderlessFullscreen = IniHelper::ReadInteger("Display", "ForceBorderlessFullscreen", 0) == 1;
    WindowStylePerMode = IniHelper::ReadInteger("Display", "WindowStylePerMode", 1) == 1;
    DisplayModeMenuOption = IniHelper::ReadInteger("Display", "DisplayModeMenuOption", 1) == 1;
    FixDPIScaling = IniHelper::ReadInteger("Display", "FixDPIScaling", 1) == 1;

    // Controller
    MouseAimMultiplier = IniHelper::ReadFloat("Controller", "MouseAimMultiplier", 1.0f);
    SDLGamepadSupport = IniHelper::ReadInteger("Controller", "SDLGamepadSupport", 1) == 1;
    RumbleEnabled = IniHelper::ReadInteger("Controller", "RumbleEnabled", 0) == 1;
    GyroEnabled = IniHelper::ReadInteger("Controller", "GyroEnabled", 0) == 1;
    GyroAimingMode = IniHelper::ReadInteger("Controller", "GyroAimingMode", 0);
    GyroSensitivity = IniHelper::ReadFloat("Controller", "GyroSensitivity", 1.0f);
    GyroSmoothing = IniHelper::ReadFloat("Controller", "GyroSmoothing", 0.016f);
    GyroCalibrationPersistence = IniHelper::ReadInteger("Controller", "GyroCalibrationPersistence", 1) == 1;
    TouchpadEnabled = IniHelper::ReadInteger("Controller", "TouchpadEnabled", 1) == 1;
    HideMouseCursor = IniHelper::ReadInteger("Controller", "HideMouseCursor", 1) == 1;
    GPadAimSensitivity = IniHelper::ReadFloat("Controller", "GPadAimSensitivity", 2.0f);
    GPadAimEdgeThreshold = IniHelper::ReadFloat("Controller", "GPadAimEdgeThreshold", 0.75f);
    GPadAimEdgeAccelTime = IniHelper::ReadFloat("Controller", "GPadAimEdgeAccelTime", 1.0f);
    GPadAimEdgeDelayTime = IniHelper::ReadFloat("Controller", "GPadAimEdgeDelayTime", 0.25f);
    GPadAimEdgeMultiplier = IniHelper::ReadFloat("Controller", "GPadAimEdgeMultiplier", 1.6f);
    GPadAimAspectRatio = IniHelper::ReadFloat("Controller", "GPadAimAspectRatio", 1.0f);
    GPadZoomMagThreshold = IniHelper::ReadFloat("Controller", "GPadZoomMagThreshold", 1.3f);
    ControllerBindings::LoadFromIni();

    // SkipIntro
    SkipSplashScreen = IniHelper::ReadInteger("SkipIntro", "SkipSplashScreen", 1) == 1;
    SkipAllIntro = IniHelper::ReadInteger("SkipIntro", "SkipAllIntro", 0) == 1;
    SkipSierraIntro = IniHelper::ReadInteger("SkipIntro", "SkipSierraIntro", 1) == 1;
    SkipMonolithIntro = IniHelper::ReadInteger("SkipIntro", "SkipMonolithIntro", 0) == 1;
    SkipWBGamesIntro = IniHelper::ReadInteger("SkipIntro", "SkipWBGamesIntro", 1) == 1;
    SkipNvidiaIntro = IniHelper::ReadInteger("SkipIntro", "SkipNvidiaIntro", 1) == 1;
    SkipTimegateIntro = IniHelper::ReadInteger("SkipIntro", "SkipTimegateIntro", 1) == 1;
    SkipDellIntro = IniHelper::ReadInteger("SkipIntro", "SkipDellIntro", 1) == 1;

    // Console
    ConsoleEnabled = IniHelper::ReadInteger("Console", "ConsoleEnabled", 0) == 1;
    ConsoleKey = IniHelper::ReadInteger("Console", "ConsoleKey", VK_HOME);
    DebugLevel = IniHelper::ReadInteger("Console", "DebugLevel", 0);
    ConsoleBufferLen = IniHelper::ReadInteger("Console", "ConsoleBufferLen", 500);
    ConsoleHistoryLen = IniHelper::ReadInteger("Console", "ConsoleHistoryLen", 20);
    ConsoleAlpha = IniHelper::ReadFloat("Console", "ConsoleAlpha", 1.0f);
    MoveConsole = IniHelper::ReadString("Console", "MoveConsole", "Top");
    HighResolutionScaling = IniHelper::ReadInteger("Console", "HighResolutionScaling", 1) == 1;
    LogOutputToFile = IniHelper::ReadInteger("Console", "LogOutputToFile", 0) == 1;

    // Extra
    RedirectSaveFolder = IniHelper::ReadInteger("Extra", "RedirectSaveFolder", 0) == 1;
    InfiniteFlashlight = IniHelper::ReadInteger("Extra", "InfiniteFlashlight", 0) == 1;
    DisablePunkBuster = IniHelper::ReadInteger("Extra", "DisablePunkBuster", 1) == 1;
    EnableCustomMaxWeaponCapacity = IniHelper::ReadInteger("Extra", "EnableCustomMaxWeaponCapacity", 0) == 1;
    MaxWeaponCapacity = IniHelper::ReadInteger("Extra", "MaxWeaponCapacity", 3);
    DisableHipFireAccuracyPenalty = IniHelper::ReadInteger("Extra", "DisableHipFireAccuracyPenalty", 0) == 1;
    DoorBashing = IniHelper::ReadInteger("Extra", "DoorBashing", 0) == 1;
    UncapDismemberment = IniHelper::ReadInteger("Extra", "UncapDismemberment", 0) == 1;
    GibFrequencyCap = IniHelper::ReadInteger("Extra", "GibFrequencyCap", 5);
    MissionStatistics = IniHelper::ReadInteger("Extra", "MissionStatistics", 0) == 1;
    EnableCrashHandler = IniHelper::ReadInteger("Extra", "EnableCrashHandler", 1) == 1;
    LoadASIPlugins = IniHelper::ReadInteger("Extra", "LoadASIPlugins", 1) == 1;
    EchoPatchMenu = IniHelper::ReadInteger("Extra", "EchoPatchMenu", 1) == 1;
    ShowErrors = IniHelper::ReadInteger("Extra", "ShowErrors", 1) == 1;

    // Get screen resolution
    if (AutoResolution != 0)
    {
        auto [screenWidth, screenHeight] = SystemHelper::GetScreenResolution();
        g_State.screenWidth = screenWidth;
        g_State.screenHeight = screenHeight;
    }

    if (!WindowStylePerMode)
    {
        DisplayModeMenuOption = false;
        ForceBorderlessFullscreen = false;
    }

    // Borderless fullscreen runs the device windowed
    if (ForceBorderlessFullscreen && !ForceWindowed)
    {
        g_State.isBorderless = true;
        ForceWindowed = true;
    }

    // Check if we should skip everything directly
    if (!SkipAllIntro && g_State.IsOriginalGame())
    {
        SkipAllIntro = SkipSierraIntro && SkipMonolithIntro && SkipWBGamesIntro && SkipNvidiaIntro;
    }
    else if (!SkipAllIntro && g_State.IsExpansion())
    {
        SkipAllIntro = SkipSierraIntro && SkipMonolithIntro && SkipNvidiaIntro && SkipTimegateIntro && SkipDellIntro;
    }

    // The console is not available in multiplayer
    if (g_State.CurrentFEARGame == FEARMP)
    {
        ConsoleEnabled = false;
    }

    if (SDLGamepadSupport)
    {
        ControllerBindings::ApplyAll();
    }

    if (HUDScaling || EchoPatchMenu)
    {
        g_State.textDataMap =
        {
            { "Default10", 0 },
            { "Default12", 0 },
            { "Default14", 0 },
            { "Default16", 0 },
            { "Default18", 0 },
            { "Default24", 0 },
            { "Default32", 0 },
            { "EndCredits16", 0 },
            { "EndCredits18", 0 },
            { "Intro16", 0 },
            { "Objective", 0 },
            { "Training", 0 },

            // HUD Entries
            { "HUDActivate", 0 },
            { "HUDActivateObject", 0 },
            { "HUDAmmo", 0 },
            { "HUDArmor", 0 },
            { "HUDBuildVersion", 0 },
            { "HUDChatInput", 2 },
            { "HUDChatMessage", 2 },
            { "HUDControlPoint", 0 },
            { "HUDControlPointBar", 0 },
            { "HUDControlPointList", 0 },
            { "HUDCrosshair", 2 },
            { "HUDCTFBaseEnemy", 0 },
            { "HUDCTFBaseFriendly", 0 },
            { "HUDCTFFlag", 0 },
            { "HUDDamageDir", 0 },
            { "HUDDebug", 0 },
            { "HUDDecision", 0 },
            { "HUDDialogue", 0 },
            { "HUDDistance", 0 },
            { "HUDEndRoundMessage", 0 },
            { "HudEndRoundMessage", 0 },
            { "HUDFocus", 0 },
            { "HUDGameMessage", 2 },
            { "HUDGear", 0 },
            { "HUDGrenade", 0 },
            { "HUDGrenadeList", 0 },
            { "HUDHealth", 0 },
            { "HUDObjective", 0 },
            { "HUDPaused", 0 },
            { "HUDPlayerList", 2 },
            { "HUDRadio", 0 },
            { "HUDRespawn", 0 },
            { "HUDScoreDiff", 0 },
            { "HUDScores", 3 },
            { "HUDSpectator", 0 },
            { "HUDSubtitle", 2 },
            { "HUDSwap", 2 },
            { "HUDTeamScoreControl", 0 },
            { "HUDTeamScoreCTF", 0 },
            { "HUDTeamScoreTDM", 0 },
            { "HUDTimerMain", 0 },
            { "HUDTimerSuddenDeath", 0 },
            { "HUDTimerTeam0", 0 },
            { "HUDTimerTeam1", 0 },
            { "HUDTransmission", 0 },
            { "HUDVote", 0 },
            { "HUDWeapon", 0 }
        };

        // HUD
        g_State.hudScalingRules =
        {
            {"HUDHealth",            {{"AdditionalPoint", "IconSize", "IconOffset", "TextOffset"}, &g_State.scalingFactor}},
            {"HUDDialogue",          {{"AdditionalPoint", "IconSize", "TextOffset"}, &g_State.scalingFactor}},
            {"HUDGrenadeList",       {{"AdditionalPoint", "IconSize", "TextOffset"}, &g_State.scalingFactor}},
            {"HUDWeapon",            {{"AdditionalPoint", "IconSize", "TextOffset"}, &g_State.scalingFactor}},
            {"HUDArmor",             {{"IconSize", "IconOffset", "TextOffset"}, &g_State.scalingFactor}},
            {"HUDSwap",              {{"IconSize", "IconOffset", "TextOffset"}, &g_State.scalingFactorText}},
            {"HUDGear",              {{"AdditionalPoint", "IconSize", "IconOffset", "TextOffset"}, &g_State.scalingFactor}},
            {"HUDGrenade",           {{"IconSize", "IconOffset", "TextOffset"}, &g_State.scalingFactor}},
            {"HUDAmmo",              {{"IconSize", "IconOffset", "TextOffset"}, &g_State.scalingFactor}},
            {"HUDFlashlight",        {{"IconSize", "IconOffset"}, &g_State.scalingFactor}},
            {"HUDSlowMo2",           {{"IconSize", "IconOffset"}, &g_State.scalingFactor}},
            {"HUDActivateObject",    {{"IconSize", "IconOffset", "TextOffset"}, &g_State.scalingFactor}},
            {"HUDDecision",          {{"IconSize", "TextOffset"}, &g_State.scalingFactor}},
            {"HUDRadio",             {{"IconSize", "TextOffset"}, &g_State.scalingFactor}},
            {"HUDCrosshair",         {{"TextOffset"}, &g_State.scalingFactorText}},
            {"HUDCTFFlag",           {{"IconSize", "IconOffset"}, &g_State.scalingFactor}},
            {"HUDCTFBaseFriendly",   {{"IconSize", "IconOffset"}, &g_State.scalingFactor}},
            {"HUDCTFBaseEnemy",      {{"IconSize", "IconOffset"}, &g_State.scalingFactor}},
            {"HUDControlPoint",      {{"IconSize", "IconOffset", "TextOffset"}, &g_State.scalingFactor}},
            {"HUDControlPointBar",   {{"TextOffset"}, &g_State.scalingFactor}},
            {"HUDRespawn",           {{"AdditionalPoint", "IconSize", "TextOffset"}, &g_State.scalingFactor}},
            {"HUDVote",              {{"TextOffset"}, &g_State.scalingFactor}},
            {"HUDDistance",          {{"IconSize", "IconOffset"}, &g_State.scalingFactor}},
        };
    }

    // 10 slots max
    MaxWeaponCapacity = std::clamp(MaxWeaponCapacity, 0, 10);

    // Same range as the menu slider
    GibFrequencyCap = std::clamp(GibFrequencyCap, 0, 10);

    // Controller Config
    SetRumbleEnabled(RumbleEnabled);
    SetGyroEnabled(GyroEnabled);
    SetGyroSensitivity(GyroSensitivity);
    SetGyroSmoothing(GyroSmoothing);
    SetGyroCalibrationPersistence(GyroCalibrationPersistence);
}

static void ApplyLAAPatch()
{
    // The game can't start with a broken Steam DRM, its removal is offered even when the check is disabled
    bool isSteamStubBroken = LAAPatcher::IsSteamStubBroken(GetModuleHandleA(NULL));

    if (!CheckLAAPatch && !isSteamStubBroken) return;

    // The expansions are patched together with FEAR.exe
    LAAPatcher::PatchResult result = LAAPatcher::PerformLAAPatch(GetModuleHandleA(NULL), CheckLAAPatch != 2, CheckLAAPatch && g_State.CurrentFEARGame == FEAR);

    if (result == LAAPatcher::PatchResult::Patched)
    {
        // An expansion could not be patched
        if (!LAAPatcher::lastError.empty())
        {
            LAAPatcher::ShowMessage(LAAPatcher::lastError, "EchoPatch - LAAPatcher Warning", MB_ICONWARNING);
        }

        if (LAAPatcher::StartNewInstance())
        {
            ExitProcess(0);
        }

        std::string message = "The patch was applied, but the game could not be restarted.\n\nError: " + std::to_string(GetLastError()) + "\n\nPlease restart the game manually. If it doesn't start anymore, restore the original from the .bak file in the game folder.";
        LAAPatcher::ShowMessage(message, "EchoPatch - LAAPatcher Warning", MB_ICONWARNING);
    }

    if (result == LAAPatcher::PatchResult::Failed)
    {
        if (isSteamStubBroken)
        {
            LAAPatcher::ShowMessage(LAAPatcher::lastError + "\n\nThe game also starts if \"Force randomization for images (Mandatory ASLR)\" is turned off for its executable in the Windows exploit protection settings.", "The game cannot start!", MB_ICONERROR);
        }
        else if (LAAPatcher::ShowMessage(LAAPatcher::lastError + "\n\nTry again at the next start?\n\n" + LAAPatcher::DISABLE_HINT, "EchoPatch - LAAPatcher Error", MB_YESNO | MB_ICONERROR) != IDYES)
        {
            result = LAAPatcher::PatchResult::Declined;
        }
    }

    // The game was not restarted, close it instead of letting the Steam DRM crash
    if (isSteamStubBroken)
    {
        ExitProcess(0);
    }

    if (result == LAAPatcher::PatchResult::Declined)
    {
        // Don't ask again
        IniHelper::iniReader["Fixes"]["CheckLAAPatch"] = "0";

        if (!IniHelper::Save())
        {
            LAAPatcher::ShowMessage("EchoPatch.ini could not be saved, the check stays enabled.\n\nSet CheckLAAPatch=0 in the [Fixes] section to disable it.", "EchoPatch - LAAPatcher Warning", MB_ICONWARNING);
        }
    }
}

static void Init()
{
    HookHelper::BeginBatch();

    ReadConfig();

    // LAA Patching if needed
    if (!LAAPatcher::HasSteamStub(GetModuleHandleA(NULL)))
    {
        ApplyLAAPatch();
    }

    // Load SDL
    if (SDLGamepadSupport)
    {
        SDLGamepadSupport = InitializeSDLGamepad();
    }

    // DSOAL fix
    if (FixSoundWrapperLoading)
    {
        DirectSoundHelper::Init();
    }

    // Install the crash handler
    if (EnableCrashHandler)
    {
        CrashHandler::Install(true, true);
    }

    // Before the fixes, it turns off the ones for Direct3D 9 drivers
    ApplyDX12Mode();

    // Get the handle of the client as soon as it is loaded
    ApplyClientHook();

    // Fixes
    ApplyFixDirectInputFps();
    ApplyHighFPSFixes();
    ApplyHavokPhysicsFix();
    ApplyOptimizeSaveSpeed();
    ApplyFixNvidiaShadowCorruption();
    ApplyFixTranslucentRendering();
    ApplyFixZFighting();
    ApplyFixAspectRatioBlur();
    ApplyFastVRAMDetection();
    ApplyFixRAMDetection();
    ApplyFixKeyboardInputLanguage();
    ApplyFixSoundWindow();
    ApplyFixMissingMP3Codec();
    ApplySoundFixes();
    ApplyCrashFixes();
    ApplyFixWindow();
    ApplyWindowStylePerMode();
    ApplyKeepRendererOnFocusLoss();
    ApplyHardwareVertexProcessing();
    ApplyFixHardwareCursor();
    ApplyCacheShaderValidation();
    ApplyReduceTextureMemory();

    // Display
    ApplyAutoResolution();
    ApplyCustomFOV();
    ApplyFixDPIScaling();

    // Graphics
    ApplySSAAScale();
    ApplyReducedMipMapBias();

    // Misc
    HookMainLoop();
    HookPresentationParameters();
    HookPresentFrame();
    ApplySkipIntroHook();
    ApplyConsoleVariableHook();
    ApplySaveFolderRedirect();
    ApplyDisablePunkBuster();
    ApplyForceRenderMode();
    ApplyDisableJoystick();
    ApplyTextureWrapperHook();
    ApplyDeviceCreationHook();

    HookHelper::EndBatch();

    ApplyASILoader();
}

static HWND WINAPI CreateWindowExA_Hook(DWORD dwExStyle, LPCSTR lpClassName, LPCSTR lpWindowName, DWORD dwStyle, int X, int Y, int nWidth, int nHeight, HWND hWndParent, HMENU hMenu, HINSTANCE hInstance, LPVOID lpParam)
{
    // Detect creation of F.E.A.R. window to initialize patches
    if (!isInit && lpWindowName && strstr(lpWindowName, "F.E.A.R.") && nWidth == 320 && nHeight == 200)
    {
        // Disable this hook and initialize patches once the game's code has been decrypted in memory (by SecuROM or SteamDRM)
        MH_DisableHook(MH_ALL_HOOKS);
        Init();
        isInit = true;

        if (WindowedFixes)
        {
            dwStyle = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        }

        g_State.hWnd = ori_CreateWindowExA(dwExStyle, lpClassName, lpWindowName, dwStyle, X, Y, nWidth, nHeight, hWndParent, hMenu, hInstance, lpParam);
        InitConsole(lpClassName);
        return g_State.hWnd;
    }

    return ori_CreateWindowExA(dwExStyle, lpClassName, lpWindowName, dwStyle, X, Y, nWidth, nHeight, hWndParent, hMenu, hInstance, lpParam);
}
