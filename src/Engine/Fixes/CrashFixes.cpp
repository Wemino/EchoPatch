#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"
#include "LAAPatcher.hpp"

static constexpr int MAX_RENDERER_TRIES = 20;
static constexpr int MIN_ATLAS_SIZE = 32;
static constexpr int MAX_ATLAS_SIZE = 1024;
static constexpr SIZE_T EFFECT_HEAP_SIZE = 0x1000000;

static HANDLE effectHeap = NULL;
static DWORD addr_MeshBuffersRead = 0;
static DWORD addr_MeshBuffersFailed = 0;

void*(__cdecl* D3DX_New)(size_t) = nullptr;
void(__cdecl* D3DX_Delete)(void*) = nullptr;
bool(__thiscall* CreateMeshVertexBuffer)(int, int) = nullptr;
bool(__thiscall* CreateMeshIndexBuffer)(int, int) = nullptr;

// ===========================
// CrashFixes
// ===========================

static int WaitForRenderer(int rMode, int result)
{
    // 'RecoverLostDevice' tries again every frame by itself
    if (isRestorePending)
        return result;

    // Without a device every try creates Direct3D again
    int triesLeft = GetRendererDevice() ? MAX_RENDERER_TRIES : 1;

    while (result != 0 && triesLeft > 0)
    {
        MSG msg;
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
        {
            if (msg.message == WM_QUIT)
            {
                // The main loop only ends when it reads the message itself
                PostQuitMessage(static_cast<int>(msg.wParam));
                return 0;
            }

            // The client passes mouse messages to its interface, which doesn't exist early in the start
            if (msg.message < WM_MOUSEFIRST || msg.message > WM_MOUSELAST)
            {
                DispatchMessageW(&msg);
            }
        }

        // The engine ignores a closed window until its main loop runs
        if (!IsWindow(g_State.hWnd))
        {
            TerminateProcess(GetCurrentProcess(), 0);
        }

        Sleep(100);

        HWND foregroundWindow = GetForegroundWindow();
        if (foregroundWindow == g_State.hWnd)
        {
            if (GetDeviceState() != D3DERR_DEVICELOST)
            {
                triesLeft--;
                result = InitRender(rMode);
            }
        }
        else if (foregroundWindow && !g_State.isWindowed && !IsIconic(g_State.hWnd))
        {
            // 'InitRender' restores the window before the reset, also when another one is in front
            ShowWindow(g_State.hWnd, SW_SHOWMINNOACTIVE);
        }
    }

    return result;
}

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

static bool __cdecl ReadMeshBuffers_Handler(int mesh, int* stream)
{
    int vertexSize = *(int*)(mesh + 0x18);
    int indexSize = *(int*)(mesh + 0x14);

    if (!CreateMeshVertexBuffer(mesh, vertexSize) || !CreateMeshIndexBuffer(mesh, indexSize))
        return false;

    // ILTInStream::Read
    auto read = reinterpret_cast<void(__thiscall*)(int*, void*, int)>(*(int*)(*stream + 0x4));
    void* data = nullptr;

    if (vertexSize)
    {
        IDirect3DVertexBuffer9* vertexBuffer = *(IDirect3DVertexBuffer9**)(mesh + 0x8);
        if (FAILED(vertexBuffer->Lock(0, 0, &data, 0)))
            return false;

        read(stream, data, vertexSize);
        vertexBuffer->Unlock();
    }

    if (indexSize)
    {
        IDirect3DIndexBuffer9* indexBuffer = *(IDirect3DIndexBuffer9**)(mesh + 0xC);
        if (FAILED(indexBuffer->Lock(0, 0, &data, 0)))
            return false;

        read(stream, data, indexSize);
        indexBuffer->Unlock();
    }

    return true;
}

static __declspec(naked) void ReadMeshBuffers_Hook()
{
    __asm
    {
        push esi
        push edi
        call ReadMeshBuffers_Handler
        add esp, 8

        mov ecx, addr_MeshBuffersRead
        test al, al
        cmovz ecx, addr_MeshBuffersFailed
        mov [esp], ecx
        ret 8
    }
}

static void ApplyLevelMemoryFix()
{
    if (LAAPatcher::HasLargeAddressSpace()) return;

    // Assets that stay loaded between two levels split the free memory into small pieces
    MemoryHelper::MakeNOP(GetAddress(Addr::KeepSharedAssets), 5);

    CreateMeshVertexBuffer = reinterpret_cast<decltype(CreateMeshVertexBuffer)>(GetAddress(Addr::CreateMeshVertexBuffer));
    CreateMeshIndexBuffer = reinterpret_cast<decltype(CreateMeshIndexBuffer)>(GetAddress(Addr::CreateMeshIndexBuffer));

    DWORD addr_LoadMesh = GetAddress(Addr::LoadMesh);
    addr_MeshBuffersRead = addr_LoadMesh + 0xA4;
    addr_MeshBuffersFailed = addr_LoadMesh + 0x28D;

    // Level geometry is read into one large temporary block before it is copied to the buffers
    MemoryHelper::MakeCALL(addr_LoadMesh + 0x63, reinterpret_cast<uintptr_t>(&ReadMeshBuffers_Hook));
    MemoryHelper::MakeJMP(addr_LoadMesh + 0x26C, addr_LoadMesh + 0x35C);
}

static void ApplyShaderMemoryFix()
{
    if (!LAAPatcher::HasLargeAddressSpace()) return;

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

static void ApplyCrashFixes()
{
    if (!CrashFixes) return;

    MemoryHelper::MakeCALL(GetAddress(Addr::GetTextAtlasSize), reinterpret_cast<uintptr_t>(&GetTextAtlasSize_Hook));

    // Jump to 'BinkWait' -> to the end, it never asks to wait again once the last frame is late
    MemoryHelper::WriteMemory<uint8_t>(GetAddress(Addr::VideoFinishedJump), 0x2D);

    ApplyLevelMemoryFix();
    ApplyShaderMemoryFix();
}
