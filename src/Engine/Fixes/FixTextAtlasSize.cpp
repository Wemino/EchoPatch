#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"

static constexpr int MIN_ATLAS_SIZE = 32;
static constexpr int MAX_ATLAS_SIZE = 1024;

// ===========================
// FixTextAtlasSize
// ===========================

static bool __cdecl GetTextAtlasSize_Handler(int glyphCount, int glyphHeight, int glyphs, int padding, int* atlasSize)
{
    int rowHeight = glyphHeight + padding;
    int rowWidth = 0;
    int width = 0;
    int height = rowHeight;

    for (int i = 0; i < glyphCount; i++)
    {
        const RECT* bounds = (const RECT*)(glyphs + i * 0x28 + 0x4);
        int glyphWidth = bounds->right - bounds->left + padding;

        rowWidth += glyphWidth;

        if (rowWidth >= MAX_ATLAS_SIZE)
        {
            // The engine starts the new row at 0 and leaves out the width of its first glyph
            rowWidth = glyphWidth;
            height += rowHeight;
        }

        width = std::max(width, rowWidth);
    }

    atlasSize[0] = 0;
    atlasSize[1] = 0;

    if (width >= MAX_ATLAS_SIZE || height >= MAX_ATLAS_SIZE)
        return false;

    for (atlasSize[0] = MIN_ATLAS_SIZE; atlasSize[0] <= width; atlasSize[0] *= 2);
    for (atlasSize[1] = MIN_ATLAS_SIZE; atlasSize[1] <= height; atlasSize[1] *= 2);

    return true;
}

static __declspec(naked) void GetTextAtlasSize_Hook()
{
    __asm
    {
        push dword ptr [esp + 12]
        push dword ptr [esp + 12]
        push dword ptr [esp + 12]
        push ecx
        push eax
        call GetTextAtlasSize_Handler
        add esp, 20
        ret
    }
}

static void ApplyFixTextAtlasSize()
{
    if (!FixTextAtlasSize) return;

    MemoryHelper::MakeCALL(GetAddress(Addr::GetTextAtlasSize), reinterpret_cast<uintptr_t>(&GetTextAtlasSize_Hook));
}
