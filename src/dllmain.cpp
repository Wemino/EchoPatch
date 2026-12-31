#include "Globals.cpp"
#include "Engine/Console/ConsoleMgr.cpp"
#include "Engine/Extra/EnableCrashHandler.cpp"
#include "LAAPatcher.hpp"
#include "Controller/Controller.hpp"
#include "Core/DInputProxy.hpp"
#include "Client/ClientPatch.cpp"
#include "ClientFX/ClientFXPatch.cpp"
#include "Controller/Controller.cpp"
#include "Server/ServerPatch.cpp"
#include "Initialization.cpp"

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

    g_State.ExecutableGame = g_State.CurrentFEARGame;
    g_State.isUALPresent = IsUALPresent();

    // The Steam DRM runs right after this and is removed by the LAA patch, it can't start if Windows relocated the executable
    if (LAAPatcher::HasSteamStub(GetModuleHandleA(NULL)))
    {
        IniHelper::Init(g_State.IsExpansion());
        CheckLAAPatch = IniHelper::ReadInteger("Fixes", "CheckLAAPatch", 1);
        ApplyLAAPatch();
    }

    // Skip wrapper initialization when loaded as .asi
    if (!g_State.isUALPresent)
    {
        LoadProxyLibrary();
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
