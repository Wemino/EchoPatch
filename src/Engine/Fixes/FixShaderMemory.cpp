#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"
#include "LAAPatcher.hpp"

static constexpr SIZE_T EFFECT_HEAP_SIZE = 0x1000000;

static HANDLE effectHeap = NULL;

void*(__cdecl* D3DX_New)(size_t) = nullptr;
void(__cdecl* D3DX_Delete)(void*) = nullptr;

// ===========================
// FixShaderMemory
// ===========================

static void* __cdecl D3DX_New_Hook(size_t size)
{
    void* memory = HeapAlloc(effectHeap, 0, size);
    return memory ? memory : D3DX_New(size);
}

static void __cdecl D3DX_Delete_Hook(void* memory)
{
    if (reinterpret_cast<uintptr_t>(memory) - reinterpret_cast<uintptr_t>(effectHeap) < EFFECT_HEAP_SIZE)
    {
        HeapFree(effectHeap, 0, memory);
        return;
    }

    D3DX_Delete(memory);
}

static void ReplaceImport(HMODULE module, void* function, void* replacement)
{
    uintptr_t base = reinterpret_cast<uintptr_t>(module);
    auto ntHeaders = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const IMAGE_DATA_DIRECTORY& imports = ntHeaders->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IAT];

    for (DWORD offset = 0; offset < imports.Size; offset += sizeof(void*))
    {
        uintptr_t slot = base + imports.VirtualAddress + offset;

        if (MemoryHelper::ReadMemory<void*>(slot) == function)
        {
            MemoryHelper::WriteMemory<void*>(slot, replacement);
        }
    }
}

static void ApplyFixShaderMemory()
{
    if (!FixShaderMemory || !LAAPatcher::HasLargeAddressSpace()) return;

    // D3DX takes a parameter name above 2GB for a handle when the two lowest bits of its address are set
    // 'lea edx, [ecx+eax+1]' -> 'lea edx, [ecx+eax*4+4]', for the size of all names and for the next name
    DWORD addr_ShaderParameterNames = GetAddress(Addr::ShaderParameterNames);
    MemoryHelper::WriteMemory<uint16_t>(addr_ShaderParameterNames + 0x2, 0x0481);
    MemoryHelper::WriteMemory<uint16_t>(addr_ShaderParameterNames + 0x2E6, 0x0481);

    HMODULE d3dx = GetModuleHandleA(g_State.CurrentFEARGame == FEARXP2 ? "d3dx9_32.dll" : "d3dx9_27.dll");
    HMODULE msvcrt = GetModuleHandleA("msvcrt.dll");
    if (!d3dx || !msvcrt) return;

    D3DX_New = reinterpret_cast<decltype(D3DX_New)>(GetProcAddress(msvcrt, "??2@YAPAXI@Z"));
    D3DX_Delete = reinterpret_cast<decltype(D3DX_Delete)>(GetProcAddress(msvcrt, "??3@YAXPAX@Z"));
    if (!D3DX_New || !D3DX_Delete) return;

    // D3DX fails to load an effect when one of its objects is above 2GB
    effectHeap = HeapCreate(0, 0, EFFECT_HEAP_SIZE);
    if (!effectHeap || reinterpret_cast<uintptr_t>(effectHeap) + EFFECT_HEAP_SIZE > 0x80000000) return;

    ReplaceImport(d3dx, D3DX_Delete, &D3DX_Delete_Hook);
    ReplaceImport(d3dx, D3DX_New, &D3DX_New_Hook);
}
