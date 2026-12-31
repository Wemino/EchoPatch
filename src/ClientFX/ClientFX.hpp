#pragma once

void ApplyClientFXPatch();

extern bool(__thiscall* ProjectDecal)(int);
void ResetClientFXState();
