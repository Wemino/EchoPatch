#pragma once

#include "../../Globals.cpp"

// =============================
// EnableCustomMaxWeaponCapacity
// =============================

static uint8_t __fastcall GetWeaponCapacity_Hook(int thisPtr, int)
{
	return MaxWeaponCapacity;
}

static uint8_t __fastcall GetWeaponKeyCount_Hook(int thisPtr, int)
{
	return std::max(MaxWeaponCapacity, 3);
}
