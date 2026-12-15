#pragma once

#include "../../Globals.cpp"
#include "../../Engine/Console/EngineInterfaces.cpp"
#include "WeaponCameraMath.hpp"

// ===================================================
// UnifyWeaponCameraPosition & weapon camera smoothing
// ===================================================

// Corrects the camera socket position read by CPlayerCamera::GetTargetSocketPosRot, before the game's own offsets
// The Torso node gets the same correction in CPlayerMgr::HeadBobNodeControl, so the arms and weapon move with it
namespace WeaponCamera
{
    using namespace WeaponCameraMath;
    using EngineInterface::CallOffset;
    using EngineInterface::Model_GetNode;
    using EngineInterface::Model_GetNodeTransform;
    using EngineInterface::Database_GetRecordName;

    // LTTransform
    struct Transform
    {
        Vec3 position;
        Quat rotation;
        float scale = 1.0f;
    };
    static_assert(sizeof(Transform) == 32, "LTTransform layout");

    // ILTModel
    constexpr DWORD Model_GetSocket = 0x04;
    constexpr DWORD Model_GetSocketTransform = 0x08;

    // Members read by GetTargetSocketPosRot, checked by its signature
    constexpr DWORD PlayerMgr_PlayerState = 0x30;
    constexpr DWORD PlayerCamera_Object = 0x0C;
    constexpr DWORD PlayerCamera_Target = 0xE8;
    constexpr DWORD PlayerCamera_Mode = 0x114;
    constexpr int PlayerState_Alive = 1;
    constexpr int CameraMode_Follow = 5;

    // trans_cam, then the bones of WeaponCameraMath::CameraBone
    constexpr int Node_Count = 1 + kBoneCount;
    constexpr const char* kNodeNames[Node_Count] = { "trans_cam", "Pelvis_cam", "Torso_cam", "Upper_torso_cam", "Neck_cam" };
    constexpr const char* kCameraSocket = "Camera";

    // See WeaponCameraMath::AimTurn
    constexpr const char* kAimerNodeNames[2] = { "aimer", "null2" };

    // CPlayerBodyMgr::UpdateAimTracking
    constexpr float kAimDistance = 10000.0f;

    // LTRigidTransform
    struct RigidTransform
    {
        Vec3 position;
        Quat rotation;
    };

    // NodeControlData, the node transform is in model space
    struct NodeControlData
    {
        const Transform* modelTransform;
        const RigidTransform* parentTransform;
        const RigidTransform* fromParentTransform;
        RigidTransform* nodeTransform;
    };

    static void(__thiscall* GetTargetSocketPosRot)(DWORD, float*, float*, int) = nullptr;
    static void(__thiscall* HandleWeaponChanged)(DWORD, DWORD, DWORD, bool) = nullptr;
    static void(__cdecl* HeadBobNodeControl)(const NodeControlData&, void*) = nullptr;

    // Read from GetTargetSocketPosRot
    static DWORD* pPlayerMgr = nullptr;
    static DWORD* pModelLT = nullptr;
    static DWORD* pLTBase = nullptr;
    static DWORD baseGetObjectPos = 0;  // ILTBase (ILTCSBase in FEAR) vtable offsets
    static DWORD baseGetObjectRotation = 0;
    static int cameraDescRotation = -1;
    static int cameraDescRotationAim = -1;

    // Read from HandleWeaponChanged
    static DWORD* pLTDatabase = nullptr;

    // Arsenal/Weapons records
    struct WeaponPoseName
    {
        const char* name;
        int pose;
    };

    constexpr WeaponPoseName kWeaponPoses[] =
    {
        { "Shotgun",                 kPoseShotgun },
        { "ChainLightningGun",       kPoseShotgun },  // XP2
        { "Submachinegun",           kPoseSMG },
        { "Minigun",                 kPoseSMG },      // XP, XP2
        { "LaserCarbine",            kPoseLaser },    // XP, XP2
        { "Cannon",                  kPoseCannon },
        { "Missile Launcher",        kPoseCannon },
        { "Plasma weapon",           kPoseCannon },
        { "GrenadeLauncher",         kPoseCannon },   // XP2

        // Thrown with the hands of the current weapon (IsGrenade)
        { "Frag Grenade",            kPoseKeep },
        { "Proximity",               kPoseKeep },
        { "Remote Charge",           kPoseKeep },
        { "DeployableTurretGrenade", kPoseKeep },     // XP, XP2
        { "DeployableTurret_NCE",    kPoseKeep },     // XP2
        { "Proximity_NCBoss",        kPoseKeep },     // XP2
    };

    static Tracker tracker;
    static Vec3 cameraOffset;  // world space
    static DWORD trackedBody = 0;
    static bool hasHandles = false;
    static bool handlesFailed = false;
    static DWORD cameraSocket = 0;
    static DWORD nodes[Node_Count] = {};
    static DWORD aimerNodes[2] = {};
    static bool hasAimerNodes = false;

    static void ShowPatchError(const char* detail)
    {
        if (!ShowErrors) return;

        char message[128];
        sprintf_s(message, "Error: Unexpected game code for patch: WeaponCamera (%s)", detail);
        MessageBoxA(NULL, message, "EchoPatch", MB_ICONERROR);
    }

    struct ExpectedCode
    {
        DWORD offset;
        uint8_t bytes[3];
        int count;
        const char* name;
    };

    static bool HasCode(DWORD function, const ExpectedCode& code)
    {
        for (int i = 0; i < code.count; i++)
        {
            if (MemoryHelper::ReadMemory<uint8_t>(function + code.offset + i) != code.bytes[i])
                return false;
        }

        return true;
    }

    // GetTargetSocketPosRot, FEAR's is 3 bytes shorter from +0x3D and calls GetObjectPos and GetObjectRotation through
    // an ILTCSBase
    enum Code { Code_PlayerMgr, Code_ModelLT, Code_GetSocket, Code_GetSocketTransform, Code_CameraRotation, Code_CameraRotationAim,
        Code_LTBase, Code_GetObjectPos, Code_GetObjectRotation, Code_Count };

    constexpr ExpectedCode kLayouts[][Code_Count] =
    {
        // XP, XP2
        {
            { 0x003, { 0xA1 },             1, "g_pPlayerMgr" },
            { 0x04D, { 0x8B, 0x0D },       2, "g_pModelLT" },
            { 0x092, { 0xFF, 0x52, 0x04 }, 3, "GetSocket" },
            { 0x0D4, { 0xFF, 0x52, 0x08 }, 3, "GetSocketTransform" },
            { 0x0F9, { 0x83, 0xF8 },       2, "kAD_CAM_Rotation" },
            { 0x101, { 0x83, 0xF8 },       2, "kAD_CAM_RotationAim" },
            { 0x234, { 0x8B, 0x0D },       2, "g_pLTBase" },
            { 0x23E, { 0xFF, 0x52 },       2, "GetObjectPos" },
            { 0x24F, { 0xFF, 0x52 },       2, "GetObjectRotation" },
        },
        // FEAR
        {
            { 0x003, { 0xA1 },             1, "g_pPlayerMgr" },
            { 0x04A, { 0x8B, 0x0D },       2, "g_pModelLT" },
            { 0x08F, { 0xFF, 0x52, 0x04 }, 3, "GetSocket" },
            { 0x0D1, { 0xFF, 0x52, 0x08 }, 3, "GetSocketTransform" },
            { 0x0F6, { 0x83, 0xF8 },       2, "kAD_CAM_Rotation" },
            { 0x0FE, { 0x83, 0xF8 },       2, "kAD_CAM_RotationAim" },
            { 0x231, { 0x8B, 0x0D },       2, "g_pLTBase" },
            { 0x23B, { 0xFF, 0x52 },       2, "GetObjectPos" },
            { 0x24C, { 0xFF, 0x52 },       2, "GetObjectRotation" },
        },
    };

    // HandleWeaponChanged: cMsg.WriteDatabaseRecord(g_pLTDatabase, hWeapon)
    constexpr ExpectedCode kExpectedWeaponCode[] =
    {
        { 0x05F, { 0x8B, 0x0D },       2, "g_pLTDatabase" },
        { 0x06B, { 0xFF, 0x52, 0x54 }, 3, "WriteDatabaseRecord" },
    };

    static bool Init(DWORD addr_GetTargetSocketPosRot, DWORD addr_HandleWeaponChanged)
    {
        const DWORD f = addr_GetTargetSocketPosRot;

        for (const ExpectedCode& code : kExpectedWeaponCode)
        {
            if (!HasCode(addr_HandleWeaponChanged, code))
            {
                ShowPatchError(code.name);
                return false;
            }
        }

        const ExpectedCode* code = nullptr;
        const char* mismatch = "GetTargetSocketPosRot";
        for (const auto& layout : kLayouts)
        {
            bool matches = true;
            for (const ExpectedCode& expected : layout)
            {
                if (!HasCode(f, expected))
                {
                    // Reported for the expansions' layout
                    if (&layout == &kLayouts[0])
                        mismatch = expected.name;
                    matches = false;
                    break;
                }
            }

            if (matches)
            {
                code = layout;
                break;
            }
        }

        if (!code)
        {
            ShowPatchError(mismatch);
            return false;
        }

        pPlayerMgr = reinterpret_cast<DWORD*>(MemoryHelper::ReadMemory<DWORD>(f + code[Code_PlayerMgr].offset + 1));
        pModelLT = reinterpret_cast<DWORD*>(MemoryHelper::ReadMemory<DWORD>(f + code[Code_ModelLT].offset + 2));
        pLTBase = reinterpret_cast<DWORD*>(MemoryHelper::ReadMemory<DWORD>(f + code[Code_LTBase].offset + 2));
        baseGetObjectPos = MemoryHelper::ReadMemory<uint8_t>(f + code[Code_GetObjectPos].offset + 2);
        baseGetObjectRotation = MemoryHelper::ReadMemory<uint8_t>(f + code[Code_GetObjectRotation].offset + 2);
        cameraDescRotation = MemoryHelper::ReadMemory<uint8_t>(f + code[Code_CameraRotation].offset + 2);
        cameraDescRotationAim = MemoryHelper::ReadMemory<uint8_t>(f + code[Code_CameraRotationAim].offset + 2);
        pLTDatabase = reinterpret_cast<DWORD*>(MemoryHelper::ReadMemory<DWORD>(addr_HandleWeaponChanged + 0x061));

        return true;
    }

    static void OnWeaponChanged(DWORD hWeapon)
    {
        DWORD database = pLTDatabase ? *pLTDatabase : 0;
        const char* name = (database && hWeapon) ? CallOffset<const char*>(database, Database_GetRecordName, hWeapon) : nullptr;

        int pose = kPoseStandard;
        if (name)
        {
            for (const WeaponPoseName& weapon : kWeaponPoses)
            {
                if (_stricmp(name, weapon.name) == 0)
                {
                    pose = weapon.pose;
                    break;
                }
            }
        }

        tracker.OnWeaponChanged(CustomFOVView::GetTime(), pose);
    }

    // First person camera on the living player's body, not driven by a scripted animation
    static DWORD GetTrackedBody(DWORD playerCamera, int eCameraDesc)
    {
        DWORD playerMgr = *pPlayerMgr;
        if (!playerMgr || !*pModelLT || !*pLTBase)
            return 0;

        if (*reinterpret_cast<int*>(playerMgr + PlayerMgr_PlayerState) != PlayerState_Alive)
            return 0;

        if (*reinterpret_cast<int*>(playerCamera + PlayerCamera_Mode) == CameraMode_Follow)
            return 0;

        if (eCameraDesc == cameraDescRotation || eCameraDesc == cameraDescRotationAim)
            return 0;

        return *reinterpret_cast<DWORD*>(playerCamera + PlayerCamera_Target);
    }

    static bool ResolveHandles(DWORD modelLT, DWORD body)
    {
        if (CallOffset<int>(modelLT, Model_GetSocket, body, kCameraSocket, &cameraSocket) != 0)
            return false;

        for (int i = 0; i < Node_Count; i++)
        {
            if (CallOffset<int>(modelLT, Model_GetNode, body, kNodeNames[i], &nodes[i]) != 0)
                return false;
        }

        // Without them the turn of the aim tracker is left as it is
        hasAimerNodes = true;
        for (int i = 0; i < 2; i++)
            hasAimerNodes = hasAimerNodes && CallOffset<int>(modelLT, Model_GetNode, body, kAimerNodeNames[i], &aimerNodes[i]) == 0;

        return true;
    }

    static bool ReadPose(DWORD modelLT, DWORD ltBase, DWORD body, Pose& pose)
    {
        Transform socket;
        if (CallOffset<int>(modelLT, Model_GetSocketTransform, body, cameraSocket, &socket, true) != 0)
            return false;

        Transform node[Node_Count];
        for (int i = 0; i < Node_Count; i++)
        {
            if (CallOffset<int>(modelLT, Model_GetNodeTransform, body, nodes[i], &node[i], true) != 0)
                return false;
        }

        if (CallOffset<int>(ltBase, baseGetObjectPos, body, &pose.bodyPosition) != 0 ||
            CallOffset<int>(ltBase, baseGetObjectRotation, body, &pose.bodyRotation) != 0)
            return false;

        pose.socket = socket.position;
        pose.transRotation = node[0].rotation;
        for (int i = 0; i < kBoneCount; i++)
            pose.bones[i] = { node[1 + i].position, node[1 + i].rotation };

        Transform aimer[2];
        pose.hasAimer = hasAimerNodes;
        for (int i = 0; i < 2 && pose.hasAimer; i++)
            pose.hasAimer = CallOffset<int>(modelLT, Model_GetNodeTransform, body, aimerNodes[i], &aimer[i], true) == 0;

        pose.aimer = { aimer[0].position, aimer[0].rotation };
        pose.aimerParent = { aimer[1].position, aimer[1].rotation };
        return true;
    }

    // The point the aim tracker aimed at this frame, from the camera of the last one
    static bool ReadAimTarget(DWORD ltBase, DWORD playerCamera, Vec3& target)
    {
        DWORD hCamera = *reinterpret_cast<DWORD*>(playerCamera + PlayerCamera_Object);
        Vec3 position;
        Quat rotation;
        if (!hCamera || CallOffset<int>(ltBase, baseGetObjectPos, hCamera, &position) != 0 ||
            CallOffset<int>(ltBase, baseGetObjectRotation, hCamera, &rotation) != 0)
            return false;

        target = position + rotation.Rotate({ 0.0f, 0.0f, kAimDistance });
        return true;
    }

    // Offset to add to the camera socket position this frame
    static bool GetOffset(DWORD playerCamera, int eCameraDesc, Vec3& offset)
    {
        DWORD body = GetTrackedBody(playerCamera, eCameraDesc);
        if (!body)
        {
            tracker.Interrupt();
            return false;
        }

        // New level, loaded save or other body: look up the bones again, the weapon stays known
        if (body != trackedBody)
        {
            trackedBody = body;
            hasHandles = false;
            handlesFailed = false;
            tracker.Interrupt();
        }

        DWORD modelLT = *pModelLT;
        DWORD ltBase = *pLTBase;

        if (!hasHandles)
        {
            // Custom models without the camera bones
            if (handlesFailed || !ResolveHandles(modelLT, body))
            {
                handlesFailed = true;
                return false;
            }

            hasHandles = true;
        }

        Pose pose;
        if (!ReadPose(modelLT, ltBase, body, pose))
        {
            tracker.Interrupt();
            return false;
        }
        pose.hasAimer = pose.hasAimer && ReadAimTarget(ltBase, playerCamera, pose.aimTarget);

        // Without a weapon in hand the body's poses aren't a weapon's
        offset = tracker.Update(pose, CustomFOVView::GetTime(), UnifyWeaponCameraPosition && CustomFOVView::IsWeaponInHand());

        return true;
    }

    static void __fastcall GetTargetSocketPosRot_Hook(DWORD thisPtr, int, float* vPos, float* rRot, int eCameraDesc)
    {
        GetTargetSocketPosRot(thisPtr, vPos, rRot, eCameraDesc);

        Vec3 offset;
        if (!GetOffset(thisPtr, eCameraDesc, offset))
            offset = Vec3();

        vPos[0] += offset.x;
        vPos[1] += offset.y;
        vPos[2] += offset.z;
        cameraOffset = offset;
    }

    // Torso of the player body, in model space
    static void __cdecl HeadBobNodeControl_Hook(const NodeControlData& data, void* playerMgr)
    {
        HeadBobNodeControl(data, playerMgr);

        const Transform& model = *data.modelTransform;
        if (model.scale != 0.0f)
        {
            Vec3& position = data.nodeTransform->position;
            position = position + model.rotation.Conjugate().Rotate(cameraOffset) * (1.0f / model.scale);
        }
    }

    static void __fastcall HandleWeaponChanged_Hook(DWORD thisPtr, int, DWORD hWeapon, DWORD hAmmo, bool bImmediateSwitch)
    {
        OnWeaponChanged(hWeapon);
        HandleWeaponChanged(thisPtr, hWeapon, hAmmo, bImmediateSwitch);
    }

    static void Apply()
    {
        DWORD addr_GetTargetSocketPosRot = ScanModuleSignature(g_State.GameClient, "83 EC 40 A1 ?? ?? ?? ?? 56 57 8B F9 C7 44 24 08 FF FF FF FF 83 78 30 01 75 0A 8B B7 E8 00 00 00 85 F6 75 ?? 83 BF 14 01 00 00 05", "WeaponCamera_GetTargetSocketPosRot");
        DWORD addr_HandleWeaponChanged = ScanModuleSignature(g_State.GameClient, "51 53 56 57 8B F9 E8 ?? ?? ?? ?? 8B C8 E8 ?? ?? ?? ?? 33 DB 88 5F ?? 8B 0D ?? ?? ?? ?? 8B 01 68 00 00 01 00 FF 50 10", "WeaponCamera_HandleWeaponChanged");
        DWORD addr_InitHeadBobNodeControl = ScanModuleSignature(g_State.GameClient, "51 56 57 8B F1 E8 ?? ?? ?? ?? 8B 78 10 85 FF 74 49 8B 0D", "WeaponCamera_InitHeadBobNodeControl");

        if (addr_GetTargetSocketPosRot == 0 || addr_HandleWeaponChanged == 0 || addr_InitHeadBobNodeControl == 0)
            return;

        // AddNodeControlFn(hBody, hTorso, HeadBobNodeControl, this): push of the function at +0x40
        if (MemoryHelper::ReadMemory<uint8_t>(addr_InitHeadBobNodeControl + 0x40) != 0x68)
        {
            ShowPatchError("HeadBobNodeControl");
            return;
        }
        DWORD addr_HeadBobNodeControl = MemoryHelper::ReadMemory<DWORD>(addr_InitHeadBobNodeControl + 0x41);

        if (!Init(addr_GetTargetSocketPosRot, addr_HandleWeaponChanged)) return;

        HookHelper::ApplyHook((void*)addr_GetTargetSocketPosRot, &GetTargetSocketPosRot_Hook, (LPVOID*)&GetTargetSocketPosRot);
        HookHelper::ApplyHook((void*)addr_HandleWeaponChanged, &HandleWeaponChanged_Hook, (LPVOID*)&HandleWeaponChanged);
        HookHelper::ApplyHook((void*)addr_HeadBobNodeControl, &HeadBobNodeControl_Hook, (LPVOID*)&HeadBobNodeControl);
    }
}

static void ApplyWeaponCameraClientPatch()
{
    WeaponCamera::Apply();
}
