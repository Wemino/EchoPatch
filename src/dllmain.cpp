#include "Globals.cpp"
#include "Addresses.cpp"

#include "Engine/Display/FixWindow.cpp"
#include "Engine/Display/WindowStylePerMode.cpp"
#include "Engine/Display/FixDPIScaling.cpp"
#include "Engine/Extra/SaveFolderRedirect.cpp"
#include "Engine/Graphics/ReducedMipMapBias.cpp"
#include "Engine/Fixes/ReduceTextureMemory.cpp"
#include "Engine/Misc/ClientHook.cpp"
#include "Engine/Misc/ConsoleVariableHook.cpp"
#include "Engine/Fixes/FixKeyboardInputLanguage.cpp"
#include "Engine/Fixes/FixAspectRatioBlur.cpp"
#include "Engine/Fixes/HighFPSFixes.cpp"
#include "Engine/Fixes/HavokPhysicsFix.cpp"
#include "Engine/Fixes/KeepRendererOnFocusLoss.cpp"
#include "Engine/Graphics/WindowedGamma.cpp"
#include "Engine/Graphics/MaxFPS.cpp"
#include "Engine/Misc/MainLoop.cpp"
#include "Engine/Display/AutoResolution.cpp"
#include "Engine/Display/CustomFOV.cpp"
#include "Engine/SkipIntro/SkipIntro.cpp"
#include "Engine/Fixes/OptimizeSaveSpeed.cpp"
#include "Engine/Graphics/SSAAScale.cpp"
#include "Engine/Fixes/FixNvidiaShadowCorruption.cpp"
#include "Engine/Fixes/FixTranslucentRendering.cpp"
#include "Engine/Fixes/FixZFighting.cpp"
#include "Engine/Misc/TextureWrapperHook.cpp"
#include "Engine/Misc/DeviceCreationHook.cpp"
#include "Engine/Fixes/FixSoundWindow.cpp"
#include "Engine/Fixes/FixMissingMP3Codec.cpp"
#include "Engine/Fixes/SoundFixes.cpp"
#include "Engine/Fixes/CrashFixes.cpp"
#include "Engine/Console/EngineInterfaces.cpp"
#include "Engine/Console/ClassTicks.cpp"
#include "Engine/Console/ConsoleEnabled.cpp"
#include "Engine/Fixes/FastVRAMDetection.cpp"
#include "Engine/Fixes/FixRAMDetection.cpp"
#include "Engine/Fixes/HardwareVertexProcessing.cpp"
#include "Engine/Fixes/FixHardwareCursor.cpp"
#include "Engine/Fixes/CacheShaderValidation.cpp"
#include "Engine/Fixes/FixDirectInputFps.cpp"
#include "Engine/Extra/DisablePunkBuster.cpp"
#include "Engine/Extra/ASILoader.cpp"
#include "Engine/Fixes/DisableJoystick.cpp"
#include "Engine/DX12/DX12Mode.cpp"

#include "Controller/Controller.cpp"

#include "Server/Misc/LocalPlayer.cpp"
#include "Server/Graphics/EnablePersistentWorldState.cpp"
#include "Server/Extra/EnableCustomMaxWeaponCapacity.cpp"
#include "Server/Extra/DoorBashing.cpp"
#include "Server/Extra/UncapDismemberment.cpp"
#include "Server/Fixes/HighFPSFixes.cpp"
#include "Server/Fixes/FixWaterReflections.cpp"
#include "Server/Fixes/FixDoorCollision.cpp"
#include "Server/Fixes/AIFixes.cpp"
#include "Server/Fixes/WeaponFixes.cpp"
#include "Server/Fixes/SoundFixes.cpp"
#include "Server/Fixes/CrashFixes.cpp"
#include "Server/Controller/Controller.cpp"
#include "Server/Console/DebugLines.cpp"
#include "Server/ServerPatch.cpp"

#include "ClientFX/Fixes/HighFPSFixes.cpp"
#include "ClientFX/Controller/Controller.cpp"
#include "ClientFX/Fixes/FixTranslucentRenderingFX.cpp"
#include "ClientFX/Fixes/FixZFightingFX.cpp"
#include "ClientFX/Fixes/EffectFixes.cpp"
#include "ClientFX/Fixes/CrashFixes.cpp"
#include "ClientFX/ClientFXPatch.cpp"

#include "Client/Client.cpp"
#include "Client/Fixes/PlayerAnimationFixes.cpp"
#include "Client/Fixes/HighFPSFixes.cpp"
#include "Client/Fixes/FixKeyboardInputLanguage.cpp"
#include "Client/Fixes/WeaponFixes.cpp"
#include "Client/Fixes/SoundFixes.cpp"
#include "Client/Fixes/CrashFixes.cpp"
#include "Client/Fixes/FixWaterReflections.cpp"
#include "Client/Fixes/FixYear2038.cpp"
#include "Client/Fixes/FixCameraPitchSnap.cpp"
#include "Client/Graphics/HighResolutionReflections.cpp"
#include "Client/Graphics/EnablePersistentWorldState.cpp"
#include "Client/Display/HUDScaling.cpp"
#include "Client/Display/CustomFOV.cpp"
#include "Client/Display/UnifyWeaponCameraPosition.cpp"
#include "Client/Graphics/SSAAScale.cpp"
#include "Client/Display/AutoResolution.cpp"
#include "Client/Controller/SDLGamepadSupport.cpp"
#include "Client/Controller/ButtonGlyphs.cpp"
#include "Client/Console/ConsoleEnabled.cpp"
#include "Client/Console/DebugTools.cpp"
#include "Client/Extra/EnableCustomMaxWeaponCapacity.cpp"
#include "Client/Extra/DisableHipFireAccuracyPenalty.cpp"
#include "Client/Extra/MissionStatistics.cpp"
#include "Client/ClientPatch.cpp"

#include "Initialization.cpp"

#pragma comment(lib, "libMinHook.x86.lib")
#pragma comment(lib, "SDL3-static.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "msacm32.lib")

bool OnProcessAttach(HMODULE hModule)
{
    // Prevents DLL from receiving thread notifications
    DisableThreadLibraryCalls(hModule);

    // Wait for the previous instance to exit if the game was restarted by the LAA patcher
    LAAPatcher::WaitForPreviousInstance();

    uintptr_t base = (uintptr_t)GetModuleHandleA(NULL);
    g_State.BaseAddress = base;
    IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)(base);
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
    DWORD timestamp = nt->FileHeader.TimeDateStamp;

    switch (timestamp)
    {
        case FEAR_TIMESTAMP:
            g_State.CurrentFEARGame = FEAR;
            break;
        case FEARMP_TIMESTAMP:
            g_State.CurrentFEARGame = FEARMP;
            break;
        case FEARXP_TIMESTAMP:
        case FEARXP_TIMESTAMP2:
            g_State.CurrentFEARGame = FEARXP;
            break;
        case FEARXP2_TIMESTAMP:
            g_State.CurrentFEARGame = FEARXP2;
            break;
        default:
            MessageBoxA(NULL, "This .exe is not supported.", "EchoPatch", MB_ICONERROR);
            return false;
    }

    // The Steam DRM runs right after this and is removed by the LAA patch, it can't start if Windows relocated the executable
    if (LAAPatcher::HasSteamStub(GetModuleHandleA(NULL)))
    {
        IniHelper::Init(g_State.IsExpansion());
        CheckLAAPatch = IniHelper::ReadInteger("Fixes", "CheckLAAPatch", 1);
        ApplyLAAPatch();
    }

    g_State.isUALPresent = SystemHelper::IsUALPresent();

    // Skip wrapper initialization when loaded as .asi
    if (!g_State.isUALPresent)
    {
        SystemHelper::LoadProxyLibrary();
    }

    HookHelper::ApplyHookAPI(L"user32.dll", "CreateWindowExA", &CreateWindowExA_Hook, (LPVOID*)&ori_CreateWindowExA);
    return true;
}

void OnProcessDetach()
{
    MH_Uninitialize();

    if (ConsoleEnabled)
    {
        Console::Shutdown();
    }

    if (SDLGamepadSupport)
    {
        ShutdownSDLGamepad();
    }

    if (EnableCrashHandler)
    {
        CrashHandler::Uninstall();
    }
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved)
{
    if (ul_reason_for_call == DLL_PROCESS_ATTACH)
        return OnProcessAttach(hModule);
    if (ul_reason_for_call == DLL_PROCESS_DETACH && lpReserved == nullptr)
        OnProcessDetach();
    return TRUE;
}
