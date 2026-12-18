#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"

// ===========================
// FixRAMDetection
// ===========================

static void ApplyFixRAMDetection()
{
    if (!FixRAMDetection) return;

    // 'GlobalMemoryStatus' gives 0xFFFFFFFF to a Large Address Aware exe above 4GB, '(dwTotalPhys + 0x80000) >> 20' wraps to 0 MB
    static constexpr uint8_t physicalMemoryRound[] = { 0xC1, 0xE9, 0x13, 0x41, 0xD1, 0xE9 };
    uintptr_t addr = GetAddress(Addr::PhysicalMemoryRound);
    MemoryHelper::WriteMemoryRaw(addr, physicalMemoryRound, sizeof(physicalMemoryRound));

    MemoryHelper::MakeNOP(addr + 0xA, 3);
}
