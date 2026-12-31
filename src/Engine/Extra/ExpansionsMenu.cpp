#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"
#include "../../Client/Client.hpp"
#include "../../ClientFX/ClientFX.hpp"
#include "../Console/ConsoleMgr.cpp"
#include "../Fixes/KeepRendererOnFocusLoss.cpp"
#include "../Fixes/WindowedFixes.cpp"
#include "../Graphics/SSAAResolve.cpp"
#include "../Misc/InitRenderHook.cpp"
#include "../SkipIntro/SkipIntro.cpp"
#include "ExpansionEngine.cpp"
#include "ExpansionInterfaces.cpp"

// ===========================
// ExpansionsMenu
// ===========================

namespace Expansions
{
    static constexpr ULONGLONG FADE_TIME = 500;

    static int s_pendingGame = -1;
    static ULONGLONG s_fadeTime = 0;
    static uint16_t s_soundVolume = 0;
    static bool s_isFadingIn = false;
    static bool s_isGameSelected = false;
    static std::filesystem::path s_gameFolder;
    static std::string s_userDirectory;
    static std::vector<const char*> s_arguments;
    static std::vector<std::pair<int*, int>> s_variables;

    static const char* GetFolderName(FEARGAME game)
    {
        return game == FEARXP ? "FEARXP" : game == FEARXP2 ? "FEARXP2" : "";
    }

    static const char* GetWindowTitle(FEARGAME game)
    {
        return game == FEARXP ? "F.E.A.R. Extraction Point" : game == FEARXP2 ? "F.E.A.R. Perseus Mandate" : "F.E.A.R.";
    }

    static std::filesystem::path GetGameFolder(FEARGAME game)
    {
        return game == FEAR ? s_gameFolder : s_gameFolder / GetFolderName(game);
    }

    static bool IsInstalled(FEARGAME game)
    {
        return game == FEAR || PathFileExistsW((GetGameFolder(game) / "Default.archcfg").c_str());
    }

    static bool IsMenuAvailable()
    {
        return ExpansionsMenu && (IsInstalled(FEARXP) || IsInstalled(FEARXP2));
    }

    static void RequestGame(FEARGAME game)
    {
        if (s_pendingGame >= 0) return;

        s_pendingGame = game;
        s_fadeTime = GetTickCount64();
        s_isFadingIn = false;

        EngineInterface::CallOffset<int>(GetAddress(Addr::ClientSoundMgr), EngineInterface::SoundMgr_GetVolume, &s_soundVolume);
    }

    static bool IsSwitchDue()
    {
        if (s_pendingGame < 0)
            return false;

        // Fullscreen can't start without the focus
        bool isFocusLost = *reinterpret_cast<int*>(GetAddress(Addr::ClientGlobals) + 0x5C) != 0;
        return !isFocusLost && !isRestorePending && GetTickCount64() - s_fadeTime > FADE_TIME + 50;
    }

    static void DrawFade()
    {
        if (s_pendingGame < 0 && !s_isFadingIn) return;

        float elapsed = std::min(static_cast<float>(GetTickCount64() - s_fadeTime) / FADE_TIME, 1.0f);
        if (s_isFadingIn && elapsed == 1.0f)
        {
            s_isFadingIn = false;
            return;
        }

        if (!s_isFadingIn)
        {
            DWORD soundMgr = GetAddress(Addr::ClientSoundMgr);
            EngineInterface::CallOffset<int>(soundMgr, EngineInterface::SoundMgr_SetVolume, static_cast<uint16_t>(s_soundVolume * (1.0f - elapsed)));
            EngineInterface::CallOffset<int>(soundMgr, EngineInterface::SoundMgr_UpdateVolumeSettings);

            if (elapsed == 1.0f)
            {
                SetCursor(nullptr);
            }
        }

        IDirect3DDevice9* device = GetRendererDevice();
        IDirect3DSurface9* backBuffer = nullptr;
        if (!device || FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backBuffer))) return;

        D3DSURFACE_DESC desc;
        if (SUCCEEDED(backBuffer->GetDesc(&desc)) && SUCCEEDED(device->BeginScene()))
        {
            DWORD states[4][2] = { { D3DRS_SRCBLEND, D3DBLEND_ZERO }, { D3DRS_DESTBLEND, D3DBLEND_BLENDFACTOR }, { D3DRS_BLENDOP, D3DBLENDOP_ADD }, { D3DRS_BLENDFACTOR, 0 } };
            states[3][1] = static_cast<DWORD>((s_isFadingIn ? elapsed : 1.0f - elapsed) * 255.0f) * 0x01010101;

            ScreenPass pass;
            BeginScreenPass(device, backBuffer, desc, nullptr, pass);
            device->SetVertexShader(nullptr);
            device->SetPixelShader(nullptr);
            device->SetFVF(D3DFVF_XYZRHW);
            device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);

            for (auto& state : states)
            {
                DWORD value = state[1];
                device->GetRenderState((D3DRENDERSTATETYPE)state[0], &state[1]);
                device->SetRenderState((D3DRENDERSTATETYPE)state[0], value);
            }

            float right = desc.Width - 0.5f;
            float bottom = desc.Height - 0.5f;
            const float quad[4][4] = { { -0.5f, -0.5f, 0.0f, 1.0f }, { right, -0.5f, 0.0f, 1.0f }, { -0.5f, bottom, 0.0f, 1.0f }, { right, bottom, 0.0f, 1.0f } };
            device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(quad[0]));

            for (const auto& state : states)
            {
                device->SetRenderState((D3DRENDERSTATETYPE)state[0], state[1]);
            }

            device->EndScene();
            EndScreenPass(device, pass);
        }

        backBuffer->Release();
    }

    static bool HasArgument(const char* name)
    {
        DWORD commandLine = *reinterpret_cast<DWORD*>(GetAddress(Addr::CommandLine));
        int count = *reinterpret_cast<int*>(commandLine + 0x8);
        const char** arguments = *reinterpret_cast<const char***>(commandLine + 0xC);

        for (int i = 0; i < count; i++)
        {
            if (_stricmp(arguments[i], name) == 0)
                return true;
        }

        return false;
    }

    // The engine reads '-workingdir', '-archcfg' and '-arch' again at each client start
    static void UpdateArguments(FEARGAME game)
    {
        DWORD commandLine = *reinterpret_cast<DWORD*>(GetAddress(Addr::CommandLine));
        int& count = *reinterpret_cast<int*>(commandLine + 0x8);
        const char** arguments = *reinterpret_cast<const char***>(commandLine + 0xC);

        if (s_arguments.empty())
        {
            s_arguments.assign(arguments, arguments + count);
        }

        count = 0;
        s_userDirectory.clear();

        for (size_t i = 0; i < s_arguments.size(); i++)
        {
            const char* argument = s_arguments[i];
            bool isRemoved = _stricmp(argument, "-workingdir") == 0 || _stricmp(argument, "+runworld") == 0 || _stricmp(argument, "+host") == 0 || _stricmp(argument, "+join") == 0;
            isRemoved |= game != FEAR && (_stricmp(argument, "-archcfg") == 0 || _stricmp(argument, "-arch") == 0);

            if (isRemoved)
            {
                i++;
                continue;
            }

            arguments[count++] = s_arguments[i];

            if (_stricmp(argument, "-userdirectory") == 0 && i + 1 < s_arguments.size())
            {
                i++;
                s_userDirectory = game == FEAR ? s_arguments[i] : std::string(s_arguments[i]) + "\\" + GetFolderName(game);
                arguments[count++] = s_userDirectory.c_str();
            }
        }
    }

    static void SetUserDirectory(FEARGAME game)
    {
        char path[MAX_PATH] = {};
        if (s_userDirectory.empty() && game != FEAR && SUCCEEDED(SHGetFolderPathA(nullptr, CSIDL_COMMON_DOCUMENTS | CSIDL_FLAG_CREATE, nullptr, 0, path)))
        {
            PathAppendA(path, "TimeGate Studios");
            PathAppendA(path, GetFolderName(game));
            SHCreateDirectoryExA(nullptr, path, nullptr);
        }
        else if (!s_userDirectory.empty())
        {
            SHCreateDirectoryExA(nullptr, s_userDirectory.c_str(), nullptr);
        }

        reinterpret_cast<void(__cdecl*)(const char*)>(GetAddress(Addr::SetUserDirectory))(path);
    }

    static void SaveVariables()
    {
        const int* variables = reinterpret_cast<const int*(__cdecl*)()>(GetAddress(Addr::Console_GetEngineVars))();
        int count = reinterpret_cast<int(__cdecl*)()>(GetAddress(Addr::Console_GetNumEngineVars))();

        // Name, float, int, console variable, string, flags
        for (int i = 0; i < count; i++, variables += 6)
        {
            int* value = reinterpret_cast<int*>(variables[1] ? variables[1] : variables[2]);
            if (value)
            {
                s_variables.emplace_back(value, *value);
            }
        }
    }

    static void ResetVariables(FEARGAME game)
    {
        for (const auto& [variable, value] : s_variables)
        {
            *variable = value;
        }

        // Variables of the renderer: vtable, default value, name, index, next
        for (uintptr_t variable = MemoryHelper::ReadMemory<uintptr_t>(GetAddress(Addr::Console_CvarListHead)); variable; variable = MemoryHelper::ReadMemory<uintptr_t>(variable + 0x10))
        {
            const char* name = MemoryHelper::ReadMemory<const char*>(variable + 0x8);

            // The only default value that differs
            if (strcmp(name, "GammaR") == 0 || strcmp(name, "GammaG") == 0 || strcmp(name, "GammaB") == 0)
            {
                *reinterpret_cast<float*>(variable + 0x4) = game == FEARXP2 ? 1.3f : 1.0f;
            }
        }
    }

    // Each game has its own version of these, Windows gives the loaded one to the game DLLs
    static void LoadLibraries(FEARGAME game)
    {
        static const char* const names[] = { "LTMemory.dll", "GameDatabase.dll", "StringEditRuntime.dll" };

        // Extraction Point never frees its own, GameDatabase.dll uses LTMemory.dll until it is unloaded
        for (int i = _countof(names) - 1; i >= 0; i--)
        {
            while (HMODULE module = GetModuleHandleA(names[i]))
            {
                FreeLibrary(module);
            }
        }

        // Keeps the preferred address of GameClient.dll free
        void* address = VirtualAlloc((void*)0x10000000, 0x1000, MEM_RESERVE, PAGE_NOACCESS);

        for (const char* name : names)
        {
            LoadLibraryExW((GetGameFolder(game) / name).c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
        }

        if (address)
        {
            VirtualFree(address, 0, MEM_RELEASE);
        }
    }

    static void SelectGame(FEARGAME game)
    {
        s_isGameSelected = true;
        SetCurrentDirectoryW(GetGameFolder(game).c_str());
        LoadLibraries(game);
        UpdateArguments(game);
        SetUserDirectory(game);
        ResetVariables(game);
        g_State.CurrentFEARGame = game;
        *reinterpret_cast<const char**>(GetAddress(Addr::WindowTitle)) = GetWindowTitle(game);

        if (game != FEAR)
        {
            ExpansionInterfaces::Create(game);
        }

        ExpansionInterfaces::SelectServer(game);
        ExpansionEngine::SelectGame(game);
    }

    static HWND WINAPI FindWindowA_Hook(LPCSTR, LPCSTR)
    {
        return g_State.hWnd;
    }

    static void PrepareGameDLL(HMODULE module);

    // GameClient.dll loads ClientFX.fxd with it
    static HMODULE WINAPI LoadLibraryA_Hook(LPCSTR fileName)
    {
        HMODULE module = LoadLibraryA(fileName);

        if (module && GetProcAddress(module, "SetMasterDatabase"))
        {
            PrepareGameDLL(module);
        }

        return module;
    }

    static void PrepareGameDLL(HMODULE module)
    {
        MemoryHelper::ReplaceImport(module, "LoadLibraryA", &LoadLibraryA_Hook);
        MemoryHelper::ReplaceImport(module, "FindWindowA", &FindWindowA_Hook);
        ExpansionInterfaces::RenameInterfaces(module, g_State.CurrentFEARGame);
    }

    static bool InitEngine()
    {
        int result = 0;
        uintptr_t globals = GetAddress(Addr::ClientGlobals);
        uintptr_t function = GetAddress(Addr::InitClient);

        __asm
        {
            push esi
            mov esi, globals
            call function
            pop esi
            mov result, eax
        }

        return result != 0;
    }

    // The HUD never releases its timer text
    static void FreeDynamicTextures()
    {
        int* pool = reinterpret_cast<int*>(GetAddress(Addr::DynamicTexturePool));

        std::unordered_set<int*> freeTextures;
        for (int* texture = reinterpret_cast<int*>(pool[6]); texture; texture = reinterpret_cast<int*>(*texture))
        {
            freeTextures.insert(texture);
        }

        for (int* block = reinterpret_cast<int*>(pool[5]); block; block = reinterpret_cast<int*>(*block))
        {
            for (int i = 0; i < block[1]; i++)
            {
                int* texture = block + 2 + i * 2;
                if (!freeTextures.contains(texture))
                {
                    texture[1] = 1;
                    reinterpret_cast<void(__thiscall*)(int*)>(GetAddress(Addr::ReleaseDynamicTexture))(texture);
                }
            }
        }
    }

    static void FreeRenderer()
    {
        FreeDynamicTextures();

        for (Addr function : { Addr::FreeModelFiles, Addr::FreeVertexLayouts, Addr::FreeShaders, Addr::FreeShaderFiles, Addr::FreeMeshDeclarations, Addr::FreeModelDeclarations })
        {
            reinterpret_cast<void(__cdecl*)()>(GetAddress(function))();
        }

        *reinterpret_cast<int*>(GetAddress(Addr::ShaderListState)) = 0;

        IUnknown*& blurDeclaration = *reinterpret_cast<IUnknown**>(GetAddress(Addr::BlurDeclaration));
        if (blurDeclaration)
        {
            blurDeclaration->Release();
            blurDeclaration = nullptr;
        }

        // Erases the whole std::map of vertex declarations
        int next;
        int* head = *reinterpret_cast<int**>(GetAddress(Addr::DeclarationMap) + 4);
        reinterpret_cast<int*(__thiscall*)(uintptr_t, int*, int, int*)>(GetAddress(Addr::EraseDeclarations))(GetAddress(Addr::DeclarationMap), &next, *head, head);
    }

    static void LeaveFullscreen()
    {
        if (g_State.isWindowed || EnableDX12) return;

        reinterpret_cast<int(__cdecl*)()>(GetAddress(Addr::TermRenderer))();
        ShowCursor(FALSE);

        // Direct3D 9 can't remove its window hook once the game client has removed its own
        D3DPRESENT_PARAMETERS parameters{};
        parameters.SwapEffect = D3DSWAPEFFECT_DISCARD;
        parameters.hDeviceWindow = g_State.hWnd;
        parameters.Windowed = TRUE;
        GetRendererDevice()->Reset(&parameters);
    }

    static bool SwitchGame(FEARGAME game)
    {
        void*& clientMgr = *reinterpret_cast<void**>(GetAddress(Addr::ClientMgr));

        // A running level still calls the hooks when it ends
        reinterpret_cast<void(__thiscall*)(void*)>(GetAddress(Addr::EndShell))(clientMgr);

        // The renderer shows the cursor when it closes
        ShowCursor(FALSE);

        // These keep the Direct3D device of the previous game
        Console::OnWindowDestroyed();
        ReleaseSSAAResolve();
        ReleaseWindowedGamma();

        LeaveFullscreen();
        HookHelper::RemoveGameHooks();

        // The window procedure calls the game client while it is set
        int& isEngineRunning = *reinterpret_cast<int*>(GetAddress(Addr::ClientGlobals));
        isEngineRunning = 0;

        reinterpret_cast<void(__thiscall*)(void*)>(GetAddress(Addr::TermClientMgr))(clientMgr);
        reinterpret_cast<void(__thiscall*)(void*)>(GetAddress(Addr::ClientMgrDestructor))(clientMgr);
        reinterpret_cast<void(__cdecl*)(void*)>(MemoryHelper::ResolveRelativeAddress(GetAddress(Addr::ClientMgrDeleteCall), 1))(clientMgr);
        clientMgr = nullptr;
        isEngineRunning = 1;

        int fileMgr = reinterpret_cast<int(__cdecl*)()>(GetAddress(Addr::GetFileMgr))();
        while (*reinterpret_cast<int*>(fileMgr + 0x28) != *reinterpret_cast<int*>(fileMgr + 0x2C))
        {
            reinterpret_cast<char(__thiscall*)(int, int)>(GetAddress(Addr::CloseFileTree))(fileMgr, *reinterpret_cast<int*>(*reinterpret_cast<int*>(fileMgr + 0x28) + 4));
        }

        // Otherwise only freed when the program closes
        FreeRenderer();

        g_State.GameClient = g_State.GameServer = g_State.GameClientFX = nullptr;
        ResetClientState();
        ResetClientFXState();
        SelectGame(game);
        SetWindowTextA(g_State.hWnd, GetWindowTitle(game));

        // The resolution kept for the other display modes is the one of the previous game
        isScreenSizeForced = false;

        // The settings of the new game can ask for fullscreen
        ForceWindowed = g_State.isBorderless || IniHelper::ReadInteger("Display", "ForceWindowed", 0) == 1;

        isIntroSkipped = SkipIntroOnGameSwitch;
        MH_EnableHook((void*)GetAddress(Addr::CreateVideoTexture));

        reinterpret_cast<void*(__cdecl*)()>(GetAddress(Addr::CreateClientMgr))();
        if (!InitEngine())
        {
            isEngineRunning = 0;

            // Removes all messages
            MSG message;
            PostQuitMessage(0);
            while (GetMessageW(&message, nullptr, 0, 0));

            return false;
        }

        s_isFadingIn = true;
        s_fadeTime = GetTickCount64();
        return true;
    }
}

static void ApplyExpansionsMenu()
{
    if (!ExpansionsMenu) return;

    wchar_t path[MAX_PATH];
    GetCurrentDirectoryW(MAX_PATH, path);
    Expansions::s_gameFolder = path;

    if (Expansions::HasArgument("-archcfg") || Expansions::HasArgument("+runworld") || Expansions::HasArgument("+host") || Expansions::HasArgument("+join"))
        return;

    FEARGAME game = StartupGame == 2 ? FEARXP2 : StartupGame == 1 ? FEARXP : FEAR;
    if (Expansions::IsInstalled(game))
    {
        g_State.CurrentFEARGame = game;
    }
}

// The config files of the game run after it
static void InitExpansionsMenu()
{
    if (!ExpansionsMenu) return;

    Expansions::SaveVariables();

    // Each vertex declaration keeps one reference too many
    MemoryHelper::MakeNOP(GetAddress(Addr::DeclarationAddRef), 6);

    if (g_State.CurrentFEARGame != FEAR)
    {
        Expansions::SelectGame(g_State.CurrentFEARGame);
    }
}
