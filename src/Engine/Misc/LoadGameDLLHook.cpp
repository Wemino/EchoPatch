#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"
#include "../../Client/Client.hpp"
#include "../../Server/Server.hpp"
#include "../Extra/ExpansionsMenu.cpp"

intptr_t(__cdecl* LoadGameDLL)(char*, char, DWORD*) = nullptr;

// When the game is loading the Client or Server
static intptr_t __cdecl LoadGameDLL_Hook(char* FileName, char a2, DWORD* a3)
{
    HMODULE preparedDLL = nullptr;
    if (g_State.CurrentFEARGame != g_State.ExecutableGame)
    {
        ExpansionInterfaces::UpdateMembers(g_State.CurrentFEARGame);

        if (!GetModuleHandleA(FileName))
        {
            // The interfaces are connected by 'SetMasterDatabase'
            preparedDLL = Expansions::LoadLibraryA_Hook(FileName);
            if (preparedDLL)
            {
                reinterpret_cast<void(__cdecl*)(int)>(GetProcAddress(preparedDLL, "SetMasterDatabase"))(reinterpret_cast<int(__cdecl*)()>(GetAddress(Addr::GetMasterDatabase))());
            }
        }
    }

    intptr_t result = LoadGameDLL(FileName, a2, a3);

    if (preparedDLL)
    {
        FreeLibrary(preparedDLL);
    }

    HMODULE ApiDLL = GetModuleHandleA(FileName);
    if (ApiDLL)
    {
        if (!g_State.GameClient) // First time is client
        {
            g_State.GameClient = ApiDLL;
            ApplyClientPatch();
        }
        else // Otherwise server
        {
            g_State.GameServer = ApiDLL;
            if (g_State.CurrentFEARGame != g_State.ExecutableGame)
            {
                ExpansionInterfaces::AdaptServerShell();
            }

            ApplyServerPatch();
        }
    }

    return result;
}

static void ApplyLoadGameDLLHook()
{
    HookHelper::ApplyHook((void*)GetAddress(Addr::LoadGameDLL), &LoadGameDLL_Hook, (LPVOID*)&LoadGameDLL);
}
