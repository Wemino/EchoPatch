#pragma once

#include <cmath>

// =========================
// Weapon camera position
// =========================

// The camera is the "Camera" socket of the player body, at the end of the trans_cam > Pelvis_cam > Torso_cam >
// Upper_torso_cam > Neck_cam > Head_cam > Eye_cam chain the weapon animations pose
// Standing, a few weapons rest Upper_torso_cam differently, so the view jumps when they're selected:
//   Shotgun, Chain Lightning Gun   2.6 units to the right
//   SMG, Minigun                   1.9 units to the left
//   Laser Carbine                  11.8 units left, down and forward
// Crouched, the SMG, Minigun, Cannon, Missile Launcher, Plasma weapon and Grenade Launcher rest Upper_torso_cam and
// Neck_cam differently (a bump of up to 0.2 units), and the Minigun also Pelvis_cam and Torso_cam (13 units)
// The aim tracker and lean turn Torso_cam and Upper_torso_cam from the left, so corrections are applied on the right
// No engine dependency, so the math can be tested on its own
namespace WeaponCameraMath
{
    // Same layout as the engine vector and quaternion
    struct Vec3
    {
        float x = 0.0f, y = 0.0f, z = 0.0f;

        Vec3 operator+(const Vec3& o) const { return { x + o.x, y + o.y, z + o.z }; }
        Vec3 operator-(const Vec3& o) const { return { x - o.x, y - o.y, z - o.z }; }
        Vec3 operator*(float s) const { return { x * s, y * s, z * s }; }
        float Length() const { return sqrtf(x * x + y * y + z * z); }
    };

    struct Quat
    {
        float x = 0.0f, y = 0.0f, z = 0.0f, w = 1.0f;

        Quat operator*(const Quat& o) const
        {
            return
            {
                w * o.x + x * o.w + y * o.z - z * o.y,
                w * o.y - x * o.z + y * o.w + z * o.x,
                w * o.z + x * o.y - y * o.x + z * o.w,
                w * o.w - x * o.x - y * o.y - z * o.z
            };
        }

        Quat Conjugate() const { return { -x, -y, -z, w }; }
        float Dot(const Quat& o) const { return x * o.x + y * o.y + z * o.z + w * o.w; }

        Quat Normalized() const
        {
            float length = sqrtf(Dot(*this));
            return length > 0.0f ? Quat{ x / length, y / length, z / length, w / length } : Quat{};
        }

        // Same as LTRotation::RotateVector (q * v * q')
        Vec3 Rotate(const Vec3& v) const
        {
            Vec3 t = { 2.0f * (y * v.z - z * v.y), 2.0f * (z * v.x - x * v.z), 2.0f * (x * v.y - y * v.x) };
            Vec3 c = { y * t.z - z * t.y, z * t.x - x * t.z, x * t.y - y * t.x };
            return v + t * w + c;
        }
    };

    static_assert(sizeof(Vec3) == 12, "LTVector layout");
    static_assert(sizeof(Quat) == 16, "LTRotation layout");

    // Angle between two rotations in degrees, q and -q being the same rotation
    inline float AngleBetween(const Quat& a, const Quat& b)
    {
        float d = fabsf(a.Dot(b));
        if (d > 1.0f) d = 1.0f;
        return 2.0f * acosf(d) * (180.0f / 3.14159265f);
    }

    // Fraction of 'q' applied, from the identity
    inline Quat Partial(const Quat& q, float amount)
    {
        if (amount >= 1.0f) return q;
        Quat start = q.w < 0.0f ? Quat{ 0.0f, 0.0f, 0.0f, -1.0f } : Quat{};
        return Quat
        {
            start.x + (q.x - start.x) * amount,
            start.y + (q.y - start.y) * amount,
            start.z + (q.z - start.z) * amount,
            start.w + (q.w - start.w) * amount
        }.Normalized();
    }

    inline float Smoothstep(float t)
    {
        t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
        return t * t * (3.0f - 2.0f * t);
    }

    // =========================
    // Poses from the game data
    // =========================

    // Pelvis_cam relative to trans_cam while standing, the same for every weapon (17 degrees or more crouched)
    constexpr Quat kStandingPelvis = { 0.464551f, -0.329263f, -0.617478f, 0.542678f };

    // Resting Upper_torso_cam rotation relative to Torso_cam while standing, used by most weapons
    constexpr Quat kStandingTwist = { -0.136265f, -0.047914f, -0.028413f, 0.989105f };

    // Weapons whose camera bones rest differently from the others, standing or crouched
    enum WeaponPose
    {
        kPoseShotgun,   // Shotgun, Chain Lightning Gun
        kPoseSMG,       // SMG, Minigun
        kPoseLaser,     // Laser Carbine
        kPoseCannon,    // Cannon, Missile Launcher, Plasma weapon, Grenade Launcher
        kPoseCount,

        kPoseStandard = -1,  // every other weapon
        kPoseUnknown = -2,   // nothing known yet
        kPoseKeep = -3,      // thrown items: the hands keep the current weapon's animations
    };

    struct WeaponRest
    {
        Quat standingTwist;  // Upper_torso_cam relative to Torso_cam while standing
        bool cannonCrouch;   // crouched with the Cannon's Upper_torso_cam and Neck_cam
    };

    constexpr WeaponRest kPoseRests[kPoseCount] =
    {
        { { -0.222630f, -0.034547f, -0.031739f, 0.973774f }, false },
        { { -0.103853f, -0.038117f, -0.027344f, 0.993486f }, true },
        { {  0.000000f,  0.000000f, -0.145513f, 0.989356f }, false },
        { kStandingTwist,                                     true },
    };

    // Tuning
    constexpr float kRestTwistTolerance = 0.75f;  // degrees, to recognize a resting pose when nothing else is known
    constexpr float kSnapTolerance = 2.5f;        // degrees, the jump between two resting poses
    constexpr float kStandingFull = 3.0f;         // degrees of pelvis turn, full correction below
    constexpr float kStandingNone = 10.0f;        // degrees of pelvis turn, no correction above
    constexpr float kMinigunCrouchFull = 1.0f;    // degrees of pelvis from the Minigun's crouch, full correction below
    constexpr float kMinigunCrouchNone = 5.0f;    // no correction above (the other crouch is 11 degrees away)
    constexpr float kTwistJump = 1.0f;            // degrees in one frame, a new upper body pose
    constexpr float kMaxSmoothedJump = 32.0f;     // units, larger jumps are not smoothed
    constexpr double kSwitchWindow = 2.0;         // seconds after a weapon change (deselect animations last up to 0.9s)
    constexpr float kSmoothSeconds = 0.15f;       // time the jump of a weapon change is eased over

    // Camera bones corrected, from the root
    enum CameraBone { kBonePelvis, kBoneTorso, kBoneUpperTorso, kBoneNeck, kBoneCount };

    // Crouched resting rotations relative to the parent bone, of the Assault Rifle and most other weapons
    constexpr Quat kCrouchRest[kBoneCount] =
    {
        { -0.520219f,  0.288430f,  0.698019f, -0.398724f },
        { -0.010254f, -0.015198f, -0.110782f,  0.993683f },
        { -0.151036f, -0.036775f, -0.029115f,  0.987426f },
        {  0.338237f,  0.035768f, -0.202582f,  0.918302f },
    };

    // Upper_torso_cam and Neck_cam crouched with the weapons of kPoseCannon, the SMG and the Minigun
    constexpr Quat kCannonCrouchUpperTorso = { -0.103854f, -0.038118f, -0.027345f, 0.993500f };
    constexpr Quat kCannonCrouchNeck = { 0.261727f, 0.052278f, -0.198981f, 0.942961f };

    // Pelvis_cam and Torso_cam of the Minigun's crouch (all its crouch animations but melee)
    constexpr Quat kMinigunCrouchRest[kBoneUpperTorso] =
    {
        {  0.541520f, -0.231758f, -0.660298f,  0.465896f },
        {  0.058748f,  0.012513f, -0.117374f,  0.991272f },
    };

    inline Quat RestingTwist(int pose, bool crouched)
    {
        bool isKnown = pose >= 0 && pose < kPoseCount;
        if (crouched)
            return isKnown && kPoseRests[pose].cannonCrouch ? kCannonCrouchUpperTorso : kCrouchRest[kBoneUpperTorso];

        return isKnown ? kPoseRests[pose].standingTwist : kStandingTwist;
    }

    struct Bone
    {
        Vec3 position;
        Quat rotation;
    };

    // World space, as returned by the engine
    struct Pose
    {
        Vec3 socket;                 // "Camera" socket position
        Vec3 bodyPosition;           // player body object
        Quat bodyRotation;
        Quat transRotation;          // trans_cam
        Bone bones[kBoneCount];      // Pelvis_cam, Torso_cam, Upper_torso_cam, Neck_cam
        bool hasAimer = false;
        Bone aimer;                  // "aimer" node and its parent "null2"
        Bone aimerParent;
        Vec3 aimTarget;              // point the aim tracker aims at, ahead of the camera
    };

    // Aim tracker (TrackerNodes "Player"): weight of each camera bone, and the pitch limit of the aimer
    constexpr float kTrackWeights[kBoneCount] = { 0.0f, 0.4f, 0.6f, 0.0f };
    constexpr float kAimerPitchLimit = 85.0f * (3.14159265f / 180.0f);

    // Aimer position relative to its parent, standing and crouched, of the Assault Rifle and most other weapons
    constexpr Vec3 kStandingAimer = { 3.11f, 64.22f, 15.31f };
    constexpr Vec3 kCrouchAimer = { 4.60f, 2.05f, 17.39f };

    // CNodeTracker::NodeControllerCB: about the aimer's X axis by the pitch of the target seen from it
    inline Quat AimTurn(const Bone& aimer, const Vec3& target, float weight)
    {
        Vec3 direction = aimer.rotation.Conjugate().Rotate(target - aimer.position);
        float length = direction.Length();
        if (length <= 0.0f)
            return {};

        float sine = direction.y / length;
        float pitch = asinf(sine < -1.0f ? -1.0f : (sine > 1.0f ? 1.0f : sine));
        pitch = pitch < -kAimerPitchLimit ? -kAimerPitchLimit : (pitch > kAimerPitchLimit ? kAimerPitchLimit : pitch);

        float half = -0.5f * weight * pitch;
        return (aimer.rotation * Quat{ sinf(half), 0.0f, 0.0f, cosf(half) } * aimer.rotation.Conjugate()).Normalized();
    }

    class Tracker
    {
    public:
        // Camera tracking stops (death, scripted camera): forget the motion, keep the weapon pose
        void Interrupt()
        {
            m_hasPrevious = false;
            m_isBlending = false;
        }

        // 'pose' of the new weapon: a WeaponPose
        void OnWeaponChanged(double now, int pose)
        {
            // Thrown items play the current weapon's animations: nothing changes
            if (pose == kPoseKeep)
                return;

            m_weaponChangedTime = now;
            m_pendingPose = pose;
            m_hasPending = true;
        }

        // World space offset to add to the camera position
        Vec3 Update(const Pose& pose, double now, bool unify)
        {
            Quat twist = GetTwist(pose);
            bool isSwitching = now - m_weaponChangedTime < kSwitchWindow;
            bool hasJumped = m_hasPrevious && AngleBetween(twist, m_previousTwist) > kTwistJump;

            UpdateWeaponPose(pose, twist, hasJumped, isSwitching);

            Vec3 offset;
            if (unify)
                offset = GetUnifyOffset(pose, m_pose);
            offset = offset + GetSmoothingOffset(pose, offset, hasJumped, now, isSwitching);

            m_previousTwist = twist;
            m_hasPrevious = true;

            return offset;
        }

    private:
        // Upper_torso_cam relative to Torso_cam
        static Quat GetTwist(const Pose& pose)
        {
            return (pose.bones[kBoneTorso].rotation.Conjugate() * pose.bones[kBoneUpperTorso].rotation).Normalized();
        }

        static Quat GetPelvis(const Pose& pose)
        {
            return (pose.transRotation.Conjugate() * pose.bones[kBonePelvis].rotation).Normalized();
        }

        // 1 standing, 0 crouched, from the turn of Pelvis_cam
        static float StandingWeight(const Pose& pose)
        {
            float angle = AngleBetween(GetPelvis(pose), kStandingPelvis);
            return 1.0f - Smoothstep((angle - kStandingFull) / (kStandingNone - kStandingFull));
        }

        // 1 in the Minigun's crouch, from Pelvis_cam, which neither the aim tracker nor lean turn
        static float MinigunCrouchWeight(const Pose& pose)
        {
            float angle = AngleBetween(GetPelvis(pose), kMinigunCrouchRest[kBonePelvis]);
            return 1.0f - Smoothstep((angle - kMinigunCrouchFull) / (kMinigunCrouchNone - kMinigunCrouchFull));
        }

        static int MatchRestingTwist(const Quat& twist)
        {
            if (AngleBetween(twist, kStandingTwist) <= kRestTwistTolerance)
                return kPoseStandard;

            for (int i = 0; i < kPoseCount; i++)
            {
                if (AngleBetween(twist, kPoseRests[i].standingTwist) <= kRestTwistTolerance)
                    return i;
            }

            return kPoseUnknown;
        }

        // Taken on the frame the select animation starts, recognized by the twist jumping between two resting
        // rotations: twist = K * rest, so conjugate(twist before) * twist after = conjugate(rest before) * rest after
        void UpdateWeaponPose(const Pose& pose, const Quat& twist, bool hasJumped, bool isSwitching)
        {
            // Nothing known yet (game started or loaded with a weapon in hand)
            if (m_pose == kPoseUnknown)
            {
                if (StandingWeight(pose) >= 0.99f)
                {
                    m_pose = MatchRestingTwist(twist);
                }

                // Not recognized (looking up or down changes the twist): the weapon in hand is the one last given
                if (m_pose == kPoseUnknown && m_hasPending)
                {
                    m_pose = m_pendingPose;
                    m_hasPending = false;
                }
            }

            if (m_hasPending)
            {
                bool crouched = StandingWeight(pose) < 0.5f;
                Quat to = RestingTwist(m_pendingPose, crouched);

                // Weapons resting the same way: the select animation can't be seen, and doesn't move the camera
                bool isTaken = !isSwitching || AngleBetween(RestingTwist(m_pose, crouched), to) < 0.01f;

                // From any resting pose, the one in use isn't always the one shown
                if (!isTaken && hasJumped)
                {
                    Quat actual = (m_previousTwist.Conjugate() * twist).Normalized();
                    for (int from = kPoseStandard; from < kPoseCount && !isTaken; from++)
                    {
                        Quat rest = RestingTwist(from, crouched);
                        if (AngleBetween(rest, to) > kSnapTolerance)
                            isTaken = AngleBetween(actual, (rest.Conjugate() * to).Normalized()) <= kSnapTolerance;
                    }
                }

                if (isTaken)
                {
                    m_pose = m_pendingPose;
                    m_hasPending = false;
                }
            }
        }

        // Resting rotations swapped for the standard ones on the right, keeping tracking, lean and the animation
        static Vec3 GetUnifyOffset(const Pose& pose, int weaponPose)
        {
            Quat corrections[kBoneCount] = {};
            bool hasCorrection = false;

            float standingWeight = StandingWeight(pose);
            if (weaponPose >= 0 && standingWeight > 0.0f)
            {
                corrections[kBoneUpperTorso] = Partial((kPoseRests[weaponPose].standingTwist.Conjugate() * kStandingTwist).Normalized(), standingWeight);
                hasCorrection = true;
            }

            float crouchedWeight = 1.0f - standingWeight;
            if (weaponPose >= 0 && kPoseRests[weaponPose].cannonCrouch && crouchedWeight > 0.0f)
            {
                corrections[kBoneUpperTorso] = Partial((kCannonCrouchUpperTorso.Conjugate() * kCrouchRest[kBoneUpperTorso]).Normalized(), crouchedWeight) * corrections[kBoneUpperTorso];
                corrections[kBoneNeck] = Partial((kCannonCrouchNeck.Conjugate() * kCrouchRest[kBoneNeck]).Normalized(), crouchedWeight);
                hasCorrection = true;
            }

            float minigunWeight = MinigunCrouchWeight(pose);
            if (minigunWeight > 0.0f)
            {
                for (int i = 0; i < kBoneUpperTorso; i++)
                    corrections[i] = Partial((kMinigunCrouchRest[i].Conjugate() * kCrouchRest[i]).Normalized(), minigunWeight);
                hasCorrection = true;
            }

            if (!hasCorrection && !pose.hasAimer)
                return {};

            // The aimer of the other weapons, in the same posture
            Bone aimer = { {}, pose.aimerParent.rotation };
            if (pose.hasAimer)
            {
                Vec3 local = kCrouchAimer + (kStandingAimer - kCrouchAimer) * standingWeight;
                aimer.position = pose.aimerParent.position + pose.aimerParent.rotation.Rotate(local);
            }

            // x -> rotation * x + translation, each bone turned about its pivot after the bones above
            Quat rotation;
            Vec3 translation;
            for (int i = 0; i < kBoneCount; i++)
            {
                const Bone& bone = pose.bones[i];
                Vec3 pivot = rotation.Rotate(bone.position) + translation;
                if (pose.hasAimer && kTrackWeights[i] > 0.0f)
                {
                    Quat tracked = AimTurn(pose.aimer, pose.aimTarget, kTrackWeights[i]);
                    rotation = (AimTurn(aimer, pose.aimTarget, kTrackWeights[i]) * rotation * tracked.Conjugate()).Normalized();
                }

                Quat boneRotation = rotation * bone.rotation;
                Quat turn = (boneRotation * corrections[i] * boneRotation.Conjugate()).Normalized();
                rotation = (turn * rotation).Normalized();
                translation = pivot - rotation.Rotate(bone.position);
            }

            return rotation.Rotate(pose.socket) + translation - pose.socket;
        }

        Vec3 GetBlendOffset(double now)
        {
            if (!m_isBlending)
                return {};

            float t = static_cast<float>((now - m_blendStart) / kSmoothSeconds);
            if (t >= 1.0f || t < 0.0f)
            {
                m_isBlending = false;
                return {};
            }

            return m_blendOffset * (1.0f - Smoothstep(t));
        }

        // Eases the jump of a weapon change, relative to the body so moving and turning aren't affected
        Vec3 GetSmoothingOffset(const Pose& pose, const Vec3& unifyOffset, bool hasJumped, double now, bool isSwitching)
        {
            Quat toBody = pose.bodyRotation.Conjugate();
            Vec3 local = toBody.Rotate(pose.socket + unifyOffset - pose.bodyPosition);

            if (m_hasPrevious && isSwitching && hasJumped)
            {
                Vec3 jump = m_previousLocal - local;
                if (jump.Length() <= kMaxSmoothedJump)
                {
                    m_blendOffset = GetBlendOffset(now) + jump;
                    m_blendStart = now;
                    m_isBlending = true;
                }
            }

            m_previousLocal = local;
            return pose.bodyRotation.Rotate(GetBlendOffset(now));
        }

        // Weapon change
        double m_weaponChangedTime = -1.0e9;
        int m_pose = kPoseUnknown;
        int m_pendingPose = kPoseUnknown;
        bool m_hasPending = false;

        // Previous frame
        bool m_hasPrevious = false;
        Quat m_previousTwist;
        Vec3 m_previousLocal;

        // Smoothing
        bool m_isBlending = false;
        Vec3 m_blendOffset;
        double m_blendStart = 0.0;
    };
}
