#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"
#include "ExpansionEngine.cpp"

// ===========================
// ExpansionsMenu
// ===========================

namespace ExpansionInterfaces
{
    static constexpr size_t MAX_FUNCTIONS = 136;
    static constexpr size_t MAX_MEMBERS = 54;
    static constexpr int LT_NOTFOUND = 61;
    static constexpr int LT_INVALIDPARAMS = 60;

    enum InterfaceType
    {
        CLIENT,
        SERVER,
        MODEL_CLIENT,
        MODEL_SERVER,
        PHYSICS_CLIENT,
        PHYSICS_SERVER,
        COMMON_CLIENT,
        COMMON_SERVER,
        GAME_UTIL,
        TEXTURE_MGR,
        INTERFACE_COUNT
    };

    struct EngineObject
    {
        Addr address;
        size_t functionCount;
        int version;
        const char* name;
        bool games[2];
    };

    // Objects of FEAR.exe that differ in Extraction Point or Perseus Mandate
    static constexpr EngineObject kObjects[INTERFACE_COUNT] =
    {
        { Addr::Console_ClientInterface, 124, 105, "ILTClient.Default", { true, true } },
        { Addr::Console_ServerInterface, 124, 105, "ILTServer.Default", { true, true } },
        { Addr::ClientModel, 69, 0, "ILTModelClient.Default", { false, true } },
        { Addr::ServerModel, 67, 0, nullptr, { false, true } },
        { Addr::ClientPhysics, 23, 0, nullptr, { false, true } },
        { Addr::ServerPhysics, 20, 0, nullptr, { false, true } },
        { Addr::Console_ClientCommon, 24, 0, nullptr, { false, true } },
        { Addr::ServerCommon, 24, 0, nullptr, { false, true } },
        { Addr::GameUtil, 25, 0, "ILTGameUtil.Default", { true, true } },
        { Addr::TextureMgr, 10, 0, "ILTTextureMgr.Default", { true, false } },
    };

    struct AdaptedObject
    {
        uintptr_t* functions;
        uintptr_t members[MAX_MEMBERS];
        uintptr_t table[MAX_FUNCTIONS];
        std::string name;
    };

    static AdaptedObject s_objects[2][INTERFACE_COUNT];
    static uint8_t* s_code = nullptr;

    static uintptr_t GetObjectAddress(InterfaceType type)
    {
        return GetAddress(kObjects[type].address);
    }

    static uintptr_t EmitJump(uint8_t* start, uintptr_t function)
    {
        *s_code = 0xE9;
        *reinterpret_cast<uintptr_t*>(s_code + 1) = function - reinterpret_cast<uintptr_t>(s_code + 5);
        s_code += 5;
        return reinterpret_cast<uintptr_t>(start);
    }

    // mov ecx, object
    static uintptr_t MakeMethod(uintptr_t object, uintptr_t function)
    {
        uint8_t* start = s_code;
        *s_code = 0xB9;
        *reinterpret_cast<uintptr_t*>(s_code + 1) = object;
        s_code += 5;
        return EmitJump(start, function);
    }

    // mov dword ptr [esp+4], object
    static uintptr_t MakeVariadic(uintptr_t object, uintptr_t function)
    {
        uint8_t* start = s_code;
        *reinterpret_cast<uint32_t*>(s_code) = 0x042444C7;
        *reinterpret_cast<uintptr_t*>(s_code + 4) = object;
        s_code += 8;
        return EmitJump(start, function);
    }

    static int __fastcall GetClientModel(AdaptedObject* thisPtr) { return reinterpret_cast<int>(thisPtr + (MODEL_CLIENT - CLIENT)); }
    static int __fastcall GetClientPhysics(AdaptedObject* thisPtr) { return reinterpret_cast<int>(thisPtr + (PHYSICS_CLIENT - CLIENT)); }
    static int __fastcall GetClientCommon(AdaptedObject* thisPtr) { return reinterpret_cast<int>(thisPtr + (COMMON_CLIENT - CLIENT)); }
    static int __fastcall GetServerCommon(AdaptedObject* thisPtr) { return reinterpret_cast<int>(thisPtr + (COMMON_SERVER - SERVER)); }
    static int __fastcall GetTextureMgr(AdaptedObject* thisPtr) { return reinterpret_cast<int>(thisPtr + (TEXTURE_MGR - CLIENT)); }
    static int __fastcall GetServerModel(AdaptedObject* thisPtr) { return reinterpret_cast<int>(thisPtr + (MODEL_SERVER - SERVER)); }
    static int __fastcall GetServerPhysics(AdaptedObject* thisPtr) { return reinterpret_cast<int>(thisPtr + (PHYSICS_SERVER - SERVER)); }

    // 'ObjectCreateStruct' has room for 15 materials in Perseus Mandate and 16 in FEAR.exe
    static constexpr size_t LAST_MATERIAL_OFFSET = 0xC38;
    static constexpr size_t MATERIAL_SIZE = 0x80;
    static constexpr size_t CREATE_STRUCT_SIZE = 0xD4C;
    static constexpr size_t REMAINING_SIZE = CREATE_STRUCT_SIZE - LAST_MATERIAL_OFFSET - MATERIAL_SIZE;

    static void CopyToEngine(uint8_t* engineStruct, const uint8_t* gameStruct)
    {
        memcpy(engineStruct, gameStruct, LAST_MATERIAL_OFFSET);
        memset(engineStruct + LAST_MATERIAL_OFFSET, 0, MATERIAL_SIZE);
        memcpy(engineStruct + LAST_MATERIAL_OFFSET + MATERIAL_SIZE, gameStruct + LAST_MATERIAL_OFFSET, REMAINING_SIZE);
    }

    static void CopyToGame(uint8_t* gameStruct, const uint8_t* engineStruct)
    {
        memcpy(gameStruct, engineStruct, LAST_MATERIAL_OFFSET);
        memcpy(gameStruct + LAST_MATERIAL_OFFSET, engineStruct + LAST_MATERIAL_OFFSET + MATERIAL_SIZE, REMAINING_SIZE);
    }

    template <typename Function>
    static int CallWithEngineStruct(uint8_t* gameStruct, Function function)
    {
        if (!gameStruct)
            return function(gameStruct);

        alignas(4) uint8_t engineStruct[CREATE_STRUCT_SIZE];
        CopyToEngine(engineStruct, gameStruct);
        int result = function(engineStruct);
        CopyToGame(gameStruct, engineStruct);
        return result;
    }

    template <InterfaceType type>
    static int __fastcall SetObjectFilenames(int, int, int hObject, uint8_t* gameStruct)
    {
        return CallWithEngineStruct(gameStruct, [&](uint8_t* engineStruct) { return EngineInterface::CallOffset<int>(GetObjectAddress(type), 0x8, hObject, engineStruct); });
    }

    template <typename Function>
    static Function* GetEngineMember(InterfaceType type, size_t offset)
    {
        return *reinterpret_cast<Function**>(GetObjectAddress(type) + offset);
    }

    // Extraction Point has two more game types between the host and the client
    static int __cdecl StartGame(int* request)
    {
        request[0] -= 2;
        int result = GetEngineMember<int __cdecl(int*)>(CLIENT, 0x28)(request);
        request[0] += 2;
        return result;
    }

    static int __cdecl GetGameMode(int* mode)
    {
        int result = GetEngineMember<int __cdecl(int*)>(CLIENT, 0x24)(mode);
        *mode += 2;
        return result;
    }

    static int __cdecl CreateClientObject(uint8_t* gameStruct)
    {
        return CallWithEngineStruct(gameStruct, [&](uint8_t* engineStruct) { return GetEngineMember<int __cdecl(uint8_t*)>(CLIENT, 0x4C)(engineStruct); });
    }

    static int __cdecl CreateServerObject(int hClass, uint8_t* gameStruct)
    {
        return CallWithEngineStruct(gameStruct, [&](uint8_t* engineStruct) { return GetEngineMember<int __cdecl(int, uint8_t*)>(SERVER, 0xD0)(hClass, engineStruct); });
    }

    static int __cdecl CreateServerObjectProps(int hClass, uint8_t* gameStruct, const char* properties)
    {
        return CallWithEngineStruct(gameStruct, [&](uint8_t* engineStruct) { return GetEngineMember<int __cdecl(int, uint8_t*, const char*)>(SERVER, 0xD4)(hClass, engineStruct, properties); });
    }

    static int __fastcall OnPrecreate(int object, int, uint8_t* engineStruct, float precreateType)
    {
        if (g_State.CurrentFEARGame != FEARXP2)
            return EngineInterface::CallOffset<int>(object, 0xC, engineStruct, precreateType);

        alignas(4) uint8_t gameStruct[CREATE_STRUCT_SIZE - MATERIAL_SIZE];
        CopyToGame(gameStruct, engineStruct);
        int result = EngineInterface::CallOffset<int>(object, 0xC, gameStruct, precreateType);
        CopyToEngine(engineStruct, gameStruct);
        return result;
    }

    static __declspec(naked) void OnPrecreateESI_Hook()
    {
        __asm
        {
            mov ecx, esi
            jmp OnPrecreate
        }
    }

    static __declspec(naked) void OnPrecreateEDI_Hook()
    {
        __asm
        {
            mov ecx, edi
            jmp OnPrecreate
        }
    }

    // Perseus Mandate also wants a CPU frequency that counts the other cores
    static int __fastcall QueryPerformanceStats(int, int, float* stats, bool isQuick)
    {
        int result = EngineInterface::CallOffset<int>(GetObjectAddress(CLIENT), 0x1D4, stats, isQuick);
        if (stats)
        {
            stats[8] = reinterpret_cast<int*>(stats)[1] > 1 ? stats[0] * 1.3f : stats[0];
        }

        return result;
    }

    static int __cdecl GetVersionInfoExt(int)
    {
        return LT_NOTFOUND;
    }

    static const char* __fastcall GetVersionString(int)
    {
        return "Unknown";
    }

    static int __fastcall GetVersionText(int, int, wchar_t* buffer, int)
    {
        *buffer = 0;
        return LT_NOTFOUND;
    }

    static const char* __fastcall GetPropertyText(int)
    {
        return nullptr;
    }

    // Only used to log slow frames
    static const char* __fastcall GetSectorName(int, int, int)
    {
        return nullptr;
    }

    static bool __fastcall GetFileVersion(int, int, const char*, char* version)
    {
        *version = 0;
        return false;
    }

    template <InterfaceType type>
    static void __fastcall PrintLevel(int, int, int, const char* message)
    {
        EngineInterface::CallOffset<void>(GetObjectAddress(type), 0x104, message);
    }

    // Never called by the game
    static int __fastcall DetectClientCollisions(int, int, int)
    {
        return 0;
    }

    static int __fastcall DetectServerCollisions(int, int, int hObject)
    {
        if (!hObject)
            return LT_INVALIDPARAMS;

        float position[3];
        memcpy(position, reinterpret_cast<void*>(hObject + 0x9C), sizeof(position));
        reinterpret_cast<void(__cdecl*)(int, float*, int)>(GetAddress(Addr::MoveServerObject))(hObject, position, 10);
        return 0;
    }

    template <bool IsEnabled>
    static int __fastcall EnableMotionTrail(int, int, int hObject)
    {
        if (!ExpansionEngine::IsModel(hObject))
            return LT_INVALIDPARAMS;

        ExpansionEngine::EnableMotionTrail(hObject, IsEnabled);
        return 0;
    }

    // Offsets are the ones of FEAR.exe until the insertions
    static void ReorderFunctions(InterfaceType type, FEARGAME game, std::vector<uintptr_t>& functions)
    {
        auto swap = [&](size_t a, size_t b) { std::swap(functions[a / 4], functions[b / 4]); };
        auto insert = [&](size_t offset, auto function) { functions.insert(functions.begin() + offset / 4, reinterpret_cast<uintptr_t>(function)); };
        bool isXP2 = game == FEARXP2;

        switch (type)
        {
            case CLIENT:
                functions[0x108 / 4] = MakeVariadic(GetObjectAddress(type), EngineInterface::GetVirtual(GetObjectAddress(type), 0x108));
                if (isXP2)
                {
                    functions[0x44 / 4] = reinterpret_cast<uintptr_t>(&GetClientModel);
                    functions[0x50 / 4] = reinterpret_cast<uintptr_t>(&GetClientCommon);
                    functions[0x54 / 4] = reinterpret_cast<uintptr_t>(&GetClientPhysics);
                    functions[0x1D4 / 4] = reinterpret_cast<uintptr_t>(&QueryPerformanceStats);
                }
                else
                {
                    functions[0x168 / 4] = reinterpret_cast<uintptr_t>(&GetTextureMgr);
                    functions[0x1E0 / 4] = reinterpret_cast<uintptr_t>(&GetVersionString);
                }

                swap(0x174, 0x178);
                swap(0x17C, 0x180);
                swap(0x184, 0x188);
                swap(0x19C, 0x1A0);
                if (isXP2)
                {
                    insert(0x1E4, &GetSectorName);
                    insert(0x1E4, &GetPropertyText);
                }

                insert(0x1E4, &GetVersionText);
                insert(0x1E4, &GetVersionString);
                if (isXP2)
                {
                    insert(0x1E4, &GetVersionString);
                    insert(0x104, &PrintLevel<CLIENT>);
                }
                break;

            case SERVER:
                functions[0x108 / 4] = MakeVariadic(GetObjectAddress(type), EngineInterface::GetVirtual(GetObjectAddress(type), 0x108));
                if (isXP2)
                {
                    functions[0x44 / 4] = reinterpret_cast<uintptr_t>(&GetServerModel);
                    functions[0x50 / 4] = reinterpret_cast<uintptr_t>(&GetServerCommon);
                    functions[0x54 / 4] = reinterpret_cast<uintptr_t>(&GetServerPhysics);
                }

                swap(0x168, 0x16C);
                swap(0x16C, 0x178);
                swap(0x170, 0x178);
                swap(0x174, 0x178);
                swap(0x19C, 0x1A0);
                swap(0x1DC, 0x1E0);
                if (isXP2) insert(0x104, &PrintLevel<SERVER>);
                break;

            case MODEL_CLIENT:
            case MODEL_SERVER:
                insert(0x10C, &EnableMotionTrail<false>);
                insert(0x10C, &EnableMotionTrail<true>);
                break;

            case PHYSICS_CLIENT:
                insert(0x50, &DetectClientCollisions);
                break;

            case PHYSICS_SERVER:
                insert(0x50, &DetectServerCollisions);
                break;

            case COMMON_CLIENT:
                functions[0x8 / 4] = reinterpret_cast<uintptr_t>(&SetObjectFilenames<COMMON_CLIENT>);
                break;

            case COMMON_SERVER:
                functions[0x8 / 4] = reinterpret_cast<uintptr_t>(&SetObjectFilenames<COMMON_SERVER>);
                break;

            case GAME_UTIL:
                insert(0x24, &GetFileVersion);
                break;

            case TEXTURE_MGR:
                functions.erase(functions.begin() + 0x18 / 4);
                functions.erase(functions.begin() + 0x8 / 4);
                break;
        }
    }

    static void ReorderMembers(InterfaceType type, FEARGAME game, uintptr_t* members)
    {
        auto swap = [&](size_t a, size_t b) { std::swap(members[a / 4 - 1], members[b / 4 - 1]); };

        if (type == CLIENT)
        {
            swap(0x8, 0x10);
            swap(0xC, 0x10);
            swap(0x40, 0x44);
            swap(0x50, 0x54);
            swap(0x60, 0x64);
            members[0x74 / 4 - 1] = reinterpret_cast<uintptr_t>(&GetVersionInfoExt);
            if (game == FEARXP2)
            {
                members[0x4C / 4 - 1] = reinterpret_cast<uintptr_t>(&CreateClientObject);
            }
            else
            {
                members[0x24 / 4 - 1] = reinterpret_cast<uintptr_t>(&GetGameMode);
                members[0x28 / 4 - 1] = reinterpret_cast<uintptr_t>(&StartGame);
            }
        }
        else if (type == SERVER)
        {
            swap(0x5C, 0x60);
            swap(0x9C, 0xA0);
            if (game == FEARXP2)
            {
                members[0xD0 / 4 - 1] = reinterpret_cast<uintptr_t>(&CreateServerObject);
                members[0xD4 / 4 - 1] = reinterpret_cast<uintptr_t>(&CreateServerObjectProps);
            }
        }
    }

    static std::string GetAdaptedName(const char* name, FEARGAME game)
    {
        std::string adaptedName = name;
        adaptedName.back() = game == FEARXP2 ? '2' : '1';
        return adaptedName;
    }

    static void Create(FEARGAME game)
    {
        AdaptedObject* objects = s_objects[game == FEARXP2];
        if (objects[CLIENT].functions) return;

        if (!s_code)
        {
            s_code = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x4000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        }

        if (game == FEARXP2)
        {
            MemoryHelper::MakeCALL(GetAddress(Addr::OnPrecreateCall1), reinterpret_cast<uintptr_t>(&OnPrecreateEDI_Hook));
            MemoryHelper::MakeCALL(GetAddress(Addr::OnPrecreateCall2), reinterpret_cast<uintptr_t>(&OnPrecreateESI_Hook));
            MemoryHelper::MakeCALL(GetAddress(Addr::OnPrecreateCall3), reinterpret_cast<uintptr_t>(&OnPrecreateEDI_Hook));
            MemoryHelper::MakeCALL(GetAddress(Addr::OnPrecreateCall4), reinterpret_cast<uintptr_t>(&OnPrecreateESI_Hook));
        }

        for (int i = 0; i < INTERFACE_COUNT; i++)
        {
            if (!kObjects[i].games[game == FEARXP2]) continue;

            InterfaceType type = static_cast<InterfaceType>(i);
            uintptr_t address = GetObjectAddress(type);
            std::vector<uintptr_t> functions;

            for (size_t j = 0; j < kObjects[i].functionCount; j++)
            {
                functions.push_back(MakeMethod(address, EngineInterface::GetVirtual(address, j * 4)));
            }

            ReorderFunctions(type, game, functions);

            AdaptedObject& object = objects[i];
            std::copy(functions.begin(), functions.end(), object.table);
            object.functions = object.table;

            if (!kObjects[i].name) continue;

            object.name = GetAdaptedName(kObjects[i].name, game);
            reinterpret_cast<void(__cdecl*)(AdaptedObject*, const char*, int)>(GetAddress(Addr::RegisterInterface))(&object, object.name.c_str(), kObjects[i].version);
        }
    }

    // The engine sets the function pointers of the server when it starts one
    static void UpdateMembers(FEARGAME game)
    {
        for (InterfaceType type : { CLIENT, SERVER })
        {
            AdaptedObject& object = s_objects[game == FEARXP2][type];
            memcpy(object.members, reinterpret_cast<void*>(GetObjectAddress(type) + 4), sizeof(object.members));
            ReorderMembers(type, game, object.members);
        }
    }

    // 'IServerShell' of the expansions has another function at 0x10
    static void AdaptServerShell()
    {
        static constexpr size_t FUNCTION_COUNT = 18;
        static uintptr_t s_serverShell = 0;
        static uintptr_t s_functions[FUNCTION_COUNT];
        static uintptr_t* s_adaptedShell = s_functions;

        s_serverShell = MemoryHelper::ReadMemory<uintptr_t>(GetAddress(Addr::ServerShell1));
        if (!s_functions[0])
        {
            for (size_t i = 0; i < FUNCTION_COUNT; i++)
            {
                s_functions[i] = reinterpret_cast<uintptr_t>(s_code);

                // mov ecx, [s_serverShell]; mov eax, [ecx]; jmp [eax + offset]
                const uint8_t code[] = { 0x8B, 0x0D, 0, 0, 0, 0, 0x8B, 0x01, 0xFF, 0xA0, 0, 0, 0, 0 };
                memcpy(s_code, code, sizeof(code));
                *reinterpret_cast<uintptr_t*>(s_code + 2) = reinterpret_cast<uintptr_t>(&s_serverShell);
                *reinterpret_cast<uintptr_t*>(s_code + 10) = (i < 4 ? i : i + 1) * 4;
                s_code += sizeof(code);
            }
        }

        for (Addr pointer : { Addr::ServerShell1, Addr::ServerShell2, Addr::ServerShell3, Addr::ServerShell4, Addr::ServerShell5 })
        {
            MemoryHelper::WriteMemory<uintptr_t>(GetAddress(pointer), reinterpret_cast<uintptr_t>(&s_adaptedShell));
        }
    }

    // The engine passes this interface to 'ObjectDLLSetup' without its name
    static void SelectServer(FEARGAME game)
    {
        static uintptr_t s_server = 0;
        s_server = game == FEAR ? GetObjectAddress(SERVER) : reinterpret_cast<uintptr_t>(&s_objects[game == FEARXP2][SERVER]);
        MemoryHelper::WriteMemory<uintptr_t>(GetAddress(Addr::ServerInterfaceParam), reinterpret_cast<uintptr_t>(&s_server));
    }

    // Before the DLL registers its interfaces
    static void RenameInterfaces(HMODULE module, FEARGAME game)
    {
        uintptr_t base = reinterpret_cast<uintptr_t>(module);
        IMAGE_NT_HEADERS* ntHeaders = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
        IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(ntHeaders);

        for (int i = 0; i < ntHeaders->FileHeader.NumberOfSections; i++, section++)
        {
            if (memcmp(section->Name, ".rdata", 7) != 0) continue;

            std::string_view data(reinterpret_cast<char*>(base + section->VirtualAddress), section->Misc.VirtualSize);
            for (const EngineObject& object : kObjects)
            {
                if (!object.name || !object.games[game == FEARXP2]) continue;

                size_t length = strlen(object.name);
                for (size_t pos = data.find(object.name); pos != std::string_view::npos; pos = data.find(object.name, pos + length))
                {
                    if (data[pos + length] == 0)
                    {
                        MemoryHelper::WriteMemory<char>(base + section->VirtualAddress + pos + length - 1, GetAdaptedName(object.name, game).back());
                    }
                }
            }
        }
    }
}
