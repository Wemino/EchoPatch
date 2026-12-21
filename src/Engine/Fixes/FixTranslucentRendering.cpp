#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"

enum class GlassPass { None, Main, Deferred };

// Technique indices of the materials
constexpr int TechniqueAmbient = 0;
constexpr int TechniqueTranslucent = 1;
constexpr int TechniquePoint = 2;
constexpr int TechniqueDirectional = 6;
constexpr int TechniqueFogVolume = 13;

// Each group of glass costs a light pass, more groups are lit together
constexpr size_t MaxGlassGroups = 4;

constexpr float GlassMargin = 8.0f;

enum DrawOrder { OrderPaint, OrderDecal, OrderNormal, OrderFirstPerson };

struct TechniqueDesc
{
    const char* name;
    uint32_t passes;
    uint32_t annotations;
};

struct ObjectBox
{
    float center[3];
    float axes[3][3];
    float size[3];
};

struct GlassPane : ObjectBox
{
    bool isOverBloodPool;
    int group;
    int limit;
    int first;
    int last;
    std::vector<int> sides; // 1 = Behind it, -1 = In front of it, 2 = On both sides
};

struct TranslucentObject
{
    int id;
    int object;
    std::array<DWORD, 3> tieBreak;
    float distance;
    ObjectBox box;
    bool hasBox;
    bool usesLastFrame;
    bool isAdditive;
    bool isMultiplied;
    bool isBlood;
    int order;
    int layer;
    int firstSlot;
    int lastSlot;
    int slot;
    int index;
    float key;
};

struct MovedDecal
{
    int object;
    float pos[3];
};

int(__thiscall* LightPasses)(int, int, int, int) = nullptr;
int(__thiscall* BlackLightPass)(int, int, int, int) = nullptr;
bool(__thiscall* RenderListIsEmpty)(int) = nullptr;
void(__thiscall* RenderListClear)(int) = nullptr;
int(__thiscall* ComputeSortKeys)(int, float*, int, int) = nullptr;
char(__thiscall* RenderSortedList)(int, int, int, int, void*, int) = nullptr;
int(__stdcall* LightTranslucentObjects)(const float*, float, const float*, int) = nullptr;
int(__stdcall* LightTranslucentDirectional)(const float*, int) = nullptr;

static GlassPass glassPass = GlassPass::None;
static bool lightOnlySkipped = false;
static int lightRenderer = 0;
static int lightScene = 0;
static int lightObjects = 0;
static int lightVariant = 0;

// Glass lit after the translucent objects behind it, the groups are positions in the sorted objects
static std::unordered_map<int, GlassPane> glassPanes;
static std::vector<int> glassGroups;
static std::vector<GlassPane*> sortedPanes;
static int glassGroup = -1;
static int translucentSlot = -1;
static std::vector<TranslucentObject> translucentObjects;
static std::unordered_map<int, TranslucentObject> translucentOrder;
static int spareLightList[3] = {};
static std::vector<MovedDecal> movedDecals;
static std::vector<int> bloodPools;

// ===========================
// FixTranslucentRendering
// ===========================

static DWORD GetTechnique(int material, int technique, int variant)
{
    return *(DWORD*)(material + 0xB0 + (technique * 3 + variant) * 4);
}

// Glass like materials have no Ambient pass and only add the light on top of what is behind
static bool IsLightOnlyMaterial(int material, int variant)
{
    int ambientMaterial = *(int*)(material + 4 + variant * 4);
    if (!ambientMaterial) return true;

    DWORD effect = *(DWORD*)(ambientMaterial + 0xAC);
    DWORD technique = GetTechnique(ambientMaterial, TechniqueAmbient, variant);
    if (!effect || !technique) return true;

    // ID3DXEffect::GetTechniqueDesc
    TechniqueDesc desc{};
    auto getTechniqueDesc = reinterpret_cast<HRESULT(__stdcall*)(DWORD, DWORD, TechniqueDesc*)>(*(DWORD*)(*(DWORD*)effect + 0x14));
    return FAILED(getTechniqueDesc(effect, technique, &desc)) || desc.passes == 0;
}

static bool UsesLastFrame(int material, int variant)
{
    if (!material) return false;

    int techniqueMaterial = *(int*)(material + 4 + (TechniqueTranslucent * 3 + variant) * 4);
    if (!techniqueMaterial) return false;

    DWORD effect = *(DWORD*)(techniqueMaterial + 0xAC);
    if (!effect) return false;

    // ID3DXEffect::GetParameterByName
    auto getParameterByName = reinterpret_cast<const char*(__stdcall*)(DWORD, const char*, const char*)>(*(DWORD*)(*(DWORD*)effect + 0x24));
    return getParameterByName(effect, nullptr, "tLastFrameMap") != nullptr;
}

// The material keeps the name of its file
static bool IsBloodMaterial(int materialInstance)
{
    int resource = *(int*)(materialInstance + 0x14);
    return resource && StrStrIA(*(const char**)(resource + 0x18), "Blood");
}

static bool HasTechnique(int material, int technique, int variant)
{
    if (!material) return false;

    int techniqueMaterial = *(int*)(material + 4 + (technique * 3 + variant) * 4);
    return techniqueMaterial && GetTechnique(techniqueMaterial, technique, variant);
}

static bool HasLightTechnique(int material, int variant)
{
    for (int technique = TechniquePoint; technique <= TechniqueDirectional; technique++)
    {
        if (HasTechnique(material, technique, variant))
            return true;
    }

    return false;
}

// Visibility sphere of a custom render object, returns its radius
static float GetCustomRenderSphere(int object, float* center)
{
    const float* pos = (float*)(object + 0x9C);

    if (!*(bool*)(object + 0xF5))
    {
        for (int i = 0; i < 3; i++)
            center[i] = pos[i] + *(float*)(object + 0xF8 + i * 4);

        return *(float*)(object + 0x104);
    }

    float radius = 0.0f;
    for (int i = 0; i < 3; i++)
    {
        float min = *(float*)(object + 0x108 + i * 4);
        float max = *(float*)(object + 0x114 + i * 4);
        center[i] = pos[i] + (min + max) * 0.5f;
        radius += (max - min) * (max - min) * 0.25f;
    }

    return sqrtf(radius);
}

static bool IsFarther(const TranslucentObject& a, const TranslucentObject& b)
{
    return std::tie(b.distance, a.tieBreak) < std::tie(a.distance, b.tieBreak);
}

static bool IsWorldModel(int object)
{
    return object && *(uint8_t*)(object + 0x57) == 2;
}

// Decals projected on the world and on the world models
static bool IsDecal(int object)
{
    uint8_t renderLayer = *(uint8_t*)(*(int*)(object + 0xD4) + 8);
    return *(uint8_t*)(object + 0x57) == 6 && *(uint8_t*)(object + 0xF4) != 2 && renderLayer >= 2 && renderLayer <= 4;
}

// Particle systems and trails have a box, most multiplied sprites facing the camera don't have 'FLAG_NOLIGHT'
static bool IsFlatSprite(int object)
{
    return object && *(uint8_t*)(object + 0x57) == 6 && !IsDecal(object) && !*(bool*)(object + 0xF5) && *(uint32_t*)(object + 0x58) & 4;
}

static ObjectBox GetWorldModelBox(int object)
{
    ObjectBox box{};

    // World models keep the size of their unrotated box, their position is its center
    const float* size = (float*)(*(int*)(object + 0xF0) + 0x10);
    const float* transform = (float*)(object + 0xF4);

    memcpy(box.center, (float*)(object + 0x9C), sizeof(box.center));
    memcpy(box.size, size, sizeof(box.size));

    for (int i = 0; i < 9; i++)
    {
        box.axes[i % 3][i / 3] = transform[i / 3 * 4 + i % 3];
    }

    return box;
}

static ObjectBox GetBox(const float* min, const float* max)
{
    ObjectBox box{};

    for (int i = 0; i < 3; i++)
    {
        box.center[i] = (min[i] + max[i]) * 0.5f;
        box.size[i] = (max[i] - min[i]) * 0.5f;
        box.axes[i][i] = 1.0f;
    }

    return box;
}

static bool GetObjectBox(int object, ObjectBox& box)
{
    uint8_t type = *(uint8_t*)(object + 0x57);
    if (type == 2)
    {
        box = GetWorldModelBox(object);
        return true;
    }

    // Only models and custom render objects
    if (type != 1 && type != 6) return false;

    // 0 for a sphere and 1 for a box
    float bounds[6] = {};
    int shape = reinterpret_cast<int(__thiscall*)(int, float*)>((*(DWORD**)object)[2])(object, bounds);

    float min[3], max[3];
    for (int i = 0; i < 3; i++)
    {
        min[i] = shape == 1 ? bounds[i] : bounds[i] - bounds[3];
        max[i] = shape == 1 ? bounds[i + 3] : bounds[i] + bounds[3];
    }

    box = GetBox(min, max);
    return shape == 0 || shape == 1;
}

static float ToGlassSpace(const ObjectBox& glass, int axis, const float* point)
{
    float result = 0.0f;
    for (int i = 0; i < 3; i++)
    {
        result += (point[i] - glass.center[i]) * glass.axes[axis][i];
    }

    return result;
}

static float GetExtent(const ObjectBox& box, const float* direction)
{
    float extent = 0.0f;
    for (int i = 0; i < 3; i++)
    {
        extent += fabsf(box.axes[i][0] * direction[0] + box.axes[i][1] * direction[1] + box.axes[i][2] * direction[2]) * box.size[i];
    }

    return extent;
}

// Blood and armor marks of a model have the same object as the model
static int GetTranslucentId(int entry)
{
    int object = *(int*)(entry + 8);
    bool isModelDecal = object && *(uint8_t*)(object + 0x57) == 1 && strstr(*(const char**)**(int**)(entry + 4), "Translucent\\Decal");
    return object + isModelDecal;
}

// Main world glass has no object
static int GetGlassId(int entry)
{
    int object = *(int*)(entry + 8);
    return object ? object : *(int*)(entry + 0x10);
}

static GlassPane GetGlassPane(int entry)
{
    GlassPane glass{};

    int object = *(int*)(entry + 8);
    if (object)
    {
        GetObjectBox(object, glass);
        return glass;
    }

    // Mesh pieces of the main world reached by the light
    int pieceSet = *(int*)(entry + (g_State.IsExpansion() ? 0x20 : 0x1C));
    for (int* it = *(int**)(lightRenderer + 0x94); it != *(int**)(lightRenderer + 0x98); it++)
    {
        int piece = **(int**)(entry + 0xC) + *(uint16_t*)(*it + 4) * 0x34;
        if (*(int*)*it != pieceSet || piece != *(int*)(entry + 0x10)) continue;

        static_cast<ObjectBox&>(glass) = GetBox((float*)(*it + 8), (float*)(*it + 0x14));
        break;
    }

    return glass;
}

// Smoke and marks can be on every side of a thick object, like a lamp
static int GetOuterAxis(const ObjectBox& box, const float* point)
{
    float distances[3];
    for (int i = 0; i < 3; i++)
        distances[i] = fabsf(ToGlassSpace(box, i, point)) - box.size[i];

    return (int)(std::max_element(distances, distances + 3) - distances);
}

static int GetThickGlassSide(const ObjectBox& glass, const float* cameraPos, const float* point)
{
    int axis = GetOuterAxis(glass, point);
    float distance = ToGlassSpace(glass, axis, point);
    if (fabsf(distance) <= glass.size[axis]) return 2;

    float camera = ToGlassSpace(glass, axis, cameraPos);
    return fabsf(camera) > glass.size[axis] && camera * distance > 0.0f ? -1 : 1;
}

static int GetGlassSide(const ObjectBox& glass, const float* cameraPos, const TranslucentObject& translucent)
{
    const ObjectBox& box = translucent.box;
    float camera[3], center[3], source[3];
    int axis = -1;

    for (int i = 0; i < 3; i++)
    {
        camera[i] = ToGlassSpace(glass, i, cameraPos);
        center[i] = ToGlassSpace(glass, i, box.center);
        source[i] = std::clamp(*(float*)(translucent.object + 0x9C + i * 4), box.center[i] - box.size[i], box.center[i] + box.size[i]);

        if (fabsf(camera[i]) > glass.size[i] && (axis == -1 || glass.size[i] < glass.size[axis]))
            axis = i;
    }

    if (axis == -1) return 0;

    float direction = camera[axis] > 0.0f ? -1.0f : 1.0f;
    float farthest = center[axis] * direction + GetExtent(box, glass.axes[axis]);
    if (farthest <= -fabsf(camera[axis])) return 0;

    for (int i = 0; i < 6; i++)
    {
        int edgeAxis = i / 2;
        float edgeSide = i % 2 ? 1.0f : -1.0f;
        if (edgeAxis == axis) continue;

        // Plane through the camera and an edge of the glass
        float edge = glass.size[edgeAxis] * edgeSide;
        float slope = (edge - camera[edgeAxis]) / camera[axis];
        float plane[3];
        for (int j = 0; j < 3; j++)
            plane[j] = glass.axes[edgeAxis][j] + glass.axes[axis][j] * slope;

        if ((center[edgeAxis] - edge + center[axis] * slope) * edgeSide > GetExtent(box, plane)) return 0;
    }

    int side, centerSide;
    if (glass.size[axis] > GlassMargin)
    {
        side = GetThickGlassSide(glass, cameraPos, source);
        centerSide = GetThickGlassSide(glass, cameraPos, box.center);
    }
    else
    {
        // The box of a particle system can reach through a glass, its position is where the particles come from
        float margin = IsWorldModel(translucent.object) ? GlassMargin : 1.0f;
        side = ToGlassSpace(glass, axis, source) * direction > glass.size[axis] + margin ? 1 : -1;
        centerSide = center[axis] * direction > 0.0f ? 1 : -1;

        if (fabsf(center[axis]) <= glass.size[axis] + GlassMargin)
            centerSide = side;
    }

    if (centerSide != side) return 2;

    // Paint covers several walls, a part of it can be behind
    return translucent.order == OrderPaint && side == -1 && farthest > glass.size[axis] + GlassMargin ? 2 : side;
}

static const GlassPane& AddGlass(int entry)
{
    int id = GetGlassId(entry);
    if (glassPanes.contains(id)) return glassPanes[id];

    GlassPane& glass = glassPanes[id];
    glass = GetGlassPane(entry);

    for (int object : bloodPools)
    {
        TranslucentObject pool{};
        pool.object = object;
        pool.order = OrderNormal;

        if (GetObjectBox(object, pool.box) && GetGlassSide(glass, (float*)(lightScene + 0x288), pool) > 0)
            glass.isOverBloodPool = true;
    }

    return glass;
}

// The blood pools are drawn right after the light passes, over the light of the glass in front of them
static bool IsGlassDeferred(int entry)
{
    if (glassPass == GlassPass::Main) return !AddGlass(entry).isOverBloodPool;

    auto it = glassPanes.find(GetGlassId(entry));
    return it == glassPanes.end() || !it->second.isOverBloodPool;
}

static bool IsDecalOnGlass(int object, const ObjectBox& glass)
{
    float center[3];
    float radius = GetCustomRenderSphere(object, center);

    // Decals of a world model share its position
    bool isWorldModel = *(uint8_t*)(object + 0xF4) == 0;
    if (isWorldModel && memcmp((float*)(object + 0x9C), glass.center, sizeof(glass.center)) != 0) return false;

    int axis = (int)(std::min_element(glass.size, glass.size + 3) - glass.size);
    float distance = 0.0f;

    for (int i = 0; i < 3; i++)
    {
        // Decals next to a thick object are on the floor or the wall
        float delta = std::max(fabsf(ToGlassSpace(glass, i, center)) - glass.size[i], 0.0f);
        if (!isWorldModel && delta > 1.0f && (i == axis || glass.size[axis] > GlassMargin)) return false;

        distance += delta * delta;
    }

    return distance <= radius * radius;
}

static bool IsDecalOnSurface(const TranslucentObject& decal, const TranslucentObject& surface)
{
    if (decal.id != decal.object) return decal.object == surface.id;
    if (!IsWorldModel(surface.object)) return false;

    if (surface.isMultiplied)
    {
        if (decal.isMultiplied) return false;

        for (int i = 0; i < 3; i++)
        {
            // Paint is some units in front of its wall
            float margin = std::max(surface.box.size[i] > GlassMargin ? decal.box.size[i] : 0.0f, GlassMargin);
            if (fabsf(ToGlassSpace(surface.box, i, decal.box.center)) > surface.box.size[i] + margin) return false;
        }

        return true;
    }

    // The sprites don't follow the world model they are on
    bool isAttached = memcmp((float*)(decal.object + 0x9C), (float*)(surface.object + 0x9C), 12) == 0;
    return (isAttached || IsFlatSprite(decal.object)) && IsDecalOnGlass(decal.object, surface.box);
}

static bool IsGlassInGroup(int id)
{
    if (glassGroup < 0) return true;

    // Not seen before the translucent pass, lit with the nearest glass
    auto it = glassPanes.find(id);
    return it != glassPanes.end() ? it->second.group == glassGroup : glassGroup == (int)glassGroups.size() - 1;
}

// The particle systems of an effect are at the same position
static void MatchEffectSides(std::vector<int>& sides)
{
    int count = (int)translucentObjects.size();

    for (int begin = 0, end = 0; begin < count; begin = end)
    {
        bool isBehind = false;
        bool isInFront = false;

        for (; end < count && translucentObjects[end].distance == translucentObjects[begin].distance; end++)
        {
            isBehind |= sides[end] == 1;
            isInFront |= sides[end] == -1;
        }

        for (int i = begin; i < end && (isBehind || isInFront); i++)
        {
            if (translucentObjects[i].order == OrderNormal)
                sides[i] = isBehind == isInFront ? 2 : (isBehind ? 1 : -1);
        }
    }
}

static void FindPlaces(GlassPane& pane)
{
    int wrong = 0;
    int fewest = 0;
    pane.first = 0;
    pane.last = 0;

    for (int i = 0; i < pane.limit; i++)
    {
        if (translucentObjects[i].order == OrderNormal && pane.sides[i] != 2)
            wrong -= pane.sides[i];

        if (wrong < fewest)
        {
            fewest = wrong;
            pane.first = i + 1;
            pane.last = i + 1;
        }
        else if (wrong == fewest && pane.last == i)
        {
            pane.last = i + 1;
        }
    }
}

static void PlanGlassGroups(const float* cameraPos)
{
    int count = (int)translucentObjects.size();

    for (auto& [id, glass] : glassPanes)
    {
        if (glass.isOverBloodPool) continue;

        glass.sides.assign(count, 0);
        glass.limit = count;
        sortedPanes.push_back(&glass);
    }

    for (int i = 0; i < count; i++)
    {
        const TranslucentObject& translucent = translucentObjects[i];
        if ((translucent.order != OrderNormal && translucent.order != OrderPaint) || !translucent.hasBox) continue;

        for (GlassPane* glass : sortedPanes)
        {
            int side = GetGlassSide(*glass, cameraPos, translucent);
            if (side == 0) continue;

            // The last frame already has the light of the glass, it would add up every frame
            if (translucent.usesLastFrame)
            {
                side = -1;
                glass->limit = std::min(glass->limit, i);
            }

            glass->sides[i] = glass->limit < i ? 2 : side;
        }
    }

    for (GlassPane* glass : sortedPanes)
    {
        MatchEffectSides(glass->sides);
        FindPlaces(*glass);
    }

    std::sort(sortedPanes.begin(), sortedPanes.end(), [](const GlassPane* a, const GlassPane* b) { return a->last < b->last; });

    int groupLast = -1;
    for (GlassPane* glass : sortedPanes)
    {
        if (glassGroups.empty() || glass->first > groupLast)
        {
            glassGroups.push_back(glass->first);
            groupLast = glass->last;
        }

        glassGroups.back() = std::max(glassGroups.back(), glass->first);
        glass->group = (int)glassGroups.size() - 1;
    }

    // Too many groups, the ones with the least translucent objects between them are lit together
    while (glassGroups.size() > MaxGlassGroups)
    {
        int merged = 0;
        for (int i = 1; i + 1 < (int)glassGroups.size(); i++)
        {
            if (glassGroups[i + 1] - glassGroups[i] < glassGroups[merged + 1] - glassGroups[merged])
                merged = i;
        }

        glassGroups.erase(glassGroups.begin() + merged + 1);

        for (GlassPane* glass : sortedPanes)
        {
            if (glass->group > merged)
                glass->group--;
        }
    }
}

static bool IsNextToBox(const ObjectBox& box, const ObjectBox& other, const float* cameraPos)
{
    for (int edge = 0; edge < 12; edge++)
    {
        int axis = edge / 4;
        int right = (axis + 1) % 3;
        int up = (axis + 2) % 3;
        float rightSize = edge & 1 ? box.size[right] : -box.size[right];
        float upSize = edge & 2 ? box.size[up] : -box.size[up];

        float point[3];
        for (int i = 0; i < 3; i++)
            point[i] = box.center[i] - cameraPos[i] + box.axes[right][i] * rightSize + box.axes[up][i] * upSize;

        // Plane through the camera and an edge of the box
        float plane[3];
        for (int i = 0; i < 3; i++)
            plane[i] = box.axes[axis][(i + 1) % 3] * point[(i + 2) % 3] - box.axes[axis][(i + 2) % 3] * point[(i + 1) % 3];

        float boxSide = 0.0f, otherSide = 0.0f;
        for (int i = 0; i < 3; i++)
        {
            boxSide += (box.center[i] - cameraPos[i]) * plane[i];
            otherSide += (other.center[i] - cameraPos[i]) * plane[i];
        }

        bool isBoxOnOneSide = fabsf(boxSide) >= GetExtent(box, plane) * 0.999f;
        if (boxSide * otherSide < 0.0f && isBoxOnOneSide && fabsf(otherSide) >= GetExtent(other, plane)) return true;
    }

    return false;
}

// Additive objects look the same in any order, multiplied ones too
static bool IsOrderVisible(const float* cameraPos, const TranslucentObject& back, const TranslucentObject& front)
{
    if ((back.isAdditive && front.isAdditive) || (back.isMultiplied && front.isMultiplied)) return false;
    if (!back.hasBox || !front.hasBox) return true;

    return !IsNextToBox(back.box, front.box, cameraPos) && !IsNextToBox(front.box, back.box, cameraPos);
}

static bool IsPaintOnGlass(const TranslucentObject& paint, const ObjectBox& glass)
{
    int axis = (int)(std::min_element(glass.size, glass.size + 3) - glass.size);
    if (glass.size[axis] > GlassMargin) return false;

    for (int i = 0; i < 3; i++)
    {
        float distance = fabsf(ToGlassSpace(glass, i, paint.box.center)) - glass.size[i];
        float extent = GetExtent(paint.box, glass.axes[i]);
        if (i == axis ? distance + extent > GlassMargin : distance > extent)
            return false;
    }

    return true;
}

static bool IsSeenThrough(const ObjectBox& glass, const float* cameraPos, const float* point)
{
    int axis = (int)(std::min_element(glass.size, glass.size + 3) - glass.size);
    bool isThick = glass.size[axis] > GlassMargin;

    if (isThick)
        axis = GetOuterAxis(glass, point);

    float camera = ToGlassSpace(glass, axis, cameraPos);
    return camera * ToGlassSpace(glass, axis, point) < 0.0f || (isThick && fabsf(camera) <= glass.size[axis]);
}

static int MoveSurface(int index, const float* cameraPos)
{
    int count = (int)translucentObjects.size();
    const TranslucentObject& surface = translucentObjects[index];
    bool isMisplaced = false;
    bool isCameraInside = true;

    for (int i = 0; i < 3; i++)
        isCameraInside &= fabsf(ToGlassSpace(surface.box, i, cameraPos)) <= surface.box.size[i];

    GlassPane pane{};
    pane.sides.assign(count, 0);
    pane.limit = count;

    for (int i = 0; i < count; i++)
    {
        const TranslucentObject& other = translucentObjects[i];
        if (other.order != OrderNormal || !other.hasBox || IsWorldModel(other.object) || (surface.isAdditive && other.isAdditive)) continue;

        int side = GetGlassSide(surface.box, cameraPos, other);
        if (isCameraInside)
            side = GetThickGlassSide(surface.box, cameraPos, other.box.center) == 1 ? 1 : -1;

        // The last frame already has the surface
        pane.sides[i] = side != 0 && other.usesLastFrame ? -1 : side;
        isMisplaced |= pane.sides[i] == (i < index ? -1 : 1);
    }

    if (!isMisplaced) return index;

    for (int i = 0; i < count; i++)
    {
        const TranslucentObject& other = translucentObjects[i];
        if (i != index && other.order == OrderNormal && other.hasBox && IsWorldModel(other.object) && IsOrderVisible(cameraPos, surface, other))
            pane.sides[i] = (other.isMultiplied ? i < index : IsFarther(other, surface)) ? 1 : -1;
    }

    FindPlaces(pane);

    int place = std::clamp(index, pane.first, pane.last);
    int gain = 0;
    for (int i = std::min(index, place); i < std::max(index, place); i++)
        gain += pane.sides[i] == 2 ? 0 : pane.sides[i];

    if (gain == 0) return index;

    auto begin = translucentObjects.begin();
    if (place > index)
    {
        std::rotate(begin + index, begin + index + 1, begin + place);
        return place - 1;
    }

    for (int i = place; i < index; i++)
    {
        if (pane.sides[i] != 1 || !IsWorldModel(translucentObjects[i].object)) continue;

        std::rotate(begin + place, begin + i, begin + i + 1);
        place++;
    }

    std::rotate(begin + place, begin + index, begin + index + 1);
    return place;
}

static void SortSurfaces(const float* cameraPos)
{
    std::vector<int> surfaces;
    for (const TranslucentObject& translucent : translucentObjects)
    {
        if (translucent.order == OrderNormal && IsWorldModel(translucent.object))
            surfaces.push_back(translucent.object);
    }

    for (int object : surfaces)
    {
        int index = 0;
        while (translucentObjects[index].object != object)
            index++;

        ObjectBox box = translucentObjects[index].box;
        int place = MoveSurface(index, cameraPos);

        for (int i = place - 1; i >= 0; i--)
        {
            TranslucentObject& paint = translucentObjects[i];
            if (!paint.isMultiplied || paint.order > OrderNormal || !IsWorldModel(paint.object) || !IsPaintOnGlass(paint, box)) continue;

            bool isInFront = !IsSeenThrough(box, cameraPos, paint.box.center);
            if (!isInFront && paint.order != OrderPaint) continue;

            paint.order = OrderNormal;
            std::rotate(translucentObjects.begin() + i, translucentObjects.begin() + i + 1, translucentObjects.begin() + place + isInFront);
            place -= isInFront;
        }
    }
}

static bool IsBehindPaint(const TranslucentObject& effect, const TranslucentObject& paint, const float* cameraPos)
{
    return IsWorldModel(paint.object) && effect.hasBox && GetGlassSide(paint.box, cameraPos, effect) == 1;
}

// Smoke that comes through a wall is only seen in front of its paint
static bool IsFullyBehindPaint(const TranslucentObject& translucent, const TranslucentObject& paint, const float* cameraPos)
{
    if (!translucent.hasBox) return false;

    for (int i = 0; i < 3; i++)
    {
        float center = ToGlassSpace(paint.box, i, translucent.box.center);
        float camera = ToGlassSpace(paint.box, i, cameraPos) * (center > 0.0f ? 1.0f : -1.0f);
        if (camera <= paint.box.size[i] && fabsf(center) - GetExtent(translucent.box, paint.box.axes[i]) >= paint.box.size[i]) return true;
    }

    return false;
}

// Paint that covers a wall and the ceiling can also cover the lamps on them
static bool IsLampUnderPaint(const TranslucentObject& lamp, const TranslucentObject& paint)
{
    if (!lamp.isAdditive || !IsWorldModel(lamp.object) || !IsFarther(lamp, paint)) return false;
    if (*std::min_element(lamp.box.size, lamp.box.size + 3) > GlassMargin) return false;

    for (int i = 0; i < 3; i++)
    {
        if (fabsf(ToGlassSpace(paint.box, i, lamp.box.center)) > paint.box.size[i] + GlassMargin) return false;
    }

    return true;
}

// Some paint hangs in the air instead of on a wall
static void MovePaintAfterObjects(const float* cameraPos, bool hasGlass)
{
    int count = (int)translucentObjects.size();

    for (int index = count - 1; index >= 0; index--)
    {
        TranslucentObject& paint = translucentObjects[index];
        if (paint.order != OrderPaint) continue;
        if (hasGlass && std::any_of(glassPanes.begin(), glassPanes.end(), [&paint](const auto& pane) { return IsPaintOnGlass(paint, pane.second); })) continue;

        int place = index;
        bool isBlocked = false;

        for (int i = index + 1; i < count; i++)
        {
            const TranslucentObject& other = translucentObjects[i];
            if (other.order == OrderFirstPerson || !IsOrderVisible(cameraPos, other, paint)) continue;

            bool isBehind = IsFullyBehindPaint(other, paint, cameraPos) || IsLampUnderPaint(other, paint);
            if (other.order == OrderDecal)
                place = std::max(place, index + isBehind);
            else if (!isBehind || other.usesLastFrame)
                isBlocked = true;
            else if (!isBlocked)
                place = i + 1;
        }

        if (place == index) continue;

        paint.order = OrderNormal;
        std::rotate(translucentObjects.begin() + index, translucentObjects.begin() + index + 1, translucentObjects.begin() + place);
    }
}

// Paint is multiplied with what is already drawn, the light of a glass added after it washes it out
static void MovePaintAfterGlass(const float* cameraPos)
{
    int count = (int)translucentObjects.size();
    std::vector<int> slots(count, 0);

    for (const GlassPane* glass : sortedPanes)
    {
        for (int i = 0; i < count; i++)
        {
            bool isPaintInFront = translucentObjects[i].order == OrderPaint && glass->sides[i] != 1;
            if (glass->sides[i] != 0 && (isPaintInFront || translucentObjects[i].isBlood))
                slots[i] = std::max(slots[i], glass->group + 1);
        }
    }

    if (std::all_of(slots.begin(), slots.end(), [](int slot) { return slot == 0; })) return;

    // The light of the glass looks the same before and after additive objects
    for (int i = 0; i < count; i++)
    {
        const TranslucentObject& translucent = translucentObjects[i];
        if (translucent.order != OrderNormal || !translucent.hasBox) continue;

        for (int back = 0; back < i; back++)
        {
            if (slots[back] > std::max(slots[i], translucentObjects[back].slot) && IsOrderVisible(cameraPos, translucentObjects[back], translucent) && !IsBehindPaint(translucent, translucentObjects[back], cameraPos))
                slots[i] = slots[back];
        }

        if (!translucent.isBlood && !translucent.isAdditive)
            slots[i] = std::min(slots[i], translucent.lastSlot);
    }

    for (int i = count - 1; i >= 0; i--)
    {
        TranslucentObject& translucent = translucentObjects[i];

        for (int front = i + 1; front < count && slots[i] > translucent.slot; front++)
        {
            const TranslucentObject& other = translucentObjects[front];
            bool isPlaced = other.order != OrderDecal || other.slot > 0;

            if (isPlaced && other.slot < slots[i] && IsOrderVisible(cameraPos, translucent, other) && !IsBehindPaint(other, translucent, cameraPos))
                slots[i] = other.slot;
        }

        // Still behind the glass, drawn before the objects in front of it
        if (translucent.order == OrderNormal && slots[i] > translucent.lastSlot)
            translucent.index -= count;

        translucent.slot = std::max(translucent.slot, slots[i]);
    }
}

// The objects behind a glass drawn after its light are still behind its paint and decals
static void MoveMarksAfterObjects(const float* cameraPos)
{
    std::vector<const TranslucentObject*> objects;
    for (const TranslucentObject& translucent : translucentObjects)
    {
        if (translucent.order == OrderNormal && translucent.slot > 0 && translucent.hasBox)
            objects.push_back(&translucent);
    }

    std::sort(objects.begin(), objects.end(), [](const TranslucentObject* a, const TranslucentObject* b) { return a->index < b->index; });

    for (const GlassPane* glass : sortedPanes)
    {
        for (int i = 0; i < (int)translucentObjects.size(); i++)
        {
            TranslucentObject& mark = translucentObjects[i];
            if (mark.slot == 0 || glass->sides[i] != -1 || (mark.order != OrderPaint && mark.order != OrderDecal)) continue;

            int order = mark.order;
            for (const TranslucentObject* object : objects)
            {
                if (object->slot != mark.slot || !IsOrderVisible(cameraPos, *object, mark)) continue;
                if (GetGlassSide(*glass, cameraPos, *object) != 1) break;

                order = OrderNormal;
                mark.index = object->index;
            }

            if (order == OrderNormal && mark.layer == 0)
                mark.layer = 1;

            mark.order = order;
        }
    }
}

// Glass over a blood pool is lit before the translucent objects behind it
static bool IsOnLitGlass(const TranslucentObject& translucent)
{
    return std::any_of(glassPanes.begin(), glassPanes.end(), [&translucent](const auto& pane)
    {
        const GlassPane& glass = pane.second;
        return glass.isOverBloodPool && (translucent.order == OrderPaint ? IsPaintOnGlass(translucent, glass) : IsDecalOnGlass(translucent.object, glass));
    });
}

static void SortTranslucentObjects(int list, const float* cameraPos, int variant, bool hasGlass)
{
    int entrySize = g_State.IsExpansion() ? 0x2C : 0x28;

    translucentObjects.clear();
    translucentOrder.clear();

    for (int entry = *(int*)(list + 4); entry != *(int*)(list + 8); entry += entrySize)
    {
        if (!*(int*)entry) continue;

        int id = GetTranslucentId(entry);
        int object = *(int*)(entry + 8);
        auto [it, isNew] = translucentOrder.try_emplace(id);
        TranslucentObject& translucent = it->second;

        if (object && UsesLastFrame(**(int**)(entry + 4), variant))
            translucent.usesLastFrame = true;

        const char* shader = *(const char**)**(int**)(entry + 4);
        translucent.isAdditive = (isNew || translucent.isAdditive) && strstr(shader, "Translucent\\additive");
        translucent.isMultiplied = (isNew || translucent.isMultiplied) && strstr(shader, "Translucent\\multiply");

        // Blood painted on the level, not the one of the effects
        if (translucent.isMultiplied && IsWorldModel(object) && IsBloodMaterial(*(int*)(entry + 4)))
            translucent.isBlood = true;

        // The game sorts equal distances by technique, material and object
        std::array<DWORD, 3> tieBreak = { *(DWORD*)entry, *(DWORD*)(entry + 4), *(DWORD*)(entry + 8) };
        translucent.tieBreak = isNew ? tieBreak : std::min(translucent.tieBreak, tieBreak);

        if (!isNew) continue;

        translucent.id = id;
        translucent.object = object;
        translucent.distance = *(float*)(entry + 0x18);
        translucent.order = OrderNormal;

        // A distance that can't be compared would break the sorting
        if (!std::isfinite(translucent.distance))
            translucent.distance = FLT_MAX;

        if (!object) continue;

        translucent.hasBox = GetObjectBox(object, translucent.box);

        uint8_t renderLayer = *(uint8_t*)(*(int*)(object + 0xD4) + 8);
        if (renderLayer == 1)
        {
            translucent.order = OrderFirstPerson;
        }
        else if (id != object)
        {
            translucent.order = OrderDecal;
            translucent.layer = 1;
        }
        else if (IsDecal(object))
        {
            translucent.order = OrderDecal;
            translucent.layer = renderLayer;
        }
    }

    for (auto& [id, translucent] : translucentOrder)
    {
        translucent.isBlood &= translucent.isMultiplied;

        if (translucent.isMultiplied && translucent.order == OrderNormal)
        {
            // Some blood splats, footprints and handprints are sprites that lie on the level
            if (IsFlatSprite(translucent.object))
            {
                translucent.order = OrderDecal;
                translucent.layer = 1;
            }
            else if (IsWorldModel(translucent.object))
            {
                translucent.order = OrderPaint;
            }
        }

        if (translucent.order <= OrderDecal && translucent.id == translucent.object && IsOnLitGlass(translucent))
            translucent.order = OrderNormal;

        translucentObjects.push_back(translucent);
    }

    std::sort(translucentObjects.begin(), translucentObjects.end(), IsFarther);
    std::stable_partition(translucentObjects.begin(), translucentObjects.end(), [](const TranslucentObject& translucent) { return translucent.order == OrderPaint; });
    SortSurfaces(cameraPos);
    MovePaintAfterObjects(cameraPos, hasGlass);

    glassGroups.clear();
    sortedPanes.clear();

    if (hasGlass)
    {
        PlanGlassGroups(cameraPos);
    }

    int groupCount = (int)glassGroups.size();
    for (int i = 0; i < (int)translucentObjects.size(); i++)
    {
        TranslucentObject& translucent = translucentObjects[i];
        if (translucent.order == OrderPaint || translucent.order == OrderDecal) continue;

        translucent.index = i;
        translucent.slot = (int)(std::upper_bound(glassGroups.begin(), glassGroups.end(), i) - glassGroups.begin());
        translucent.firstSlot = translucent.order == OrderFirstPerson ? groupCount : 0;
        translucent.lastSlot = groupCount;

        for (const GlassPane* glass : sortedPanes)
        {
            int side = glass->sides[i];
            if (side == 1 || (side == 2 && translucent.slot <= glass->group))
            {
                translucent.lastSlot = std::min(translucent.lastSlot, glass->group);
            }
            else if (side != 0)
            {
                translucent.firstSlot = std::max(translucent.firstSlot, glass->group + 1);
            }
        }

        // Behind a glass and in front of another one lit with it
        if (translucent.firstSlot > translucent.lastSlot)
        {
            translucent.firstSlot = translucent.slot;
            translucent.lastSlot = translucent.slot;
        }

        translucent.slot = std::clamp(translucent.slot, translucent.firstSlot, translucent.lastSlot);
    }

    int slot = groupCount;
    for (auto it = translucentObjects.rbegin(); it != translucentObjects.rend(); it++)
    {
        if (it->order != OrderNormal) continue;

        slot = std::min(slot, it->slot);
        it->slot = std::max(slot, it->firstSlot);
    }

    slot = 0;
    for (TranslucentObject& translucent : translucentObjects)
    {
        if (translucent.order != OrderNormal) continue;

        slot = std::max(slot, translucent.slot);
        translucent.slot = std::min(slot, translucent.lastSlot);
    }

    for (int i = 0; i < (int)translucentObjects.size(); i++)
    {
        TranslucentObject& decal = translucentObjects[i];
        if (decal.order != OrderDecal || !hasGlass) continue;

        for (auto& [glassId, glass] : glassPanes)
        {
            // Marks of a model are on its own glass
            bool isOnGlass = decal.id != decal.object ? decal.object == glassId : IsDecalOnGlass(decal.object, glass);
            if (glass.isOverBloodPool || !isOnGlass) continue;

            decal.slot = std::max(decal.slot, glass.group + 1);
            glass.sides[i] = -1;
        }
    }

    MovePaintAfterGlass(cameraPos);
    MoveMarksAfterObjects(cameraPos);

    std::vector<const TranslucentObject*> surfaces;
    for (const TranslucentObject& translucent : translucentObjects)
    {
        bool isMovedPaint = translucent.order == OrderPaint && translucent.slot > 0;
        if (isMovedPaint || (translucent.order == OrderNormal && (IsWorldModel(translucent.object) || translucent.usesLastFrame)))
            surfaces.push_back(&translucent);
    }

    for (TranslucentObject& decal : translucentObjects)
    {
        if (decal.order != OrderDecal || decal.slot > 0) continue;

        for (const TranslucentObject* surface : surfaces)
        {
            if (!IsDecalOnSurface(decal, *surface)) continue;

            decal.slot = surface->slot;
            decal.order = surface->order;
            decal.index = surface->index;

            // Seen through this glass, drawn right before it
            if (IsWorldModel(surface->object) && !surface->isMultiplied && IsSeenThrough(surface->box, cameraPos, decal.box.center))
            {
                decal.layer -= 5;
                break;
            }
        }
    }

    auto isBefore = [](const TranslucentObject& a, const TranslucentObject& b) { return std::tie(a.slot, a.order, a.index, a.layer) < std::tie(b.slot, b.order, b.index, b.layer); };
    std::sort(translucentObjects.begin(), translucentObjects.end(), isBefore);

    float key = 0.0f;
    for (size_t i = 0; i < translucentObjects.size(); i++)
    {
        if (i > 0 && isBefore(translucentObjects[i - 1], translucentObjects[i]))
            key -= 1.0f;

        translucentObjects[i].key = key;
        translucentOrder[translucentObjects[i].id] = translucentObjects[i];
    }
}

// Lights the glass skipped by the light passes
static void DrawDeferredGlass(int group, bool isTranslucentPass)
{
    IDirect3DDevice9* device = isTranslucentPass ? GetRendererDevice() : nullptr;
    int lightList = lightRenderer + 0x60;
    DWORD states[4][2] = { { D3DRS_ZENABLE }, { D3DRS_ZWRITEENABLE }, { D3DRS_ALPHABLENDENABLE }, { D3DRS_STENCILENABLE } };

    // The light passes use the list of the translucent pass, it's kept aside meanwhile
    if (isTranslucentPass)
    {
        std::swap_ranges((int*)(lightList + 4), (int*)(lightList + 0x10), spareLightList);

        for (auto& state : states)
        {
            device->GetRenderState((D3DRENDERSTATETYPE)state[0], &state[1]);
        }
    }

    glassPass = GlassPass::Deferred;
    glassGroup = group;

    LightPasses(lightRenderer, lightScene, lightObjects, lightVariant);

    glassPass = GlassPass::None;
    glassGroup = -1;

    if (isTranslucentPass)
    {
        if (*(int*)(lightList + 4) != *(int*)(lightList + 8))
        {
            RenderListClear(lightList);
        }

        std::swap_ranges((int*)(lightList + 4), (int*)(lightList + 0x10), spareLightList);

        for (const auto& state : states)
        {
            device->SetRenderState((D3DRENDERSTATETYPE)state[0], state[1]);
        }
    }
}

static int __fastcall LightPasses_Hook(int thisPtr, int, int scene, int visibleObjects, int variant)
{
    glassPass = GlassPass::Main;
    lightOnlySkipped = false;
    lightRenderer = thisPtr;
    lightScene = scene;
    lightObjects = visibleObjects;
    lightVariant = variant;
    glassPanes.clear();

    // Render targets without fog volumes don't draw the blood pools
    if (!(**(uint8_t**)(scene + 0x314) & 0x20))
        bloodPools.clear();

    int result = LightPasses(thisPtr, scene, visibleObjects, variant);

    glassPass = GlassPass::None;
    return result;
}

// Called right after the translucent pass, the glass is lit here when the translucent pass did not
static int __fastcall BlackLightPass_Hook(int thisPtr, int, int scene, int visibleObjects, int variant)
{
    if (lightOnlySkipped)
    {
        lightOnlySkipped = false;
        lightRenderer = thisPtr;
        lightScene = scene;
        lightObjects = visibleObjects;
        lightVariant = variant;

        DrawDeferredGlass(-1, false);
    }

    return BlackLightPass(thisPtr, scene, visibleObjects, variant);
}

static bool __fastcall RenderListIsEmpty_Hook(int list, int)
{
    bool result = RenderListIsEmpty(list);

    // The glass is drawn without stencil, its shadow casters are skipped
    if (!result && glassPass == GlassPass::Deferred && list == lightRenderer + 0x70)
    {
        RenderListClear(list);
        return true;
    }

    // Only the lit objects list of a light during the light passes
    if (result || glassPass == GlassPass::None || list != lightRenderer + 0x60)
        return result;

    bool hasLightOnly = false;
    bool hasLit = false;

    int entrySize = g_State.IsExpansion() ? 0x2C : 0x28;
    for (int entry = *(int*)(list + 4); entry != *(int*)(list + 8); entry += entrySize)
    {
        int material = **(int**)(entry + 4);
        if (!material || !HasLightTechnique(material, lightVariant)) continue;

        if (!IsLightOnlyMaterial(material, lightVariant) || !IsGlassDeferred(entry))
        {
            hasLit = true;
        }
        else if (glassPass == GlassPass::Main || IsGlassInGroup(GetGlassId(entry)))
        {
            hasLightOnly = true;
        }
    }

    if (glassPass == GlassPass::Main && hasLightOnly)
        lightOnlySkipped = true;

    if (glassPass == GlassPass::Main ? hasLit : hasLightOnly)
        return false;

    // Skips the light and its shadows when it has nothing to light in this pass
    RenderListClear(list);
    return true;
}

static int __fastcall ComputeSortKeys_Hook(int list, int, float* cameraPos, int technique, int variant)
{
    int result = ComputeSortKeys(list, cameraPos, technique, variant);
    int entrySize = g_State.IsExpansion() ? 0x2C : 0x28;

    // The list of the ambient pass also has the fog volumes
    if (technique == TechniqueAmbient)
    {
        bloodPools.clear();

        for (int entry = *(int*)(list + 4); entry != *(int*)(list + 8); entry += entrySize)
        {
            int object = *(int*)(entry + 8);
            if (object && HasTechnique(**(int**)(entry + 4), TechniqueFogVolume, variant) && IsBloodMaterial(*(int*)(entry + 4)))
                bloodPools.push_back(object);
        }

        return result;
    }

    // Each object is checked from its own material, the light technique can come from a parent, fallback or detail level material
    if (glassPass != GlassPass::None && technique >= TechniquePoint && technique <= TechniqueDirectional)
    {
        for (int entry = *(int*)(list + 4); entry != *(int*)(list + 8); entry += entrySize)
        {
            if (!*(int*)entry) continue;

            bool lightOnly = IsLightOnlyMaterial(**(int**)(entry + 4), variant) && IsGlassDeferred(entry);

            // Left without technique like the materials missing it, the glass is drawn again during the translucent pass
            if (glassPass == GlassPass::Main && lightOnly)
            {
                *(int*)entry = 0;
                lightOnlySkipped = true;
            }
            else if (glassPass == GlassPass::Deferred && (!lightOnly || !IsGlassInGroup(GetGlassId(entry))))
            {
                *(int*)entry = 0;
            }
        }

        return result;
    }

    // The game sorts translucent objects by the distance to their position only
    if (technique != TechniqueTranslucent) return result;

    if (translucentSlot == -1)
    {
        SortTranslucentObjects(list, cameraPos, variant, false);
    }

    for (int entry = *(int*)(list + 4); entry != *(int*)(list + 8); entry += entrySize)
    {
        if (!*(int*)entry) continue;

        const TranslucentObject& translucent = translucentOrder[GetTranslucentId(entry)];
        *(float*)(entry + 0x18) = translucent.key;

        // Only the objects between two groups of glass
        if (translucentSlot != -1 && translucent.slot != translucentSlot)
            *(int*)entry = 0;
    }

    return result;
}

// The translucent objects behind the glass are drawn before its light, the ones in front after
static char __fastcall RenderSortedList_Hook(int list, int, int scene, int technique, int variant, void* callback, int userData)
{
    if (technique != TechniqueTranslucent || !lightOnlySkipped || list != lightRenderer + 0x60 || scene != lightScene || !GetRendererDevice())
        return RenderSortedList(list, scene, technique, variant, callback, userData);

    lightOnlySkipped = false;

    float* cameraPos = (float*)(scene + 0x288);
    ComputeSortKeys(list, cameraPos, technique, variant);
    SortTranslucentObjects(list, cameraPos, variant, true);

    char result = 1;
    int groupCount = (int)glassGroups.size();

    for (int slot = 0; slot <= groupCount; slot++)
    {
        if (std::any_of(translucentObjects.begin(), translucentObjects.end(), [slot](const TranslucentObject& translucent) { return translucent.slot == slot; }))
        {
            translucentSlot = slot;
            result = RenderSortedList(list, scene, technique, variant, callback, userData);
            translucentSlot = -1;
        }

        if (slot < groupCount)
        {
            DrawDeferredGlass(slot, true);
        }
    }

    return result;
}

// Translucent objects are lit from their position, the center of a decal can be far from it
static int __stdcall LightTranslucentObjects_Hook(const float* lightPos, float radius, const float* color, int objects)
{
    // Already lit by the light passes
    if (glassPass == GlassPass::Deferred)
        return *(int*)(objects + 8);

    movedDecals.clear();

    for (int* it = *(int**)(objects + 4); it != *(int**)(objects + 8); it++)
    {
        int object = *it;
        float* pos = (float*)(object + 0x9C);
        float center[3];

        if (!(*(uint16_t*)(object + 0x64) & 0x400) || !IsDecal(object)) continue;

        GetCustomRenderSphere(object, center);
        if (center[0] == pos[0] && center[1] == pos[1] && center[2] == pos[2]) continue;

        movedDecals.push_back({ object, { pos[0], pos[1], pos[2] } });
        memcpy(pos, center, sizeof(center));
    }

    int result = LightTranslucentObjects(lightPos, radius, color, objects);

    for (auto it = movedDecals.rbegin(); it != movedDecals.rend(); it++)
        memcpy((float*)(it->object + 0x9C), it->pos, sizeof(it->pos));

    return result;
}

static int __stdcall LightTranslucentDirectional_Hook(const float* color, int objects)
{
    // Already lit by the light passes
    if (glassPass == GlassPass::Deferred)
        return *(int*)(objects + 8);

    return LightTranslucentDirectional(color, objects);
}

static void ApplyFixTranslucentRendering()
{
    if (!FixTranslucentRendering) return;

    bool checkRegion = g_State.CurrentFEARGame == FEAR;

    RenderListClear = reinterpret_cast<decltype(RenderListClear)>(GetAddress(Addr::RenderListClear));

    HookHelper::ApplyHook((void*)GetAddress(Addr::LightPasses), &LightPasses_Hook, (LPVOID*)&LightPasses, checkRegion);
    HookHelper::ApplyHook((void*)GetAddress(Addr::BlackLightPass), &BlackLightPass_Hook, (LPVOID*)&BlackLightPass, checkRegion);
    HookHelper::ApplyHook((void*)GetAddress(Addr::RenderListIsEmpty), &RenderListIsEmpty_Hook, (LPVOID*)&RenderListIsEmpty, checkRegion);
    HookHelper::ApplyHook((void*)GetAddress(Addr::ComputeSortKeys), &ComputeSortKeys_Hook, (LPVOID*)&ComputeSortKeys, checkRegion);
    HookHelper::ApplyHook((void*)GetAddress(Addr::LightTranslucentObjects), &LightTranslucentObjects_Hook, (LPVOID*)&LightTranslucentObjects, checkRegion);
    HookHelper::ApplyHook((void*)GetAddress(Addr::LightTranslucentDirectional), &LightTranslucentDirectional_Hook, (LPVOID*)&LightTranslucentDirectional, checkRegion);
    HookHelper::ApplyHook((void*)GetAddress(Addr::RenderSortedList), &RenderSortedList_Hook, (LPVOID*)&RenderSortedList, checkRegion);
}
