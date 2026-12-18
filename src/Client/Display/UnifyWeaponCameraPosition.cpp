#pragma once

#include "../../Globals.cpp"
#include "../../Controller/Controller.hpp"
#include "../../Controller/ScreenJoystickHook.hpp"
#include "../../ClientFX/ClientFX.hpp"
#include "../../Server/Server.hpp"
#include "../../Engine/Console/EngineInterfaces.cpp"

using EngineInterface::Vector3;
using EngineInterface::Rotation;

struct LTTransform
{
	Vector3 m_vPos;
	Rotation m_rRot;
	float m_fScale;
};

struct LTRigidTransform
{
	Vector3 m_vPos;
	Rotation m_rRot;
};

struct NodeControlData
{
	const LTTransform* m_pModelTransform;
	const LTRigidTransform* m_pParentTransform;
	const LTRigidTransform* m_pFromParentTransform;
	LTRigidTransform* m_pNodeTransform;
};

enum WeaponPose
{
	ShotgunPose,
	SMGPose,
	LaserCarbinePose,
	CannonPose,
	WeaponPoseCount,
	StandardPose = -1,
	UnknownPose = -2,
	KeepPose = -3
};

enum CameraBone
{
	PelvisCamBone,
	TorsoCamBone,
	UpperTorsoCamBone,
	NeckCamBone,
	CameraBoneCount
};

struct WeaponRest
{
	Rotation standingTwist;
	bool hasCannonCrouch;
};

struct WeaponPoseName
{
	const char* name;
	int pose;
};

struct CameraPose
{
	Vector3 socket;
	Vector3 bodyPosition;
	Rotation bodyRotation;
	Rotation transRotation;
	LTRigidTransform bones[CameraBoneCount] = {};
	bool hasAimer = false;
	LTRigidTransform aimer = {};
	LTRigidTransform aimerParent = {};
	Vector3 aimTarget;
};

// ePlayerState_Alive, kCM_Follow, kAD_CAM_Rotation, kAD_CAM_RotationAim
static constexpr int PlayerStateAlive = 1;
static constexpr int CameraModeFollow = 5;
static constexpr int CameraDescRotation = 29;
static constexpr int CameraDescRotationAim = 30;

// trans_cam, then the nodes of CameraBone
static constexpr const char* CameraNodeNames[1 + CameraBoneCount] = { "trans_cam", "Pelvis_cam", "Torso_cam", "Upper_torso_cam", "Neck_cam" };
static constexpr const char* AimerNodeNames[2] = { "aimer", "null2" };

// Arsenal/Weapons records, thrown items keep the animations of the weapon in hand
static constexpr WeaponPoseName WeaponPoseNames[] =
{
	{ "Shotgun", ShotgunPose },
	{ "ChainLightningGun", ShotgunPose },
	{ "Submachinegun", SMGPose },
	{ "Minigun", SMGPose },
	{ "LaserCarbine", LaserCarbinePose },
	{ "Cannon", CannonPose },
	{ "Missile Launcher", CannonPose },
	{ "Plasma weapon", CannonPose },
	{ "GrenadeLauncher", CannonPose },
	{ "Frag Grenade", KeepPose },
	{ "Proximity", KeepPose },
	{ "Remote Charge", KeepPose },
	{ "DeployableTurretGrenade", KeepPose },
	{ "DeployableTurret_NCE", KeepPose },
	{ "Proximity_NCBoss", KeepPose },
};

// Pelvis_cam relative to trans_cam standing, the same for every weapon
static constexpr Rotation STANDING_PELVIS = { 0.464551f, -0.329263f, -0.617478f, 0.542678f };

// Upper_torso_cam relative to Torso_cam standing, for most weapons
static constexpr Rotation STANDING_TWIST = { -0.136265f, -0.047914f, -0.028413f, 0.989105f };

static constexpr WeaponRest WEAPON_RESTS[WeaponPoseCount] =
{
	{ { -0.222630f, -0.034547f, -0.031739f, 0.973774f }, false },
	{ { -0.103853f, -0.038117f, -0.027344f, 0.993486f }, true },
	{ { 0.0f, 0.0f, -0.145513f, 0.989356f }, false },
	{ STANDING_TWIST, true },
};

// Crouched rotations of the camera bones relative to their parent, for most weapons
static constexpr Rotation CROUCH_RESTS[CameraBoneCount] =
{
	{ -0.520219f, 0.288430f, 0.698019f, -0.398724f },
	{ -0.010254f, -0.015198f, -0.110782f, 0.993683f },
	{ -0.151036f, -0.036775f, -0.029115f, 0.987426f },
	{ 0.338237f, 0.035768f, -0.202582f, 0.918302f },
};

// Upper_torso_cam and Neck_cam crouched with the Cannon, the SMG and the Minigun
static constexpr Rotation CANNON_CROUCH_UPPER_TORSO = { -0.103854f, -0.038118f, -0.027345f, 0.993500f };
static constexpr Rotation CANNON_CROUCH_NECK = { 0.261727f, 0.052278f, -0.198981f, 0.942961f };

// Pelvis_cam and Torso_cam in the crouch animations of the Minigun but melee
static constexpr Rotation MINIGUN_CROUCH_RESTS[UpperTorsoCamBone] =
{
	{ 0.541520f, -0.231758f, -0.660298f, 0.465896f },
	{ 0.058748f, 0.012513f, -0.117374f, 0.991272f },
};

// Degrees
static constexpr float REST_TWIST_TOLERANCE = 0.75f;
static constexpr float SNAP_TOLERANCE = 2.5f;
static constexpr float STANDING_FULL_ANGLE = 3.0f;
static constexpr float STANDING_NONE_ANGLE = 10.0f;
static constexpr float MINIGUN_CROUCH_FULL_ANGLE = 1.0f;
static constexpr float MINIGUN_CROUCH_NONE_ANGLE = 5.0f;
static constexpr float TWIST_JUMP_ANGLE = 1.0f;

static constexpr float MAX_SMOOTHED_JUMP = 32.0f;

// The deselect animations last up to 0.9 s
static constexpr double WEAPON_SWITCH_TIME = 2.0;
static constexpr double SMOOTHING_TIME = 0.15;

// TrackerNodes "Player": weight of each camera bone and the pitch limit of the aimer
static constexpr float TRACK_WEIGHTS[CameraBoneCount] = { 0.0f, 0.4f, 0.6f, 0.0f };
static constexpr float AIMER_PITCH_LIMIT = 85.0f * DEGREES_TO_RADIANS;

// Aimer relative to its parent, standing and crouched, for most weapons
static constexpr Vector3 STANDING_AIMER = { 3.11f, 64.22f, 15.31f };
static constexpr Vector3 CROUCH_AIMER = { 4.60f, 2.05f, 17.39f };

// CPlayerBodyMgr::UpdateAimTracking
static constexpr float AIM_DISTANCE = 10000.0f;

static DWORD weaponCameraLTDatabaseAddr = 0;
static DWORD trackedBody = 0;
static bool hasCameraNodes = false;
static bool hasCameraNodesFailed = false;
static DWORD cameraSocket = 0;
static DWORD cameraNodes[1 + CameraBoneCount] = {};
static DWORD aimerNodes[2] = {};
static bool hasAimerNodes = false;
static Vector3 socketOffset;

static double weaponChangedTime = 0.0;
static int weaponPose = UnknownPose;
static int pendingWeaponPose = UnknownPose;
static bool hasPendingWeaponPose = false;
static bool hasPreviousPose = false;
static Rotation previousTwist;
static Vector3 previousBodySocket;
static bool isBlending = false;
static Vector3 blendOffset;
static double blendStartTime = 0.0;

// =============================
// UnifyWeaponCameraPosition
// =============================

// q and -q are the same rotation
static float GetAngleBetween(const Rotation& a, const Rotation& b)
{
	return 2.0f * acosf(std::min(fabsf(a.Dot(b)), 1.0f)) * EngineInterface::kRadiansToDegrees;
}

static Rotation GetPartialRotation(const Rotation& rotation, float amount)
{
	if (amount >= 1.0f)
		return rotation;

	Rotation start = rotation.w < 0.0f ? Rotation{ 0.0f, 0.0f, 0.0f, -1.0f } : Rotation{};
	return Rotation{ start.x + (rotation.x - start.x) * amount, start.y + (rotation.y - start.y) * amount, start.z + (rotation.z - start.z) * amount, start.w + (rotation.w - start.w) * amount }.Normalized();
}

static float GetSmoothstep(float t)
{
	t = std::clamp(t, 0.0f, 1.0f);
	return t * t * (3.0f - 2.0f * t);
}

static Rotation GetTwist(const CameraPose& pose)
{
	return (pose.bones[TorsoCamBone].m_rRot.Conjugate() * pose.bones[UpperTorsoCamBone].m_rRot).Normalized();
}

static Rotation GetPelvis(const CameraPose& pose)
{
	return (pose.transRotation.Conjugate() * pose.bones[PelvisCamBone].m_rRot).Normalized();
}

// Neither the aim tracker nor the lean turn Pelvis_cam
static float GetStandingWeight(const CameraPose& pose)
{
	float angle = GetAngleBetween(GetPelvis(pose), STANDING_PELVIS);
	return 1.0f - GetSmoothstep((angle - STANDING_FULL_ANGLE) / (STANDING_NONE_ANGLE - STANDING_FULL_ANGLE));
}

static float GetMinigunCrouchWeight(const CameraPose& pose)
{
	float angle = GetAngleBetween(GetPelvis(pose), MINIGUN_CROUCH_RESTS[PelvisCamBone]);
	return 1.0f - GetSmoothstep((angle - MINIGUN_CROUCH_FULL_ANGLE) / (MINIGUN_CROUCH_NONE_ANGLE - MINIGUN_CROUCH_FULL_ANGLE));
}

static Rotation GetRestingTwist(int pose, bool isCrouched)
{
	bool isKnown = pose >= 0 && pose < WeaponPoseCount;
	if (isCrouched)
		return isKnown && WEAPON_RESTS[pose].hasCannonCrouch ? CANNON_CROUCH_UPPER_TORSO : CROUCH_RESTS[UpperTorsoCamBone];

	return isKnown ? WEAPON_RESTS[pose].standingTwist : STANDING_TWIST;
}

static int FindRestingPose(const Rotation& twist)
{
	if (GetAngleBetween(twist, STANDING_TWIST) <= REST_TWIST_TOLERANCE)
		return StandardPose;

	for (int i = 0; i < WeaponPoseCount; i++)
	{
		if (GetAngleBetween(twist, WEAPON_RESTS[i].standingTwist) <= REST_TWIST_TOLERANCE)
			return i;
	}

	return UnknownPose;
}

// CNodeTracker::NodeControllerCB turns the aimer about its X axis by the pitch of the target
static Rotation GetAimTurn(const LTRigidTransform& aimer, const Vector3& target, float weight)
{
	Vector3 direction = aimer.m_rRot.Conjugate().Rotate(target - aimer.m_vPos);
	float length = direction.Length();
	if (length <= 0.0f)
		return {};

	float pitch = std::clamp(asinf(std::clamp(direction.y / length, -1.0f, 1.0f)), -AIMER_PITCH_LIMIT, AIMER_PITCH_LIMIT);
	float half = -0.5f * weight * pitch;
	return (aimer.m_rRot * Rotation{ sinf(half), 0.0f, 0.0f, cosf(half) } * aimer.m_rRot.Conjugate()).Normalized();
}

// The twist jumps between two resting rotations on the frame the select animation starts
static void UpdateWeaponPose(const CameraPose& pose, const Rotation& twist, bool hasJumped, bool isSwitching)
{
	// Looking up or down changes the twist
	if (weaponPose == UnknownPose)
	{
		if (GetStandingWeight(pose) >= 0.99f)
		{
			weaponPose = FindRestingPose(twist);
		}

		if (weaponPose == UnknownPose && hasPendingWeaponPose)
		{
			weaponPose = pendingWeaponPose;
			hasPendingWeaponPose = false;
		}
	}

	if (!hasPendingWeaponPose)
		return;

	bool isCrouched = GetStandingWeight(pose) < 0.5f;
	Rotation to = GetRestingTwist(pendingWeaponPose, isCrouched);

	// Weapons that rest the same way have no jump to wait for
	bool isTaken = !isSwitching || GetAngleBetween(GetRestingTwist(weaponPose, isCrouched), to) < 0.01f;

	// conjugate(twist before) * twist after = conjugate(rest before) * rest after, the pose in use can differ from the known one
	if (!isTaken && hasJumped)
	{
		Rotation jump = (previousTwist.Conjugate() * twist).Normalized();
		for (int from = StandardPose; from < WeaponPoseCount && !isTaken; from++)
		{
			Rotation rest = GetRestingTwist(from, isCrouched);
			if (GetAngleBetween(rest, to) > SNAP_TOLERANCE)
			{
				isTaken = GetAngleBetween(jump, (rest.Conjugate() * to).Normalized()) <= SNAP_TOLERANCE;
			}
		}
	}

	if (isTaken)
	{
		weaponPose = pendingWeaponPose;
		hasPendingWeaponPose = false;
	}
}

// The aim tracker and the lean turn Torso_cam and Upper_torso_cam on the left, the corrections are applied on the right
static Vector3 GetUnifyOffset(const CameraPose& pose)
{
	Rotation corrections[CameraBoneCount] = {};
	bool hasCorrection = false;

	float standingWeight = GetStandingWeight(pose);
	if (weaponPose >= 0 && standingWeight > 0.0f)
	{
		corrections[UpperTorsoCamBone] = GetPartialRotation((WEAPON_RESTS[weaponPose].standingTwist.Conjugate() * STANDING_TWIST).Normalized(), standingWeight);
		hasCorrection = true;
	}

	float crouchedWeight = 1.0f - standingWeight;
	if (weaponPose >= 0 && WEAPON_RESTS[weaponPose].hasCannonCrouch && crouchedWeight > 0.0f)
	{
		corrections[UpperTorsoCamBone] = GetPartialRotation((CANNON_CROUCH_UPPER_TORSO.Conjugate() * CROUCH_RESTS[UpperTorsoCamBone]).Normalized(), crouchedWeight) * corrections[UpperTorsoCamBone];
		corrections[NeckCamBone] = GetPartialRotation((CANNON_CROUCH_NECK.Conjugate() * CROUCH_RESTS[NeckCamBone]).Normalized(), crouchedWeight);
		hasCorrection = true;
	}

	float minigunWeight = GetMinigunCrouchWeight(pose);
	if (minigunWeight > 0.0f)
	{
		for (int i = 0; i < UpperTorsoCamBone; i++)
		{
			corrections[i] = GetPartialRotation((MINIGUN_CROUCH_RESTS[i].Conjugate() * CROUCH_RESTS[i]).Normalized(), minigunWeight);
		}

		hasCorrection = true;
	}

	if (!hasCorrection && !pose.hasAimer)
		return {};

	LTRigidTransform aimer = { {}, pose.aimerParent.m_rRot };
	if (pose.hasAimer)
	{
		Vector3 local = CROUCH_AIMER + (STANDING_AIMER - CROUCH_AIMER) * standingWeight;
		aimer.m_vPos = pose.aimerParent.m_vPos + pose.aimerParent.m_rRot.Rotate(local);
	}

	// x -> rotation * x + translation, each bone turns about its pivot after the bones above it
	Rotation rotation;
	Vector3 translation;
	for (int i = 0; i < CameraBoneCount; i++)
	{
		const LTRigidTransform& bone = pose.bones[i];
		Vector3 pivot = rotation.Rotate(bone.m_vPos) + translation;
		if (pose.hasAimer && TRACK_WEIGHTS[i] > 0.0f)
		{
			Rotation tracked = GetAimTurn(pose.aimer, pose.aimTarget, TRACK_WEIGHTS[i]);
			rotation = (GetAimTurn(aimer, pose.aimTarget, TRACK_WEIGHTS[i]) * rotation * tracked.Conjugate()).Normalized();
		}

		Rotation boneRotation = rotation * bone.m_rRot;
		Rotation turn = (boneRotation * corrections[i] * boneRotation.Conjugate()).Normalized();
		rotation = (turn * rotation).Normalized();
		translation = pivot - rotation.Rotate(bone.m_vPos);
	}

	return rotation.Rotate(pose.socket) + translation - pose.socket;
}

static Vector3 GetBlendOffset(double now)
{
	if (!isBlending)
		return {};

	float t = static_cast<float>((now - blendStartTime) / SMOOTHING_TIME);
	if (t >= 1.0f || t < 0.0f)
	{
		isBlending = false;
		return {};
	}

	return blendOffset * (1.0f - GetSmoothstep(t));
}

// Relative to the body, so moving and turning are not eased
static Vector3 GetSmoothingOffset(const CameraPose& pose, const Vector3& unifyOffset, bool hasJumped, bool isSwitching, double now)
{
	Vector3 bodySocket = pose.bodyRotation.Conjugate().Rotate(pose.socket + unifyOffset - pose.bodyPosition);
	if (hasPreviousPose && isSwitching && hasJumped)
	{
		Vector3 jump = previousBodySocket - bodySocket;
		if (jump.Length() <= MAX_SMOOTHED_JUMP)
		{
			blendOffset = GetBlendOffset(now) + jump;
			blendStartTime = now;
			isBlending = true;
		}
	}

	previousBodySocket = bodySocket;
	return pose.bodyRotation.Rotate(GetBlendOffset(now));
}

static void InterruptCameraTracking()
{
	hasPreviousPose = false;
	isBlending = false;
}

static Vector3 UpdateSocketOffset(const CameraPose& pose, double now)
{
	Rotation twist = GetTwist(pose);
	bool isSwitching = now - weaponChangedTime < WEAPON_SWITCH_TIME;
	bool hasJumped = hasPreviousPose && GetAngleBetween(twist, previousTwist) > TWIST_JUMP_ANGLE;

	UpdateWeaponPose(pose, twist, hasJumped, isSwitching);

	// CClientWeapon::m_bDisabled, the body poses without a weapon in hand are no weapon's
	DWORD clientWeaponMgr = *(DWORD*)g_State.clientWeaponMgrAddr;
	int weapon = clientWeaponMgr ? GetCurrentClientWeapon(clientWeaponMgr) : 0;
	Vector3 offset;
	if (weapon && !*(bool*)(weapon + 0x223))
	{
		offset = GetUnifyOffset(pose);
	}

	offset = offset + GetSmoothingOffset(pose, offset, hasJumped, isSwitching, now);

	previousTwist = twist;
	hasPreviousPose = true;
	return offset;
}

// First person camera on the living player body, not driven by a scripted animation
static DWORD GetTrackedBody(int playerCamera, int eCameraDesc)
{
	// CPlayerMgr::m_ePlayerState, CPlayerCamera::m_eCameraMode
	DWORD playerMgr = *(DWORD*)g_State.playerMgrAddr;
	if (!playerMgr || *(int*)(playerMgr + 0x30) != PlayerStateAlive || *(int*)(playerCamera + 0x114) == CameraModeFollow)
		return 0;

	if (eCameraDesc == CameraDescRotation || eCameraDesc == CameraDescRotationAim)
		return 0;

	// CPlayerCamera::m_hTarget
	return *(DWORD*)(playerCamera + 0xE8);
}

static bool FindCameraNodes(DWORD modelLT, DWORD hBody)
{
	if (EngineInterface::CallOffset<int>(modelLT, EngineInterface::Model_GetSocket, hBody, "Camera", &cameraSocket) != 0)
		return false;

	for (int i = 0; i < 1 + CameraBoneCount; i++)
	{
		if (EngineInterface::CallOffset<int>(modelLT, EngineInterface::Model_GetNode, hBody, CameraNodeNames[i], &cameraNodes[i]) != 0)
			return false;
	}

	hasAimerNodes = true;
	for (int i = 0; i < 2; i++)
	{
		hasAimerNodes = hasAimerNodes && EngineInterface::CallOffset<int>(modelLT, EngineInterface::Model_GetNode, hBody, AimerNodeNames[i], &aimerNodes[i]) == 0;
	}

	return true;
}

static bool ReadCameraPose(DWORD client, DWORD modelLT, DWORD hBody, CameraPose& pose)
{
	LTTransform socket;
	if (EngineInterface::CallOffset<int>(modelLT, EngineInterface::Model_GetSocketTransform, hBody, cameraSocket, &socket, true) != 0)
		return false;

	LTTransform nodes[1 + CameraBoneCount];
	for (int i = 0; i < 1 + CameraBoneCount; i++)
	{
		if (EngineInterface::CallOffset<int>(modelLT, EngineInterface::Model_GetNodeTransform, hBody, cameraNodes[i], &nodes[i], true) != 0)
			return false;
	}

	if (EngineInterface::Call<int>(client, EngineInterface::Slot::GetObjectPos, hBody, &pose.bodyPosition) != 0 ||
		EngineInterface::Call<int>(client, EngineInterface::Slot::GetObjectRotation, hBody, &pose.bodyRotation) != 0)
		return false;

	pose.socket = socket.m_vPos;
	pose.transRotation = nodes[0].m_rRot;
	for (int i = 0; i < CameraBoneCount; i++)
	{
		pose.bones[i] = { nodes[1 + i].m_vPos, nodes[1 + i].m_rRot };
	}

	LTTransform aimer[2];
	pose.hasAimer = hasAimerNodes;
	for (int i = 0; i < 2 && pose.hasAimer; i++)
	{
		pose.hasAimer = EngineInterface::CallOffset<int>(modelLT, EngineInterface::Model_GetNodeTransform, hBody, aimerNodes[i], &aimer[i], true) == 0;
	}

	pose.aimer = { aimer[0].m_vPos, aimer[0].m_rRot };
	pose.aimerParent = { aimer[1].m_vPos, aimer[1].m_rRot };
	return true;
}

// The aim tracker aimed from the camera of the last frame
static bool ReadAimTarget(DWORD client, int playerCamera, Vector3& target)
{
	// CPlayerCamera::m_hCamera
	DWORD hCamera = *(DWORD*)(playerCamera + 0xC);
	Vector3 position;
	Rotation rotation;
	if (!hCamera ||
		EngineInterface::Call<int>(client, EngineInterface::Slot::GetObjectPos, hCamera, &position) != 0 ||
		EngineInterface::Call<int>(client, EngineInterface::Slot::GetObjectRotation, hCamera, &rotation) != 0)
		return false;

	target = position + rotation.Rotate({ 0.0f, 0.0f, AIM_DISTANCE });
	return true;
}

static Vector3 GetSocketOffset(int playerCamera, int eCameraDesc)
{
	DWORD client = EngineInterface::GetClient();
	DWORD modelLT = GetModelLT();
	DWORD hBody = GetTrackedBody(playerCamera, eCameraDesc);
	if (!client || !modelLT || !hBody)
	{
		InterruptCameraTracking();
		return {};
	}

	// A new level, a loaded save or another body
	if (hBody != trackedBody)
	{
		trackedBody = hBody;
		hasCameraNodes = false;
		hasCameraNodesFailed = false;
		InterruptCameraTracking();
	}

	// Custom models can have no camera nodes
	if (!hasCameraNodes && !hasCameraNodesFailed)
	{
		hasCameraNodes = FindCameraNodes(modelLT, hBody);
		hasCameraNodesFailed = !hasCameraNodes;
	}

	CameraPose pose;
	if (!hasCameraNodes || !ReadCameraPose(client, modelLT, hBody, pose))
	{
		InterruptCameraTracking();
		return {};
	}

	pose.hasAimer = pose.hasAimer && ReadAimTarget(client, playerCamera, pose.aimTarget);
	return UpdateSocketOffset(pose, SystemHelper::GetTimeSeconds());
}

static void __fastcall GetTargetSocketPosRot_Hook(int thisPtr, int, float* vPos, float* rRot, int eCameraDesc)
{
	GetTargetSocketPosRot(thisPtr, vPos, rRot, eCameraDesc);

	socketOffset = GetSocketOffset(thisPtr, eCameraDesc);
	vPos[0] += socketOffset.x;
	vPos[1] += socketOffset.y;
	vPos[2] += socketOffset.z;
}

// The Torso node in model space, the arms and the weapon follow the camera
static void __cdecl HeadBobNodeControl_Hook(const NodeControlData* data, void* pUserData)
{
	HeadBobNodeControl(data, pUserData);

	const LTTransform& model = *data->m_pModelTransform;
	if (model.m_fScale != 0.0f)
	{
		Vector3& position = data->m_pNodeTransform->m_vPos;
		position = position + model.m_rRot.Conjugate().Rotate(socketOffset) * (1.0f / model.m_fScale);
	}
}

static void __fastcall HandleWeaponChanged_Hook(int thisPtr, int, int hWeapon, int hAmmo, bool bImmediateSwitch)
{
	DWORD database = *(DWORD*)weaponCameraLTDatabaseAddr;
	const char* name = database && hWeapon ? EngineInterface::CallOffset<const char*>(database, EngineInterface::Database_GetRecordName, hWeapon) : nullptr;

	int pose = StandardPose;
	for (const WeaponPoseName& weapon : WeaponPoseNames)
	{
		if (name && _stricmp(name, weapon.name) == 0)
		{
			pose = weapon.pose;
			break;
		}
	}

	if (pose != KeepPose)
	{
		weaponChangedTime = SystemHelper::GetTimeSeconds();
		pendingWeaponPose = pose;
		hasPendingWeaponPose = true;
	}

	HandleWeaponChanged(thisPtr, hWeapon, hAmmo, bImmediateSwitch);
}
