#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"

#include <algorithm>
#include <unordered_map>
#include <vector>
#include <emmintrin.h>

void(__thiscall* PhysicsSimUpdate)(uintptr_t, float, float, unsigned int) = nullptr;
int(__thiscall* PhysicsSimTerm)(uintptr_t) = nullptr;
int(__thiscall* PhysicsSimStepForward)(uintptr_t, float, float, unsigned int) = nullptr;
int(__thiscall* hkWorldStepDeltaTime)(uintptr_t, float) = nullptr;
uint8_t(__thiscall* RigidBodyKeyframe)(uintptr_t, const float*, float) = nullptr;
void* RigidBodySoftKeyframe = nullptr;
int(__thiscall* RigidBodyTerm)(uintptr_t) = nullptr;
int(__thiscall* RigidBodyTeleport)(uintptr_t, const float*) = nullptr;
void(__thiscall* RigidBodySetKeyframed)(uintptr_t, bool) = nullptr;
int(__thiscall* RigidBodyApplyForce)(uintptr_t, const float*, const float*) = nullptr;
int(__thiscall* RigidBodyApplyTorque)(uintptr_t, const float*) = nullptr;
void(__thiscall* BreakableBuildJacobian)(uintptr_t, uintptr_t, uintptr_t) = nullptr;
void(__thiscall* RigidBodyMarkTransformDirty)(uintptr_t) = nullptr;
void(__thiscall* ObjectMarkAttachmentsDirty)(uintptr_t) = nullptr;

// =========================
// Constants
// =========================

// hkWorld
static constexpr uintptr_t OFF_WORLD_ACTIVE_ISLANDS = 0x08;
static constexpr uintptr_t OFF_WORLD_SLEEP_CHECK_INTERVAL = 0x30;
static constexpr uintptr_t OFF_WORLD_ISLAND_LISTENERS = 0x78;
static constexpr uintptr_t OFF_WORLD_SOLVER_STEPS = 0x17C;
static constexpr uintptr_t OFF_WORLD_SOLVER_INV_STEPS = 0x180;
static constexpr uintptr_t OFF_WORLD_QUERY_INV_STEPS = 0x1AC;

// hkSimulationIsland
static constexpr uintptr_t OFF_ISLAND_IS_ACTIVE = 0x29;
static constexpr uintptr_t OFF_ISLAND_STILL_CHECKS = 0x2C;
static constexpr uintptr_t OFF_ISLAND_SLEEP_CHECK_TIME = 0x34;
static constexpr uintptr_t OFF_ISLAND_LONG_SLEEP_CHECK_TIME = 0x38;
static constexpr uintptr_t OFF_ISLAND_ENTITIES = 0x3C;

// hkRigidBody
static constexpr uintptr_t OFF_ENTITY_WORLD = 0x08;
static constexpr uintptr_t OFF_ENTITY_SHAPE = 0x0C;
static constexpr uintptr_t OFF_ENTITY_COLLISION_FILTER = 0x28;
static constexpr uintptr_t OFF_ENTITY_PROPERTIES = 0x30;
static constexpr uintptr_t OFF_ENTITY_MOTION = 0x3C;
static constexpr uintptr_t OFF_ENTITY_REQUEST_INDEX = 0x42; // Padding
static constexpr uintptr_t OFF_ENTITY_ISLAND = 0x44;

// hkShape
static constexpr size_t VT_SHAPE_GET_AABB = 0x18 / 4;

// hkMotion
static constexpr uintptr_t OFF_MOTION_CENTER_OF_MASS_LOCAL = 0x20;
static constexpr uintptr_t OFF_MOTION_ROTATION = 0x30;
static constexpr uintptr_t OFF_MOTION_LINEAR_VELOCITY = 0x40;
static constexpr uintptr_t OFF_MOTION_ANGULAR_VELOCITY = 0x50;
static constexpr uintptr_t OFF_MOTION_CENTER_OF_MASS = 0x70;
static constexpr uintptr_t OFF_MOTION_TRANSFORM = 0x80;
static constexpr size_t VT_MOTION_GET_TYPE = 0x18 / 4;

// hkConstraint
static constexpr size_t VT_CONSTRAINT_GET_RESULTS = 0x14 / 4;
static constexpr size_t VT_CONSTRAINT_GET_RESULT_COUNT = 0x18 / 4;

// hkBreakableConstraint
static constexpr uintptr_t OFF_BREAKABLE_CONSTRAINT = 0x20;
static constexpr uintptr_t OFF_BREAKABLE_IS_BROKEN = 0x2C;
static constexpr uintptr_t OFF_BREAKABLE_LISTENER = 0x30;

static constexpr uintptr_t OFF_SIM_WORLD = 0x1C;
static constexpr uintptr_t OFF_RIGID_BODY_OWNER = 0x08;
static constexpr uintptr_t OFF_RIGID_BODY_ENTITY = 0x10;

static constexpr uintptr_t OFF_OWNER_NEXT_UPDATED = 0x50;
static constexpr size_t VT_OWNER_ON_PHYSICS_UPDATE = 0x38 / 4;

static constexpr int MOTION_DYNAMIC = 1;
static constexpr int MOTION_STABILIZED_BOX_INERTIA = 5;
static constexpr int MOTION_KEYFRAMED = 6;

static constexpr uint32_t COLLISION_GROUP_MASK = 0x1F;
static constexpr uint32_t COLLISION_GROUP_NON_SOLID = 1;

static constexpr float GAME_TO_HAVOK_SCALE = 0.01f;
static constexpr int MAX_TICKS_PER_FRAME = 8;
static constexpr float SNAP_DISTANCE = 4.0f;
static constexpr float AWAKE_SPEED = 0.5f;
static constexpr uint8_t STILL_CHECKS_BEFORE_SLEEP = 5;

static constexpr int MAX_SUBSTEPS = 4;
static constexpr float SUBSTEP_TRAVEL = 0.05f;
static constexpr float LIMB_RADIUS = 0.25f;
static constexpr int SUBSTEP_BODY_BUDGET = 256;
static constexpr int MAX_SUBSTEPPED_TICKS_PER_FRAME = 2;
static constexpr float ONE_SOLVER_STEP_FRICTION = 0.72f;
static constexpr float TWO_SOLVER_STEPS_FRICTION = 0.83f;
static constexpr int MAX_CONSTRAINT_RESULTS = 9;

// Frame lengths are in ticks
static constexpr float FRAME_LENGTH_SMOOTHING = 0.05f;
static constexpr float MAX_AVERAGED_FRAME_LENGTH = 1.5f;
static constexpr float FOLLOW_TOLERANCE = 0.05f;
static constexpr float STOP_FOLLOWING_TOLERANCE = 0.15f;
static constexpr float SHOWN_LEAD_CHANGE = 0.1f;
static constexpr float SHORTEST_FOLLOWED_FRAME = 0.5f;
static constexpr float LONGEST_TICK = 4.0f / 3.0f; // 1/45 s

// =========================
// Static State
// =========================

struct HkVector4
{
    float x, y, z, w;
};

struct HkArray
{
    uintptr_t* data;
    int size;
    int capacityAndFlags;
};

struct BodyPose
{
    HkVector4 rotation;
    HkVector4 centerOfMass;
    HkVector4 transform[4];
};

struct PhysicsWorld;

struct ShownBody
{
    uintptr_t entity = 0;
    uintptr_t motion = 0;
    bool isShown = false;
    BodyPose restore;
    BodyPose shown;
};

struct SimulatedBody : ShownBody
{
    HkVector4 previousRotation{};
    HkVector4 previousCenterOfMass{};

    SimulatedBody() {}
};

struct KeyframeRequest : ShownBody
{
    PhysicsWorld* physicsWorld = nullptr;
    uintptr_t rigidBody = 0;
    uint32_t frame = 0;
    uint32_t newTargetFrame = 0;
    float transform[7] = {};
    HkVector4 position{};
    HkVector4 rotation{};
    float invDeltaTime = 0.0f;
    float weight = 0.0f;
    float maxLinearVelocity = 0.0f;
    float maxAngularVelocity = 0.0f;
    bool isKeyframed = false;
    bool isSoft = false;
};

struct PhysicsWorld
{
    uintptr_t sim = 0;
    uintptr_t world = 0;
    double accumulator = 0.0;
    float alpha = 0.0f;
    float frameTime = 0.0f;
    float tickTime = TARGET_FRAME_TIME;
    float averageFrameLength = 0.0f;
    float shownLead = 0.0f;
    uint32_t frame = 0;
    uint32_t firstFrameSinceTick = 0;
    int ticksThisFrame = 0;
    int tickIndex = 0;
    bool isUpdating = false;
    bool isStepping = false;
    bool isSettling = false;
    std::vector<SimulatedBody> bodies;
    std::vector<KeyframeRequest> requests;
};

struct BreakableImpulses
{
    float sums[MAX_CONSTRAINT_RESULTS] = {};
};

// hkIslandActivationListener
struct IslandListener
{
    virtual void Destroy(int) {}
    virtual void OnActivated(uintptr_t island);
    virtual void OnDeactivated(uintptr_t) {}
};

static PhysicsWorld s_physicsWorlds[4];
static IslandListener s_islandListener;
static uintptr_t s_islandListeners[] = { reinterpret_cast<uintptr_t>(&s_islandListener) };
static std::unordered_map<uintptr_t, BreakableImpulses> s_breakableImpulses;
static std::vector<uintptr_t> s_movedOwners;
static bool s_isSteppingForward = false;
static uint32_t s_worldTick = 0;
static int s_substep = 0;

// =========================
// Havok Helpers
// =========================

static uintptr_t GetEntityWorld(uintptr_t entity)
{
    return *reinterpret_cast<uintptr_t*>(entity + OFF_ENTITY_WORLD);
}

static uintptr_t GetMotion(uintptr_t entity)
{
    return *reinterpret_cast<uintptr_t*>(entity + OFF_ENTITY_MOTION);
}

static uintptr_t GetEntity(uintptr_t rigidBody)
{
    return *reinterpret_cast<uintptr_t*>(rigidBody + OFF_RIGID_BODY_ENTITY);
}

static uintptr_t GetIsland(uintptr_t entity)
{
    return *reinterpret_cast<uintptr_t*>(entity + OFF_ENTITY_ISLAND);
}

static int GetMotionType(uintptr_t motion)
{
    using GetType = int(__thiscall*)(uintptr_t);
    return (*reinterpret_cast<GetType**>(motion))[VT_MOTION_GET_TYPE](motion);
}

static bool IsDynamicMotion(int type)
{
    return type >= MOTION_DYNAMIC && type <= MOTION_STABILIZED_BOX_INERTIA;
}

static bool IsSolid(uintptr_t entity)
{
    return (*reinterpret_cast<uint32_t*>(entity + OFF_ENTITY_COLLISION_FILTER) & COLLISION_GROUP_MASK) != COLLISION_GROUP_NON_SOLID;
}

static uintptr_t GetRigidBody(uintptr_t entity)
{
    const HkArray* properties = reinterpret_cast<const HkArray*>(entity + OFF_ENTITY_PROPERTIES);

    // Key and value pairs
    for (int i = 0; i < properties->size; i++)
    {
        if (properties->data[i * 2] == 0) return properties->data[i * 2 + 1];
    }

    return 0;
}

// =========================
// SIMD Helpers
// =========================

static __m128 LoadVector(uintptr_t address)
{
    return _mm_loadu_ps(reinterpret_cast<const float*>(address));
}

static __m128 LoadVector(const HkVector4& v)
{
    return _mm_loadu_ps(&v.x);
}

static void StoreVector(HkVector4& v, const __m128& value)
{
    _mm_storeu_ps(&v.x, value);
}

template <int Lane>
static __m128 Splat(const __m128& v)
{
    return _mm_shuffle_ps(v, v, _MM_SHUFFLE(Lane, Lane, Lane, Lane));
}

static __m128 MaskXYZ()
{
    return _mm_castsi128_ps(_mm_set_epi32(0, -1, -1, -1));
}

static __m128 SelectXYZ(const __m128& a, const __m128& b)
{
    const __m128 mask = MaskXYZ();
    return _mm_or_ps(_mm_and_ps(mask, a), _mm_andnot_ps(mask, b));
}

static float SumInOrder(const __m128& v)
{
    __m128 sum = _mm_add_ss(v, Splat<1>(v));
    sum = _mm_add_ss(sum, _mm_movehl_ps(v, v));
    return _mm_cvtss_f32(_mm_add_ss(sum, Splat<3>(v)));
}

static void ReadPose(uintptr_t motion, BodyPose& pose)
{
    const __m128i* rotation = reinterpret_cast<const __m128i*>(motion + OFF_MOTION_ROTATION);
    const __m128i* placement = reinterpret_cast<const __m128i*>(motion + OFF_MOTION_CENTER_OF_MASS);
    __m128i* out = reinterpret_cast<__m128i*>(&pose);

    _mm_storeu_si128(out, _mm_loadu_si128(rotation));

    for (int i = 0; i < 5; i++)
    {
        _mm_storeu_si128(out + 1 + i, _mm_loadu_si128(placement + i));
    }
}

static void WritePose(uintptr_t motion, const BodyPose& pose)
{
    __m128i* rotation = reinterpret_cast<__m128i*>(motion + OFF_MOTION_ROTATION);
    __m128i* placement = reinterpret_cast<__m128i*>(motion + OFF_MOTION_CENTER_OF_MASS);
    const __m128i* in = reinterpret_cast<const __m128i*>(&pose);

    _mm_storeu_si128(rotation, _mm_loadu_si128(in));

    for (int i = 0; i < 5; i++)
    {
        _mm_storeu_si128(placement + i, _mm_loadu_si128(in + 1 + i));
    }
}

static bool HasPose(uintptr_t motion, const BodyPose& pose)
{
    const __m128i* rotation = reinterpret_cast<const __m128i*>(motion + OFF_MOTION_ROTATION);
    const __m128i* placement = reinterpret_cast<const __m128i*>(motion + OFF_MOTION_CENTER_OF_MASS);
    const __m128i* in = reinterpret_cast<const __m128i*>(&pose);

    __m128i equal = _mm_cmpeq_epi32(_mm_loadu_si128(rotation), _mm_loadu_si128(in));

    for (int i = 0; i < 5; i++)
    {
        equal = _mm_and_si128(equal, _mm_cmpeq_epi32(_mm_loadu_si128(placement + i), _mm_loadu_si128(in + 1 + i)));
    }

    return _mm_movemask_epi8(equal) == 0xFFFF;
}

static bool IsResting(const SimulatedBody& body)
{
    __m128i rotation = _mm_cmpeq_epi32(_mm_castps_si128(LoadVector(body.previousRotation)), _mm_castps_si128(LoadVector(body.motion + OFF_MOTION_ROTATION)));
    __m128i centerOfMass = _mm_cmpeq_epi32(_mm_castps_si128(LoadVector(body.previousCenterOfMass)), _mm_castps_si128(LoadVector(body.motion + OFF_MOTION_CENTER_OF_MASS)));
    return _mm_movemask_epi8(_mm_and_si128(rotation, centerOfMass)) == 0xFFFF;
}

static bool IsFinitePose(const BodyPose& pose)
{
    const __m128i exponent = _mm_set1_epi32(0x7F800000);
    const __m128i* in = reinterpret_cast<const __m128i*>(&pose);
    __m128i notFinite = _mm_setzero_si128();

    for (int i = 0; i < 6; i++)
    {
        notFinite = _mm_or_si128(notFinite, _mm_cmpeq_epi32(_mm_and_si128(_mm_loadu_si128(in + i), exponent), exponent));
    }

    return _mm_movemask_epi8(notFinite) == 0;
}

static __m128 Nlerp(const __m128& a, const __m128& b, float t)
{
    // Shortest path between the two rotations
    __m128 sign = _mm_set1_ps(SumInOrder(_mm_mul_ps(a, b)) < 0.0f ? -1.0f : 1.0f);
    __m128 q = _mm_add_ps(a, _mm_mul_ps(_mm_sub_ps(_mm_mul_ps(b, sign), a), _mm_set1_ps(t)));

    __m128 length = _mm_sqrt_ss(_mm_set_ss(SumInOrder(_mm_mul_ps(q, q))));
    if (_mm_cvtss_f32(length) < 1e-6f) return b;

    __m128 invLength = _mm_div_ss(_mm_set_ss(1.0f), length);
    return _mm_mul_ps(q, Splat<0>(invLength));
}

// Same as hkRotation::set from a quaternion
static void SetRotation(const __m128& q, __m128& column0, __m128& column1, __m128& column2)
{
    __m128 q2 = _mm_add_ps(q, q);
    __m128 px = _mm_mul_ps(q2, Splat<0>(q)); // xx xy xz
    __m128 py = _mm_mul_ps(q2, Splat<1>(q)); // -  yy yz
    __m128 pz = _mm_mul_ps(q2, Splat<2>(q)); // -  -  zz
    __m128 pw = _mm_mul_ps(q2, Splat<3>(q)); // wx wy wz

    __m128 products = _mm_shuffle_ps(px, py, _MM_SHUFFLE(2, 2, 2, 1)); // xy xz yz
    __m128 rotations = _mm_shuffle_ps(pw, pw, _MM_SHUFFLE(0, 0, 1, 2)); // wz wy wx
    __m128 sums = _mm_and_ps(_mm_add_ps(products, rotations), MaskXYZ());
    __m128 differences = _mm_and_ps(_mm_sub_ps(products, rotations), MaskXYZ());

    __m128 squares = _mm_unpacklo_ps(px, py);
    __m128 first = _mm_shuffle_ps(pz, py, _MM_SHUFFLE(1, 1, 2, 2)); // zz zz yy
    __m128 second = _mm_shuffle_ps(squares, squares, _MM_SHUFFLE(0, 0, 0, 3)); // yy xx xx
    __m128 diagonal = _mm_and_ps(_mm_sub_ps(_mm_set1_ps(1.0f), _mm_add_ps(first, second)), MaskXYZ());

    column0 = _mm_shuffle_ps(_mm_unpacklo_ps(diagonal, sums), differences, _MM_SHUFFLE(3, 1, 1, 0));
    column1 = _mm_shuffle_ps(_mm_unpacklo_ps(differences, diagonal), sums, _MM_SHUFFLE(3, 2, 3, 0));
    column2 = _mm_shuffle_ps(_mm_shuffle_ps(sums, differences, _MM_SHUFFLE(2, 2, 1, 1)), diagonal, _MM_SHUFFLE(3, 2, 2, 0));
}

// Only x, y and z are meaningful
static __m128 Rotate(const __m128& column0, const __m128& column1, const __m128& column2, const __m128& v)
{
    __m128 x = _mm_mul_ps(column0, Splat<0>(v));
    __m128 y = _mm_mul_ps(column1, Splat<1>(v));
    __m128 z = _mm_mul_ps(column2, Splat<2>(v));
    return _mm_add_ps(_mm_add_ps(x, y), z);
}

static float GetSquaredDistanceMoved(const SimulatedBody& body)
{
    __m128 moved = _mm_sub_ps(LoadVector(body.motion + OFF_MOTION_CENTER_OF_MASS), LoadVector(body.previousCenterOfMass));
    moved = _mm_mul_ps(moved, moved);
    return _mm_cvtss_f32(_mm_add_ss(_mm_add_ss(moved, Splat<1>(moved)), _mm_movehl_ps(moved, moved)));
}

static float GetSpeed(uintptr_t motion, float radius)
{
    __m128 v = LoadVector(motion + OFF_MOTION_LINEAR_VELOCITY);
    __m128 w = LoadVector(motion + OFF_MOTION_ANGULAR_VELOCITY);
    v = _mm_mul_ps(v, v);
    w = _mm_mul_ps(w, w);

    __m128 low = _mm_unpacklo_ps(v, w);
    __m128 lengths = _mm_sqrt_ps(_mm_add_ps(_mm_add_ps(low, _mm_movehl_ps(low, low)), _mm_unpackhi_ps(v, w)));
    return _mm_cvtss_f32(lengths) + _mm_cvtss_f32(Splat<1>(lengths)) * radius;
}

static HkVector4 GetSize(uintptr_t entity)
{
    alignas(16) static constexpr HkVector4 IDENTITY[4] = { { 1.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 1.0f } };
    alignas(16) HkVector4 aabb[2];

    using GetAabb = void(__thiscall*)(uintptr_t, const HkVector4*, float, HkVector4*);
    uintptr_t shape = *reinterpret_cast<uintptr_t*>(entity + OFF_ENTITY_SHAPE);
    (*reinterpret_cast<GetAabb**>(shape))[VT_SHAPE_GET_AABB](shape, IDENTITY, 0.0f, aabb);

    return { aabb[1].x - aabb[0].x, aabb[1].y - aabb[0].y, aabb[1].z - aabb[0].z, 0.0f };
}

static void BuildInterpolatedPose(SimulatedBody& body, float alpha)
{
    __m128 previousCenter = LoadVector(body.previousCenterOfMass);
    __m128 currentCenter = LoadVector(body.restore.centerOfMass);
    __m128 centerOfMass = _mm_add_ps(previousCenter, _mm_mul_ps(_mm_sub_ps(currentCenter, previousCenter), _mm_set1_ps(alpha)));
    centerOfMass = SelectXYZ(centerOfMass, currentCenter);
    __m128 rotation = Nlerp(LoadVector(body.previousRotation), LoadVector(body.restore.rotation), alpha);

    // Placed by its center of mass, like the integration does
    __m128 column0, column1, column2;
    SetRotation(rotation, column0, column1, column2);
    __m128 offset = Rotate(column0, column1, column2, LoadVector(body.motion + OFF_MOTION_CENTER_OF_MASS_LOCAL));
    __m128 translation = SelectXYZ(_mm_sub_ps(centerOfMass, offset), LoadVector(body.restore.transform[3]));

    BodyPose& pose = body.shown;
    StoreVector(pose.rotation, rotation);
    StoreVector(pose.centerOfMass, centerOfMass);
    StoreVector(pose.transform[0], column0);
    StoreVector(pose.transform[1], column1);
    StoreVector(pose.transform[2], column2);
    StoreVector(pose.transform[3], translation);
}

static void BuildKeyframedPose(uintptr_t motion, const float* transform, BodyPose& pose)
{
    __m128 rotation = _mm_loadu_ps(transform + 3);
    __m128 column0, column1, column2;
    SetRotation(rotation, column0, column1, column2);

    __m128 position = _mm_mul_ps(_mm_loadu_ps(transform), _mm_set1_ps(GAME_TO_HAVOK_SCALE));
    __m128 translation = SelectXYZ(position, LoadVector(motion + OFF_MOTION_TRANSFORM + 3 * sizeof(HkVector4)));
    __m128 offset = Rotate(column0, column1, column2, LoadVector(motion + OFF_MOTION_CENTER_OF_MASS_LOCAL));
    __m128 centerOfMass = SelectXYZ(_mm_add_ps(translation, offset), LoadVector(motion + OFF_MOTION_CENTER_OF_MASS));

    StoreVector(pose.rotation, rotation);
    StoreVector(pose.centerOfMass, centerOfMass);
    StoreVector(pose.transform[0], column0);
    StoreVector(pose.transform[1], column1);
    StoreVector(pose.transform[2], column2);
    StoreVector(pose.transform[3], translation);
}

// =========================
// Physics Worlds
// =========================

static PhysicsWorld* FindPhysicsWorld(uintptr_t world)
{
    if (!world) return nullptr;

    for (PhysicsWorld& physicsWorld : s_physicsWorlds)
    {
        if (physicsWorld.world == world) return &physicsWorld;
    }

    return nullptr;
}

static PhysicsWorld* FindEntityPhysicsWorld(uintptr_t entity)
{
    return entity ? FindPhysicsWorld(GetEntityWorld(entity)) : nullptr;
}

static void ForgetPhysicsWorld(PhysicsWorld& physicsWorld)
{
    s_breakableImpulses.clear();
    physicsWorld = {};
}

static void RegisterPhysicsWorld(PhysicsWorld& physicsWorld, uintptr_t sim, uintptr_t world)
{
    physicsWorld.sim = sim;
    physicsWorld.world = world;

    // The engine never adds one, the top bit keeps the world from freeing the array
    HkArray* listeners = reinterpret_cast<HkArray*>(world + OFF_WORLD_ISLAND_LISTENERS);
    *listeners = { s_islandListeners, 1, static_cast<int>(0x80000001) };
}

static PhysicsWorld* GetPhysicsWorld(uintptr_t sim, uintptr_t world)
{
    PhysicsWorld* freeWorld = nullptr;

    for (PhysicsWorld& physicsWorld : s_physicsWorlds)
    {
        if (physicsWorld.sim == sim)
        {
            // The level changed
            if (physicsWorld.world != world)
            {
                ForgetPhysicsWorld(physicsWorld);
                RegisterPhysicsWorld(physicsWorld, sim, world);
            }

            return &physicsWorld;
        }

        if (!freeWorld && !physicsWorld.sim) freeWorld = &physicsWorld;
    }

    if (freeWorld) RegisterPhysicsWorld(*freeWorld, sim, world);

    return freeWorld;
}

// =========================
// Bodies
// =========================

static void CapturePreviousPose(PhysicsWorld& physicsWorld, uintptr_t entity, uintptr_t motion)
{
    SimulatedBody& body = physicsWorld.bodies.emplace_back();
    body.entity = entity;
    body.motion = motion;
    StoreVector(body.previousRotation, LoadVector(motion + OFF_MOTION_ROTATION));
    StoreVector(body.previousCenterOfMass, LoadVector(motion + OFF_MOTION_CENTER_OF_MASS));
}

void IslandListener::OnActivated(uintptr_t island)
{
    const HkArray* entities = reinterpret_cast<const HkArray*>(island + OFF_ISLAND_ENTITIES);

    for (int i = 0; i < entities->size; i++)
    {
        uintptr_t entity = entities->data[i];
        uintptr_t motion = GetMotion(entity);
        PhysicsWorld* physicsWorld = FindEntityPhysicsWorld(entity);

        // Another body woke it up during the tick, it hasn't moved yet
        if (physicsWorld && physicsWorld->isStepping && IsDynamicMotion(GetMotionType(motion))) CapturePreviousPose(*physicsWorld, entity, motion);
    }
}

static bool IsCurrent(const ShownBody& body)
{
    return GetMotion(body.entity) == body.motion && GetIsland(body.entity);
}

static bool IsAwake(const ShownBody& body)
{
    return *reinterpret_cast<bool*>(GetIsland(body.entity) + OFF_ISLAND_IS_ACTIVE);
}

static void RestoreBody(ShownBody& body)
{
    // Keep the pose the game gave the body since
    if (body.isShown && IsCurrent(body) && HasPose(body.motion, body.shown))
    {
        WritePose(body.motion, body.restore);
    }

    body.isShown = false;
}

static void RestoreBodies(PhysicsWorld& physicsWorld)
{
    for (SimulatedBody& body : physicsWorld.bodies) RestoreBody(body);
    for (KeyframeRequest& request : physicsWorld.requests) RestoreBody(request);
}

static uint16_t& GetRequestIndex(uintptr_t entity)
{
    return *reinterpret_cast<uint16_t*>(entity + OFF_ENTITY_REQUEST_INDEX);
}

static KeyframeRequest* FindKeyframeRequest(uintptr_t entity)
{
    if (!entity) return nullptr;

    uint16_t index = GetRequestIndex(entity);

    for (PhysicsWorld& physicsWorld : s_physicsWorlds)
    {
        if (index < physicsWorld.requests.size() && physicsWorld.requests[index].entity == entity) return &physicsWorld.requests[index];
    }

    return nullptr;
}

static KeyframeRequest& GetKeyframeRequest(PhysicsWorld& physicsWorld, uintptr_t entity, uintptr_t rigidBody)
{
    uintptr_t motion = GetMotion(entity);
    KeyframeRequest* request = FindKeyframeRequest(entity);

    if (!request)
    {
        GetRequestIndex(entity) = static_cast<uint16_t>(physicsWorld.requests.size());
        request = &physicsWorld.requests.emplace_back();
        request->entity = entity;
        request->rigidBody = rigidBody;
        request->physicsWorld = &physicsWorld;
    }

    if (request->motion != motion)
    {
        request->motion = motion;
        request->isKeyframed = GetMotionType(motion) == MOTION_KEYFRAMED;
    }

    request->frame = physicsWorld.frame;
    return *request;
}

static void EraseKeyframeRequest(uintptr_t entity)
{
    KeyframeRequest* request = FindKeyframeRequest(entity);
    if (!request) return;

    std::vector<KeyframeRequest>& requests = request->physicsWorld->requests;
    GetRequestIndex(requests.back().entity) = GetRequestIndex(entity);
    *request = requests.back();
    requests.pop_back();
}

static void EraseSimulatedBody(uintptr_t entity)
{
    for (PhysicsWorld& physicsWorld : s_physicsWorlds)
    {
        std::erase_if(physicsWorld.bodies, [entity](const SimulatedBody& body) { return body.entity == entity; });
    }
}

static void ForgetBody(uintptr_t entity)
{
    if (KeyframeRequest* request = FindKeyframeRequest(entity)) RestoreBody(*request);

    for (PhysicsWorld& physicsWorld : s_physicsWorlds)
    {
        for (SimulatedBody& body : physicsWorld.bodies)
        {
            if (body.entity == entity) RestoreBody(body);
        }
    }

    EraseKeyframeRequest(entity);
    EraseSimulatedBody(entity);
}

// =========================
// Keyframes
// =========================

static __declspec(noinline) void CallSoftKeyframe(uintptr_t entity, const HkVector4* position, const HkVector4* rotation, float invDeltaTime, float weight, float maxLinearVelocity, float maxAngularVelocity)
{
    void* softKeyframe = RigidBodySoftKeyframe;

    __asm
    {
        push edi
        push maxAngularVelocity
        push maxLinearVelocity
        push weight
        push invDeltaTime
        push rotation
        push position
        mov edi, entity
        call softKeyframe
        add esp, 24
        pop edi
    }
}

static void ApplyKeyframeRequests(const PhysicsWorld& physicsWorld, int remainingTicks)
{
    for (const KeyframeRequest& request : physicsWorld.requests)
    {
        if (!IsCurrent(request)) continue;

        float requestInvDeltaTime = request.invDeltaTime;

        if (remainingTicks > 0)
        {
            float ticksLeft = static_cast<float>(remainingTicks);

            // A new target is for the end of the frame, 'alpha' past its last tick
            if (request.isKeyframed || request.isSoft)
            {
                ticksLeft = request.newTargetFrame == physicsWorld.frame ? remainingTicks + physicsWorld.alpha : 1.0f;
            }

            // Only this tick can have another length than the ones after it
            requestInvDeltaTime = 1.0f / (TARGET_FRAME_TIME * ticksLeft + (physicsWorld.tickTime - TARGET_FRAME_TIME));
        }

        if (request.isSoft)
        {
            CallSoftKeyframe(request.entity, &request.position, &request.rotation, requestInvDeltaTime, request.weight, request.maxLinearVelocity, request.maxAngularVelocity);
        }
        else
        {
            RigidBodyKeyframe(request.rigidBody, request.transform, requestInvDeltaTime);
        }
    }
}

static void ClearReachedKeyframeRequests(PhysicsWorld& physicsWorld)
{
    for (size_t i = physicsWorld.requests.size(); i-- > 0;)
    {
        // A keyframed body still has the time past the last tick to go
        const KeyframeRequest& request = physicsWorld.requests[i];
        if (request.frame != physicsWorld.frame || !request.isKeyframed) EraseKeyframeRequest(request.entity);
    }
}

static void HandOverKeyframe(const PhysicsWorld& physicsWorld, uintptr_t rigidBody, uintptr_t entity)
{
    const KeyframeRequest* request = FindKeyframeRequest(entity);
    if (!request || !request->isKeyframed || request->motion != GetMotion(entity) || request->frame != physicsWorld.frame) return;

    // It has to be where the previous frame's keyframe took it
    bool isShown = request->isShown && HasPose(request->motion, request->shown);
    if (!isShown && physicsWorld.firstFrameSinceTick != physicsWorld.frame) return;

    RigidBodyKeyframe(rigidBody, request->transform, request->invDeltaTime);
}

// =========================
// Interpolation
// =========================

static void CaptureCurrentPoses(PhysicsWorld& physicsWorld)
{
    std::erase_if(physicsWorld.bodies, [](const SimulatedBody& body)
    {
        return !IsCurrent(body) || !IsAwake(body) || IsResting(body) || GetSquaredDistanceMoved(body) > SNAP_DISTANCE * SNAP_DISTANCE;
    });

    for (SimulatedBody& body : physicsWorld.bodies) ReadPose(body.motion, body.restore);
}

static void ShowBody(ShownBody& body, bool updateOwner)
{
    if (!IsFinitePose(body.shown)) return;

    WritePose(body.motion, body.shown);
    body.isShown = true;

    uintptr_t rigidBody = updateOwner ? GetRigidBody(body.entity) : 0;
    if (!rigidBody) return;

    RigidBodyMarkTransformDirty(rigidBody);

    uintptr_t owner = *reinterpret_cast<uintptr_t*>(rigidBody + OFF_RIGID_BODY_OWNER);
    if (!owner) return;

    uintptr_t& next = *reinterpret_cast<uintptr_t*>(owner + OFF_OWNER_NEXT_UPDATED);
    if (next) return;

    next = owner;
    s_movedOwners.push_back(owner);
}

static void ShowBodies(PhysicsWorld& physicsWorld, bool updateOwners)
{
    s_movedOwners.clear();

    for (SimulatedBody& body : physicsWorld.bodies)
    {
        // Moved by the game since the tick
        if (!IsCurrent(body) || !HasPose(body.motion, body.restore)) continue;

        BuildInterpolatedPose(body, physicsWorld.alpha + physicsWorld.shownLead);
        ShowBody(body, updateOwners);
    }

    for (KeyframeRequest& request : physicsWorld.requests)
    {
        if (!request.isKeyframed || !IsCurrent(request)) continue;

        if (!IsAwake(request) && request.newTargetFrame < physicsWorld.firstFrameSinceTick) continue;

        ReadPose(request.motion, request.restore);
        BuildKeyframedPose(request.motion, request.transform, request.shown);
        ShowBody(request, updateOwners);
    }

    for (uintptr_t owner : s_movedOwners)
    {
        *reinterpret_cast<uintptr_t*>(owner + OFF_OWNER_NEXT_UPDATED) = 0;
    }

    // Same as after the game's own physics steps
    using OnPhysicsUpdate = void(__thiscall*)(uintptr_t);

    for (uintptr_t owner : s_movedOwners)
    {
        (*reinterpret_cast<OnPhysicsUpdate**>(owner))[VT_OWNER_ON_PHYSICS_UPDATE](owner);
        ObjectMarkAttachmentsDirty(owner);
    }
}

// =========================
// Substeps
// =========================

static float GetNeededSubsteps(uintptr_t entity, uintptr_t motion, float tickTime)
{
    HkVector4 size = GetSize(entity);
    float radius = std::sqrt(size.x * size.x + size.y * size.y + size.z * size.z) * 0.5f;

    return GetSpeed(motion, radius) * tickTime / std::max(SUBSTEP_TRAVEL, std::min({ size.x, size.y, size.z }));
}

static int ChooseSubsteps(const PhysicsWorld& physicsWorld, float neededSubsteps, int bodies)
{
    int substeps = 1;
    while (substeps < MAX_SUBSTEPS && neededSubsteps > substeps) substeps *= 2;

    while (substeps > 1 && (bodies * (substeps - 1) > SUBSTEP_BODY_BUDGET || physicsWorld.ticksThisFrame > MAX_SUBSTEPPED_TICKS_PER_FRAME)) substeps /= 2;

    int solverSteps = *reinterpret_cast<int*>(physicsWorld.world + OFF_WORLD_SOLVER_STEPS);
    while (substeps > 1 && (solverSteps < substeps || solverSteps % substeps != 0)) substeps /= 2;

    return substeps;
}

static int PrepareTick(PhysicsWorld& physicsWorld, bool isLastTick)
{
    const HkArray* islands = reinterpret_cast<const HkArray*>(physicsWorld.world + OFF_WORLD_ACTIVE_ISLANDS);

    float sleepCheckInterval = *reinterpret_cast<float*>(physicsWorld.world + OFF_WORLD_SLEEP_CHECK_INTERVAL);

    float dueTime = sleepCheckInterval * 0.99f - physicsWorld.tickTime;
    float neededSubsteps = 0.0f;
    int bodies = 0;

    physicsWorld.bodies.clear();

    for (int i = 0; i < islands->size; i++)
    {
        uintptr_t island = islands->data[i];
        const HkArray* entities = reinterpret_cast<const HkArray*>(island + OFF_ISLAND_ENTITIES);
        float& sleepCheckTime = *reinterpret_cast<float*>(island + OFF_ISLAND_SLEEP_CHECK_TIME);
        bool isAboutToSleep = *reinterpret_cast<uint8_t*>(island + OFF_ISLAND_STILL_CHECKS) == STILL_CHECKS_BEFORE_SLEEP && sleepCheckTime >= dueTime;

        for (int j = 0; j < entities->size; j++)
        {
            uintptr_t entity = entities->data[j];
            uintptr_t motion = GetMotion(entity);
            int motionType = GetMotionType(motion);
            float speed = GetSpeed(motion, LIMB_RADIUS);

            bool isMoving = motionType == MOTION_KEYFRAMED ? speed > 0.0f : speed >= AWAKE_SPEED;

            if (isAboutToSleep && isMoving)
            {
                sleepCheckTime = std::min(sleepCheckTime - physicsWorld.tickTime, dueTime);
                isAboutToSleep = false;
            }

            if (!IsDynamicMotion(motionType)) continue;

            // Hidden parts of breakable objects fall out of the level
            if (speed * physicsWorld.tickTime > SUBSTEP_TRAVEL && bodies < SUBSTEP_BODY_BUDGET && IsSolid(entity))
            {
                neededSubsteps = std::max(neededSubsteps, GetNeededSubsteps(entity, motion, physicsWorld.tickTime));
            }

            bodies++;

            if (isLastTick && physicsWorld.shownLead < 1.0f) CapturePreviousPose(physicsWorld, entity, motion);
        }

        if (isAboutToSleep) sleepCheckTime = sleepCheckInterval;
    }

    return ChooseSubsteps(physicsWorld, neededSubsteps, bodies);
}

static int StepWorld(const PhysicsWorld& physicsWorld, int substeps)
{
    uintptr_t world = physicsWorld.world;

    if (substeps == 1)
    {
        return hkWorldStepDeltaTime(world, physicsWorld.tickTime);
    }

    int& solverSteps = *reinterpret_cast<int*>(world + OFF_WORLD_SOLVER_STEPS);
    float& invSolverSteps = *reinterpret_cast<float*>(world + OFF_WORLD_SOLVER_INV_STEPS);
    float& queryInvSolverSteps = *reinterpret_cast<float*>(world + OFF_WORLD_QUERY_INV_STEPS);

    int savedSolverSteps = solverSteps;
    float savedInvSolverSteps = invSolverSteps;
    float savedQueryInvSolverSteps = queryInvSolverSteps;

    solverSteps = savedSolverSteps / substeps;
    invSolverSteps = 1.0f / solverSteps;

    queryInvSolverSteps = invSolverSteps * (solverSteps == 1 ? ONE_SOLVER_STEP_FRICTION : TWO_SOLVER_STEPS_FRICTION);

    int result = 0;

    for (s_substep = 0; s_substep < substeps; s_substep++)
    {
        result = hkWorldStepDeltaTime(world, physicsWorld.tickTime / substeps);
    }

    s_substep = 0;
    solverSteps = savedSolverSteps;
    invSolverSteps = savedInvSolverSteps;
    queryInvSolverSteps = savedQueryInvSolverSteps;

    return result;
}

// =========================
// 60 FPS
// =========================

// At about 60 FPS the ticks end with the frames, like the steps of the original, and need no interpolation
static void FollowFrames(PhysicsWorld& physicsWorld, float frameTime)
{
    float frameLength = std::min(frameTime / TARGET_FRAME_TIME, MAX_AVERAGED_FRAME_LENGTH);
    physicsWorld.averageFrameLength += (frameLength - physicsWorld.averageFrameLength) * FRAME_LENGTH_SMOOTHING;

    float tolerance = physicsWorld.shownLead > 0.0f ? STOP_FOLLOWING_TOLERANCE : FOLLOW_TOLERANCE;
    bool isNearTickLength = std::abs(physicsWorld.averageFrameLength - 1.0f) <= tolerance;

    // A short frame right after a late one only catches up
    bool isSlowMotion = frameLength < SHORTEST_FOLLOWED_FRAME && physicsWorld.frameTime < TARGET_FRAME_TIME * LONGEST_TICK;

    // In slow motion ticks as short as the frames would throw resting bodies up
    if (!isNearTickLength || isSlowMotion)
    {
        // The lead becomes time to simulate, the shown poses stay the same
        physicsWorld.accumulator += TARGET_FRAME_TIME * physicsWorld.shownLead;
        physicsWorld.shownLead = 0.0f;
        return;
    }

    // Without the lead bodies are shown a tick earlier, the change has to be shorter than the frame
    physicsWorld.shownLead = std::min(physicsWorld.shownLead + SHOWN_LEAD_CHANGE * frameLength, 1.0f);

    float timeSinceTick = static_cast<float>(physicsWorld.accumulator);
    double ticks = std::max(std::ceil(timeSinceTick / TARGET_FRAME_TIME + 1.0f - LONGEST_TICK), 1.0f);

    // The first tick is shorter or longer than the others
    physicsWorld.tickTime = timeSinceTick - static_cast<float>(ticks - 1.0) * TARGET_FRAME_TIME;
    physicsWorld.accumulator = ticks * TARGET_FRAME_TIME;
}

// =========================
// Breakable Joints
// =========================

static float* GetConstraintResults(uintptr_t constraint)
{
    using GetResults = float*(__thiscall*)(uintptr_t);
    return (*reinterpret_cast<GetResults**>(constraint))[VT_CONSTRAINT_GET_RESULTS](constraint);
}

static int GetConstraintResultCount(uintptr_t constraint)
{
    using GetResultCount = int(__thiscall*)(uintptr_t);
    return (*reinterpret_cast<GetResultCount**>(constraint))[VT_CONSTRAINT_GET_RESULT_COUNT](constraint);
}

static void SumBreakableImpulses(uintptr_t breakable)
{
    // The engine never uses the listener and its constructor sets it to 0
    uint32_t& lastTick = *reinterpret_cast<uint32_t*>(breakable + OFF_BREAKABLE_LISTENER);
    bool isNewTick = lastTick != s_worldTick;

    if (lastTick == 0) s_breakableImpulses.erase(breakable);

    lastTick = s_worldTick;

    if (isNewTick && !s_breakableImpulses.contains(breakable)) return;

    uintptr_t constraint = *reinterpret_cast<uintptr_t*>(breakable + OFF_BREAKABLE_CONSTRAINT);
    float* results = GetConstraintResults(constraint);
    int count = std::min(GetConstraintResultCount(constraint), MAX_CONSTRAINT_RESULTS);
    BreakableImpulses& impulses = s_breakableImpulses[breakable];

    // Impulse and friction data pairs
    for (int i = 0; i < count; i++)
    {
        impulses.sums[i] += results[i * 2];
        results[i * 2] = isNewTick ? impulses.sums[i] : 0.0f;
    }

    if (isNewTick) s_breakableImpulses.erase(breakable);
}

// =========================
// Settling
// =========================

static void SettleWorld(PhysicsWorld& physicsWorld, uintptr_t sim, float elapsedTime, float targetFrameTime, unsigned int maxSteps)
{
    RestoreBodies(physicsWorld);

    ApplyKeyframeRequests(physicsWorld, 0);
    physicsWorld.requests.clear();

    if (elapsedTime > 0.0f)
    {
        maxSteps = std::max(static_cast<unsigned int>(elapsedTime / TARGET_FRAME_TIME + 0.5f), 1u);
        elapsedTime = TARGET_FRAME_TIME * maxSteps;
        targetFrameTime = TARGET_FRAME_TIME;
    }

    physicsWorld.isSettling = true;
    PhysicsSimUpdate(sim, elapsedTime, targetFrameTime, maxSteps);
    physicsWorld.isSettling = false;

    physicsWorld.bodies.clear();
    physicsWorld.firstFrameSinceTick = physicsWorld.frame;
}

// =========================
// HavokPhysicsFix
// =========================

static void __fastcall PhysicsSimUpdate_Hook(uintptr_t sim, int, float frameTime, float targetFrameTime, unsigned int maxSteps)
{
    uintptr_t world = *reinterpret_cast<uintptr_t*>(sim + OFF_SIM_WORLD);
    PhysicsWorld* physicsWorld = world ? GetPhysicsWorld(sim, world) : nullptr;

    if (!physicsWorld || physicsWorld->isUpdating)
    {
        PhysicsSimUpdate(sim, frameTime, targetFrameTime, maxSteps);
        return;
    }

    if (s_isSteppingForward)
    {
        SettleWorld(*physicsWorld, sim, frameTime, targetFrameTime, maxSteps);
        return;
    }

    RestoreBodies(*physicsWorld);

    if (frameTime > 0.0f)
    {
        physicsWorld->accumulator += frameTime;
        FollowFrames(*physicsWorld, frameTime);
        physicsWorld->frameTime = frameTime;
    }

    int ticks = static_cast<int>(physicsWorld->accumulator / TARGET_FRAME_TIME);

    // Too far behind, the time that can't be caught up on is dropped
    if (ticks > MAX_TICKS_PER_FRAME)
    {
        physicsWorld->accumulator -= (ticks - MAX_TICKS_PER_FRAME) * static_cast<double>(TARGET_FRAME_TIME);
        ticks = MAX_TICKS_PER_FRAME;
    }

    physicsWorld->accumulator -= ticks * static_cast<double>(TARGET_FRAME_TIME);
    physicsWorld->alpha = std::clamp(static_cast<float>(physicsWorld->accumulator / TARGET_FRAME_TIME), 0.0f, 1.0f);

    if (ticks == 0)
    {
        ShowBodies(*physicsWorld, true);
    }
    else
    {
        // The game's own update runs the ticks as its steps, then updates its objects from the bodies
        physicsWorld->ticksThisFrame = ticks;
        physicsWorld->tickIndex = 0;
        physicsWorld->isUpdating = true;
        PhysicsSimUpdate(sim, TARGET_FRAME_TIME * ticks, TARGET_FRAME_TIME, ticks);
        physicsWorld->isUpdating = false;
    }

    physicsWorld->frame++;
    if (ticks > 0) physicsWorld->firstFrameSinceTick = physicsWorld->frame;
}

static int __fastcall PhysicsSimTerm_Hook(uintptr_t sim, int)
{
    for (PhysicsWorld& physicsWorld : s_physicsWorlds)
    {
        if (physicsWorld.sim == sim) ForgetPhysicsWorld(physicsWorld);
    }

    return PhysicsSimTerm(sim);
}

static int __fastcall PhysicsSimStepForward_Hook(uintptr_t ltPhysicsSim, int, float elapsedTime, float targetFrameTime, unsigned int maxSteps)
{
    s_isSteppingForward = true;
    int result = PhysicsSimStepForward(ltPhysicsSim, elapsedTime, targetFrameTime, maxSteps);
    s_isSteppingForward = false;

    return result;
}

static int __fastcall hkWorldStepDeltaTime_Hook(uintptr_t world, int, float deltaTime)
{
    s_worldTick++;

    PhysicsWorld* physicsWorld = FindPhysicsWorld(world);

    // Forces given during a settling step are for that step
    if (physicsWorld && physicsWorld->isSettling)
    {
        physicsWorld->isStepping = true;
        int result = hkWorldStepDeltaTime(world, deltaTime);
        physicsWorld->isStepping = false;
        return result;
    }

    if (!physicsWorld) return hkWorldStepDeltaTime(world, deltaTime);

    int remainingTicks = std::max(physicsWorld->ticksThisFrame - physicsWorld->tickIndex, 1);
    bool isLastTick = remainingTicks == 1;

    // The game keyframed once for the whole frame, its ticks share the way to the target
    ApplyKeyframeRequests(*physicsWorld, remainingTicks);
    int substeps = PrepareTick(*physicsWorld, isLastTick);

    physicsWorld->isStepping = true;
    int result = StepWorld(*physicsWorld, substeps);
    physicsWorld->isStepping = false;
    physicsWorld->tickTime = TARGET_FRAME_TIME;
    physicsWorld->tickIndex++;

    if (isLastTick)
    {
        ClearReachedKeyframeRequests(*physicsWorld);
        CaptureCurrentPoses(*physicsWorld);

        // Shown before the game updates its objects from the bodies
        ShowBodies(*physicsWorld, false);
    }

    return result;
}

static uint8_t __fastcall RigidBodyKeyframe_Hook(uintptr_t rigidBody, int, const float* transform, float invDeltaTime)
{
    uintptr_t entity = GetEntity(rigidBody);
    PhysicsWorld* physicsWorld = FindEntityPhysicsWorld(entity);

    if (!physicsWorld || physicsWorld->isStepping)
    {
        // Pushed by the player during a tick, as fast as at 60Hz
        if (physicsWorld && !physicsWorld->isSettling) invDeltaTime = 1.0f / TARGET_FRAME_TIME;

        return RigidBodyKeyframe(rigidBody, transform, invDeltaTime);
    }

    // The velocity it sets is for one frame, but the frames between ticks aren't simulated
    KeyframeRequest& request = GetKeyframeRequest(*physicsWorld, entity, rigidBody);
    request.invDeltaTime = invDeltaTime;
    request.isSoft = false;

    if (memcmp(request.transform, transform, sizeof(request.transform)) != 0) request.newTargetFrame = physicsWorld->frame;

    memcpy(request.transform, transform, sizeof(request.transform));

    return 1;
}

static void __cdecl RigidBodySoftKeyframe_Handler(uintptr_t entity, const HkVector4* position, const HkVector4* rotation, float invDeltaTime, float weight, float maxLinearVelocity, float maxAngularVelocity)
{
    PhysicsWorld* physicsWorld = FindEntityPhysicsWorld(entity);

    if (!physicsWorld || physicsWorld->isStepping)
    {
        if (physicsWorld && !physicsWorld->isSettling) invDeltaTime = 1.0f / TARGET_FRAME_TIME;

        CallSoftKeyframe(entity, position, rotation, invDeltaTime, weight, maxLinearVelocity, maxAngularVelocity);
        return;
    }

    uintptr_t motion = GetMotion(entity);
    uintptr_t rigidBody = GetRigidBody(entity);

    // A keyframed body has no velocity to blend
    if (rigidBody && GetMotionType(motion) == MOTION_KEYFRAMED)
    {
        float framesPerTick = TARGET_FRAME_TIME * invDeltaTime;
        float share = weight / (weight + (1.0f - weight) * framesPerTick);

        __m128 current = LoadVector(motion + OFF_MOTION_TRANSFORM + 3 * sizeof(HkVector4));
        __m128 between = _mm_add_ps(current, _mm_mul_ps(_mm_sub_ps(LoadVector(*position), current), _mm_set1_ps(share)));

        float transform[7];
        _mm_storeu_ps(transform, _mm_mul_ps(between, _mm_set1_ps(1.0f / GAME_TO_HAVOK_SCALE)));
        _mm_storeu_ps(transform + 3, Nlerp(LoadVector(motion + OFF_MOTION_ROTATION), LoadVector(*rotation), share));

        RigidBodyKeyframe_Hook(rigidBody, 0, transform, invDeltaTime);
        return;
    }

    // Blends the velocity toward the target on each call
    KeyframeRequest& request = GetKeyframeRequest(*physicsWorld, entity, rigidBody);
    request.position = *position;
    request.rotation = *rotation;
    request.invDeltaTime = invDeltaTime;
    request.weight = weight;
    request.maxLinearVelocity = maxLinearVelocity;
    request.maxAngularVelocity = maxAngularVelocity;
    request.isSoft = true;
    request.newTargetFrame = request.frame;
}

static __declspec(naked) void RigidBodySoftKeyframe_Hook()
{
    __asm
    {
        push dword ptr [esp + 24]
        push dword ptr [esp + 24]
        push dword ptr [esp + 24]
        push dword ptr [esp + 24]
        push dword ptr [esp + 24]
        push dword ptr [esp + 24]
        push edi
        call RigidBodySoftKeyframe_Handler
        add esp, 28
        ret
    }
}

static int __fastcall RigidBodyTerm_Hook(uintptr_t rigidBody, int)
{
    uintptr_t entity = GetEntity(rigidBody);
    EraseKeyframeRequest(entity);
    int result = RigidBodyTerm(rigidBody);

    EraseSimulatedBody(entity);

    return result;
}

static int __fastcall RigidBodyTeleport_Hook(uintptr_t rigidBody, int, const float* transform)
{
    uintptr_t entity = GetEntity(rigidBody);
    KeyframeRequest* request = FindKeyframeRequest(entity);

    // In a frame of 0 ms the engine keyframes with a teleport to the pending target
    bool isPendingTarget = request && request->isKeyframed && memcmp(request->transform, transform, sizeof(request->transform)) == 0;

    // Movers that don't push are teleported to their next position, then keyframed to their next rotation
    bool isTurnPending = request && request->isKeyframed && !isPendingTarget && memcmp(&request->transform[3], &transform[3], 4 * sizeof(float)) == 0 && request->isShown && request->motion == GetMotion(entity) && HasPose(request->motion, request->shown);

    // The engine skips a teleport to the pose the body already has
    if (request && !isPendingTarget && !isTurnPending)
    {
        ForgetBody(entity);
    }

    int result = RigidBodyTeleport(rigidBody, transform);

    if (isTurnPending)
    {
        // The next tick still has the whole turn to do
        float start[7];
        memcpy(start, transform, 3 * sizeof(float));
        memcpy(start + 3, &request->restore.rotation, sizeof(HkVector4));

        memcpy(request->transform, transform, sizeof(request->transform));
        BuildKeyframedPose(request->motion, start, request->restore);
        ReadPose(request->motion, request->shown);
    }

    return result;
}

static void __fastcall RigidBodySetKeyframed_Hook(uintptr_t rigidBody, int, bool keyframed)
{
    uintptr_t entity = GetEntity(rigidBody);
    PhysicsWorld* physicsWorld = FindEntityPhysicsWorld(entity);
    uintptr_t motion = entity ? GetMotion(entity) : 0;

    // A body made a ragdoll keeps the velocity of its last keyframe
    if (physicsWorld && !physicsWorld->isStepping && !keyframed)
    {
        HandOverKeyframe(*physicsWorld, rigidBody, entity);
    }

    // The keyframed motion is created from the pose of the dynamic one
    if (physicsWorld && !physicsWorld->isStepping && keyframed && IsDynamicMotion(GetMotionType(motion)))
    {
        ForgetBody(entity);
    }

    RigidBodySetKeyframed(rigidBody, keyframed);

    uintptr_t island = physicsWorld && !keyframed ? GetIsland(entity) : 0;

    // It falls too slowly at first for a sleep check that is due
    if (island)
    {
        *reinterpret_cast<float*>(island + OFF_ISLAND_SLEEP_CHECK_TIME) = 0.0f;
        *reinterpret_cast<float*>(island + OFF_ISLAND_LONG_SLEEP_CHECK_TIME) = 0.0f;
    }

    // Its keyframes were for the motion it had
    if (entity && GetMotion(entity) != motion)
    {
        EraseKeyframeRequest(entity);
    }
}

static float GetForceScale(uintptr_t rigidBody)
{
    PhysicsWorld* physicsWorld = FindEntityPhysicsWorld(GetEntity(rigidBody));
    if (!physicsWorld || physicsWorld->isStepping || !(physicsWorld->frameTime > 0.0f)) return 1.0f;

    return std::min(physicsWorld->frameTime / physicsWorld->tickTime, static_cast<float>(MAX_TICKS_PER_FRAME));
}

static int __fastcall RigidBodyApplyForce_Hook(uintptr_t rigidBody, int, const float* force, const float* point)
{
    float scale = GetForceScale(rigidBody);
    float scaledForce[3] = { force[0] * scale, force[1] * scale, force[2] * scale };

    return RigidBodyApplyForce(rigidBody, scaledForce, point);
}

static int __fastcall RigidBodyApplyTorque_Hook(uintptr_t rigidBody, int, const float* torque)
{
    float scale = GetForceScale(rigidBody);
    float scaledTorque[3] = { torque[0] * scale, torque[1] * scale, torque[2] * scale };

    return RigidBodyApplyTorque(rigidBody, scaledTorque);
}

static void __fastcall BreakableBuildJacobian_Hook(uintptr_t breakable, int, uintptr_t query, uintptr_t jacobians)
{
    // Breaks when the impulses of the last world step exceed the break force
    if (!*reinterpret_cast<uint8_t*>(breakable + OFF_BREAKABLE_IS_BROKEN)) SumBreakableImpulses(breakable);

    BreakableBuildJacobian(breakable, query, jacobians);
}

static void ApplyHavokPhysicsFix()
{
    if (!HavokPhysicsFix) return;

    RigidBodyMarkTransformDirty = reinterpret_cast<decltype(RigidBodyMarkTransformDirty)>(GetAddress(Addr::RigidBodyMarkTransformDirty));
    ObjectMarkAttachmentsDirty = reinterpret_cast<decltype(ObjectMarkAttachmentsDirty)>(GetAddress(Addr::ObjectMarkAttachmentsDirty));

    HookHelper::ApplyHook((void*)GetAddress(Addr::PhysicsSimUpdate), &PhysicsSimUpdate_Hook, (LPVOID*)&PhysicsSimUpdate, g_State.CurrentFEARGame == FEAR);
    HookHelper::ApplyHook((void*)GetAddress(Addr::PhysicsSimTerm), &PhysicsSimTerm_Hook, (LPVOID*)&PhysicsSimTerm, g_State.CurrentFEARGame == FEAR);
    HookHelper::ApplyHook((void*)GetAddress(Addr::PhysicsSimStepForward), &PhysicsSimStepForward_Hook, (LPVOID*)&PhysicsSimStepForward, g_State.CurrentFEARGame == FEAR);
    HookHelper::ApplyHook((void*)GetAddress(Addr::hkWorldStepDeltaTime), &hkWorldStepDeltaTime_Hook, (LPVOID*)&hkWorldStepDeltaTime, g_State.CurrentFEARGame == FEAR);
    HookHelper::ApplyHook((void*)GetAddress(Addr::RigidBodyKeyframe), &RigidBodyKeyframe_Hook, (LPVOID*)&RigidBodyKeyframe, g_State.CurrentFEARGame == FEAR);
    HookHelper::ApplyHook((void*)GetAddress(Addr::RigidBodySoftKeyframe), &RigidBodySoftKeyframe_Hook, (LPVOID*)&RigidBodySoftKeyframe, g_State.CurrentFEARGame == FEAR);
    HookHelper::ApplyHook((void*)GetAddress(Addr::RigidBodyTerm), &RigidBodyTerm_Hook, (LPVOID*)&RigidBodyTerm, g_State.CurrentFEARGame == FEAR);
    HookHelper::ApplyHook((void*)GetAddress(Addr::RigidBodyTeleport), &RigidBodyTeleport_Hook, (LPVOID*)&RigidBodyTeleport, g_State.CurrentFEARGame == FEAR);
    HookHelper::ApplyHook((void*)GetAddress(Addr::RigidBodySetKeyframed), &RigidBodySetKeyframed_Hook, (LPVOID*)&RigidBodySetKeyframed, g_State.CurrentFEARGame == FEAR);
    HookHelper::ApplyHook((void*)GetAddress(Addr::RigidBodyApplyForce), &RigidBodyApplyForce_Hook, (LPVOID*)&RigidBodyApplyForce, g_State.CurrentFEARGame == FEAR);
    HookHelper::ApplyHook((void*)GetAddress(Addr::RigidBodyApplyTorque), &RigidBodyApplyTorque_Hook, (LPVOID*)&RigidBodyApplyTorque, g_State.CurrentFEARGame == FEAR);
    HookHelper::ApplyHook((void*)GetAddress(Addr::BreakableBuildJacobian), &BreakableBuildJacobian_Hook, (LPVOID*)&BreakableBuildJacobian, g_State.CurrentFEARGame == FEAR);
}
