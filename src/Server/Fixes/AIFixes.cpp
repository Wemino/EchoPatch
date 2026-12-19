#pragma once

#include "../../Globals.cpp"

// 'EnumAITargetType', 'ENUM_AIWMFACT_TYPE' and 'EnumCharacterStance'
static constexpr int AITargetTypeCharacter = 0x2;
static constexpr int AITargetTypeObject = 0x40;
static constexpr int AIFactTypeCharacter = 1;
static constexpr int AIFactTypeObject = 7;
static constexpr int AICharStanceLike = 1;

// CAIWMFact, same in every game
static constexpr int AIFactTypeOffset = 0x4;
static constexpr int AIFactTargetObjectOffset = 0x2C;
static constexpr int AIFactPosOffset = 0x68;
static constexpr int AIFactMaskOffset = 0xD0;
static constexpr int AIFactDeletedOffset = 0xE0;
static constexpr DWORD AIFactMaskTypeAndTarget = 0x12;

// 'm_lstWMFacts' of CAIWorkingMemory
static constexpr int AIWorkingMemoryFactsOffset = 0xC;

static int aiWorkingMemoryOffset = 0;
static int aiBlackBoardOffset = 0;
static int aiAlignmentOffset = 0;
static int aiBBTargetTypeOffset = 0;
static int aiBBTargetObjectOffset = 0;
static int aiHandleToObjectOffset = 0;
static DWORD aiLTServerAddr = 0;
static DWORD aiCharacterDBAddr = 0;

void(__thiscall* TargetSelectAbstractActivate)(int, int) = nullptr;
void(__thiscall* TargetSelectTargetCharacter)(int, int, int) = nullptr;
void(__thiscall* TargetSelectTargetObject)(int, int, int) = nullptr;
int(__thiscall* WorkingMemoryFindFactDisturbanceMax)(int) = nullptr;
int(__thiscall* WorkingMemoryCreateWMFact)(int, int) = nullptr;
void(__thiscall* WMFactSetTargetObject)(int, int, float) = nullptr;
void(__thiscall* WMFactGetStimulus)(int, int*, int*) = nullptr;
void(__thiscall* WMFactSetStimulus)(int, int, int, float) = nullptr;
void(__thiscall* WMFactSetPos)(int, int, float) = nullptr;
void(__thiscall* WMFactSetRadius)(int, float, float) = nullptr;
void(__thiscall* WMFactSetFactFlags)(int, int, float) = nullptr;
int(__thiscall* CharacterDBGetStance)(int, int, int) = nullptr;
bool(__cdecl* AIIsAI)(int) = nullptr;
bool(__cdecl* AIIsCharacter)(int) = nullptr;

// ===========================
// AIFixes
// ===========================

static int AIHandleToObject(int hObject)
{
    // 'ILTServer::HandleToObject' is a function pointer member
    int ltServer = MemoryHelper::ReadMemory<int>(aiLTServerAddr);
    return reinterpret_cast<int(__cdecl*)(int)>(*(DWORD*)(ltServer + aiHandleToObjectOffset))(hObject);
}

// 'CAIWorkingMemory::FindWMFact' with a query of the fact type and the target object
static int FindTargetFact(int workingMemory, int factType, int hTarget)
{
    for (int* fact = *(int**)(workingMemory + AIWorkingMemoryFactsOffset); fact != *(int**)(workingMemory + AIWorkingMemoryFactsOffset + 0x4); fact++)
    {
        if (!*(bool*)(*fact + AIFactDeletedOffset) &&
            (*(DWORD*)(*fact + AIFactMaskOffset) & AIFactMaskTypeAndTarget) == AIFactMaskTypeAndTarget &&
            *(int*)(*fact + AIFactTypeOffset) == factType &&
            *(int*)(*fact + AIFactTargetObjectOffset) == hTarget)
            return *fact;
    }

    return 0;
}

// The ally whose disturbance the AI knows of most, when it targets a character or an object
static int GetDisturbingAlly(int pAI)
{
    if (!pAI)
        return 0;

    int fact = WorkingMemoryFindFactDisturbanceMax(*(int*)(pAI + aiWorkingMemoryOffset));
    if (!fact || !AIIsAI(*(int*)(fact + AIFactTargetObjectOffset)))
        return 0;

    int pOther = AIHandleToObject(*(int*)(fact + AIFactTargetObjectOffset));
    if (!pOther || CharacterDBGetStance(MemoryHelper::ReadMemory<int>(aiCharacterDBAddr), *(int*)(pAI + aiAlignmentOffset), *(int*)(pOther + aiAlignmentOffset)) != AICharStanceLike)
        return 0;

    // 'type != kTarget_Character || type != kTarget_Object' -> '&&', the game's test is always true
    int targetType = *(int*)(*(int*)(pOther + aiBlackBoardOffset) + aiBBTargetTypeOffset);
    if (targetType != AITargetTypeCharacter && targetType != AITargetTypeObject)
        return 0;

    return pOther;
}

// Replaces 'CAITargetSelectAllyDisturbance::ValidatePreconditions', the compiled one always returns false
static bool __fastcall AllyDisturbanceValidatePreconditions_Hook(int thisPtr, int, int pAI)
{
    int pOther = GetDisturbingAlly(pAI);
    return pOther && *(int*)(*(int*)(pOther + aiBlackBoardOffset) + aiBBTargetObjectOffset);
}

// Replaces 'CAITargetSelectAllyDisturbance::Activate', the compiled one only calls 'CAITargetSelectAbstract::Activate'
static void __fastcall AllyDisturbanceActivate_Hook(int thisPtr, int, int pAI)
{
    TargetSelectAbstractActivate(thisPtr, pAI);

    int pOther = GetDisturbingAlly(pAI);
    if (!pOther)
        return;

    int hTarget = *(int*)(*(int*)(pOther + aiBlackBoardOffset) + aiBBTargetObjectOffset);
    int blackBoard = *(int*)(pAI + aiBlackBoardOffset);
    int targetType = *(int*)(blackBoard + aiBBTargetTypeOffset);
    if (!hTarget || (hTarget == *(int*)(blackBoard + aiBBTargetObjectOffset) && (targetType == AITargetTypeCharacter || targetType == AITargetTypeObject)))
        return;

    int factType = AIIsCharacter(hTarget) ? AIFactTypeCharacter : AIFactTypeObject;
    int allyFact = FindTargetFact(*(int*)(pOther + aiWorkingMemoryOffset), factType, hTarget);
    if (!allyFact)
        return;

    int workingMemory = *(int*)(pAI + aiWorkingMemoryOffset);
    int fact = FindTargetFact(workingMemory, factType, hTarget);
    if (!fact)
    {
        fact = WorkingMemoryCreateWMFact(workingMemory, factType);
        if (!fact)
            return;

        int stimulusType = 0;
        int stimulusID = 0;
        WMFactGetStimulus(allyFact, &stimulusType, &stimulusID);
        WMFactSetTargetObject(fact, hTarget, 1.0f);
        WMFactSetStimulus(fact, stimulusType, stimulusID, 0.0f);
        WMFactSetPos(fact, allyFact + AIFactPosOffset, 1.0f);
        WMFactSetRadius(fact, 0.0f, 1.0f);
        WMFactSetFactFlags(fact, 0, 1.0f);
    }

    if (factType == AIFactTypeCharacter)
        TargetSelectTargetCharacter(thisPtr, pAI, fact);
    else
        TargetSelectTargetObject(thisPtr, pAI, fact);
}

// The save holds the class type of the current activity, 'm_apAIActivities' is sorted by priority
static void __cdecl AISquadLoadActivity(int squad, int activityType)
{
    int curActivity = 0;

    for (int i = 0; i < 5; i++)
    {
        int activity = *(int*)(squad + 0x170 + i * 0x4); // 'm_apAIActivities'

        // 'CAIActivityAbstract::GetActivityClassType'
        if (reinterpret_cast<int(__thiscall*)(int)>(*(DWORD*)(*(DWORD*)activity + 0x8))(activity) == activityType)
        {
            curActivity = activity;
            break;
        }
    }

    *(int*)(squad + 0x16C) = curActivity; // 'm_pCurActivity'
}

// Replaces 'm_pCurActivity = m_apAIActivities[eCurrentActivityID]' in 'CAISquad::Load', eax = class type and edi = squad
static __declspec(naked) void AISquadLoadActivity_Hook()
{
    __asm
    {
        push eax
        push edi
        call AISquadLoadActivity
        add esp, 8
        ret
    }
}

static void ApplyAIFixesServerPatch()
{
    if (!AIFixes || g_State.CurrentFEARGame == FEARMP) return;

    DWORD addr_AllyDisturbanceValidatePreconditions = ScanModuleSignature(g_State.GameServer, "53 8B 5C 24 08 85 DB 74 58 8B 8B ?? ?? 00 00 56 E8 ?? ?? ?? ?? 8B F0 85 F6 74 45 8B CE E8 ?? ?? ?? ?? 50 E8 ?? ?? ?? ?? 83 C4 04 84 C0 74 31 57 8B 3D ?? ?? ?? ?? 8B CE 83 C7 ?? E8 ?? ?? ?? ?? 50 FF 17 8B 80 ?? ?? 00 00 8B 8B ?? ?? 00 00 83 C4 04 50 51 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 5F 5E 32 C0 5B C2 04 00", "AllyDisturbanceValidatePreconditions");
    DWORD addr_AllyDisturbanceActivate = ScanModuleSignature(g_State.GameServer, "56 8B 74 24 08 56 E8 ?? ?? ?? ?? 85 F6 74 58 8B 8E ?? ?? 00 00 57 E8", "AllyDisturbanceActivate");
    DWORD addr_DamagerTargetFact = ScanModuleSignature(g_State.GameServer, "E8 ?? ?? ?? ?? 83 C4 04 F6 D8 68 00 00 80 3F 8D 4C 24 24 1B C0 83 E0 FA 83 C0 07 8B F0 56 89 74 24 20 E8 ?? ?? ?? ?? 68 00 00 80 3F 55 8D 4C 24 28 E8 ?? ?? ?? ?? 8B 8B ?? ?? 00 00 8D 54 24 20 52 E8 ?? ?? ?? ?? 85 C0 75 73 8B 8B ?? ?? 00 00 56 E8 ?? ?? ?? ?? 8B F0 68 00 00 80 3F 55 8B CE E8 ?? ?? ?? ?? 8D 44 24 1C 50 8D 4C 24 18 51 8B CF E8 ?? ?? ?? ?? 8B 54 24 1C 8B 44 24 14 6A 00 52 50 8B CE E8 ?? ?? ?? ?? 68 00 00 80 3F 8B CF E8 ?? ?? ?? ?? 50 8B CE E8 ?? ?? ?? ?? 68 00 00 80 3F 6A 00 8B CE E8 ?? ?? ?? ?? 68 00 00 80 3F 6A 00 8B CE E8 ?? ?? ?? ?? 8B 74 24 18 83 FE 01 8B 4C 24 10 5D 57 53 75 07 E8 ?? ?? ?? ?? EB 05 E8", "DamagerTargetFact");
    DWORD addr_TargetSelectTargetObject = ScanModuleSignature(g_State.GameServer, "56 8B 74 24 08 85 F6 0F 84 93 00 00 00 53 8B 5C 24 10 85 DB 0F 84 85 00 00 00 57 8B CB E8 ?? ?? ?? ?? 8B F8 8D 44 24 14 50 8D 4C 24 14 51 8B CB E8 ?? ?? ?? ?? 8B 96 ?? ?? 00 00 C7 82 ?? ?? 00 00 40 00 00 00 8B 86 ?? ?? 00 00 8B 4C 24 10 89 88 ?? ?? 00 00 8B 96 ?? ?? 00 00 8B 44 24 14 89 82 ?? ?? 00 00 8B 0D ?? ?? ?? ?? 8B 11 8B 9E ?? ?? 00 00 FF 92 ?? ?? 00 00 DD 9B ?? ?? 00 00 8B B6 ?? ?? 00 00 8B 46 ?? 83 C6 ?? 3B F8", "TargetSelectTargetObject");
    DWORD addr_AISquadLoadActivity = ScanModuleSignature(g_State.GameServer, "83 F8 FF 75 0C C7 87 6C 01 00 00 00 00 00 00 EB 0D 8B 84 87 70 01 00 00 89 87 6C 01 00 00", "AISquadLoadActivity");

    if (addr_AllyDisturbanceValidatePreconditions == 0 ||
        addr_AllyDisturbanceActivate == 0 ||
        addr_DamagerTargetFact == 0 ||
        addr_TargetSelectTargetObject == 0 ||
        addr_AISquadLoadActivity == 0)
        return;

    aiWorkingMemoryOffset = MemoryHelper::ReadMemory<int>(addr_AllyDisturbanceValidatePreconditions + 0xB);
    aiLTServerAddr = MemoryHelper::ReadMemory<DWORD>(addr_AllyDisturbanceValidatePreconditions + 0x32);
    aiHandleToObjectOffset = MemoryHelper::ReadMemory<uint8_t>(addr_AllyDisturbanceValidatePreconditions + 0x3A);
    aiAlignmentOffset = MemoryHelper::ReadMemory<int>(addr_AllyDisturbanceValidatePreconditions + 0x45);
    aiCharacterDBAddr = MemoryHelper::ReadMemory<DWORD>(addr_AllyDisturbanceValidatePreconditions + 0x56);
    aiBlackBoardOffset = MemoryHelper::ReadMemory<int>(addr_TargetSelectTargetObject + 0x37);
    aiBBTargetTypeOffset = MemoryHelper::ReadMemory<int>(addr_TargetSelectTargetObject + 0x3D);
    aiBBTargetObjectOffset = MemoryHelper::ReadMemory<uint8_t>(addr_TargetSelectTargetObject + 0x87);

    WorkingMemoryFindFactDisturbanceMax = reinterpret_cast<decltype(WorkingMemoryFindFactDisturbanceMax)>(MemoryHelper::ResolveRelativeAddress(addr_AllyDisturbanceValidatePreconditions, 0x11));
    AIIsAI = reinterpret_cast<decltype(AIIsAI)>(MemoryHelper::ResolveRelativeAddress(addr_AllyDisturbanceValidatePreconditions, 0x24));
    CharacterDBGetStance = reinterpret_cast<decltype(CharacterDBGetStance)>(MemoryHelper::ResolveRelativeAddress(addr_AllyDisturbanceValidatePreconditions, 0x5B));
    TargetSelectAbstractActivate = reinterpret_cast<decltype(TargetSelectAbstractActivate)>(MemoryHelper::ResolveRelativeAddress(addr_AllyDisturbanceActivate, 0x7));
    AIIsCharacter = reinterpret_cast<decltype(AIIsCharacter)>(MemoryHelper::ResolveRelativeAddress(addr_DamagerTargetFact, 0x1));
    WMFactSetTargetObject = reinterpret_cast<decltype(WMFactSetTargetObject)>(MemoryHelper::ResolveRelativeAddress(addr_DamagerTargetFact, 0x32));
    WorkingMemoryCreateWMFact = reinterpret_cast<decltype(WorkingMemoryCreateWMFact)>(MemoryHelper::ResolveRelativeAddress(addr_DamagerTargetFact, 0x52));
    WMFactGetStimulus = reinterpret_cast<decltype(WMFactGetStimulus)>(MemoryHelper::ResolveRelativeAddress(addr_DamagerTargetFact, 0x72));
    WMFactSetStimulus = reinterpret_cast<decltype(WMFactSetStimulus)>(MemoryHelper::ResolveRelativeAddress(addr_DamagerTargetFact, 0x85));
    WMFactSetPos = reinterpret_cast<decltype(WMFactSetPos)>(MemoryHelper::ResolveRelativeAddress(addr_DamagerTargetFact, 0x99));
    WMFactSetRadius = reinterpret_cast<decltype(WMFactSetRadius)>(MemoryHelper::ResolveRelativeAddress(addr_DamagerTargetFact, 0xA7));
    WMFactSetFactFlags = reinterpret_cast<decltype(WMFactSetFactFlags)>(MemoryHelper::ResolveRelativeAddress(addr_DamagerTargetFact, 0xB5));
    TargetSelectTargetCharacter = reinterpret_cast<decltype(TargetSelectTargetCharacter)>(MemoryHelper::ResolveRelativeAddress(addr_DamagerTargetFact, 0xCA));
    TargetSelectTargetObject = reinterpret_cast<decltype(TargetSelectTargetObject)>(addr_TargetSelectTargetObject);

    MemoryHelper::MakeJMP(addr_AllyDisturbanceValidatePreconditions, reinterpret_cast<uintptr_t>(&AllyDisturbanceValidatePreconditions_Hook));
    MemoryHelper::MakeJMP(addr_AllyDisturbanceActivate, reinterpret_cast<uintptr_t>(&AllyDisturbanceActivate_Hook));
    MemoryHelper::MakeCALL(addr_AISquadLoadActivity + 0x11, reinterpret_cast<uintptr_t>(&AISquadLoadActivity_Hook));
    MemoryHelper::MakeNOP(addr_AISquadLoadActivity + 0x16, 8);
}
