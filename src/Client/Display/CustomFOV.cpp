#pragma once

#include <cmath>
#include <cstring>
#include <algorithm>
#include "../../Globals.cpp"
#include "../../Addresses.cpp"
#include "../../Engine/Console/EngineInterfaces.cpp"

// ===========
// CustomFOV
// ===========

// Above 70, the arms and weapon are drawn as at 70, and nearer by the same factor so they keep their true size
// The rest of the body keeps its true size: the legs are hidden while crouched, and the head without a weapon in hand
namespace CustomFOVView
{
    constexpr float kDefaultFOV = 70.0f;
    constexpr float kDegreesToRadians = 3.14159265f / 180.0f;

    // ShadowVolume, ShadowVolumeDebug, DirectionalShadowVolume, DirectionalShadowVolumeDebug
    constexpr int kFirstShadowTechnique = 8;
    constexpr int kLastShadowTechnique = 11;

    // Normal turn of the replaced rigid shadow volume shaders (rigidshadowvolume_fxo.hpp)
    constexpr UINT kShadowNormalRegister = 80;
    constexpr float kShadowNormalIdentity[12] = { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f };

    // Body shadow easing after a weapon switch
    constexpr double kShadowEaseTime = 0.06;
    constexpr double kShadowEaseSettle = 0.3;

    // Render mesh: bone count and the model node of each bone
    constexpr DWORD Mesh_BoneCount = 0x17;
    constexpr DWORD Mesh_Bones = 0x18;

    // CClientWeapon: right and left hand weapon, silencer and scope objects
    constexpr DWORD kWeaponObjects[] = { 0x1C, 0x2C, 0x3C, 0xD4, 0xE4, 0xF4 };

    // CClientWeapon: 'm_bDisabled', set on ladders, underwater and when dead
    constexpr DWORD ClientWeapon_Disabled = 0x223;

    // CPlayerBodyMgr: body object. CPlayerMgr: player camera. CPlayerCamera: camera object. CBaseFX: parent object
    constexpr DWORD PlayerBodyMgr_Body = 0x10;
    constexpr DWORD PlayerMgr_Camera = 0x28;
    constexpr DWORD PlayerCamera_Object = 0x0C;
    constexpr DWORD BaseFX_Parent = 0x5C;

    // Bones drawn with the weapon
    constexpr const char* kArmNodes[] =
    {
        "Left_shoulder", "Left_armu", "Left_arml", "Left_hand",
        "L_Thumb0", "L_Thumb1", "L_Thumb2", "L_Index0", "L_Index1", "L_Index2", "L_Middle0", "L_Middle1", "L_Middle2",
        "L_Ring0", "L_Ring1", "L_Ring2", "L_Pinkie0", "L_Pinkie1", "L_Pinkie2",
        "Right_shoulder", "Right_armu", "Right_arml", "Right_hand",
        "R_Thumb0", "R_Thumb1", "R_Thumb2", "R_Index0", "R_Index1", "R_Index2", "R_Middle0", "R_Middle1", "R_Middle2",
        "R_Ring0", "R_Ring1", "R_Ring2", "R_Pinkie0", "R_Pinkie1", "R_Pinkie2",
    };

    // Hip height in model space, about 5 standing and -10.7 crouched
    constexpr float kCrouchedHipHeight = -10.6f;
    constexpr float kStandingHipHeight = -3.0f;

    constexpr const char* kLegNodes[2][3] =
    {
        { "Left_legu", "Left_legl", "Left_foot" },
        { "Right_legu", "Right_legl", "Right_foot" },
    };

    // Arm: the shoulders. LeftArm, RightArm: from the upper arm down
    enum BodyNode : uint8_t { Other, Arm, LeftLeg, RightLeg, LeftArm, RightArm, Head };

    enum class Part { None, Body, Weapon, Effect };

    using EngineInterface::Vector3;
    using EngineInterface::Rotation;

    // Engine
    static void(__thiscall* SetObjectTransforms)(void*, DWORD, int, void*, void*, BYTE*) = nullptr;
    static void(__stdcall* SetNodeTransforms)(DWORD, const BYTE*) = nullptr;
    static void(__thiscall* RenderListDraw)(void*, void*, void*, int, int, void*, void*) = nullptr;
    static void(__thiscall* CommitParameter)(void*) = nullptr;
    static float* clipData = nullptr;
    static void* clipParameter = nullptr;
    static float* boneData = nullptr;
    static void* boneParameter = nullptr;
    static int boneCount = 0;
    static DWORD viewEyeOffset = 0;

    // Game client
    static DWORD(__cdecl* GetPlayerBodyMgr)() = nullptr;
    static DWORD(__thiscall* GetCurrentClientWeapon)(DWORD) = nullptr;
    static bool(__thiscall* IsAnimPropLocked)(DWORD, int, int) = nullptr;
    static int slideKickGroup = 0;
    static int slideKickProp = 0;
    static void(__thiscall* EnumerateFXObjects)(DWORD, void(__cdecl*)(DWORD, DWORD, void*), void*) = nullptr;
    static void(__thiscall* GetBreachTransform)(DWORD, float*) = nullptr;
    static float*(__thiscall* CalcFirePos)(DWORD, float*, const float*, bool) = nullptr;
    static DWORD* clientWeaponMgr = nullptr;
    static DWORD* gameClientShell = nullptr;
    static DWORD simulationFXMgrOffset = 0;
    static DWORD* playerMgr = nullptr;
    static DWORD* renderCount = nullptr;
    static DWORD localFiredMember = 0;

    // Distance of the arms and weapon from the camera as drawn, 1 / scale looking level, kLookDownDepth looking down
    constexpr float kLookDownDepth = 0.4f;
    constexpr float kDepthLookStart = 0.09f;  // sin(5 deg) below level
    constexpr float kDepthLookFull = 0.5f;    // sin(30 deg) below level
    static float depthFactor = 1.0f;

    // Clip space change: x' = scale * x
    static float scale = 1.0f;
    static float mappedFOV = -1.0f;

    // On a ladder, the bottom of the view stays at most 80 degrees below level: 45 degrees down at FOV 70, 25 at 110
    constexpr float kLadderViewBottom = 80.0f;
    constexpr double kLadderLookEaseTime = 0.15;
    static double ladderLookTime = 0.0;

    // Objects of this frame
    static DWORD refreshedCount = 0xFFFFFFFF;
    static DWORD body = 0;
    static DWORD weapons[std::size(kWeaponObjects)] = {};
    static bool weaponInHand = false;
    static DWORD effects[64] = {};
    static int effectCount = 0;
    static Vector3 cameraPosition;
    static bool hasCamera = false;

    // Body bones by model node, and where the hidden parts are folded into (model space)
    static DWORD bodyNodesBody = 0;
    static BodyNode bodyNodes[256] = {};
    static DWORD hipNodes[2] = {};
    static Vector3 hips[2];
    static bool hasHips = false;
    static bool legsHidden = false;

    static DWORD upperArmNodes[2] = {};
    static Vector3 upperArms[2];
    static bool armsHidden = false;

    static DWORD headNode = 0xFFFFFFFF;
    static Vector3 headPosition;
    static bool headHidden = false;

    // Body shadow bones while easing, by model node
    static bool shadowEasing = false;
    static double easeStart = 0.0;
    static double easeEnd = 0.0;
    static double frameTime = 0.0;
    static double easedTimes[256] = {};
    static float easedBones[256][12] = {};

    // Technique of the render list being drawn
    static int technique = -1;

    // Bone change of the body or weapon being drawn
    struct PaletteChange
    {
        DWORD object = 0;
        bool body = false;
        bool shadow = false;
        bool scaled = false;
        double matrix[3][4] = {};
        float normalTurn[12] = {};  // inverse(A * transpose(A)), A the linear part of 'matrix'
    };
    static PaletteChange palette;

    static bool IsActive()
    {
        return CustomFOV > kDefaultFOV;
    }

    static double GetTime()
    {
        static LARGE_INTEGER frequency = {};
        if (frequency.QuadPart == 0)
            QueryPerformanceFrequency(&frequency);

        LARGE_INTEGER counter;
        QueryPerformanceCounter(&counter);
        return static_cast<double>(counter.QuadPart) / static_cast<double>(frequency.QuadPart);
    }

    // ---------------------
    // Clip space change
    // ---------------------

    // The FOV 70 framing is CustomFOV's view scaled about the screen center
    static void UpdateMapping()
    {
        mappedFOV = CustomFOV;
        scale = tanf(std::clamp(CustomFOV, 1.0f, 170.0f) * 0.5f * kDegreesToRadians) / tanf(kDefaultFOV * 0.5f * kDegreesToRadians);
    }

    // Scaled about the screen center, then nearer in depth looking down
    static void ChangeClip(double c[4][4])
    {
        for (int k = 0; k < 4; k++)
        {
            c[0][k] *= scale;
            c[1][k] *= scale;
        }

        // Scaled about the eye, at clip (0, 0, b, 0) as clip z = a * w + b in view space
        double length3 = c[3][0] * c[3][0] + c[3][1] * c[3][1] + c[3][2] * c[3][2];
        if (depthFactor != 1.0f && length3 > 0.0)
        {
            double a = (c[2][0] * c[3][0] + c[2][1] * c[3][1] + c[2][2] * c[3][2]) / length3;
            double b = c[2][3] - a * c[3][3];
            for (int r = 0; r < 4; r++)
                for (int k = 0; k < 4; k++)
                    c[r][k] *= depthFactor;
            c[2][3] += (1.0 - depthFactor) * b;
        }
    }

    static void ScaleClipRows(float* m)
    {
        double c[4][4];
        for (int i = 0; i < 16; i++)
            c[i / 4][i % 4] = m[i];

        ChangeClip(c);
        for (int i = 0; i < 16; i++)
            m[i] = static_cast<float>(c[i / 4][i % 4]);
    }

    static bool Invert(const double a[4][4], double out[4][4])
    {
        double m[4][8];
        for (int r = 0; r < 4; r++)
            for (int c = 0; c < 4; c++)
            {
                m[r][c] = a[r][c];
                m[r][c + 4] = r == c ? 1.0 : 0.0;
            }

        for (int c = 0; c < 4; c++)
        {
            int pivot = c;
            for (int r = c + 1; r < 4; r++)
                if (fabs(m[r][c]) > fabs(m[pivot][c]))
                    pivot = r;

            if (fabs(m[pivot][c]) < 1e-12)
                return false;

            std::swap(m[c], m[pivot]);
            for (int r = 0; r < 4; r++)
            {
                if (r == c)
                    continue;

                double f = m[r][c] / m[c][c];
                for (int k = 0; k < 8; k++)
                    m[r][k] -= f * m[c][k];
            }
        }

        for (int r = 0; r < 4; r++)
            for (int c = 0; c < 4; c++)
                out[r][c] = m[r][c + 4] / m[r][r];

        return true;
    }

    // The change in object space: inverse(clip) * change * clip
    static bool GetObjectSpaceChange(const float* clip, double out[3][4])
    {
        double c[4][4], cInv[4][4], changed[4][4];
        for (int r = 0; r < 4; r++)
            for (int k = 0; k < 4; k++)
                c[r][k] = clip[r * 4 + k];

        if (!Invert(c, cInv))
            return false;

        memcpy(changed, c, sizeof(c));
        ChangeClip(changed);

        // Its last row is (0, 0, 0, 1)
        for (int r = 0; r < 3; r++)
            for (int k = 0; k < 4; k++)
            {
                double sum = 0.0;
                for (int j = 0; j < 4; j++)
                    sum += cInv[r][j] * changed[j][k];
                out[r][k] = sum;
            }

        return true;
    }

    // A point of the weapon, moved to where it's drawn
    static bool GetCamera(Vector3& position, Rotation& rotation)
    {
        DWORD client = EngineInterface::GetClient();
        DWORD camera = (playerMgr && *playerMgr) ? *(DWORD*)(*playerMgr + PlayerMgr_Camera) : 0;
        DWORD hCamera = camera ? *(DWORD*)(camera + PlayerCamera_Object) : 0;
        if (!client || !hCamera)
            return false;

        EngineInterface::Call<int>(client, EngineInterface::Slot::GetObjectPos, hCamera, &position);
        EngineInterface::Call<int>(client, EngineInterface::Slot::GetObjectRotation, hCamera, &rotation);
        return true;
    }

    static void MapPoint(float* point)
    {
        Vector3 eye;
        Rotation rotation;
        if (!GetCamera(eye, rotation))
            return;

        Vector3 right = rotation.Right(), up = rotation.Up(), forward = rotation.Forward();
        Vector3 d = Vector3{ point[0], point[1], point[2] } - eye;
        Vector3 mapped = eye + right * (scale * d.Dot(right)) + up * (scale * d.Dot(up)) + forward * d.Dot(forward);
        point[0] = mapped.x;
        point[1] = mapped.y;
        point[2] = mapped.z;
    }

    // ---------------------
    // Objects
    // ---------------------

    static void __cdecl AddEffectObject(DWORD fx, DWORD hObject, void*)
    {
        DWORD parent = fx ? *(DWORD*)(fx + BaseFX_Parent) : 0;
        if (!hObject || !parent || effectCount >= (int)std::size(effects))
            return;

        for (DWORD weapon : weapons)
        {
            if (weapon && parent == weapon)
            {
                effects[effectCount++] = hObject;
                return;
            }
        }
    }

    static void UpdateBodyNodes()
    {
        bodyNodesBody = body;
        memset(bodyNodes, 0, sizeof(bodyNodes));
        hipNodes[0] = hipNodes[1] = 0xFFFFFFFF;
        upperArmNodes[0] = upperArmNodes[1] = 0xFFFFFFFF;
        headNode = 0xFFFFFFFF;

        DWORD client = EngineInterface::GetClient();
        DWORD model = client ? EngineInterface::Call<DWORD>(client, EngineInterface::Slot::GetModelLT) : 0;
        if (!model || !body)
            return;

        auto find = [&](const char* name, BodyNode kind) -> DWORD {
            DWORD node = 0xFFFFFFFF;
            if (EngineInterface::CallOffset<int>(model, EngineInterface::Model_GetNode, body, name, &node) != 0 || node >= std::size(bodyNodes))
                return 0xFFFFFFFF;
            bodyNodes[node] = kind;
            return node;
        };

        for (size_t i = 0; i < std::size(kArmNodes); i++)
        {
            // Each side starts with its shoulder then its upper arm
            size_t sideStart = i < std::size(kArmNodes) / 2 ? 0 : std::size(kArmNodes) / 2;
            int side = sideStart == 0 ? 0 : 1;
            BodyNode kind = i == sideStart ? BodyNode::Arm : side == 0 ? BodyNode::LeftArm : BodyNode::RightArm;
            DWORD node = find(kArmNodes[i], kind);
            if (i == sideStart + 1)
                upperArmNodes[side] = node;
        }

        for (int side = 0; side < 2; side++)
        {
            for (int i = 0; i < 3; i++)
            {
                DWORD node = find(kLegNodes[side][i], side == 0 ? BodyNode::LeftLeg : BodyNode::RightLeg);
                if (i == 0)
                    hipNodes[side] = node;
            }
        }

        headNode = find("Head", BodyNode::Head);
    }

    // A node of the body in model space
    static bool GetNodePosition(DWORD node, Vector3& position)
    {
        DWORD client = EngineInterface::GetClient();
        DWORD model = client ? EngineInterface::Call<DWORD>(client, EngineInterface::Slot::GetModelLT) : 0;
        float transform[8];  // LTTransform: position, rotation, scale
        if (!model || !body || node == 0xFFFFFFFF ||
            EngineInterface::CallOffset<int>(model, EngineInterface::Model_GetNodeTransform, body, node, transform, false) != 0)
            return false;

        position = Vector3{ transform[0], transform[1], transform[2] };
        return true;
    }

    static void UpdateHips(DWORD bodyMgr)
    {
        hasHips = GetNodePosition(hipNodes[0], hips[0]) && GetNodePosition(hipNodes[1], hips[1]);

        // Slide kicks keep the legs
        bool slideKick = bodyMgr && IsAnimPropLocked(bodyMgr, slideKickGroup, slideKickProp);
        float height = (hips[0].y + hips[1].y) * 0.5f;
        legsHidden = hasHips && !slideKick && height < (legsHidden ? kStandingHipHeight : kCrouchedHipHeight);
    }

    // Hidden with the weapon FixWeaponSwitchFlash hides, as they still hold the old weapon's pose
    static void UpdateUpperArms()
    {
        armsHidden = IsWeaponSwitchHidden() && GetNodePosition(upperArmNodes[0], upperArms[0]) && GetNodePosition(upperArmNodes[1], upperArms[1]);
    }

    // Without a weapon in hand above FOV 70, looking down shows the inside of the body
    static void UpdateLadderLook(float lookDown)
    {
        double now = GetTime();
        float step = static_cast<float>(1.0 - exp((ladderLookTime - now) / kLadderLookEaseTime));
        ladderLookTime = now;

        if (!IsActive() || weaponInHand)
        {
            ladderLookDown = 0.0f;
            return;
        }

        float target = (kLadderViewBottom - CustomFOV * 0.5f) * kDegreesToRadians;
        if (ladderLookDown == 0.0f)
            ladderLookDown = std::max(target, asinf(std::clamp(lookDown, -1.0f, 1.0f)));
        ladderLookDown += (target - ladderLookDown) * step;
    }

    // The ladder animations move the head off the camera
    static void UpdateHead()
    {
        headHidden = !weaponInHand && GetNodePosition(headNode, headPosition);
    }

    // The select animations start with no blend, so the body's shadow eases into the new pose
    static void UpdateShadowEasing()
    {
        frameTime = GetTime();
        bool wasEasing = shadowEasing;
        if (IsWeaponSwitchHidden())
            easeEnd = frameTime + kShadowEaseSettle;
        shadowEasing = frameTime < easeEnd;
        if (shadowEasing && !wasEasing)
            easeStart = frameTime;
    }

    // Once a frame
    static void EaseShadowBone(BYTE node, float* bone)
    {
        float* eased = easedBones[node];
        if (easedTimes[node] < easeStart)
            memcpy(eased, bone, sizeof(easedBones[0]));
        else if (easedTimes[node] < frameTime)
        {
            float step = static_cast<float>(1.0 - exp((easedTimes[node] - frameTime) / kShadowEaseTime));
            for (int k = 0; k < 12; k++)
                eased[k] += step * (bone[k] - eased[k]);
        }

        easedTimes[node] = frameTime;
        memcpy(bone, eased, sizeof(easedBones[0]));
    }

    static bool IsInHand(DWORD weapon)
    {
        return weapon && !*(bool*)(weapon + ClientWeapon_Disabled);
    }

    // Also used by WeaponCamera
    static bool IsWeaponInHand()
    {
        if (!clientWeaponMgr)
            return true;
        return *clientWeaponMgr && IsInHand(GetCurrentClientWeapon(*clientWeaponMgr));
    }

    // Once a frame
    static bool IsWithoutWeapon()
    {
        static DWORD checkedCount = 0xFFFFFFFF;
        static bool withoutWeapon = false;
        if (renderCount && *renderCount != checkedCount)
        {
            checkedCount = *renderCount;
            withoutWeapon = !IsWeaponInHand();
        }
        return withoutWeapon;
    }

    // Once per world render, after the game updated
    static void Refresh()
    {
        if (!renderCount || *renderCount == refreshedCount)
            return;
        refreshedCount = *renderCount;
        UpdateShadowEasing();

        // The engine console isn't ready when the GameClient patch applies
        if (CustomFOV != mappedFOV)
        {
            bool wasActive = mappedFOV > kDefaultFOV;
            UpdateMapping();
            if (IsActive() || wasActive)
                SetConsoleVariableFloat("NearZ", GetNearZ(kDefaultNearZ));
        }

        DWORD bodyMgr = GetPlayerBodyMgr();
        body = bodyMgr ? *(DWORD*)(bodyMgr + PlayerBodyMgr_Body) : 0;
        if (body != bodyNodesBody)
            UpdateBodyNodes();
        UpdateHips(bodyMgr);
        UpdateUpperArms();

        DWORD weapon = (clientWeaponMgr && *clientWeaponMgr) ? GetCurrentClientWeapon(*clientWeaponMgr) : 0;
        for (size_t i = 0; i < std::size(kWeaponObjects); i++)
            weapons[i] = weapon ? *(DWORD*)(weapon + kWeaponObjects[i]) : 0;
        weaponInHand = IsInHand(weapon);
        UpdateHead();
        if (weaponInHand != customFOVDrawsNearer && IsActive())
        {
            customFOVDrawsNearer = weaponInHand;
            SetConsoleVariableFloat("NearZ", GetNearZ(kDefaultNearZ));
        }

        effectCount = 0;
        if (gameClientShell && *gameClientShell && weapon)
            EnumerateFXObjects(*gameClientShell + simulationFXMgrOffset, &AddEffectObject, nullptr);

        Rotation rotation;
        hasCamera = GetCamera(cameraPosition, rotation);
        depthFactor = std::min(1.0f, 1.0f / scale);
        if (hasCamera)
        {
            float lookDown = std::clamp((-rotation.Forward().y - kDepthLookStart) / (kDepthLookFull - kDepthLookStart), 0.0f, 1.0f);
            depthFactor = std::min(depthFactor, 1.0f - (1.0f - kLookDownDepth) * lookDown);
            UpdateLadderLook(-rotation.Forward().y);
        }
    }

    static Part FindPart(DWORD object)
    {
        if (!object)
            return Part::None;

        if (object == body)
            return Part::Body;

        for (DWORD weapon : weapons)
            if (object == weapon)
                return Part::Weapon;

        for (int i = 0; i < effectCount; i++)
            if (object == effects[i])
                return Part::Effect;

        return Part::None;
    }

    // Reflections and other views keep everything at true size
    static bool IsPlayerView(const BYTE* view)
    {
        if (!hasCamera || !view)
            return false;

        const float* eye = reinterpret_cast<const float*>(view + viewEyeOffset);
        float dx = eye[0] - cameraPosition.x, dy = eye[1] - cameraPosition.y, dz = eye[2] - cameraPosition.z;
        return dx * dx + dy * dy + dz * dz < 1.0f;
    }

    // ---------------------
    // Hooks
    // ---------------------

    static void __fastcall RenderListDraw_Hook(void* list, int, void* view, void* sortCallback, int listTechnique, int flags, void* objectCallback, void* data)
    {
        int previous = technique;
        technique = listTechnique;
        RenderListDraw(list, view, sortCallback, listTechnique, flags, objectCallback, data);
        technique = previous;
        palette.object = 0;
    }

    // Set for every shadow volume, other shaders use these registers
    static void SetShadowNormalTransform(const float* rows)
    {
        if (IDirect3DDevice9* device = GetRendererDevice())
            device->SetVertexShaderConstantF(kShadowNormalRegister, rows, 3);
    }

    // inverse(transpose(A)) * n = inverse(A * transpose(A)) * (A * n)
    static void GetNormalTurn(const double change[3][4], float rows[12])
    {
        double m[3][3];
        for (int r = 0; r < 3; r++)
            for (int c = 0; c < 3; c++)
                m[r][c] = change[r][0] * change[c][0] + change[r][1] * change[c][1] + change[r][2] * change[c][2];

        double det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) +
            m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
        for (int r = 0; r < 3; r++)
        {
            for (int c = 0; c < 3; c++)
            {
                int r1 = (c + 1) % 3, r2 = (c + 2) % 3, c1 = (r + 1) % 3, c2 = (r + 2) % 3;
                rows[r * 4 + c] = static_cast<float>((m[r1][c1] * m[r2][c2] - m[r1][c2] * m[r2][c1]) / det);
            }
            rows[r * 4 + 3] = 0.0f;
        }
    }

    static void __fastcall SetObjectTransforms_Hook(void* thisPtr, int, DWORD object, int mode, void* matrix, void* extra, BYTE* view)
    {
        SetObjectTransforms(thisPtr, object, mode, matrix, extra, view);
        palette.object = 0;

        bool shadow = technique >= kFirstShadowTechnique && technique <= kLastShadowTechnique;
        if (shadow && overrideShadowVolumeShaders)
            SetShadowNormalTransform(kShadowNormalIdentity);

        // At any FOV for FixWeaponSwitchFlash and without a weapon in hand
        bool active = IsActive();
        if (!active && !IsWeaponSwitchHidden() && !shadowEasing && !IsWithoutWeapon())
            return;

        Refresh();

        Part part = FindPart(object);
        if (part == Part::None || !IsPlayerView(view))
            return;

        if (part == Part::Body || (part == Part::Weapon && shadow))
        {
            palette.body = part == Part::Body;
            palette.shadow = shadow;
            palette.scaled = active && weaponInHand && GetObjectSpaceChange(clipData, palette.matrix);
            if (palette.scaled && shadow)
                GetNormalTurn(palette.matrix, palette.normalTurn);
            if (palette.scaled || (palette.body && (shadow ? shadowEasing : armsHidden || headHidden)))
                palette.object = object;
            return;
        }

        // Effects cast no shadows
        if (!active || shadow)
            return;

        ScaleClipRows(clipData);
        CommitParameter(clipParameter);
    }

    static void __stdcall SetNodeTransforms_Hook(DWORD object, const BYTE* mesh)
    {
        SetNodeTransforms(object, mesh);

        if (!palette.object || object != palette.object || !mesh)
            return;

        int count = std::min<int>(mesh[Mesh_BoneCount], boneCount);

        // The head's own mesh, the torso's also has the head bone for its collar
        bool headMesh = palette.body && !palette.shadow && headHidden;
        bool hasHead = false;
        for (int i = 0; i < count && headMesh; i++)
        {
            BodyNode kind = bodyNodes[mesh[Mesh_Bones + i]];
            hasHead = hasHead || kind == BodyNode::Head;
            headMesh = kind == BodyNode::Other || kind == BodyNode::Head;
        }
        headMesh = headMesh && hasHead;

        bool changed = false, turned = false;
        for (int i = 0; i < count; i++)
        {
            float* bone = boneData + i * 12;
            BodyNode kind = palette.body ? bodyNodes[mesh[Mesh_Bones + i]] : BodyNode::Arm;

            if (palette.body && palette.shadow && shadowEasing)
            {
                EaseShadowBone(mesh[Mesh_Bones + i], bone);
                changed = true;
            }

            // Hidden parts are folded into a point, still casting their shadow
            const Vector3* fold = nullptr;
            if ((kind == BodyNode::LeftLeg || kind == BodyNode::RightLeg) && palette.scaled && !palette.shadow && legsHidden)
                fold = &hips[kind - BodyNode::LeftLeg];
            else if ((kind == BodyNode::LeftArm || kind == BodyNode::RightArm) && !palette.shadow && armsHidden)
                fold = &upperArms[kind - BodyNode::LeftArm];
            else if (headMesh)
                fold = &headPosition;

            if (fold)
            {
                const float folded[12] = { 0.0f, 0.0f, 0.0f, fold->x, 0.0f, 0.0f, 0.0f, fold->y, 0.0f, 0.0f, 0.0f, fold->z };
                memcpy(bone, folded, sizeof(folded));
                changed = true;
                continue;
            }

            if (!palette.scaled || (kind != BodyNode::Arm && kind != BodyNode::LeftArm && kind != BodyNode::RightArm))
                continue;

            // 3x4 rows, the bone's change applied first
            float result[12];
            for (int r = 0; r < 3; r++)
                for (int k = 0; k < 4; k++)
                {
                    double sum = palette.matrix[r][0] * bone[k] + palette.matrix[r][1] * bone[4 + k] + palette.matrix[r][2] * bone[8 + k];
                    result[r * 4 + k] = static_cast<float>(k == 3 ? sum + palette.matrix[r][3] : sum);
                }

            memcpy(bone, result, sizeof(result));
            changed = turned = true;
        }

        if (changed)
            CommitParameter(boneParameter);

        if (palette.shadow && overrideShadowVolumeShaders)
            SetShadowNormalTransform(turned ? palette.normalTurn : kShadowNormalIdentity);
    }

    // Shell casings leave from the breach of the weapon as it's drawn
    static void __fastcall GetBreachTransform_Hook(DWORD weapon, int, float* transform)
    {
        GetBreachTransform(weapon, transform);

        if (IsActive() && transform)
            MapPoint(transform);
    }

    // The player's shots start at the muzzle of the weapon as it's drawn
    static float* __fastcall CalcFirePos_Hook(DWORD weaponFX, int, float* result, const float* firePos, bool leftHand)
    {
        float* position = CalcFirePos(weaponFX, result, firePos, leftHand);

        if (IsActive() && position && *(bool*)(weaponFX + localFiredMember))
            MapPoint(position);

        return position;
    }

    // ---------------------
    // Setup
    // ---------------------

    static void ShowError(const char* message)
    {
        if (ShowErrors)
            MessageBoxA(NULL, message, "EchoPatch", MB_ICONERROR);
    }

    // "push data, push size, push type, push name, mov ecx, parameter", the size as an imm8 when it fits
    static bool FindShaderParameter(const char* name, float*& data, void*& parameter, int& bytes)
    {
        DWORD string = MemoryHelper::PatternScan((HMODULE)g_State.BaseAddress, name);
        if (!string)
            return false;

        char pattern[96];
        auto scan = [&](const char* format) {
            sprintf_s(pattern, format, string & 0xFF, (string >> 8) & 0xFF, (string >> 16) & 0xFF, string >> 24);
            return MemoryHelper::PatternScan((HMODULE)g_State.BaseAddress, pattern);
        };

        DWORD push = scan("68 ?? ?? ?? ?? 6A ?? 6A ?? 68 %02X %02X %02X %02X B9");
        if (push)
        {
            bytes = MemoryHelper::ReadMemory<uint8_t>(push + 0x6);
            parameter = MemoryHelper::ReadMemory<void*>(push + 0xF);
        }
        else if ((push = scan("68 ?? ?? ?? ?? 68 ?? ?? ?? ?? 6A ?? 68 %02X %02X %02X %02X B9")) != 0)
        {
            bytes = MemoryHelper::ReadMemory<int>(push + 0x6);
            parameter = MemoryHelper::ReadMemory<void*>(push + 0x12);
        }
        else
        {
            return false;
        }

        data = MemoryHelper::ReadMemory<float*>(push + 0x1);
        return true;
    }

    static bool ApplyEngineHooks()
    {
        static bool applied = false;
        if (applied)
            return true;

        DWORD addr_SetObjectTransforms = GetAddress(Addr::SetObjectTransforms);
        DWORD addr_RenderSortedList = GetAddress(Addr::RenderSortedList);
        if (!addr_SetObjectTransforms || !addr_RenderSortedList)
        {
            ShowError("Error: Unable to find the renderer functions for patch: CustomFOV");
            return false;
        }

        int clipSize = 0, boneSize = 0;
        if (!FindShaderParameter("6D 4F 62 6A 65 63 74 54 6F 43 6C 69 70 00", clipData, clipParameter, clipSize) ||              // "mObjectToClip"
            !FindShaderParameter("6D 4D 6F 64 65 6C 4F 62 6A 65 63 74 4E 6F 64 65 73 00", boneData, boneParameter, boneSize))   // "mModelObjectNodes"
        {
            ShowError("Error: Unable to find the shader parameters for patch: CustomFOV");
            return false;
        }
        boneCount = boneSize / 48;

        // "mov reg, data", after int3 padding
        DWORD addr_SetNodeTransforms = 0;
        for (int reg = 0xB8; reg <= 0xBF && !addr_SetNodeTransforms; reg++)
        {
            char pattern[32];
            DWORD d = reinterpret_cast<DWORD>(boneData);
            sprintf_s(pattern, "%02X %02X %02X %02X %02X", reg, d & 0xFF, (d >> 8) & 0xFF, (d >> 16) & 0xFF, d >> 24);
            addr_SetNodeTransforms = MemoryHelper::FindSignatureAddress((HMODULE)g_State.BaseAddress, pattern, 2);
        }

        // "mov ecx, parameter; call commit"
        DWORD addr_Commit = 0;
        if (addr_SetNodeTransforms)
        {
            DWORD p = reinterpret_cast<DWORD>(boneParameter);
            for (DWORD a = addr_SetNodeTransforms; a < addr_SetNodeTransforms + 0x200 && !addr_Commit; a++)
            {
                if (MemoryHelper::ReadMemory<uint8_t>(a) == 0xB9 && MemoryHelper::ReadMemory<DWORD>(a + 1) == p && MemoryHelper::ReadMemory<uint8_t>(a + 5) == 0xE8)
                    addr_Commit = MemoryHelper::ResolveRelativeAddress(a, 6);
            }
        }

        // The view's eye position: "mov eax, [view + eye]; mov [data], eax; mov ecx, [view + eye + 4]; mov [data + 4], ecx"
        DWORD addr_Eye = 0;
        for (DWORD a = addr_SetObjectTransforms; a < addr_SetObjectTransforms + 0x200 && !addr_Eye; a++)
        {
            if (MemoryHelper::ReadMemory<uint8_t>(a) == 0x8B && MemoryHelper::ReadMemory<uint8_t>(a + 6) == 0xA3 && MemoryHelper::ReadMemory<uint8_t>(a + 11) == 0x8B &&
                MemoryHelper::ReadMemory<DWORD>(a + 13) == MemoryHelper::ReadMemory<DWORD>(a + 2) + 4)
                addr_Eye = a;
        }

        DWORD addr_RenderListDraw = MemoryHelper::ReadMemory<uint8_t>(addr_RenderSortedList + 0x1E) == 0xE8 ? MemoryHelper::ResolveRelativeAddress(addr_RenderSortedList, 0x1F) : 0;

        if (!addr_SetNodeTransforms || !addr_Commit || !addr_Eye || !addr_RenderListDraw)
        {
            ShowError("Error: Unable to find the renderer functions for patch: CustomFOV");
            return false;
        }

        viewEyeOffset = MemoryHelper::ReadMemory<DWORD>(addr_Eye + 2);
        CommitParameter = reinterpret_cast<decltype(CommitParameter)>(addr_Commit);

        bool checkRegion = g_State.CurrentFEARGame == FEAR;
        HookHelper::ApplyHook((void*)addr_RenderListDraw, &RenderListDraw_Hook, (LPVOID*)&RenderListDraw, checkRegion);
        HookHelper::ApplyHook((void*)addr_SetObjectTransforms, &SetObjectTransforms_Hook, (LPVOID*)&SetObjectTransforms, checkRegion);
        HookHelper::ApplyHook((void*)addr_SetNodeTransforms, &SetNodeTransforms_Hook, (LPVOID*)&SetNodeTransforms, checkRegion);

        applied = true;
        return true;
    }

    static void Apply()
    {
        renderCount = nullptr;

        DWORD addr_BodyMgr = ScanModuleSignature(g_State.GameClient, "51 56 57 8B F1 E8 ?? ?? ?? ?? 8B 78 10 85 FF 74 49 8B 0D", "CustomFOV_PlayerBodyMgr");
        DWORD addr_WeaponMgr = ScanModuleSignature(g_State.GameClient, "83 EC 44 56 8B F1 57 8B 7E 08 85 FF 0F 84 ?? ?? ?? ?? 8B 0D ?? ?? ?? ?? 53 E8", "CustomFOV_ClientWeaponMgr");
        DWORD addr_EnumerateFXObjects = ScanModuleSignature(g_State.GameClient, "51 8B 44 24 08 85 C0 74 48 53 8B 59 24 83 C1 20 3B D9 89 4C 24 04 74 38 55 8B 6C 24 14 56 57 90 8B 43 08 8B 70 08", "CustomFOV_EnumerateFXObjects");
        DWORD addr_SimulationFXMgr = ScanModuleSignature(g_State.GameClient, "0F 84 86 00 00 00 8B 0D ?? ?? ?? ?? 50 81 C1 ?? ?? ?? ?? E8 ?? ?? ?? ?? EB 72", "CustomFOV_SimulationFXMgr");
        DWORD addr_PlayerMgr = ScanModuleSignature(g_State.GameClient, "A1 ?? ?? ?? ?? D9 44 24 20 8B 48 28 8B 40 28 83 C1 10", "CustomFOV_PlayerMgr");
        DWORD addr_WorldRender = ScanModuleSignature(g_State.GameClient, "FF 50 ?? A1 ?? ?? ?? ?? 83 C4 0C 8D 4C 24 ?? 51 8D 54 24 ?? 40 52 8B CD A3", "CustomFOV_WorldRender");
        DWORD addr_GetBreachTransform = ScanModuleSignature(g_State.GameClient, "8A 81 ?? ?? 00 00 84 C0 74 0B 81 C1 ?? 00 00 00 E9 ?? ?? ?? ?? 83 C1 10 E9", "CustomFOV_GetBreachTransform");
        DWORD addr_SlideKick = ScanModuleSignature(g_State.GameClient, "68 ?? ?? 00 00 6A ?? E8 ?? ?? ?? ?? 8B C8 E8 ?? ?? ?? ?? 8A D8 8A 44 24 ?? 84 C0 74 ?? 84 DB 75 ?? 8A 86 ?? ?? 00 00 84 C0", "CustomFOV_SlideKick");
        DWORD addr_CalcFirePos = ScanModuleSignature(g_State.GameClient, "83 EC 1C 8B 44 24 24 56 8B F1 8B 08 8B 50 04 8B 40 08 89 44 24 0C 8A 86 ?? ?? 00 00 84 C0 89 4C 24 04 89 54 24 08 74", "CustomFOV_CalcFirePos");

        if (addr_BodyMgr == 0 ||
            addr_WeaponMgr == 0 ||
            addr_EnumerateFXObjects == 0 ||
            addr_SimulationFXMgr == 0 ||
            addr_PlayerMgr == 0 ||
            addr_WorldRender == 0 ||
            addr_GetBreachTransform == 0 ||
            addr_CalcFirePos == 0 ||
            addr_SlideKick == 0) {
            return;
        }

        GetPlayerBodyMgr = reinterpret_cast<decltype(GetPlayerBodyMgr)>(MemoryHelper::ResolveRelativeAddress(addr_BodyMgr, 0x6));
        clientWeaponMgr = MemoryHelper::ReadMemory<DWORD*>(addr_WeaponMgr + 0x14);
        GetCurrentClientWeapon = reinterpret_cast<decltype(GetCurrentClientWeapon)>(MemoryHelper::ResolveRelativeAddress(addr_WeaponMgr, 0x1A));
        EnumerateFXObjects = reinterpret_cast<decltype(EnumerateFXObjects)>(addr_EnumerateFXObjects);
        gameClientShell = MemoryHelper::ReadMemory<DWORD*>(addr_SimulationFXMgr + 0x8);
        simulationFXMgrOffset = MemoryHelper::ReadMemory<DWORD>(addr_SimulationFXMgr + 0xF);
        playerMgr = MemoryHelper::ReadMemory<DWORD*>(addr_PlayerMgr + 0x1);
        localFiredMember = MemoryHelper::ReadMemory<DWORD>(addr_CalcFirePos + 0x18);

        // CMoveMgr::UpdateNormalControlFlags: CPlayerBodyMgr::Instance().IsLocked(kAPG_Action, kAP_ACT_SlideKick)
        slideKickProp = MemoryHelper::ReadMemory<int>(addr_SlideKick + 0x1);
        slideKickGroup = MemoryHelper::ReadMemory<uint8_t>(addr_SlideKick + 0x6);
        IsAnimPropLocked = reinterpret_cast<decltype(IsAnimPropLocked)>(MemoryHelper::ResolveRelativeAddress(addr_SlideKick, 0xF));

        if (!ApplyEngineHooks())
            return;

        HookHelper::ApplyHook((void*)addr_GetBreachTransform, &GetBreachTransform_Hook, (LPVOID*)&GetBreachTransform);
        HookHelper::ApplyHook((void*)addr_CalcFirePos, &CalcFirePos_Hook, (LPVOID*)&CalcFirePos);

        refreshedCount = 0xFFFFFFFF;
        bodyNodesBody = 0;
        renderCount = MemoryHelper::ReadMemory<DWORD*>(addr_WorldRender + 0x4);
    }
}

// Before any shader is loaded, so the shadow volume shaders can be replaced
static void ApplyCustomFOVEnginePatch()
{
    if (g_State.CurrentFEARGame == FEARMP) return;

    if (CustomFOVView::ApplyEngineHooks())
        ApplyShadowVolumeShaders();
}

static void ApplyCustomFOVClientPatch()
{
    // At every FOV for FixWeaponSwitchFlash
    if (g_State.CurrentFEARGame == FEARMP) return;

    CustomFOVView::Apply();
}
