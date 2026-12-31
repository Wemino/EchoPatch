#pragma once

#include "Globals.cpp"
#include "LAAPatcher.hpp"
#include "Controller/Controller.hpp"
#include "Controller/ControllerBindings.cpp"
#include "Engine/Console/ConsoleEnabled.cpp"
#include "Engine/Display/AutoResolution.cpp"
#include "Engine/Display/CustomFOV.cpp"
#include "Engine/Display/FixDPIScaling.cpp"
#include "Engine/DX12/DX12Mode.cpp"
#include "Engine/Extra/DisablePunkBuster.cpp"
#include "Engine/Extra/EnableCrashHandler.cpp"
#include "Engine/Extra/ExpansionsMenu.cpp"
#include "Engine/Extra/LoadASIPlugins.cpp"
#include "Engine/Extra/RedirectSaveFolder.cpp"
#include "Engine/Fixes/CacheShaderValidation.cpp"
#include "Engine/Fixes/CrashFixes.cpp"
#include "Engine/Fixes/DisableRedundantHIDInit.cpp"
#include "Engine/Fixes/FastVRAMDetection.cpp"
#include "Engine/Fixes/FixAspectRatioBlur.cpp"
#include "Engine/Fixes/FixHardwareCursor.cpp"
#include "Engine/Fixes/FixKeyboardInputLanguage.cpp"
#include "Engine/Fixes/FixMissingMP3Codec.cpp"
#include "Engine/Fixes/FixNvidiaShadowCorruption.cpp"
#include "Engine/Fixes/FixRAMDetection.cpp"
#include "Engine/Fixes/FixSoundWindow.cpp"
#include "Engine/Fixes/FixSoundWrapperLoading.cpp"
#include "Engine/Fixes/FixTranslucentRendering.cpp"
#include "Engine/Fixes/FixWaterReflections.cpp"
#include "Engine/Fixes/FixZFighting.cpp"
#include "Engine/Fixes/HardwareVertexProcessing.cpp"
#include "Engine/Fixes/HavokPhysicsFix.cpp"
#include "Engine/Fixes/HighFPSFixes.cpp"
#include "Engine/Fixes/KeepRendererOnFocusLoss.cpp"
#include "Engine/Fixes/OptimizePerformance.cpp"
#include "Engine/Fixes/OptimizeSaveSpeed.cpp"
#include "Engine/Fixes/ReduceTextureMemory.cpp"
#include "Engine/Fixes/SoundFixes.cpp"
#include "Engine/Fixes/WindowedFixes.cpp"
#include "Engine/Graphics/ReducedMipMapBias.cpp"
#include "Engine/Graphics/SSAAScale.cpp"
#include "Engine/Misc/ConsoleVariableHook.cpp"
#include "Engine/Misc/DeviceCreationHook.cpp"
#include "Engine/Misc/InitRenderHook.cpp"
#include "Engine/Misc/LoadGameDLLHook.cpp"
#include "Engine/Misc/LoadSoundDriverHook.cpp"
#include "Engine/Misc/MainLoop.cpp"
#include "Engine/Misc/PresentationParametersHook.cpp"
#include "Engine/Misc/PresentFrameHook.cpp"
#include "Engine/Misc/TextureWrapperHook.cpp"
#include "Engine/SkipIntro/SkipIntro.cpp"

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
    OptimizePerformance = IniHelper::ReadInteger("Fixes", "OptimizePerformance", 1) == 1;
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
    if (SSAAScale <= 0.0f) SSAAScale = 1.0f;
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
    ExpansionsMenu = g_State.ExecutableGame == FEAR && IniHelper::ReadInteger("Extra", "ExpansionsMenu", 1) == 1;
    StartupGame = std::clamp(IniHelper::ReadInteger("Extra", "StartupGame", 0), 0, 2);
    SkipIntroOnGameSwitch = IniHelper::ReadInteger("Extra", "SkipIntroOnGameSwitch", 1) == 1;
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

    // The console is not available in multiplayer
    if (g_State.CurrentFEARGame == FEARMP)
    {
        ConsoleEnabled = false;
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

static bool IsAnsiPath(const wchar_t* path)
{
    BOOL isCharLost = FALSE;
    WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, path, -1, nullptr, 0, nullptr, &isCharLost);
    return !isCharLost;
}

// The game loads its DLLs from the temp folder with the ANSI functions of Windows
static void FixTempFolder()
{
    wchar_t path[MAX_PATH] = {};
    if (!GetTempPathW(MAX_PATH, path) || IsAnsiPath(path)) return;

    // Windows makes no short name for every folder
    if (!GetShortPathNameW(path, path, MAX_PATH) || !IsAnsiPath(path))
    {
        GetEnvironmentVariableW(L"ProgramData", path, MAX_PATH);
    }

    SetEnvironmentVariableW(L"TMP", path);
}

static void Init()
{
    FixTempFolder();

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

    ApplyEnableCrashHandler();

    ApplyExpansionsMenu();

    // Before the fixes, it turns off the ones for Direct3D 9 drivers
    ApplyDX12Mode();

    // Get the handle of the client as soon as it is loaded
    ApplyLoadGameDLLHook();

    // Fixes
    ApplyDisableRedundantHIDInit();
    ApplyHighFPSFixes();
    ApplyHavokPhysicsFix();
    ApplyOptimizeSaveSpeed();
    ApplyOptimizePerformance();
    ApplyFixNvidiaShadowCorruption();
    ApplyFixTranslucentRendering();
    ApplyFixZFighting();
    ApplyFixWaterReflections();
    ApplyFixAspectRatioBlur();
    ApplyFastVRAMDetection();
    ApplyFixRAMDetection();
    ApplyFixKeyboardInputLanguage();
    ApplyLoadSoundDriverHook();
    ApplySoundFixes();
    ApplyCrashFixes();
    ApplyWindowedFixes();
    ApplyInitRenderHook();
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
    ApplyRedirectSaveFolder();
    ApplyDisablePunkBuster();
    ApplyForceRenderMode();
    ApplyDisableJoystickInit();
    ApplyTextureWrapperHook();
    ApplyDeviceCreationHook();

    HookHelper::EndBatch();

    ApplyLoadASIPlugins();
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

        if (g_State.CurrentFEARGame != g_State.ExecutableGame)
        {
            lpWindowName = Expansions::GetWindowTitle(g_State.CurrentFEARGame);
        }

        if (WindowedFixes)
        {
            dwStyle = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        }

        g_State.hWnd = ori_CreateWindowExA(dwExStyle, lpClassName, lpWindowName, dwStyle, X, Y, nWidth, nHeight, hWndParent, hMenu, hInstance, lpParam);
        InitConsole(lpClassName);
        InitExpansionsMenu();
        return g_State.hWnd;
    }

    return ori_CreateWindowExA(dwExStyle, lpClassName, lpWindowName, dwStyle, X, Y, nWidth, nHeight, hWndParent, hMenu, hInstance, lpParam);
}
