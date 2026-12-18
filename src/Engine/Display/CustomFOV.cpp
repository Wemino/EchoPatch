#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"
#include "../Console/EngineInterfaces.cpp"
#include "../../Client/Client.hpp"

void(__stdcall* SetObjectTransforms)(DWORD, int, void*, void*, BYTE*) = nullptr;
void(__stdcall* SetNodeTransforms)(DWORD, const BYTE*) = nullptr;
bool(__thiscall* RenderListDraw)(int, int, int, int, int, int, int) = nullptr;
void(__thiscall* CommitParameter)(DWORD) = nullptr;

// ===========================
//  CustomFOV & WeaponFixes
// ===========================

// ShadowVolume, ShadowVolumeDebug, DirectionalShadowVolume, DirectionalShadowVolumeDebug
static constexpr int FirstShadowTechnique = 8;
static constexpr int LastShadowTechnique = 11;

static constexpr int ModelObjectNodeCount = 24;
static constexpr DWORD InvalidModelNode = 0xFFFFFFFF;

// CClientWeapon: right and left hand weapon, silencer and scope objects
static constexpr DWORD WeaponObjectOffsets[6] = { 0x1C, 0x2C, 0x3C, 0xD4, 0xE4, 0xF4 };

// c80 to c82 of the replaced rigid shadow volume shaders turn the normal of the facing test
static constexpr UINT SHADOW_NORMAL_REGISTER = 80;
static constexpr float SHADOW_NORMAL_IDENTITY[12] = { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f };
static constexpr double SHADOW_EASE_TIME = 0.06;
static constexpr double SHADOW_EASE_SETTLE_TIME = 0.3;

// Hip height in model space, about 5 standing and -10.7 crouched
static constexpr float CROUCHED_HIP_HEIGHT = -10.6f;
static constexpr float STANDING_HIP_HEIGHT = -3.0f;

// Depth of the arms and weapon looking down, from sin(5 deg) to sin(30 deg) below level
static constexpr float LOOK_DOWN_DEPTH = 0.4f;
static constexpr float LOOK_DOWN_START = 0.09f;
static constexpr float LOOK_DOWN_FULL = 0.5f;

// Lowest angle the bottom of the view reaches on ladders, in degrees below level
static constexpr float LADDER_VIEW_BOTTOM = 80.0f;
static constexpr double LADDER_LOOK_EASE_TIME = 0.15;

static constexpr float DEGREES_TO_RADIANS = 3.14159265f / 180.0f;

static constexpr const char* ShoulderNodeNames[2] = { "Left_shoulder", "Right_shoulder" };

static constexpr const char* ArmNodeNames[2][18] =
{
    { "Left_armu", "Left_arml", "Left_hand", "L_Thumb0", "L_Thumb1", "L_Thumb2", "L_Index0", "L_Index1", "L_Index2", "L_Middle0", "L_Middle1", "L_Middle2", "L_Ring0", "L_Ring1", "L_Ring2", "L_Pinkie0", "L_Pinkie1", "L_Pinkie2" },
    { "Right_armu", "Right_arml", "Right_hand", "R_Thumb0", "R_Thumb1", "R_Thumb2", "R_Index0", "R_Index1", "R_Index2", "R_Middle0", "R_Middle1", "R_Middle2", "R_Ring0", "R_Ring1", "R_Ring2", "R_Pinkie0", "R_Pinkie1", "R_Pinkie2" },
};

static constexpr const char* LegNodeNames[2][3] =
{
    { "Left_legu", "Left_legl", "Left_foot" },
    { "Right_legu", "Right_legl", "Right_foot" },
};

enum class BodyNode : uint8_t { Other, Shoulder, LeftArm, RightArm, LeftLeg, RightLeg, Head };
enum class ViewPart { None, Body, Weapon, Effect };

struct BoneChange
{
    DWORD object = 0;
    bool isBody = false;
    bool isShadow = false;
    bool isScaled = false;
    double matrix[3][4] = {};
    float normalTurn[12] = {};
};

static float* objectToClip = nullptr;
static DWORD objectToClipParameter = 0;
static float* modelObjectNodes = nullptr;
static DWORD modelObjectNodesParameter = 0;
static int renderTechnique = -1;
static BoneChange boneChange = {};

// Set by the client patch
static DWORD renderCountAddr = 0;
static int simulationFXMgr = 0;
static int slideKickGroup = 0;
static int slideKickProp = 0;

static DWORD refreshedRenderCount = 0xFFFFFFFF;
static float viewScale = 1.0f;
static float depthFactor = 1.0f;
static double ladderLookTime = 0.0;
static DWORD playerBody = 0;
static DWORD weaponObjects[6] = {};
static DWORD weaponEffects[64] = {};
static int weaponEffectCount = 0;
static EngineInterface::Vector3 cameraPosition;
static bool hasCameraPosition = false;

static DWORD bodyNodesBody = 0;
static BodyNode bodyNodes[256] = {};
static DWORD hipNodes[2] = { InvalidModelNode, InvalidModelNode };
static DWORD upperArmNodes[2] = { InvalidModelNode, InvalidModelNode };
static DWORD headNode = InvalidModelNode;
static EngineInterface::Vector3 hipPositions[2];
static EngineInterface::Vector3 upperArmPositions[2];
static EngineInterface::Vector3 headPosition;
static bool areLegsHidden = false;
static bool areArmsHidden = false;
static bool isHeadHidden = false;

static bool isShadowEasing = false;
static double shadowEaseStartTime = 0.0;
static double shadowEaseEndTime = 0.0;
static double shadowFrameTime = 0.0;
static double easedBoneTimes[256] = {};
static float easedBones[256][12] = {};

static void ChangeClip(double clip[4][4])
{
    for (int k = 0; k < 4; k++)
    {
        clip[0][k] *= viewScale;
        clip[1][k] *= viewScale;
    }

    // Clip z = a * w + b in view space, the eye is at clip (0, 0, b, 0)
    double length = clip[3][0] * clip[3][0] + clip[3][1] * clip[3][1] + clip[3][2] * clip[3][2];
    if (depthFactor == 1.0f || length <= 0.0) return;

    double a = (clip[2][0] * clip[3][0] + clip[2][1] * clip[3][1] + clip[2][2] * clip[3][2]) / length;
    double b = clip[2][3] - a * clip[3][3];
    for (int r = 0; r < 4; r++)
    {
        for (int k = 0; k < 4; k++)
        {
            clip[r][k] *= depthFactor;
        }
    }

    clip[2][3] += (1.0 - depthFactor) * b;
}

static void ScaleClipRows(float* rows)
{
    double clip[4][4];
    for (int i = 0; i < 16; i++)
    {
        clip[i / 4][i % 4] = rows[i];
    }

    ChangeClip(clip);

    for (int i = 0; i < 16; i++)
    {
        rows[i] = static_cast<float>(clip[i / 4][i % 4]);
    }
}

static bool InvertMatrix(const double matrix[4][4], double inverse[4][4])
{
    double m[4][8];
    for (int r = 0; r < 4; r++)
    {
        for (int c = 0; c < 4; c++)
        {
            m[r][c] = matrix[r][c];
            m[r][c + 4] = r == c ? 1.0 : 0.0;
        }
    }

    for (int c = 0; c < 4; c++)
    {
        int pivot = c;
        for (int r = c + 1; r < 4; r++)
        {
            if (fabs(m[r][c]) > fabs(m[pivot][c])) pivot = r;
        }

        if (fabs(m[pivot][c]) < 1e-12)
            return false;

        std::swap(m[c], m[pivot]);
        for (int r = 0; r < 4; r++)
        {
            if (r == c) continue;

            double factor = m[r][c] / m[c][c];
            for (int k = 0; k < 8; k++)
            {
                m[r][k] -= factor * m[c][k];
            }
        }
    }

    for (int r = 0; r < 4; r++)
    {
        for (int c = 0; c < 4; c++)
        {
            inverse[r][c] = m[r][c + 4] / m[r][r];
        }
    }

    return true;
}

// inverse(clip) * changed clip, its last row is (0, 0, 0, 1)
static bool GetObjectSpaceChange(const float* rows, double change[3][4])
{
    double clip[4][4];
    double inverse[4][4];
    double changed[4][4];
    for (int i = 0; i < 16; i++)
    {
        clip[i / 4][i % 4] = rows[i];
    }

    if (!InvertMatrix(clip, inverse))
        return false;

    memcpy(changed, clip, sizeof(clip));
    ChangeClip(changed);

    for (int r = 0; r < 3; r++)
    {
        for (int k = 0; k < 4; k++)
        {
            double sum = 0.0;
            for (int j = 0; j < 4; j++)
            {
                sum += inverse[r][j] * changed[j][k];
            }

            change[r][k] = sum;
        }
    }

    return true;
}

// inverse(transpose(A)) * n = inverse(A * transpose(A)) * (A * n)
static void GetNormalTurn(const double change[3][4], float rows[12])
{
    double m[3][3];
    for (int r = 0; r < 3; r++)
    {
        for (int c = 0; c < 3; c++)
        {
            m[r][c] = change[r][0] * change[c][0] + change[r][1] * change[c][1] + change[r][2] * change[c][2];
        }
    }

    double determinant = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
    for (int r = 0; r < 3; r++)
    {
        for (int c = 0; c < 3; c++)
        {
            int r1 = (c + 1) % 3;
            int r2 = (c + 2) % 3;
            int c1 = (r + 1) % 3;
            int c2 = (r + 2) % 3;
            rows[r * 4 + c] = static_cast<float>((m[r1][c1] * m[r2][c2] - m[r1][c2] * m[r2][c1]) / determinant);
        }

        rows[r * 4 + 3] = 0.0f;
    }
}

static void SetShadowNormalTurn(const float* rows)
{
    IDirect3DDevice9* device = GetRendererDevice();
    if (device) device->SetVertexShaderConstantF(SHADOW_NORMAL_REGISTER, rows, 3);
}

static DWORD GetModelLT()
{
    DWORD client = EngineInterface::GetClient();
    return client ? EngineInterface::Call<DWORD>(client, EngineInterface::Slot::GetModelLT) : 0;
}

static DWORD FindBodyNode(DWORD modelLT, const char* name, BodyNode kind)
{
    DWORD node = InvalidModelNode;
    if (EngineInterface::CallOffset<int>(modelLT, EngineInterface::Model_GetNode, playerBody, name, &node) != 0 || node >= std::size(bodyNodes))
        return InvalidModelNode;

    bodyNodes[node] = kind;
    return node;
}

static void UpdateBodyNodes()
{
    bodyNodesBody = playerBody;
    memset(bodyNodes, 0, sizeof(bodyNodes));
    hipNodes[0] = InvalidModelNode;
    hipNodes[1] = InvalidModelNode;
    upperArmNodes[0] = InvalidModelNode;
    upperArmNodes[1] = InvalidModelNode;
    headNode = InvalidModelNode;

    DWORD modelLT = GetModelLT();
    if (!modelLT || !playerBody) return;

    for (int side = 0; side < 2; side++)
    {
        FindBodyNode(modelLT, ShoulderNodeNames[side], BodyNode::Shoulder);

        BodyNode arm = side == 0 ? BodyNode::LeftArm : BodyNode::RightArm;
        upperArmNodes[side] = FindBodyNode(modelLT, ArmNodeNames[side][0], arm);
        for (int i = 1; i < 18; i++)
        {
            FindBodyNode(modelLT, ArmNodeNames[side][i], arm);
        }

        BodyNode leg = side == 0 ? BodyNode::LeftLeg : BodyNode::RightLeg;
        hipNodes[side] = FindBodyNode(modelLT, LegNodeNames[side][0], leg);
        for (int i = 1; i < 3; i++)
        {
            FindBodyNode(modelLT, LegNodeNames[side][i], leg);
        }
    }

    headNode = FindBodyNode(modelLT, "Head", BodyNode::Head);
}

static bool GetNodePosition(DWORD node, EngineInterface::Vector3& position)
{
    DWORD modelLT = GetModelLT();
    if (!modelLT || !playerBody || node == InvalidModelNode)
        return false;

    // LTTransform in model space
    float transform[8];
    if (EngineInterface::CallOffset<int>(modelLT, EngineInterface::Model_GetNodeTransform, playerBody, node, transform, false) != 0)
        return false;

    position = { transform[0], transform[1], transform[2] };
    return true;
}

static bool GetCameraTransform(EngineInterface::Vector3& position, EngineInterface::Rotation& rotation)
{
    // CPlayerMgr::m_pPlayerCamera, CPlayerCamera::m_hCamera
    DWORD client = EngineInterface::GetClient();
    DWORD playerMgr = g_State.playerMgrAddr ? *(DWORD*)g_State.playerMgrAddr : 0;
    DWORD playerCamera = playerMgr ? *(DWORD*)(playerMgr + 0x28) : 0;
    DWORD hCamera = playerCamera ? *(DWORD*)(playerCamera + 0xC) : 0;
    if (!client || !hCamera)
        return false;

    EngineInterface::Call<int>(client, EngineInterface::Slot::GetObjectPos, hCamera, &position);
    EngineInterface::Call<int>(client, EngineInterface::Slot::GetObjectRotation, hCamera, &rotation);
    return true;
}

static void MapPoint(float* point)
{
    EngineInterface::Vector3 eye;
    EngineInterface::Rotation rotation;
    if (!GetCameraTransform(eye, rotation)) return;

    EngineInterface::Vector3 right = rotation.Right();
    EngineInterface::Vector3 up = rotation.Up();
    EngineInterface::Vector3 forward = rotation.Forward();
    EngineInterface::Vector3 offset = EngineInterface::Vector3{ point[0], point[1], point[2] } - eye;
    EngineInterface::Vector3 mapped = eye + right * (viewScale * offset.Dot(right)) + up * (viewScale * offset.Dot(up)) + forward * offset.Dot(forward);
    point[0] = mapped.x;
    point[1] = mapped.y;
    point[2] = mapped.z;
}

static void __cdecl AddWeaponEffect(int pFX, DWORD hObject, void*)
{
    // CBaseFX::m_hParent
    DWORD hParent = pFX ? *(DWORD*)(pFX + 0x5C) : 0;
    if (!hObject || !hParent || weaponEffectCount >= (int)std::size(weaponEffects)) return;

    for (DWORD weapon : weaponObjects)
    {
        if (weapon && hParent == weapon)
        {
            weaponEffects[weaponEffectCount++] = hObject;
            return;
        }
    }
}

static void UpdateLegs(int bodyMgr)
{
    bool hasHips = GetNodePosition(hipNodes[0], hipPositions[0]) && GetNodePosition(hipNodes[1], hipPositions[1]);
    bool isSlideKick = PlayerBodyMgrIsLocked(bodyMgr, slideKickGroup, slideKickProp);
    float hipHeight = (hipPositions[0].y + hipPositions[1].y) * 0.5f;
    areLegsHidden = hasHips && !isSlideKick && hipHeight < (areLegsHidden ? STANDING_HIP_HEIGHT : CROUCHED_HIP_HEIGHT);
}

// The select animations start without a blend
static void UpdateShadowEasing()
{
    shadowFrameTime = SystemHelper::GetTimeSeconds();
    if (IsWeaponSwitchHidden())
    {
        shadowEaseEndTime = shadowFrameTime + SHADOW_EASE_SETTLE_TIME;
    }

    bool wasEasing = isShadowEasing;
    isShadowEasing = shadowFrameTime < shadowEaseEndTime;
    if (isShadowEasing && !wasEasing)
    {
        shadowEaseStartTime = shadowFrameTime;
    }
}

static void EaseShadowBone(BYTE node, float* bone)
{
    float* eased = easedBones[node];
    if (easedBoneTimes[node] < shadowEaseStartTime)
    {
        memcpy(eased, bone, sizeof(easedBones[0]));
    }
    else if (easedBoneTimes[node] < shadowFrameTime)
    {
        float step = static_cast<float>(1.0 - exp((easedBoneTimes[node] - shadowFrameTime) / SHADOW_EASE_TIME));
        for (int k = 0; k < 12; k++)
        {
            eased[k] += step * (bone[k] - eased[k]);
        }
    }

    easedBoneTimes[node] = shadowFrameTime;
    memcpy(bone, eased, sizeof(easedBones[0]));
}

static void UpdateLadderLook(float lookDown, bool isFOVScaled)
{
    double now = SystemHelper::GetTimeSeconds();
    float step = static_cast<float>(1.0 - exp((ladderLookTime - now) / LADDER_LOOK_EASE_TIME));
    ladderLookTime = now;

    if (!isFOVScaled || g_State.isWeaponInHand)
    {
        g_State.ladderLookDown = 0.0f;
        return;
    }

    float target = (LADDER_VIEW_BOTTOM - CustomFOV * 0.5f) * DEGREES_TO_RADIANS;
    if (g_State.ladderLookDown == 0.0f)
    {
        g_State.ladderLookDown = std::max(target, asinf(std::clamp(lookDown, -1.0f, 1.0f)));
    }

    g_State.ladderLookDown += (target - g_State.ladderLookDown) * step;
}

static bool UpdateView()
{
    bool isFOVScaled = CustomFOV > DEFAULT_FOV;
    if (!isFOVScaled)
    {
        g_State.ladderLookDown = 0.0f;
    }

    if (!renderCountAddr || (!isFOVScaled && !IsWeaponSwitchHidden() && !isShadowEasing))
        return false;

    DWORD renderCount = *(DWORD*)renderCountAddr;
    if (renderCount == refreshedRenderCount)
        return true;

    refreshedRenderCount = renderCount;
    UpdateShadowEasing();
    viewScale = tanf(CustomFOV * 0.5f * DEGREES_TO_RADIANS) / tanf(DEFAULT_FOV * 0.5f * DEGREES_TO_RADIANS);

    // CPlayerBodyMgr::m_hPlayerBody
    int bodyMgr = PlayerBodyMgrInstance();
    playerBody = *(DWORD*)(bodyMgr + 0x10);
    if (playerBody != bodyNodesBody)
    {
        UpdateBodyNodes();
    }

    UpdateLegs(bodyMgr);

    // The arms keep the pose of the old weapon while the new one is hidden
    areArmsHidden = IsWeaponSwitchHidden() && GetNodePosition(upperArmNodes[0], upperArmPositions[0]) && GetNodePosition(upperArmNodes[1], upperArmPositions[1]);

    DWORD clientWeaponMgr = *(DWORD*)g_State.clientWeaponMgrAddr;
    int weapon = clientWeaponMgr ? GetCurrentClientWeapon(clientWeaponMgr) : 0;
    for (int i = 0; i < 6; i++)
    {
        weaponObjects[i] = weapon ? *(DWORD*)(weapon + WeaponObjectOffsets[i]) : 0;
    }

    // CClientWeapon::m_bDisabled, set on ladders, underwater and when dead
    bool isWeaponInHand = weapon && !*(bool*)(weapon + 0x223);
    if (isFOVScaled && isWeaponInHand != g_State.isWeaponInHand)
    {
        g_State.isWeaponInHand = isWeaponInHand;
        SetConsoleVariableFloat("NearZ", GetNearZ(DEFAULT_NEAR_Z));
    }

    // The ladder animations move the head away from the camera
    isHeadHidden = isFOVScaled && !g_State.isWeaponInHand && GetNodePosition(headNode, headPosition);

    weaponEffectCount = 0;
    if (isFOVScaled && weapon)
    {
        ClientFXMgrEnumerateObjects(simulationFXMgr, &AddWeaponEffect, nullptr);
    }

    EngineInterface::Rotation cameraRotation;
    hasCameraPosition = GetCameraTransform(cameraPosition, cameraRotation);
    depthFactor = std::min(1.0f, 1.0f / viewScale);
    if (hasCameraPosition)
    {
        float lookDown = -cameraRotation.Forward().y;
        float lookDownWeight = std::clamp((lookDown - LOOK_DOWN_START) / (LOOK_DOWN_FULL - LOOK_DOWN_START), 0.0f, 1.0f);
        depthFactor = std::min(depthFactor, 1.0f - (1.0f - LOOK_DOWN_DEPTH) * lookDownWeight);
        UpdateLadderLook(lookDown, isFOVScaled);
    }

    return true;
}

static ViewPart FindViewPart(DWORD object)
{
    if (!object)
        return ViewPart::None;

    if (object == playerBody)
        return ViewPart::Body;

    for (DWORD weapon : weaponObjects)
    {
        if (object == weapon)
            return ViewPart::Weapon;
    }

    for (int i = 0; i < weaponEffectCount; i++)
    {
        if (object == weaponEffects[i])
            return ViewPart::Effect;
    }

    return ViewPart::None;
}

// Reflections and other render targets are drawn from another eye
static bool IsPlayerView(const BYTE* view)
{
    if (!hasCameraPosition || !view)
        return false;

    const float* eye = reinterpret_cast<const float*>(view + 0x288);
    float dx = eye[0] - cameraPosition.x;
    float dy = eye[1] - cameraPosition.y;
    float dz = eye[2] - cameraPosition.z;
    return dx * dx + dy * dy + dz * dz < 1.0f;
}

static bool __fastcall RenderListDraw_Hook(int thisPtr, int, int a2, int a3, int technique, int a5, int a6, int a7)
{
    int previousTechnique = renderTechnique;
    renderTechnique = technique;
    bool result = RenderListDraw(thisPtr, a2, a3, technique, a5, a6, a7);
    renderTechnique = previousTechnique;
    boneChange.object = 0;
    return result;
}

static void __stdcall SetObjectTransforms_Hook(DWORD object, int a2, void* a3, void* a4, BYTE* view)
{
    SetObjectTransforms(object, a2, a3, a4, view);
    boneChange.object = 0;

    // Other shaders use c80 to c82 too
    bool isShadow = renderTechnique >= FirstShadowTechnique && renderTechnique <= LastShadowTechnique;
    if (isShadow && g_State.areShadowVolumesReplaced)
    {
        SetShadowNormalTurn(SHADOW_NORMAL_IDENTITY);
    }

    if (!UpdateView()) return;

    ViewPart part = FindViewPart(object);
    if (part == ViewPart::None || !IsPlayerView(view)) return;

    bool isFOVScaled = CustomFOV > DEFAULT_FOV;
    if (part == ViewPart::Body || (part == ViewPart::Weapon && isShadow))
    {
        boneChange.isBody = part == ViewPart::Body;
        boneChange.isShadow = isShadow;
        boneChange.isScaled = isFOVScaled && g_State.isWeaponInHand && GetObjectSpaceChange(objectToClip, boneChange.matrix);
        if (boneChange.isScaled && isShadow)
        {
            GetNormalTurn(boneChange.matrix, boneChange.normalTurn);
        }

        if (boneChange.isScaled || (boneChange.isBody && (isShadow ? isShadowEasing : areArmsHidden || isHeadHidden)))
        {
            boneChange.object = object;
        }
        return;
    }

    // Effects cast no shadows
    if (!isFOVScaled || isShadow) return;

    ScaleClipRows(objectToClip);
    CommitParameter(objectToClipParameter);
}

static void __stdcall SetNodeTransforms_Hook(DWORD object, const BYTE* mesh)
{
    SetNodeTransforms(object, mesh);

    if (!boneChange.object || object != boneChange.object || !mesh) return;

    // Node count of the mesh, then its nodes
    int count = std::min<int>(mesh[0x17], ModelObjectNodeCount);
    const BYTE* nodes = mesh + 0x18;

    // The torso mesh has the head node too
    bool isHeadMesh = boneChange.isBody && !boneChange.isShadow && isHeadHidden;
    bool hasHead = false;
    for (int i = 0; i < count && isHeadMesh; i++)
    {
        BodyNode kind = bodyNodes[nodes[i]];
        hasHead = hasHead || kind == BodyNode::Head;
        isHeadMesh = kind == BodyNode::Other || kind == BodyNode::Head;
    }

    isHeadMesh = isHeadMesh && hasHead;

    bool isChanged = false;
    bool isTurned = false;
    for (int i = 0; i < count; i++)
    {
        float* bone = modelObjectNodes + i * 12;
        BodyNode kind = boneChange.isBody ? bodyNodes[nodes[i]] : BodyNode::Shoulder;

        if (boneChange.isBody && boneChange.isShadow && isShadowEasing)
        {
            EaseShadowBone(nodes[i], bone);
            isChanged = true;
        }

        // Folded into a point only where it is drawn, its shadow stays
        const EngineInterface::Vector3* fold = nullptr;
        if ((kind == BodyNode::LeftLeg || kind == BodyNode::RightLeg) && boneChange.isScaled && !boneChange.isShadow && areLegsHidden)
        {
            fold = &hipPositions[kind == BodyNode::LeftLeg ? 0 : 1];
        }
        else if ((kind == BodyNode::LeftArm || kind == BodyNode::RightArm) && !boneChange.isShadow && areArmsHidden)
        {
            fold = &upperArmPositions[kind == BodyNode::LeftArm ? 0 : 1];
        }
        else if (isHeadMesh)
        {
            fold = &headPosition;
        }

        if (fold)
        {
            float folded[12] = { 0.0f, 0.0f, 0.0f, fold->x, 0.0f, 0.0f, 0.0f, fold->y, 0.0f, 0.0f, 0.0f, fold->z };
            memcpy(bone, folded, sizeof(folded));
            isChanged = true;
            continue;
        }

        if (!boneChange.isScaled || (kind != BodyNode::Shoulder && kind != BodyNode::LeftArm && kind != BodyNode::RightArm))
            continue;

        // Rows of a 3x4 matrix, the change is applied after the bone
        float result[12];
        for (int r = 0; r < 3; r++)
        {
            for (int k = 0; k < 4; k++)
            {
                double sum = boneChange.matrix[r][0] * bone[k] + boneChange.matrix[r][1] * bone[4 + k] + boneChange.matrix[r][2] * bone[8 + k];
                result[r * 4 + k] = static_cast<float>(k == 3 ? sum + boneChange.matrix[r][3] : sum);
            }
        }

        memcpy(bone, result, sizeof(result));
        isChanged = true;
        isTurned = true;
    }

    if (isChanged)
    {
        CommitParameter(modelObjectNodesParameter);
    }

    if (boneChange.isShadow && g_State.areShadowVolumesReplaced)
    {
        SetShadowNormalTurn(isTurned ? boneChange.normalTurn : SHADOW_NORMAL_IDENTITY);
    }
}

static void ApplyCustomFOV()
{
    if (CustomFOV == 0.0f && !EchoPatchMenu && !WeaponFixes) return;

    if (GetAddress(Addr::SetObjectTransforms) == 0 || GetAddress(Addr::SetNodeTransforms) == 0) return;

    objectToClip = reinterpret_cast<float*>(GetAddress(Addr::ObjectToClip));
    objectToClipParameter = GetAddress(Addr::ObjectToClipParameter);
    modelObjectNodes = reinterpret_cast<float*>(GetAddress(Addr::ModelObjectNodes));
    modelObjectNodesParameter = GetAddress(Addr::ModelObjectNodesParameter);
    CommitParameter = reinterpret_cast<decltype(CommitParameter)>(GetAddress(Addr::CommitParameter));

    HookHelper::ApplyHook((void*)GetAddress(Addr::RenderListDraw), &RenderListDraw_Hook, (LPVOID*)&RenderListDraw, g_State.CurrentFEARGame == FEAR);
    HookHelper::ApplyHook((void*)GetAddress(Addr::SetObjectTransforms), &SetObjectTransforms_Hook, (LPVOID*)&SetObjectTransforms, g_State.CurrentFEARGame == FEAR);
    HookHelper::ApplyHook((void*)GetAddress(Addr::SetNodeTransforms), &SetNodeTransforms_Hook, (LPVOID*)&SetNodeTransforms, g_State.CurrentFEARGame == FEAR);

    g_State.areShadowVolumesReplaced = CustomFOV != 0.0f || EchoPatchMenu;
}
