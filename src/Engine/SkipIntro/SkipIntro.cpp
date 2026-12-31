#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"
#include "../../Client/Client.cpp"

int(__stdcall* CreateVideoTexture)(char*, int) = nullptr;

static bool isIntroSkipped = false;

// =======================
// SkipIntro
// =======================

static int __stdcall CreateVideoTexture_Hook(char* video_path, int a2)
{
    // eVTO_PlayOnce, only the menu video is opened without it
    if (!(a2 & 0x8))
    {
        MH_DisableHook((void*)GetAddress(Addr::CreateVideoTexture));
        return CreateVideoTexture(video_path, a2);
    }

    bool isSkipped = SkipAllIntro || isIntroSkipped;

    static const struct { bool flag; const char* names[2]; } skips[] =
    {
        { SkipSierraIntro,   { "sierralogo.bik",       nullptr } },
        { SkipMonolithIntro, { "MonolithLogo.bik",     nullptr } },
        { SkipWBGamesIntro,  { "WBGames.bik",          nullptr } },
        { SkipNvidiaIntro,   { "TWIMTBP_640x480.bik",  "Nvidia_LogoXP2.bik" } },
        { SkipTimegateIntro, { "timegate.bik",         "TimeGate.bik" } },
        { SkipDellIntro,     { "dell_xps.bik",         "Dell_LogoXP2.bik" } },
    };

    for (const auto& s : skips)
    {
        for (const char* name : s.names)
        {
            if (s.flag && name && strstr(video_path, name))
            {
                isSkipped = true;
            }
        }
    }

    if (isSkipped)
    {
        video_path[0] = '\0';
    }

    return CreateVideoTexture(video_path, a2);
}

static bool __fastcall PreMovieState_Hook(int thisPtr, int, int currentState)
{
    // The main menu is already open when all videos are skipped, GS_MOVIE would pause its music
    return PreMovieState(thisPtr, currentState) && *(int*)(thisPtr + 0x8) != 6; // GS_SCREEN
}

static void ApplySkipIntroHook()
{
    if (!ExpansionsMenu && !SkipAllIntro && !SkipSierraIntro && !SkipMonolithIntro && !SkipWBGamesIntro && !SkipNvidiaIntro && !SkipTimegateIntro && !SkipDellIntro) return;

    HookHelper::ApplyHook((void*)GetAddress(Addr::CreateVideoTexture), &CreateVideoTexture_Hook, (LPVOID*)&CreateVideoTexture);
}
