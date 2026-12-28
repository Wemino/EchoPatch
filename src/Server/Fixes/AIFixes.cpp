#pragma once

#include "../../Globals.cpp"
#include "../../Core/EngineInterface.cpp"

// 'EnumAITargetType', 'ENUM_AIWMFACT_TYPE', 'EnumCharacterStance' and 'ENUM_AIFiringState'
static constexpr int AITargetTypeCharacter = 0x2;
static constexpr int AITargetTypeObject = 0x40;
static constexpr int AIFactTypeCharacter = 1;
static constexpr int AIFactTypeObject = 7;
static constexpr int AICharStanceLike = 1;
static constexpr int AIFiringStateThrowing = 5;

// CAIWMFact, same in every game
static constexpr int AIFactTypeOffset = 0x4;
static constexpr int AIFactTargetObjectOffset = 0x2C;
static constexpr int AIFactPosOffset = 0x68;
static constexpr int AIFactMaskOffset = 0xD0;
static constexpr int AIFactDeletedOffset = 0xE0;
static constexpr DWORD AIFactMaskTypeAndTarget = 0x12;

// 'm_lstWMFacts' of CAIWorkingMemory
static constexpr int AIWorkingMemoryFactsOffset = 0xC;

// CAINavMesh, same in every game
static constexpr int AINavMeshPolyCountOffset = 0x24;
static constexpr int AINavMeshPolysOffset = 0x28;
static constexpr int AINavMeshComponentCountOffset = 0x6C;
static constexpr int AINavMeshComponentsOffset = 0x70;
static constexpr int AINavMeshEdgeCountOffset = 0x7C;
static constexpr int AINavMeshEdgesOffset = 0x80;

// CAINavMeshPoly
static constexpr int AIPolySize = 0x48;
static constexpr int AIPolyComponentOffset = 0x8;
static constexpr int AIPolyMinOffset = 0x20;
static constexpr int AIPolyMaxOffset = 0x2C;
static constexpr int AIPolyEdgeCountOffset = 0x38;
static constexpr int AIPolyEdgeListOffset = 0x3C;

// CAINavMeshEdge
static constexpr int AIEdgeSize = 0x48;
static constexpr int AIEdgeTypeOffset = 0x4;
static constexpr int AIEdgeVert0Offset = 0x8;
static constexpr int AIEdgeVert1Offset = 0x18;
static constexpr int AIEdgeMidOffset = 0x28;
static constexpr int AIEdgePolyAOffset = 0x34;
static constexpr int AIEdgePolyBOffset = 0x38;
static constexpr int AIEdgeNormalOffset = 0x3C;
static constexpr int AIEdgeTypeBorder = 0;
static constexpr int AIEdgeTypeInner = 1;

// CAINavMeshComponent
static constexpr int AIComponentSize = 0x10;
static constexpr int AIComponentSensoryOffset = 0x4;

struct AINavMeshJoin
{
    int polyCount;
    int edgeCount;
    int movedEdge;
    int targetEdge;
    int portalEdge;
};

// Borders that touch or lie up to 10 units apart, the shorter one becomes the portal between both polygons
static constexpr AINavMeshJoin AINavMeshJoins[] =
{
    { 1326, 3150, 1793, 1534, 1793 }, // FEAR 'Facility_Upper'
    { 1988, 4611,  606,  716,  606 }, // FEAR 'Factory'
    { 1988, 4611,  796,  799,  796 },
    { 1058, 2413, 1789, 1911, 1911 }, // FEARXP 'Warehouse_01'
    {  941, 2096,  147,  164,  147 }, // FEARXP 'Subway_03'
    {  941, 2096,  155,  164,  155 },
    { 1288, 2950, 1622,  668, 1622 }  // FEARXP2 'W17_Escape'
};

static int aiNavMeshEdgeLists[_countof(AINavMeshJoins)][8] = {};

static int aiWorkingMemoryOffset = 0;
static int aiBlackBoardOffset = 0;
static int aiAlignmentOffset = 0;
static int aiBBTargetTypeOffset = 0;
static int aiBBTargetObjectOffset = 0;
static DWORD aiCharacterDBAddr = 0;
static int aiDestructibleFlagsOffset = 0;
static int aiFirstDeathUpdateOffset = 0;
static std::vector<int> aiLoadedDeathStimuli;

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
void(__thiscall* HHWeaponModelSetup)(int, int, int, const char*) = nullptr;
void(__thiscall* WeaponHideWeapon)(int, bool) = nullptr;
void(__thiscall* AINavMeshRuntimeSetup)(int, int, bool) = nullptr;
void(__thiscall* RegisterPersistentStimuli)(int) = nullptr;
void(__thiscall* AIStimulusRecordLoad)(int, int) = nullptr;
void(__thiscall* AIStimulusMgrInit)(int) = nullptr;
void(__thiscall* AIInsertStimulusRecord)(int, int) = nullptr;

// ===========================
// AIFixes
// ===========================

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

    int pOther = EngineInterface::HandleToObject(*(int*)(fact + AIFactTargetObjectOffset));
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

// Replaces 'CAIWeaponThrown::Deselect', an empty function
static void __fastcall AIWeaponThrownDeselect_Hook(int thisPtr, int, int pAI)
{
    *(int*)(thisPtr + 0x24) = 0; // 'm_eFiringState'

    int pWeapon = *(int*)(thisPtr + 0x4); // 'm_pWeapon'
    if (pWeapon)
        WeaponHideWeapon(pWeapon, true);
}

// Replaces 'CAIWeaponThrown::Update', the model of a thrown weapon is in 'LeftHandWeapon' and the game only loads 'RightHandWeapon'
static void __fastcall AIWeaponThrownUpdate_Hook(int thisPtr, int, int pAI)
{
    int* pFiringState = (int*)(thisPtr + 0x24); // 'm_eFiringState'
    bool* pIsHidden = (bool*)(thisPtr + 0x48); // 'm_bHidden'

    // 'CAIWeaponThrown::Fire' hides the weapon once it's thrown
    if (*pFiringState == AIFiringStateThrowing && *pIsHidden)
        return;

    *pFiringState = AIFiringStateThrowing;

    int pWeapon = *(int*)(thisPtr + 0x4); // 'm_pWeapon'
    if (!pWeapon)
        return;

    // 'm_bHidden' of CWeapon is set until the model is shown
    int hModel = *(int*)(pWeapon + 0x24); // 'm_hModelObject'
    if (hModel && *(bool*)(pWeapon + 0xC0))
        HHWeaponModelSetup(EngineInterface::HandleToObject(hModel), pWeapon, *(int*)(pWeapon + 0x50), "LeftHandWeapon");

    *pIsHidden = false;
}

static void __fastcall AIStimulusRecordLoad_Hook(int thisPtr, int, int pMsg)
{
    AIStimulusRecordLoad(thisPtr, pMsg);

    if (*(int*)(thisPtr + 0x8) == 0x2000 && *(int*)(thisPtr + 0x20) != 0) // 'kStim_DeathVisible' with a source
    {
        aiLoadedDeathStimuli.push_back(thisPtr);
    }
}

static void __fastcall AIStimulusMgrInit_Hook(int thisPtr, int)
{
    AIStimulusMgrInit(thisPtr);

    // The loaded stimuli are dropped, but a body only registers its own when it dies
    for (int stimulusRecord : aiLoadedDeathStimuli)
    {
        *(int*)(stimulusRecord + 0x4) = 0; // 'm_pStimulusRecordNext'
        *(double*)(stimulusRecord + 0x68) = 0.0; // 'm_fExpirationTime', 0 = never
        AIInsertStimulusRecord(thisPtr, stimulusRecord);
    }

    aiLoadedDeathStimuli.clear();
}

static void __fastcall RegisterPersistentStimuli_Hook(int thisPtr, int)
{
    bool isDead = (*(BYTE*)(thisPtr + aiDestructibleFlagsOffset) & 0x2) != 0; // 'kDFlagDead'

    // The first death update removes the stimulus of a living character
    if (isDead && !*(bool*)(thisPtr + aiFirstDeathUpdateOffset))
        return;

    RegisterPersistentStimuli(thisPtr);
}

static void MoveAINavMeshEdge(int polys, int edges, int movedEdge, int targetEdge)
{
    int edge = edges + movedEdge * AIEdgeSize;
    float* mid = (float*)(edge + AIEdgeMidOffset);
    float* normal = (float*)(edge + AIEdgeNormalOffset);
    float* targetMid = (float*)(edges + targetEdge * AIEdgeSize + AIEdgeMidOffset);

    float distance = (targetMid[0] - mid[0]) * normal[0] + (targetMid[2] - mid[2]) * normal[2];
    if (distance == 0.0f)
        return;

    float offsetX = normal[0] * distance;
    float offsetZ = normal[2] * distance;
    float oldVerts[2][2] =
    {
        { *(float*)(edge + AIEdgeVert0Offset), *(float*)(edge + AIEdgeVert0Offset + 0x8) },
        { *(float*)(edge + AIEdgeVert1Offset), *(float*)(edge + AIEdgeVert1Offset + 0x8) }
    };

    int poly = polys + *(int*)(edge + AIEdgePolyAOffset) * AIPolySize;
    float* polyMin = (float*)(poly + AIPolyMinOffset);
    float* polyMax = (float*)(poly + AIPolyMaxOffset);
    int* edgeList = *(int**)(poly + AIPolyEdgeListOffset);

    for (int i = 0; i < *(int*)(poly + AIPolyEdgeCountOffset); i++)
    {
        int polyEdge = edges + edgeList[i] * AIEdgeSize;
        float* verts[2] = { (float*)(polyEdge + AIEdgeVert0Offset), (float*)(polyEdge + AIEdgeVert1Offset) };
        bool moved = false;

        for (float* vert : verts)
        {
            if ((vert[0] != oldVerts[0][0] || vert[2] != oldVerts[0][1]) && (vert[0] != oldVerts[1][0] || vert[2] != oldVerts[1][1]))
                continue;

            vert[0] += offsetX;
            vert[2] += offsetZ;
            polyMin[0] = std::min(polyMin[0], vert[0]);
            polyMin[2] = std::min(polyMin[2], vert[2]);
            polyMax[0] = std::max(polyMax[0], vert[0]);
            polyMax[2] = std::max(polyMax[2], vert[2]);
            moved = true;
        }

        if (!moved)
            continue;

        mid = (float*)(polyEdge + AIEdgeMidOffset);
        mid[0] = (verts[0][0] + verts[1][0]) * 0.5f;
        mid[2] = (verts[0][2] + verts[1][2]) * 0.5f;

        normal = (float*)(polyEdge + AIEdgeNormalOffset);
        float normalX = verts[1][2] - verts[0][2];
        float normalZ = verts[0][0] - verts[1][0];
        float length = sqrtf(normalX * normalX + normalZ * normalZ);
        if (normalX * normal[0] + normalZ * normal[2] < 0.0f)
            length = -length;

        normal[0] = normalX / length;
        normal[2] = normalZ / length;
    }
}

static void __fastcall AINavMeshRuntimeSetup_Hook(int thisPtr, int, int pData, bool bDelete)
{
    AINavMeshRuntimeSetup(thisPtr, pData, bDelete);

    if (!*(bool*)thisPtr) // 'm_bNMInitialized'
        return;

    int polys = *(int*)(thisPtr + AINavMeshPolysOffset);
    int edges = *(int*)(thisPtr + AINavMeshEdgesOffset);

    for (int i = 0; i < _countof(AINavMeshJoins); i++)
    {
        const AINavMeshJoin& join = AINavMeshJoins[i];
        if (*(int*)(thisPtr + AINavMeshPolyCountOffset) != join.polyCount || *(int*)(thisPtr + AINavMeshEdgeCountOffset) != join.edgeCount)
            continue;

        // The data of the level is kept when its server restarts
        int portal = edges + join.portalEdge * AIEdgeSize;
        if (*(int*)(portal + AIEdgeTypeOffset) != AIEdgeTypeBorder)
            continue;

        MoveAINavMeshEdge(polys, edges, join.movedEdge, join.targetEdge);

        // The portal is already an edge of its own polygon, the other one gets it as an additional edge
        int border = edges + (join.portalEdge == join.movedEdge ? join.targetEdge : join.movedEdge) * AIEdgeSize;
        int polyB = *(int*)(border + AIEdgePolyAOffset);
        int poly = polys + polyB * AIPolySize;
        int edgeCount = *(int*)(poly + AIPolyEdgeCountOffset);

        memcpy(aiNavMeshEdgeLists[i], *(int**)(poly + AIPolyEdgeListOffset), edgeCount * sizeof(int));
        aiNavMeshEdgeLists[i][edgeCount] = join.portalEdge;
        *(int**)(poly + AIPolyEdgeListOffset) = aiNavMeshEdgeLists[i];
        *(int*)(poly + AIPolyEdgeCountOffset) = edgeCount + 1;

        *(int*)(portal + AIEdgeTypeOffset) = AIEdgeTypeInner;
        *(int*)(portal + AIEdgePolyBOffset) = polyB;

        // An AI loses a target it can't see in another sensory area
        int components = *(int*)(thisPtr + AINavMeshComponentsOffset);
        int polyA = polys + *(int*)(portal + AIEdgePolyAOffset) * AIPolySize;
        int sensoryA = *(int*)(components + *(int*)(polyA + AIPolyComponentOffset) * AIComponentSize + AIComponentSensoryOffset);
        int sensoryB = *(int*)(components + *(int*)(poly + AIPolyComponentOffset) * AIComponentSize + AIComponentSensoryOffset);

        for (int j = 0; j < *(int*)(thisPtr + AINavMeshComponentCountOffset); j++)
        {
            int* sensory = (int*)(components + j * AIComponentSize + AIComponentSensoryOffset);
            if (*sensory == sensoryB)
            {
                *sensory = sensoryA;
            }
        }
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
    DWORD addr_HHWeaponModelSetup = ScanModuleSignature(g_State.GameServer, "81 EC ?? ?? 00 00 53 55 56 57 33 FF 89 4C 24 14 8D 8C 24 18 01 00 00", "HHWeaponModelSetup");
    DWORD addr_AIWeaponThrown = ScanModuleSignature(g_State.GameServer, "C7 06 ?? ?? ?? ?? C6 46 48 00 C7 46 4C FF FF FF FF", "AIWeaponThrown");
    DWORD addr_AINavMeshRuntimeSetup = ScanModuleSignature(g_State.GameServer, "8B 44 24 04 85 C0 56 8B F1 0F 84 ?? ?? 00 00 80 3E 00 0F 85 ?? ?? 00 00 8B 4E 08", "AINavMeshRuntimeSetup");
    DWORD addr_AINodeLock = ScanModuleSignature(g_State.GameServer, "8D BE A0 00 00 00 74 0F 8B CF E8 ?? ?? ?? ?? 53 8B CF E8 ?? ?? ?? ?? 8B 46 3C 83 F8 FF", "AINodeLock");
    DWORD addr_RegisterPersistentStimuli = ScanModuleSignature(g_State.GameServer, "83 EC 74 56 8B F1 8B 86 ?? ?? 00 00 85 C0 74 27 8B 0D", "RegisterPersistentStimuli");
    DWORD addr_UpdateDead = ScanModuleSignature(g_State.GameServer, "81 EC 8C 00 00 00 56 8B F1 F6 86 ?? ?? 00 00 02 57", "UpdateDead");
    DWORD addr_AIStimulusMgrInit = ScanModuleSignature(g_State.GameServer, "8B 41 0C 33 D2 83 F8 01 89 51 04 89 51 08 77 05", "AIStimulusMgrInit");
    DWORD addr_AIStimulusMgrLoad = ScanModuleSignature(g_State.GameServer, "E8 ?? ?? ?? ?? 85 ED 75 05 89 7B 04 EB 03 89 7D 04 8B 47 20 85 C0 8B EF 75 09 8B 17 8B CF FF 52 04 EB 08 57 8B CB E8", "AIStimulusMgrLoad");
    DWORD addr_AIWeaponThrownFan = 0;

    if (g_State.CurrentFEARGame == FEARXP2)
        addr_AIWeaponThrownFan = ScanModuleSignature(g_State.GameServer, "C7 06 ?? ?? ?? ?? C7 46 50 00 00 00 00 8B 0D ?? ?? ?? ?? 68", "AIWeaponThrownFan");

    if (addr_AllyDisturbanceValidatePreconditions == 0 ||
        addr_AllyDisturbanceActivate == 0 ||
        addr_DamagerTargetFact == 0 ||
        addr_TargetSelectTargetObject == 0 ||
        addr_AISquadLoadActivity == 0 ||
        addr_HHWeaponModelSetup == 0 ||
        addr_AIWeaponThrown == 0 ||
        addr_AINavMeshRuntimeSetup == 0 ||
        addr_AINodeLock == 0 ||
        addr_RegisterPersistentStimuli == 0 ||
        addr_UpdateDead == 0 ||
        addr_AIStimulusMgrInit == 0 ||
        addr_AIStimulusMgrLoad == 0 ||
        (addr_AIWeaponThrownFan == 0 && g_State.CurrentFEARGame == FEARXP2))
        return;

    aiWorkingMemoryOffset = MemoryHelper::ReadMemory<int>(addr_AllyDisturbanceValidatePreconditions + 0xB);
    aiAlignmentOffset = MemoryHelper::ReadMemory<int>(addr_AllyDisturbanceValidatePreconditions + 0x45);
    aiCharacterDBAddr = MemoryHelper::ReadMemory<DWORD>(addr_AllyDisturbanceValidatePreconditions + 0x56);
    aiBlackBoardOffset = MemoryHelper::ReadMemory<int>(addr_TargetSelectTargetObject + 0x37);
    aiBBTargetTypeOffset = MemoryHelper::ReadMemory<int>(addr_TargetSelectTargetObject + 0x3D);
    aiBBTargetObjectOffset = MemoryHelper::ReadMemory<uint8_t>(addr_TargetSelectTargetObject + 0x87);
    aiDestructibleFlagsOffset = MemoryHelper::ReadMemory<int>(addr_UpdateDead + 0xB);
    aiFirstDeathUpdateOffset = MemoryHelper::ReadMemory<int>(addr_UpdateDead + 0xCB);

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
    HHWeaponModelSetup = reinterpret_cast<decltype(HHWeaponModelSetup)>(addr_HHWeaponModelSetup);
    WeaponHideWeapon = reinterpret_cast<decltype(WeaponHideWeapon)>(MemoryHelper::ResolveRelativeAddress(addr_HHWeaponModelSetup, 0x196));
    AIInsertStimulusRecord = reinterpret_cast<decltype(AIInsertStimulusRecord)>(MemoryHelper::ResolveRelativeAddress(addr_AIStimulusMgrLoad, 0x27));

    MemoryHelper::MakeJMP(addr_AllyDisturbanceValidatePreconditions, reinterpret_cast<uintptr_t>(&AllyDisturbanceValidatePreconditions_Hook));
    MemoryHelper::MakeJMP(addr_AllyDisturbanceActivate, reinterpret_cast<uintptr_t>(&AllyDisturbanceActivate_Hook));
    MemoryHelper::MakeCALL(addr_AISquadLoadActivity + 0x11, reinterpret_cast<uintptr_t>(&AISquadLoadActivity_Hook));
    MemoryHelper::MakeNOP(addr_AISquadLoadActivity + 0x16, 8);

    for (DWORD addr : { addr_AIWeaponThrown, addr_AIWeaponThrownFan })
    {
        if (addr == 0)
            continue;

        DWORD vtable = MemoryHelper::ReadMemory<DWORD>(addr + 0x2);
        MemoryHelper::WriteMemory<DWORD>(vtable + 0x20, (DWORD)&AIWeaponThrownDeselect_Hook);
        MemoryHelper::WriteMemory<DWORD>(vtable + 0x24, (DWORD)&AIWeaponThrownUpdate_Hook);
    }

    // Arriving at a node locks its cluster a second time, but leaving only unlocks it once
    MemoryHelper::WriteMemory<uint8_t>(addr_AINodeLock + 0x7, 0x2F);

    HookHelper::ApplyHookReplaceable((void*)MemoryHelper::ResolveRelativeAddress(addr_AIStimulusMgrLoad, 0x1), &AIStimulusRecordLoad_Hook, (LPVOID*)&AIStimulusRecordLoad);
    HookHelper::ApplyHookReplaceable((void*)addr_AIStimulusMgrInit, &AIStimulusMgrInit_Hook, (LPVOID*)&AIStimulusMgrInit);
    HookHelper::ApplyHookReplaceable((void*)addr_RegisterPersistentStimuli, &RegisterPersistentStimuli_Hook, (LPVOID*)&RegisterPersistentStimuli);
    HookHelper::ApplyHookReplaceable((void*)addr_AINavMeshRuntimeSetup, &AINavMeshRuntimeSetup_Hook, (LPVOID*)&AINavMeshRuntimeSetup);
}
