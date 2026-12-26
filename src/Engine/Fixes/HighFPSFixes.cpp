#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"

struct AnimTrackerEntry
{
    double lastTime;
    float remainder;
};
static std::unordered_map<DWORD, AnimTrackerEntry> animTrackerCache;
static double animTrackerCachePruneTime = 0.0;

struct ClientTimerEntry
{
    double lastTime;
    double remainder;
};
static std::unordered_map<int, ClientTimerEntry> clientTimerCache;
static double clientTimerCachePruneTime = 0.0;
static double clientTimerTime = 0.0;
static double clientTimerExactTime = 0.0;
static double clientTimerOffset = 0.0;
static LARGE_INTEGER clientTimerFrequency{};
static int clientTimerMgr = 0;
static double shadowOutlineStep = 0.025;
static bool isClientTimerAnchored = false;
static bool isClientTimerUpdate = false;

void(__thiscall* AnimTrackerUpdate)(DWORD, unsigned int, DWORD, DWORD, unsigned int*) = nullptr;
void(__thiscall* AnimTrackerAdvance)(DWORD, unsigned int, DWORD, DWORD, unsigned int*) = nullptr;
unsigned int(__thiscall* TimerListUpdate)(int, double) = nullptr;
unsigned int(__thiscall* TimerUpdate)(int, double) = nullptr;

// ========================
// HighFPSFixes
// ========================

static void __fastcall AnimTrackerUpdate_Hook(DWORD thisPtr, int, unsigned int elapsedMs, DWORD keyCallback, DWORD keyUserData, unsigned int* pLoopCount)
{
    bool isPlaying = (*reinterpret_cast<BYTE*>(thisPtr + 0xC) & 1) != 0;
    float rate = *reinterpret_cast<float*>(thisPtr + 0x10);
    bool isScaled = rate > 0.0f && rate < 1000.0f && rate != 1.0f;

    if (!isPlaying || !isScaled || elapsedMs == 0)
    {
        AnimTrackerUpdate(thisPtr, elapsedMs, keyCallback, keyUserData, pLoopCount);
        return;
    }

    double currentTime = g_State.totalRealTime;
    auto entry = animTrackerCache.try_emplace(thisPtr, AnimTrackerEntry{ currentTime, 0.0f }).first;
    double scaledMs = static_cast<double>(elapsedMs) * rate + entry->second.remainder;
    unsigned int advanceMs = static_cast<unsigned int>(scaledMs);
    entry->second.remainder = static_cast<float>(scaledMs - advanceMs);
    entry->second.lastTime = currentTime;

    // Forget animations that stopped updating
    if (currentTime - animTrackerCachePruneTime > 1.0)
    {
        std::erase_if(animTrackerCache, [currentTime](const auto& cached) { return currentTime - cached.second.lastTime > 1.0; });
        animTrackerCachePruneTime = currentTime;
    }

    AnimTrackerAdvance(thisPtr, advanceMs, keyCallback, keyUserData, pLoopCount);
}

static unsigned int __fastcall TimerListUpdate_Hook(int thisPtr, int, double elapsedMs)
{
    if (thisPtr != clientTimerMgr)
        return TimerListUpdate(thisPtr, elapsedMs);

    // Read right after the engine reads 'timeGetTime' for 'elapsedMs'
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    double counterTime = static_cast<double>(counter.QuadPart) * 1000.0 / clientTimerFrequency.QuadPart;
    clientTimerTime += elapsedMs;

    if (!isClientTimerAnchored || elapsedMs > 1000.0)
    {
        clientTimerOffset = clientTimerTime - counterTime;
        clientTimerExactTime = clientTimerTime - elapsedMs;
        isClientTimerAnchored = true;
    }

    // 'elapsedMs' is whole ms of 'timeGetTime', which can step by 2 ms, the exact time stays within 2 ms of their sum
    double exactTime = counterTime + clientTimerOffset;
    if (std::fabs(exactTime - clientTimerTime) > 2.0)
    {
        // 'timeGetTime' and the performance counter drift apart, the exact time restarts from the sum
        clientTimerOffset = clientTimerTime - counterTime;
        exactTime = clientTimerTime;
    }

    exactTime = std::max(clientTimerExactTime, exactTime);
    double exactElapsedMs = exactTime - clientTimerExactTime;
    clientTimerExactTime = exactTime;

    isClientTimerUpdate = true;
    unsigned int result = TimerListUpdate(thisPtr, exactElapsedMs);
    isClientTimerUpdate = false;

    double currentTime = g_State.totalRealTime;
    if (currentTime - clientTimerCachePruneTime > 1.0)
    {
        std::erase_if(clientTimerCache, [currentTime](const auto& cached) { return currentTime - cached.second.lastTime > 1.0; });
        clientTimerCachePruneTime = currentTime;
    }

    return result;
}

static unsigned int __fastcall TimerUpdate_Hook(int thisPtr, int, double elapsedMs)
{
    if (!isClientTimerUpdate)
        return TimerUpdate(thisPtr, elapsedMs);

    // 0x28 = elapsed ms, 0x2C = elapsed seconds, 0x40 = fraction of a ms left for the next update
    double* remainder = reinterpret_cast<double*>(thisPtr + 0x40);
    ClientTimerEntry& entry = clientTimerCache.try_emplace(thisPtr, ClientTimerEntry{ 0.0, *remainder }).first->second;
    entry.lastTime = g_State.totalRealTime;

    unsigned int result = TimerUpdate(thisPtr, elapsedMs);

    // The client physics steps by 0x2C only when 0x28 isn't 0
    unsigned int elapsed = *reinterpret_cast<unsigned int*>(thisPtr + 0x28);
    if (elapsed == 0)
    {
        entry.remainder = std::min(entry.remainder, *remainder);
    }
    else
    {
        *reinterpret_cast<float*>(thisPtr + 0x2C) = static_cast<float>((elapsed + *remainder - entry.remainder) * 0.001);
        entry.remainder = *remainder;
    }

    return result;
}

static float __cdecl SoundVelocityFrameTime(int timer)
{
    // 0x2C = elapsed seconds, 0x48 / 0x4C = time scale, 0x58 = paused
    float frameTime = *reinterpret_cast<float*>(timer + 0x2C);
    if (*reinterpret_cast<bool*>(timer + 0x58))
        return frameTime;

    // 'UpdateOutput' runs once per 100 ms and divides the movement since its last run by this time
    float minFrameTime = TARGET_FRAME_TIME * *reinterpret_cast<unsigned int*>(timer + 0x48) / *reinterpret_cast<unsigned int*>(timer + 0x4C);
    return std::max(frameTime, minFrameTime);
}

// Replaces 'mov [esp + 14h], eax' and 'fld dword ptr [esp + 14h]' in 'C3DSoundInstance::UpdateOutput', edx = simulation timer
static __declspec(naked) void SoundVelocityFrameTime_Hook()
{
    __asm
    {
        push edx
        call SoundVelocityFrameTime
        add esp, 4
        fst dword ptr [esp + 0x18]
        ret
    }
}

static void ApplyHighFPSFixes()
{
    if (!HighFPSFixes) return;

    DWORD addr_AnimTrackerUpdate = GetAddress(Addr::AnimTrackerUpdate);
    DWORD addr_SoundVelocityFrameTime = GetAddress(Addr::SoundVelocityFrameTime);

    QueryPerformanceFrequency(&clientTimerFrequency);
    AnimTrackerAdvance = reinterpret_cast<decltype(AnimTrackerAdvance)>(MemoryHelper::ResolveRelativeAddress(addr_AnimTrackerUpdate, 0x36));
    HookHelper::ApplyHook((void*)addr_AnimTrackerUpdate, &AnimTrackerUpdate_Hook, (LPVOID*)&AnimTrackerUpdate);
    HookHelper::ApplyHook((void*)GetAddress(Addr::TimerListUpdate), &TimerListUpdate_Hook, (LPVOID*)&TimerListUpdate);
    HookHelper::ApplyHook((void*)GetAddress(Addr::TimerUpdate), &TimerUpdate_Hook, (LPVOID*)&TimerUpdate);

    MemoryHelper::MakeCALL(addr_SoundVelocityFrameTime, reinterpret_cast<uintptr_t>(&SoundVelocityFrameTime_Hook));
    MemoryHelper::MakeNOP(addr_SoundVelocityFrameTime + 0x5, 3);

    if (g_State.CurrentFEARGame == FEARXP || g_State.CurrentFEARGame == FEARXP2)
    {
        MemoryHelper::WriteMemory<double*>(GetAddress(Addr::ShadowOutlineStep) + 0x2, &shadowOutlineStep);
    }
}
