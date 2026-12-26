#pragma once

#include "../Globals.cpp"
#include "Controller/RumbleEnabled.cpp"
#include "Fixes/CrashFixes.cpp"
#include "Fixes/EffectFixes.cpp"
#include "Fixes/FixTranslucentRendering.cpp"
#include "Fixes/FixZFighting.cpp"
#include "Fixes/HighFPSFixes.cpp"

void ApplyClientFXPatch()
{
    HookHelper::BeginBatch();
    ApplyHighFPSFixesClientFXPatch();
    ApplyRumbleEnabledClientFXPatch();
    ApplyFixTranslucentRenderingClientFXPatch();
    ApplyFixZFightingClientFXPatch();
    ApplyEffectFixesClientFXPatch();
    ApplyCrashFixesClientFXPatch();
    HookHelper::EndBatch();
    ShowMissingSignatures("ClientFX.fxd");
}
