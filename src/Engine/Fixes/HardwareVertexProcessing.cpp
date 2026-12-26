#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"

// ===========================
// HardwareVertexProcessing
// ===========================

static void ApplyHardwareVertexProcessing()
{
    if (!HardwareVertexProcessing) return;

    // D3DCREATE_MIXED_VERTEXPROCESSING -> D3DCREATE_HARDWARE_VERTEXPROCESSING, software vertex processing is never used
    MemoryHelper::WriteMemory<uint8_t>(GetAddress(Addr::DeviceBehaviorFlags), 0x20);
}
