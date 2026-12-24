#pragma once

#include "../../Globals.cpp"

// ===========================
// SoundFixes
// ===========================

static void ApplySoundFixesServerPatch()
{
    if (!SoundFixes || g_State.CurrentFEARGame == FEARMP) return;

    DWORD addr_StartResponses = ScanModuleSignature(g_State.GameServer, "88 43 3F E8 ?? ?? ?? ?? 8A 53 3F 0A D0", "StartResponses");

    if (addr_StartResponses != 0)
    {
        // 'mov [ebx + 3Fh], al' -> 'or [ebx + 3Fh], al', 'CollisionResponse' keeps one result for both of its responses
        MemoryHelper::WriteMemory<uint8_t>(addr_StartResponses, 0x08);
    }
}
