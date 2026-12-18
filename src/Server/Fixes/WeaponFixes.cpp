#pragma once

#include "../../Globals.cpp"

static int grenadeRotatedToRestOffset = 0;
static int grenadeRigidBodyOffset = 0;
static DWORD grenadeLTServerAddr = 0;

bool(__thiscall* GrenadeUpdate)(int) = nullptr;
bool(__thiscall* GrenadeSetupRigidBody)(int) = nullptr;

// ===========================
// WeaponFixes
// ===========================

static bool __fastcall GrenadeUpdate_Hook(int thisPtr, int)
{
    // A grenade saved in flight is loaded without its rigid body, the game then stops it in the air or moves it to an unset position
    if (!*(bool*)(thisPtr + grenadeRotatedToRestOffset) && !*(int*)(thisPtr + grenadeRigidBodyOffset))
    {
        int ltServer = MemoryHelper::ReadMemory<int>(grenadeLTServerAddr);

        // ILTServer::Physics
        int physics = reinterpret_cast<int(__thiscall*)(int)>((*(DWORD**)ltServer)[21])(ltServer);

        // ILTPhysics::GetVelocity, the object velocity is restored by the engine and cleared by 'SetupRigidBody'
        float velocity[3] = {};
        reinterpret_cast<int(__thiscall*)(int, int, float*)>((*(DWORD**)physics)[10])(physics, *(int*)(thisPtr + 0x8), velocity);

        if (GrenadeSetupRigidBody(thisPtr))
        {
            // ILTServer::PhysicsSim
            int physicsSim = reinterpret_cast<int(__thiscall*)(int)>((*(DWORD**)ltServer)[22])(ltServer);

            // ILTPhysicsSim::SetRigidBodyVelocity
            reinterpret_cast<int(__thiscall*)(int, int, const float*)>((*(DWORD**)physicsSim)[38])(physicsSim, *(int*)(thisPtr + grenadeRigidBodyOffset), velocity);
        }
    }

    return GrenadeUpdate(thisPtr);
}

static void ApplyWeaponFixesServerPatch()
{
    if (!WeaponFixes || g_State.CurrentFEARGame == FEARMP) return;

    DWORD addr_GrenadeUpdate = ScanModuleSignature(g_State.GameServer, "81 EC D4 00 00 00 53 56 8B F1 8B 0D ?? ?? ?? ?? 8B 01 8D 54 24 5C 52 8B 56 08 52 FF 50 20 8A 86 ?? 02 00 00 33 DB 3A C3 0F 85 32 03 00 00", "GrenadeUpdate");
    DWORD addr_GrenadeSetupRigidBody = ScanModuleSignature(g_State.GameServer, "83 EC 2C 56 8B F1 8B 06 FF 90 ?? 00 00 00 8B 86 ?? 02 00 00 85 C0 75 07 32 C0 5E 83 C4 2C C3 8B 0D ?? ?? ?? ?? 8B 46 08 8B 11 68 20 00 83 00 68 00 00 80 00", "GrenadeSetupRigidBody");

    if (addr_GrenadeUpdate == 0 ||
        addr_GrenadeSetupRigidBody == 0)
        return;

    grenadeLTServerAddr = MemoryHelper::ReadMemory<DWORD>(addr_GrenadeUpdate + 0xC);
    grenadeRotatedToRestOffset = MemoryHelper::ReadMemory<int>(addr_GrenadeUpdate + 0x20);
    grenadeRigidBodyOffset = MemoryHelper::ReadMemory<int>(addr_GrenadeSetupRigidBody + 0x10);
    GrenadeSetupRigidBody = reinterpret_cast<decltype(GrenadeSetupRigidBody)>(addr_GrenadeSetupRigidBody);

    HookHelper::ApplyHookReplaceable((void*)addr_GrenadeUpdate, &GrenadeUpdate_Hook, (LPVOID*)&GrenadeUpdate);
}
