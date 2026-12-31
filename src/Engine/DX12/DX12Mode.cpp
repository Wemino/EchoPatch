#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"
#include "DX12Layer.hpp"
#include "DX12Core.cpp"
#include "DX12ShaderTranslator.cpp"
#include "DX12Resources.cpp"
#include "DX12Device.cpp"
#include "DX12Direct3D9.cpp"
#include "../Extra/LoadASIPlugins.cpp"

// ===========================
// DX12Mode
// ===========================

// SecuROM builds are loaded through an import table of their own, then copy it into the game's
// The address table has the slot the game calls through, the other builds import by name from that same slot
static uintptr_t FindDirect3DCreate9Import()
{
    uintptr_t slot = GetAddress(Addr::Direct3DCreate9Import);
    HMODULE d3d9 = GetModuleHandleA("d3d9.dll");
    FARPROC original = d3d9 ? GetProcAddress(d3d9, "Direct3DCreate9") : nullptr;
    if (slot && original && *reinterpret_cast<uintptr_t*>(slot) == reinterpret_cast<uintptr_t>(original))
        return slot;

    uint8_t* base = reinterpret_cast<uint8_t*>(GetModuleHandleA(NULL));
    auto dosHeader = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    auto ntHeaders = reinterpret_cast<IMAGE_NT_HEADERS*>(base + dosHeader->e_lfanew);
    const IMAGE_DATA_DIRECTORY& directory = ntHeaders->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];

    if (directory.VirtualAddress)
    {
        for (auto descriptor = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + directory.VirtualAddress); descriptor->Name; descriptor++)
        {
            if (_stricmp(reinterpret_cast<const char*>(base + descriptor->Name), "d3d9.dll") != 0 || !descriptor->OriginalFirstThunk) continue;

            auto names = reinterpret_cast<IMAGE_THUNK_DATA*>(base + descriptor->OriginalFirstThunk);
            auto slots = reinterpret_cast<IMAGE_THUNK_DATA*>(base + descriptor->FirstThunk);
            for (; names->u1.AddressOfData; names++, slots++)
            {
                if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;

                auto import = reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData);
                if (strcmp(reinterpret_cast<const char*>(import->Name), "Direct3DCreate9") == 0)
                {
                    // SecuROM's own slot is only copied once at the start, the game never calls through it
                    uintptr_t named = reinterpret_cast<uintptr_t>(&slots->u1.Function);
                    return !slot || named == slot ? named : 0;
                }
            }
        }
    }

    return 0;
}

static std::wstring GetDX12Folder()
{
    HMODULE module = NULL;
    wchar_t path[MAX_PATH] = {};
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&GetDX12Folder), &module);
    GetModuleFileNameW(module, path, MAX_PATH);

    std::filesystem::path folder = std::filesystem::path(path).parent_path();
    if (g_State.IsExpansionExecutable())
    {
        folder = folder.parent_path();
    }

    folder /= L"DX12";

    std::error_code error;
    std::filesystem::create_directories(folder, error);
    return folder.wstring() + L"\\";
}

static std::wstring GetDX12GameFolder()
{
    std::wstring folder = GetDX12Folder();
    switch (g_State.ExecutableGame)
    {
        case FEARMP: folder += L"FEARMP\\"; break;
        case FEARXP: folder += L"FEARXP\\"; break;
        case FEARXP2: folder += L"FEARXP2\\"; break;
        default: return folder;
    }

    std::error_code error;
    std::filesystem::create_directories(folder, error);
    return folder;
}

static void ForgetDX12Failures()
{
    DeleteFileW((GetDX12GameFolder() + L"Session.txt").c_str());
}

static bool StartDX12()
{
    std::string reason;
    if (DX12::CheckRequirements(reason)) return true;

    DX12::Log("Requirements not met: %s", reason.c_str());

    DX12::Core* core = DX12::g_Core;
    if (!core) return false;
    if (core->d3d12Module && core->dxgiModule && DX12::IsSystemModule(core->d3d12Module) && DX12::IsSystemModule(core->dxgiModule))
        return false;

    DX12::Log("Retrying with the System32 copies of d3d12.dll and dxgi.dll");
    delete core;
    DX12::g_Core = nullptr;
    DX12::UseSystemModules();
    if (DX12::CheckRequirements(reason)) return true;

    DX12::Log("Requirements not met: %s", reason.c_str());
    return false;
}

static std::string DescribeDX12Adapter()
{
    std::string description = "unknown adapter";
    IDXGIFactory4* factory = nullptr;
    if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory4), reinterpret_cast<void**>(&factory)))) return description;

    IDXGIAdapter1* adapter = DX12::PickAdapter(factory);
    if (adapter)
    {
        description = DX12::DescribeAdapter(adapter);
        adapter->Release();
    }

    factory->Release();
    return description;
}

static std::string DescribeEchoPatchBuild()
{
    HMODULE module = NULL;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&DescribeEchoPatchBuild), &module))
        return "EchoPatch";

    auto dosHeader = reinterpret_cast<IMAGE_DOS_HEADER*>(module);
    auto ntHeaders = reinterpret_cast<IMAGE_NT_HEADERS*>(reinterpret_cast<uint8_t*>(module) + dosHeader->e_lfanew);

    char text[32];
    snprintf(text, sizeof(text), "EchoPatch %08X", (unsigned)ntHeaders->FileHeader.TimeDateStamp);
    return text;
}

static bool IsReShadeWithoutDX12(const std::string& version)
{
    size_t field = version.find("FileVersion: ");
    unsigned major = 0, minor = 0;
    if (version.find("ProductName: ReShade") == std::string::npos || field == std::string::npos || sscanf_s(version.c_str() + field + 13, "%u.%u", &major, &minor) != 2)
        return false;

    return major < 4 || (major == 4 && minor < 3);
}

static std::filesystem::path FindReShadePlugin()
{
    if (!LoadASIPlugins || g_State.isUALPresent) return {};

    const std::filesystem::path directory = GetPluginsFolder();
    std::error_code error;
    if (!std::filesystem::is_directory(directory, error)) return {};

    for (const auto& entry : std::filesystem::directory_iterator(directory, error))
    {
        if (!entry.is_regular_file(error) || _wcsicmp(entry.path().extension().c_str(), L".asi") != 0) continue;

        if (DX12::DescribeVersion(entry.path().c_str()).find("ProductName: ReShade") != std::string::npos) return entry.path();
    }

    return {};
}

static bool ShouldKeepDirect3D9(HMODULE d3d9, UINT& failures, std::string& adapter)
{
    std::filesystem::path plugin = FindReShadePlugin();
    if (IsReShadeWithoutDX12(DX12::DescribeModule(GetModuleHandleA("dxgi.dll"))) || (!plugin.empty() && IsReShadeWithoutDX12(DX12::DescribeVersion(plugin.c_str()))))
    {
        DX12::Log("ReShade is older than 4.3 and has no Direct3D 12 support, the game stays on Direct3D 9");
        return true;
    }

    // Ultimate ASI Loader as d3d9.dll passes the calls on to the one in System32
    if (d3d9 && !DX12::IsSystemModule(d3d9) && !GetProcAddress(d3d9, "IsUltimateASILoader"))
    {
        wchar_t path[MAX_PATH] = {};
        GetModuleFileNameW(d3d9, path, MAX_PATH);
        std::string version = DX12::DescribeVersion(path);

        // ReShade as d3d9.dll also hooks Direct3D 12
        bool isReShade = version.find("ProductName: ReShade") != std::string::npos && !IsReShadeWithoutDX12(version);
        for (auto& c : version) c = (char)tolower((unsigned char)c);
        if (version.find("dxwrapper") == std::string::npos && !isReShade)
        {
            DX12::Log("d3d9.dll next to the game is a Direct3D 9 wrapper or a ReShade older than 4.3");
            return true;
        }
    }

    adapter = DescribeDX12Adapter() + ", " + DescribeEchoPatchBuild();
    std::string state, previousAdapter, reason;
    if (!DX12::ReadSession(state, failures, previousAdapter, reason) || previousAdapter != adapter || state == "ok" || state == "unsupported")
    {
        failures = 0;
    }
    else if (state == "starting")
    {
        failures++;
        reason = "the session before closed before its frames reached the screen for a few seconds";
        DX12::KeepFailedLog(L"PreviousLog.txt");
    }

    if (failures)
    {
        DX12::Log("DX12 mode failed in the last %u sessions with %s: %s", failures, adapter.c_str(), reason.c_str());
    }

    if (failures >= 2)
    {
        if (state == "starting")
        {
            DX12::KeepSessionFailed(adapter, failures, reason);
        }

        DX12::Log("The game stays on Direct3D 9 until the driver or EchoPatch changes, turning DirectX 12 on in the EchoPatch menu tries DX12 mode again");
        return true;
    }

    return false;
}

static void ApplyDX12Mode()
{
    if (!EnableDX12) return;

    DX12::SetFolder(GetDX12GameFolder(), GetDX12Folder());
    DX12::LogOpen();

    HMODULE d3d9 = GetModuleHandleA("d3d9.dll");
    DX12::Log("d3d9.dll: %s", d3d9 ? DX12::DescribeModule(d3d9).c_str() : "not loaded");

    uintptr_t slot = FindDirect3DCreate9Import();
    if (!slot)
    {
        DX12::Log("Direct3DCreate9 import not found where the game calls it, the game runs on Direct3D 9");
        EnableDX12 = false;
        return;
    }

    uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleA(NULL));
    DX12::Log("Direct3DCreate9 import: exe+0x%X", (unsigned)(slot - base));

    UINT failures = 0;
    std::string adapter;
    if (ShouldKeepDirect3D9(d3d9, failures, adapter))
    {
        EnableDX12 = false;
        return;
    }

    // ReShade only sees a device made after it was loaded, the other plugins come later
    std::filesystem::path plugin = FindReShadePlugin();
    if (!plugin.empty())
    {
        DX12::Log("ReShade plugin: %s", DX12::DescribeFile(plugin.c_str()).c_str());
        LoadLibraryW(plugin.c_str());
    }

    // Written before the device is made, a driver that crashes in it leaves the session as "starting"
    if (!DX12::StartSession(adapter, failures))
    {
        DX12::Log("Session.txt can't be written, the game runs on Direct3D 9");
        EnableDX12 = false;
        return;
    }

    bool isStarted = StartDX12();
    if (isStarted && !MemoryHelper::WriteMemory<uintptr_t>(slot, reinterpret_cast<uintptr_t>(&DX12::CreateDirect3D9)))
    {
        DX12::Log("The Direct3DCreate9 import could not be redirected");
        isStarted = false;
    }

    if (!isStarted)
    {
        delete DX12::g_Core;
        DX12::g_Core = nullptr;
        DX12::MarkSession("unsupported");
        DX12::Log("The game runs on Direct3D 9");
        EnableDX12 = false;
        return;
    }

    DX12::g_Core->Start();
    DX12::Log("DX12 mode is on");

    // On a scaled desktop a fullscreen window that isn't DPI aware is stretched up and blurred
    // Set before the game creates its window
    auto pSetProcessDpiAwarenessContext = reinterpret_cast<decltype(&SetProcessDpiAwarenessContext)>(GetProcAddress(GetModuleHandleA("user32.dll"), "SetProcessDpiAwarenessContext"));
    if (!pSetProcessDpiAwarenessContext || (!pSetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2) && !(GetLastError() == ERROR_INVALID_PARAMETER && pSetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE))))
    {
        // Already set by the compatibility settings of the game, 0 = unaware, 1 = system, 2 = per monitor
        DWORD error = GetLastError();
        auto pGetThreadDpiAwarenessContext = reinterpret_cast<decltype(&GetThreadDpiAwarenessContext)>(GetProcAddress(GetModuleHandleA("user32.dll"), "GetThreadDpiAwarenessContext"));
        auto pGetAwarenessFromDpiAwarenessContext = reinterpret_cast<decltype(&GetAwarenessFromDpiAwarenessContext)>(GetProcAddress(GetModuleHandleA("user32.dll"), "GetAwarenessFromDpiAwarenessContext"));
        int awareness = pGetThreadDpiAwarenessContext && pGetAwarenessFromDpiAwarenessContext ? pGetAwarenessFromDpiAwarenessContext(pGetThreadDpiAwarenessContext()) : -1;
        if (error == ERROR_ACCESS_DENIED)
        {
            DX12::Log("The DPI awareness was already set before EchoPatch, by the compatibility settings of the game or another mod, awareness %d", awareness);
        }
        else
        {
            DX12::Log("The DPI awareness of the game is unchanged (error %u), awareness %d", error, awareness);
        }
    }

    // These work around Direct3D 9 drivers, textures have no system memory copy in DX12 mode
    FixNvidiaShadowCorruption = false;
    ReduceTextureMemory = false;

    // The adapter identifier of DX12 mode matches no device of DxDiag, the game's own detection would find 0MB
    FastVRAMDetection = true;
}
