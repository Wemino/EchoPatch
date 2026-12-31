#pragma once

#include "../Globals.cpp"

void ApplyClientPatch();

// Subset of client function pointers used by controller handling
extern int (__thiscall* HUDWeaponListUpdateTriggerNames)(int);
extern int (__thiscall* HUDGrenadeListUpdateTriggerNames)(int);
extern void (__cdecl* HUDSwapUpdateTriggerName)();
extern bool (__thiscall* OnCommandOn)(int, int);
extern bool (__thiscall* OnCommandOff)(int, int);
extern void (__thiscall* SetCurrentType)(int, int);
extern void(__thiscall* UseCursor)(int, bool, bool);

// Used by the server save hook
void WritePersistentWorldStateFile(const std::string& savePath);

// Used by the ClientFX decal hook
bool ProjectPersistentDecal(int decal);

// Used by the controller when the button prompts change
void RefreshButtonGlyphs();

// Used by the CustomFOV render hooks
extern int(__cdecl* PlayerBodyMgrInstance)();
extern int(__cdecl* LadderMgrInstance)();
extern int(__thiscall* GetCurrentClientWeapon)(int);
extern void(__thiscall* ClientFXMgrEnumerateObjects)(int, void(__cdecl*)(int, DWORD, void*), void*);
extern bool(__thiscall* PlayerBodyMgrIsLocked)(int, int, int);
bool IsWeaponSwitchHidden();
void ResetClientState();