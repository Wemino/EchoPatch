#pragma once

#include "../../Globals.cpp"
#include "../../ClientFX/ClientFX.hpp"
#include "../Client.cpp"
#include "EnablePersistentWorldState.cpp"
#include "../../Core/EngineInterface.cpp"

// What a persistent effect is attached to, the values are saved
enum class PersistentFXParent : uint8_t
{
	None,
	Object,
	Node,
	RigidBody,
	World
};

enum class PersistentShape : uint32_t
{
	Sphere,
	Box,
	Capsule
};

struct PersistentFXInfo
{
	std::string name;
	uint32_t flags;
	int props;
	uint32_t type;
	uint32_t key;
	float random;
	bool isRestored;
	bool isOnWorld;
	bool isProjected;
	float pieceOffsets[4][7];
};

struct PersistentFXKeyRecord
{
	uint16_t key;
	float random[2];
};

struct PersistentRigidBodyRecord
{
	PersistentShape shape;
	uint32_t group;
	uint32_t system;
	uint32_t body;
	float shapeData[7];
	float mass;
	float density;
	float friction;
	float cor;
	float transform[7];
	float velocity[3];
	float angularVelocity[3];
};

struct PersistentFXRecord
{
	std::string name;
	uint32_t flags;
	float transform[7];
	std::vector<PersistentFXKeyRecord> keys;
	PersistentFXParent parent;
	DWORD hParent;
	float parentPos[3];
	float parentDims[3];
	std::string node;
	uint32_t socket;
	float offset[7];
	PersistentRigidBodyRecord rigidBody;
};

struct PersistentShellCasingRecord
{
	std::string category;
	std::string ammo;
	uint32_t flags;
	float transform[7];
	uint32_t age;
};

struct PersistentShatterInfo
{
	uint32_t seed;
	uint32_t dataId;
	float transform[7];
	float hitPos[3];
	float hitDir[3];
};

struct PersistentShatterPieceRecord
{
	float transform[7];
	float motion[7];
};

struct PersistentShatterRecord
{
	std::string category;
	std::string type;
	PersistentShatterInfo info;
	float elapsed;
	std::vector<PersistentShatterPieceRecord> pieces;
};

struct PersistentWorldState
{
	std::vector<PersistentFXRecord> fx;
	std::vector<PersistentShellCasingRecord> shellCasings;
	std::vector<uint8_t> decalData;
	uint32_t decalBits = 0;
	std::vector<uint8_t> decalMaterials;
	std::vector<PersistentShatterRecord> shatters;
};

static std::unordered_map<int, PersistentFXInfo> persistentFXInfos;
static std::unordered_map<int, PersistentShatterInfo> persistentShatterInfos;
static std::unordered_map<DWORD, uint8_t> persistentDecalMaterials;
static std::vector<uint8_t> restoredDecalMaterials;
static std::vector<PersistentFXRecord> pendingFX;
static ULONGLONG pendingFXTime = 0;
static PersistentWorldState persistentWorldState;
static const PersistentFXRecord* restoringFXRecord = nullptr;
static const void* restoringCreateStruct = nullptr;
static DWORD pLTDatabaseAddr = 0;
static DWORD pPhysicsLTAddr = 0;
static DWORD sfxMgrOffset = 0;
static DWORD modelDecalMgrOffset = 0;
static DWORD shatterEffectMgrOffset = 0;
static DWORD findObjectsInBoxOffset = 0;
static DWORD randImportAddr = 0;
static uint32_t shatterRandState = 0;

// ========================
// SavePersistentWorldState
// ========================

static int GameRand()
{
	return reinterpret_cast<int(__cdecl*)()>(*(DWORD*)randImportAddr)();
}

static DWORD CreateEngineMessage()
{
	DWORD common = EngineInterface::GetClientCommon();
	DWORD message = 0;

	if (!common || EngineInterface::CallOffset<int>(common, EngineInterface::Common_CreateMessage, &message) != 0 || !message)
		return 0;

	EngineInterface::CallOffset<void>(message, EngineInterface::Message_AddRef);
	return message;
}

static DWORD GetPhysicsSim()
{
	DWORD client = EngineInterface::GetClient();
	return client ? EngineInterface::Call<DWORD>(client, EngineInterface::Slot::PhysicsSim) : 0;
}

static bool IsServerObject(DWORD hObject)
{
	// 'm_ObjectID', the objects created by the client have none
	return hObject && *(uint16_t*)(hObject + 0x66) != 0xFFFF;
}

static void GetObjectTransform(DWORD hObject, float* transform)
{
	DWORD client = EngineInterface::GetClient();
	EngineInterface::Call<int>(client, EngineInterface::Slot::GetObjectPos, hObject, (void*)transform);
	EngineInterface::Call<int>(client, EngineInterface::Slot::GetObjectRotation, hObject, (void*)(transform + 3));
}

static bool GetDatabaseNames(DWORD hRecord, std::string& category, std::string& name)
{
	DWORD database = *(DWORD*)pLTDatabaseAddr;
	DWORD hCategory = database && hRecord ? EngineInterface::CallOffset<DWORD>(database, EngineInterface::Database_GetRecordParent, hRecord) : 0;
	const char* categoryName = hCategory ? EngineInterface::CallOffset<const char*>(database, EngineInterface::Database_GetCategoryName, hCategory) : nullptr;
	const char* recordName = hCategory ? EngineInterface::CallOffset<const char*>(database, EngineInterface::Database_GetRecordName, hRecord) : nullptr;
	if (!categoryName || !recordName) return false;

	category = categoryName;
	name = recordName;
	return true;
}

static DWORD FindDatabaseRecord(const std::string& category, const std::string& name)
{
	DWORD database = *(DWORD*)pLTDatabaseAddr;
	int decalCategory = GetModelDecalCategory();
	if (!database || !decalCategory) return 0;

	// Same database as the model decals
	DWORD hDatabase = EngineInterface::CallOffset<DWORD>(database, EngineInterface::Database_GetCategoryParent, *(DWORD*)(decalCategory + 0x24));
	DWORD hCategory = hDatabase ? EngineInterface::CallOffset<DWORD>(database, EngineInterface::Database_GetCategory, hDatabase, category.c_str()) : 0;
	return hCategory ? EngineInterface::CallOffset<DWORD>(database, EngineInterface::Database_GetRecord, hCategory, name.c_str()) : 0;
}

int CreatePersistentFXPart(char* effectType, int fxData, int prop, bool isPersistent)
{
	// Only recreate the persistent parts of the effect
	if (restoringFXRecord && !isPersistent) return 0;

	// 'nCurrKey' of the effect group being started
	uint32_t key = *(uint32_t*)(fxData + 0x70);
	uint32_t type = *reinterpret_cast<uint32_t*>(effectType);
	const PersistentFXKeyRecord* restoredKey = nullptr;

	// Only the parts still in the world when saving
	if (restoringFXRecord && *(const void**)(fxData + 0x74) == restoringCreateStruct)
	{
		auto it = std::find_if(restoringFXRecord->keys.begin(), restoringFXRecord->keys.end(), [key](const PersistentFXKeyRecord& record) { return record.key == key; });
		if (it == restoringFXRecord->keys.end()) return 0;

		// Decal, without its object it would be projected on the wall behind, 'm_hParentObject'
		if (type == 0x61636544 && restoringFXRecord->parent == PersistentFXParent::Object && !*(DWORD*)((DWORD)restoringCreateStruct + 0x84)) return 0;

		restoredKey = &*it;
	}

	bool isRestoredSprite = restoredKey && type == 0x69727053;
	float minScale = isRestoredSprite ? *(float*)(prop + 0x58) : 0.0f;
	float maxScale = isRestoredSprite ? *(float*)(prop + 0x5C) : 0.0f;

	// Sprite, the same random scale as when saved, 'm_fMinScale' and 'm_fMaxScale'
	if (isRestoredSprite)
	{
		*(float*)(prop + 0x58) = restoredKey->random[1];
		*(float*)(prop + 0x5C) = restoredKey->random[1];
	}

	int fx = CreateFX(effectType, fxData, prop);

	if (isRestoredSprite)
	{
		*(float*)(prop + 0x58) = minScale;
		*(float*)(prop + 0x5C) = maxScale;

		// 'm_fCurrRotationRad'
		if (fx)
		{
			*(float*)(fx + 0x90) = restoredKey->random[0];
		}
	}

	// Keep the name of the effect group to recreate it from a save, with FXFLAG_LOOP the level starts it again
	if (isPersistent && fx && !(*(uint32_t*)(fxData + 0x44) & 1))
	{
		const char* groupName = *(const char**)(fxData + 0x74);
		float random = restoredKey ? restoredKey->random[0] : 0.0f;

		// Decal, the random scale is picked here to be saved, 'm_fScaleMin' and 'm_fScaleMax'
		if (type == 0x61636544 && !restoredKey)
		{
			float scaleMin = *(float*)(prop + 0x4C);
			float scaleMax = *(float*)(prop + 0x50);
			random = scaleMin + (scaleMax - scaleMin) * (GameRand() / (float)RAND_MAX);
		}

		persistentFXInfos[fx] = { std::string(groupName, strnlen(groupName, 127)), *(uint32_t*)(fxData + 0x44), prop, type, key, random, restoredKey != nullptr, restoredKey && restoringFXRecord->parent == PersistentFXParent::World };
	}

	return fx;
}

// Used by the ClientFX decal hook
bool ProjectPersistentDecal(int decal)
{
	int props = *(int*)(decal + 0x14);
	auto it = persistentFXInfos.find(decal);
	if (it == persistentFXInfos.end() || it->second.props != props)
		return ProjectDecal(decal);

	PersistentFXInfo& info = it->second;
	float scaleMin = *(float*)(props + 0x4C);
	float scaleMax = *(float*)(props + 0x50);
	bool placeOnWorldModels = *(bool*)(props + 0x59);
	bool canOverlap = *(bool*)(props + 0x5C);

	// Projected with the random scale kept for the save, 'm_fScaleMin' and 'm_fScaleMax'
	*(float*)(props + 0x4C) = info.random;
	*(float*)(props + 0x50) = info.random;

	// 'm_bPlaceOnWorldModels' and 'm_bCanOverlap', the decals of a save were already projected next to each other
	*(bool*)(props + 0x59) = placeOnWorldModels && !info.isOnWorld;
	*(bool*)(props + 0x5C) = canOverlap || info.isRestored;

	bool result = ProjectDecal(decal);

	*(float*)(props + 0x4C) = scaleMin;
	*(float*)(props + 0x50) = scaleMax;
	*(bool*)(props + 0x59) = placeOnWorldModels;
	*(bool*)(props + 0x5C) = canOverlap;

	// Relative to each object it's projected on, 'm_tParentTransform' and 'm_hAttachedWM'
	const float* transform = (const float*)(decal + 0x24);
	uint32_t pieceCount = std::min(*(uint32_t*)(decal + 0x1EC), 4u);
	info.isProjected = true;

	for (uint32_t i = 0; i < pieceCount; i++)
	{
		DWORD hObject = *(DWORD*)(decal + 0x7C + i * 0x5C + 0xC);
		if (!hObject) continue;

		float object[7];
		GetObjectTransform(hObject, object);

		EngineInterface::Rotation inverse = EngineInterface::Rotation{ object[3], object[4], object[5], object[6] }.Conjugate();
		EngineInterface::Vector3 pos = inverse.Rotate({ transform[0] - object[0], transform[1] - object[1], transform[2] - object[2] });
		EngineInterface::Rotation rot = inverse * EngineInterface::Rotation{ transform[3], transform[4], transform[5], transform[6] };
		memcpy(info.pieceOffsets[i], &pos, sizeof(pos));
		memcpy(info.pieceOffsets[i] + 3, &rot, sizeof(rot));
	}

	return result;
}

static void CapturePersistentDecalMaterials(int modelDecalMgr)
{
	std::unordered_map<DWORD, uint8_t> liveDecalMaterials;

	// 'm_aDecals', in the same order as the saved decals
	for (DWORD decal = *(DWORD*)(modelDecalMgr + 0x18); decal && decal != *(DWORD*)(modelDecalMgr + 0x1C); decal += 0x28)
	{
		auto it = persistentDecalMaterials.find(*(DWORD*)(decal + 0x14));
		persistentWorldState.decalMaterials.push_back(it != persistentDecalMaterials.end() ? it->second : 0xFF);

		if (it != persistentDecalMaterials.end())
		{
			liveDecalMaterials.emplace(*it);
		}
	}

	persistentDecalMaterials = std::move(liveDecalMaterials);
}

bool CapturePersistentDecals(int modelDecalMgr, int eSaveDataState)
{
	// Only kept for a save file, not for eSaveDataStateSwitchLevels and eSaveDataStateTransitionLevels
	if (eSaveDataState <= 2) return true;

	DWORD message = CreateEngineMessage();
	if (!message) return false;

	ModelDecalMgrSave(modelDecalMgr, (int*)message, eSaveDataState);

	DWORD bits = EngineInterface::CallOffset<DWORD>(message, EngineInterface::Message_Size);
	DWORD readMessage = EngineInterface::CallOffset<DWORD>(message, EngineInterface::Message_Read);

	if (readMessage)
	{
		EngineInterface::CallOffset<void>(readMessage, EngineInterface::Message_AddRef);
		persistentWorldState.decalData.assign((bits + 7) / 8, 0);
		persistentWorldState.decalBits = bits;
		EngineInterface::CallOffset<void>(readMessage, EngineInterface::Message_ReadData, (void*)persistentWorldState.decalData.data(), (uint32_t)bits);
		EngineInterface::CallOffset<void>(readMessage, EngineInterface::Message_Release);
		CapturePersistentDecalMaterials(modelDecalMgr);
	}

	EngineInterface::CallOffset<void>(message, EngineInterface::Message_Release);
	return readMessage != 0;
}

static void CapturePersistentShellCasings()
{
	// 'm_dynSFXLists', with 'm_pArray' and 'm_pAgeArray'
	int sfxList = *(int*)pGameClientShellAddr + sfxMgrOffset + shellCasingSFXId * 0x10;
	DWORD* sfxArray = *(DWORD**)sfxList;
	uint32_t* ageArray = *(uint32_t**)(sfxList + 0x4);
	uint32_t sfxArraySize = *(uint32_t*)(sfxList + 0x8);
	if (!sfxArray || !ageArray) return;

	for (uint32_t i = 0; i < sfxArraySize; i++)
	{
		DWORD shellCasing = sfxArray[i];
		if (!shellCasing) continue;

		DWORD hObject = *(DWORD*)(shellCasing + 0x14);
		PersistentShellCasingRecord record{};

		// Skip if 'm_bWantRemove' or not 'm_bResting'
		if (!hObject || *(bool*)(shellCasing + 0x40) || !*(bool*)(shellCasing + 0x82) || !GetDatabaseNames(*(DWORD*)(shellCasing + 0x78), record.category, record.ammo)) continue;

		record.flags = *(uint32_t*)(shellCasing + 0x7C);
		record.age = ageArray[i];
		GetObjectTransform(hObject, record.transform);
		persistentWorldState.shellCasings.push_back(std::move(record));
	}

	// The game removes the oldest one when the list is full
	std::stable_sort(persistentWorldState.shellCasings.begin(), persistentWorldState.shellCasings.end(), [](const PersistentShellCasingRecord& a, const PersistentShellCasingRecord& b) { return a.age > b.age; });
}

static void CapturePersistentShatters()
{
	// 'm_ShatterList'
	int shatterMgr = *(int*)pGameClientShellAddr + shatterEffectMgrOffset;
	DWORD* shatterBegin = *(DWORD**)(shatterMgr + 0x4);
	DWORD* shatterEnd = *(DWORD**)(shatterMgr + 0x8);
	std::unordered_map<int, PersistentShatterInfo> liveShatterInfos;

	for (DWORD* it = shatterBegin; it && it != shatterEnd; it++)
	{
		int shatter = *it;
		auto info = persistentShatterInfos.find(shatter);
		if (info == persistentShatterInfos.end()) continue;

		liveShatterInfos.emplace(*info);

		// 'm_fTotalElapsed', 'm_hShatterType' and 'm_DebrisList'
		PersistentShatterRecord record{ .info = info->second, .elapsed = *(float*)shatter };
		uint32_t pieceCount = *(uint32_t*)(shatter + 0x14);
		DWORD* pieces = *(DWORD**)(shatter + 0x1C);
		if (!pieces || pieceCount > (*(DWORD*)(shatter + 0x20) - (DWORD)pieces) / 4 || !GetDatabaseNames(*(DWORD*)(shatter + 0x8), record.category, record.type)) continue;

		record.pieces.resize(pieceCount);
		for (uint32_t i = 0; i < pieceCount; i++)
		{
			memcpy(record.pieces[i].transform, (void*)pieces[i], sizeof(record.pieces[i].transform)); // m_tTransform
			memcpy(record.pieces[i].motion, (void*)(pieces[i] + 0x20), sizeof(record.pieces[i].motion)); // m_fUpdateDelayS, m_vLinearVel, m_vAngularVel
		}

		persistentWorldState.shatters.push_back(std::move(record));
	}

	persistentShatterInfos = std::move(liveShatterInfos);
}

// IShapeTraversalCallback, gives the shape of a debris piece to recreate it
class PersistentShapeTraversal
{
public:
	explicit PersistentShapeTraversal(PersistentRigidBodyRecord& record) : m_record(record) {}
	virtual ~PersistentShapeTraversal() = default;

	virtual void HandleSphere(const float* center, float radius, float mass, float density)
	{
		SetShape(PersistentShape::Sphere, mass, density, IsAtOrigin(center));
		m_record.shapeData[0] = radius;
	}

	virtual void HandleCapsule(const float* point1, const float* point2, float radius, float mass, float density)
	{
		SetShape(PersistentShape::Capsule, mass, density, true);
		memcpy(m_record.shapeData, point1, sizeof(float) * 3);
		memcpy(m_record.shapeData + 3, point2, sizeof(float) * 3);
		m_record.shapeData[6] = radius;
	}

	virtual void HandleOBB(const float* transform, const float* halfDims, float mass, float density)
	{
		SetShape(PersistentShape::Box, mass, density, IsAtOrigin(transform) && fabsf(transform[6]) > 0.9999f);
		memcpy(m_record.shapeData, halfDims, sizeof(float) * 3);
	}

	// Only the single shapes of the debris are recreated
	bool IsValid() const { return m_shapeCount == 1 && m_isAtOrigin; }

private:
	static bool IsAtOrigin(const float* position)
	{
		return fabsf(position[0]) < 0.01f && fabsf(position[1]) < 0.01f && fabsf(position[2]) < 0.01f;
	}

	void SetShape(PersistentShape shape, float mass, float density, bool isAtOrigin)
	{
		m_record.shape = shape;
		m_record.mass = mass;
		m_record.density = density;
		m_isAtOrigin = isAtOrigin;
		m_shapeCount++;
	}

	PersistentRigidBodyRecord& m_record;
	int m_shapeCount = 0;
	bool m_isAtOrigin = false;
};

static bool CapturePersistentRigidBody(PersistentRigidBodyRecord& record, DWORD hRigidBody)
{
	DWORD physicsSim = GetPhysicsSim();
	DWORD hShape = 0;
	if (!physicsSim || EngineInterface::CallOffset<int>(physicsSim, EngineInterface::PhysicsSim_GetRigidBodyShape, hRigidBody, &hShape) != 0 || !hShape)
		return false;

	const float identity[7] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f };
	PersistentShapeTraversal traversal(record);
	EngineInterface::CallOffset<int>(physicsSim, EngineInterface::PhysicsSim_TraverseShapeHierarchy, hShape, (void*)&traversal, identity);
	EngineInterface::CallOffset<int>(physicsSim, EngineInterface::PhysicsSim_ReleaseShape, hShape);
	if (!traversal.IsValid()) return false;

	// The effects on the same debris share its body
	record.body = hRigidBody;
	EngineInterface::CallOffset<int>(physicsSim, EngineInterface::PhysicsSim_GetRigidBodyTransform, hRigidBody, (void*)record.transform);
	EngineInterface::CallOffset<int>(physicsSim, EngineInterface::PhysicsSim_GetRigidBodyCollisionInfo, hRigidBody, &record.group, &record.system);
	EngineInterface::CallOffset<int>(physicsSim, EngineInterface::PhysicsSim_GetRigidBodyFriction, hRigidBody, &record.friction);
	EngineInterface::CallOffset<int>(physicsSim, EngineInterface::PhysicsSim_GetRigidBodyCOR, hRigidBody, &record.cor);
	EngineInterface::CallOffset<int>(physicsSim, EngineInterface::PhysicsSim_GetRigidBodyVelocity, hRigidBody, (void*)record.velocity);
	EngineInterface::CallOffset<int>(physicsSim, EngineInterface::PhysicsSim_GetRigidBodyAngularVelocity, hRigidBody, (void*)record.angularVelocity);
	return true;
}

// Found again by its position and dims once loaded, like the model decals
static void SetPersistentFXObject(PersistentFXRecord& record, DWORD hObject, const float* offset, PersistentFXParent parent)
{
	EngineInterface::Call<int>(EngineInterface::GetClient(), EngineInterface::Slot::GetObjectPos, hObject, (void*)record.parentPos);
	EngineInterface::CallOffset<int>(*(DWORD*)pPhysicsLTAddr, EngineInterface::Physics_GetObjectDims, hObject, (void*)record.parentDims);
	memcpy(record.offset, offset, sizeof(record.offset));
	record.hParent = hObject;
	record.parent = parent;
}

static bool CapturePersistentFXParent(PersistentFXRecord& record, int fx, int props, DWORD hPlayer)
{
	DWORD hParent = *(DWORD*)(fx + 0x5C);
	DWORD hRigidBody = *(DWORD*)(fx + 0x60);
	int hNode = *(int*)(fx + 0x64);
	const float* offset = (const float*)(fx + 0x40); // m_tParentOffset

	// Debris simulated by the client, without its physics it's only left at its current transform
	if (hRigidBody)
	{
		if (CapturePersistentRigidBody(record.rigidBody, hRigidBody))
		{
			memcpy(record.offset, offset, sizeof(record.offset));
			record.hParent = hRigidBody;
			record.parent = PersistentFXParent::RigidBody;
		}

		return true;
	}

	if (!hParent || EngineInterface::CallOffset<int>(*(DWORD*)pPhysicsLTAddr, EngineInterface::Physics_IsWorldObject, hParent) == 86)
		return true;

	// Skip if attached to the player or to an object of the client, recreated by its owner
	if (hParent == hPlayer || !IsServerObject(hParent))
		return false;

	// Fixed, it stayed where it was created when its parent moved, 'm_eFollowType'
	if (*(uint8_t*)(props + 0x14) == 0)
		return true;

	// Attached to a model node, the node is found by its name
	if (hNode != -1)
	{
		char nodeName[128] = {};
		DWORD modelLT = EngineInterface::Call<DWORD>(EngineInterface::GetClient(), EngineInterface::Slot::GetModelLT);

		// Left where it is without it
		if (!modelLT || EngineInterface::CallOffset<int>(modelLT, EngineInterface::Model_GetNodeName, hParent, hNode, nodeName, (uint32_t)sizeof(nodeName)) != 0 || !nodeName[0])
			return true;

		record.node = nodeName;
	}

	record.socket = *(uint32_t*)(fx + 0x68);
	SetPersistentFXObject(record, hParent, offset, hNode != -1 ? PersistentFXParent::Node : PersistentFXParent::Object);
	return true;
}

static void CapturePersistentFX()
{
	DWORD client = EngineInterface::GetClient();
	if (!client || !*(DWORD*)pPhysicsLTAddr) return;

	DWORD hPlayer = EngineInterface::CallMember<DWORD>(client, EngineInterface::Client_GetClientObject);
	std::unordered_map<int, PersistentFXInfo> liveFXInfos;
	std::vector<PersistentFXRecord>& records = persistentWorldState.fx;
	size_t groupBegin = 0;
	int lastInstance = 0;

	auto addRecord = [&records, &groupBegin](PersistentFXRecord&& record, const PersistentFXKeyRecord& key)
	{
		auto group = std::find_if(records.begin() + groupBegin, records.end(), [&record](const PersistentFXRecord& other)
		{
			return record.parent == other.parent && record.hParent == other.hParent && record.socket == other.socket && record.node == other.node && memcmp(record.offset, other.offset, sizeof(record.offset)) == 0;
		});

		if (group == records.end())
		{
			group = records.insert(records.end(), std::move(record));
		}

		if (group->keys.size() < 255)
		{
			group->keys.push_back(key);
		}
	};

	ForEachFX([&](int instance, int fx)
	{
		auto it = persistentFXInfos.find(fx);
		if (it == persistentFXInfos.end() || *(int*)(fx + 0x14) != it->second.props) return;

		if (instance != lastInstance)
		{
			lastInstance = instance;
			groupBegin = records.size();
		}

		const PersistentFXInfo& info = liveFXInfos.emplace(fx, it->second).first->second;
		bool isSprite = info.type == 0x69727053;

		// At the current world transform of the effect, the sprites keep their 'm_fCurrRotationRad' and 'm_fScale'
		PersistentFXKeyRecord key{ (uint16_t)info.key, { isSprite ? *(float*)(fx + 0x90) : info.random, isSprite ? *(float*)(fx + 0x98) : 0.0f } };
		PersistentFXRecord record{ .name = info.name, .flags = info.flags, .parent = info.isOnWorld ? PersistentFXParent::World : PersistentFXParent::None, .socket = (uint32_t)-1 };
		memcpy(record.transform, (void*)(fx + 0x24), sizeof(record.transform));
		memcpy(record.offset, record.transform, sizeof(record.offset));

		if (!info.isProjected)
		{
			if (CapturePersistentFXParent(record, fx, info.props, hPlayer))
			{
				addRecord(std::move(record), key);
			}

			return;
		}

		// 'm_nNumWMDecals', each object has its own piece of the decal
		for (uint32_t i = 0; i < std::min(*(uint32_t*)(fx + 0x1EC), 4u); i++)
		{
			int piece = fx + 0x7C + i * 0x5C;
			DWORD hObject = *(DWORD*)(piece + 0xC);

			// 'm_hAttachedWM' is empty once the object is gone, only the main world isn't followed, 'm_bDisableFollowWM'
			if (!hObject) continue;

			PersistentFXRecord pieceRecord = record;
			if (*(bool*)(piece + 0x54))
			{
				pieceRecord.parent = PersistentFXParent::World;
			}
			else
			{
				SetPersistentFXObject(pieceRecord, hObject, info.pieceOffsets[i], PersistentFXParent::Object);
			}

			addRecord(std::move(pieceRecord), key);
		}
	});

	persistentFXInfos = std::move(liveFXInfos);

	// Not restored yet, still waiting for their object
	records.insert(records.begin(), pendingFX.begin(), pendingFX.end());

	// Keep the newest effects
	if (records.size() > MAX_PERSISTENT_FX)
	{
		records.erase(records.begin(), records.end() - MAX_PERSISTENT_FX);
	}
}

// The names of the decal types, then 76 bytes for each decal
static bool AreDecalsValid(const std::vector<uint8_t>& data)
{
	uint32_t typeCount = 0, decalCount = 0;
	const uint8_t* it = data.data();
	const uint8_t* end = it + data.size();
	if (data.size() < sizeof(typeCount)) return false;

	memcpy(&typeCount, it, sizeof(typeCount));
	it += sizeof(typeCount);

	for (uint32_t i = 0; i < typeCount; i++)
	{
		it = std::find(it, end, 0);
		if (it == end) return false;

		it++;
	}

	if ((size_t)(end - it) < sizeof(decalCount)) return false;

	memcpy(&decalCount, it, sizeof(decalCount));
	return end - it - sizeof(decalCount) == (uint64_t)decalCount * 76;
}

struct PersistentWorldStateFile
{
	std::fstream stream;
	bool isReading;
	uint64_t fileSize = 0;
	bool isOutdated = false;
	bool isBroken = false;

	bool Data(void* data, size_t size)
	{
		return isReading ? (bool)stream.read((char*)data, size) : (bool)stream.write((const char*)data, size);
	}

	template <typename T>
	bool Value(T& value)
	{
		return Data(&value, sizeof(T));
	}

	bool Floats(float* values, size_t count)
	{
		if (!Data(values, sizeof(float) * count)) return false;

		isBroken |= isReading && !std::all_of(values, values + count, [](float value) { return std::isfinite(value); });
		return true;
	}

	bool Text(std::string& text)
	{
		uint8_t length = (uint8_t)std::min<size_t>(text.size(), 255);
		if (!Value(length)) return false;

		text.resize(length);
		return Data(text.data(), length);
	}

	template <typename Count, typename T, typename Fn>
	bool List(std::vector<T>& records, size_t maxCount, Fn&& serialize)
	{
		Count count = (Count)std::min(records.size(), maxCount);
		if (!Value(count) || count > maxCount) return false;

		bool isParentBroken = isBroken;

		for (size_t i = 0; i < count; i++)
		{
			isBroken = false;

			if (!serialize(isReading ? records.emplace_back() : records[i]))
			{
				if (isReading)
				{
					records.pop_back();
				}

				return false;
			}

			if (isBroken)
			{
				records.pop_back();
			}
		}

		isBroken = isParentBroken;
		return true;
	}

	bool FX(PersistentFXRecord& record)
	{
		if (!Text(record.name) || record.name.size() > 127 || !Value(record.flags) || !Floats(record.transform, 7) ||
			!List<uint8_t>(record.keys, 255, [this](PersistentFXKeyRecord& key) { return Value(key.key) && Floats(key.random, 2); }) ||
			!Value(record.parent))
			return false;

		switch (record.parent)
		{
			case PersistentFXParent::None:
			case PersistentFXParent::World:
				return true;

			case PersistentFXParent::Object:
				return Floats(record.parentPos, 3) && Floats(record.parentDims, 3) && Value(record.socket) && Floats(record.offset, 7);

			case PersistentFXParent::Node:
				return Floats(record.parentPos, 3) && Floats(record.parentDims, 3) && Text(record.node) && Floats(record.offset, 7);

			case PersistentFXParent::RigidBody:
				// The values after the shape and the collision info are all floats
				return Data(&record.rigidBody, offsetof(PersistentRigidBodyRecord, shapeData)) && record.rigidBody.shape <= PersistentShape::Capsule && Floats(record.rigidBody.shapeData, 24) && Floats(record.offset, 7);
		}

		return false;
	}

	bool ShellCasing(PersistentShellCasingRecord& record)
	{
		return Text(record.category) && Text(record.ammo) && Value(record.flags) && Floats(record.transform, 7);
	}

	bool Shatter(PersistentShatterRecord& record)
	{
		// The game itself makes pieces without vertices, their values aren't numbers and are kept
		return Text(record.category) && Text(record.type) && Value(record.info.seed) && Value(record.info.dataId) && Floats(record.info.transform, 13) && Floats(&record.elapsed, 1) &&
			List<uint32_t>(record.pieces, 0xFFFF, [this](PersistentShatterPieceRecord& piece) { return Value(piece); });
	}

	bool Decals(PersistentWorldState& state)
	{
		uint32_t bits = state.decalBits;
		if (!Value(bits) || (isReading && bits / 8 > fileSize)) return false;

		state.decalData.resize((bits + 7) / 8);
		if (!Data(state.decalData.data(), state.decalData.size())) return false;

		// The game uses the counts in them without a check
		if (AreDecalsValid(state.decalData))
		{
			state.decalBits = state.decalData.size() * 8;
		}

		return List<uint32_t>(state.decalMaterials, 0x100000, [this](uint8_t& material) { return Value(material); });
	}

	bool WorldState(PersistentWorldState& state, uint32_t saveChecksum)
	{
		// "EPWS", version
		uint32_t header[2] = { 0x53575045, 2 };
		if (!Value(header) || header[0] != 0x53575045 || (header[1] != 1 && header[1] != 2)) return false;

		// The file of another save is skipped, version 1 has no checksum, only its date
		uint32_t checksum = saveChecksum;
		if (header[1] == 1 ? isOutdated : !Value(checksum) || checksum != saveChecksum) return false;

		return List<uint32_t>(state.fx, MAX_PERSISTENT_FX, [this](PersistentFXRecord& record) { return FX(record); }) &&
			List<uint32_t>(state.shellCasings, 0xFFFF, [this](PersistentShellCasingRecord& record) { return ShellCasing(record); }) &&
			Decals(state) &&
			List<uint32_t>(state.shatters, 0xFFFF, [this](PersistentShatterRecord& record) { return Shatter(record); });
	}
};

static uint32_t GetFileChecksum(const std::string& path)
{
	std::ifstream file(path, std::ios::binary);
	uint32_t checksum = HashHelper::FNV_OFFSET_BASIS;
	char buffer[0x4000];

	while (file.read(buffer, sizeof(buffer)) || file.gcount() > 0)
	{
		for (std::streamsize i = 0; i < file.gcount(); i++)
		{
			checksum = (checksum ^ (uint8_t)buffer[i]) * HashHelper::FNV_PRIME;
		}
	}

	return checksum;
}

void WritePersistentWorldStateFile(const std::string& savePath)
{
	if (!savePath.ends_with(".sav")) return;

	PersistentWorldStateFile file{ std::fstream(savePath.substr(0, savePath.size() - 4) + ".pws", std::ios::binary | std::ios::out | std::ios::trunc), false };
	file.WorldState(persistentWorldState, GetFileChecksum(savePath));
	persistentWorldState = {};
}

static void ReadPersistentWorldStateFile(const std::string& savePath, PersistentWorldState& state)
{
	std::string path = savePath.substr(0, savePath.size() - 4) + ".pws";
	PersistentWorldStateFile file{ std::fstream(path, std::ios::binary | std::ios::in | std::ios::ate), true };
	if (!file.stream) return;

	std::error_code error;
	file.isOutdated = std::filesystem::last_write_time(path, error) + std::chrono::minutes(1) < std::filesystem::last_write_time(savePath, error);

	file.fileSize = file.stream.tellg();
	file.stream.seekg(0);
	file.WorldState(state, GetFileChecksum(savePath));
}

static DWORD CreatePersistentRigidBody(const PersistentRigidBodyRecord& record, std::unordered_map<uint32_t, uint32_t>& systems)
{
	DWORD physicsSim = GetPhysicsSim();
	if (!physicsSim) return 0;

	DWORD hShape = 0;

	switch (record.shape)
	{
		case PersistentShape::Sphere:
			hShape = EngineInterface::CallOffset<DWORD>(physicsSim, EngineInterface::PhysicsSim_CreateSphereShape, record.shapeData[0], record.mass, record.density);
			break;

		case PersistentShape::Box:
			hShape = EngineInterface::CallOffset<DWORD>(physicsSim, EngineInterface::PhysicsSim_CreateBoxShape, (const float*)record.shapeData, record.mass, record.density, 0.0f);
			break;

		case PersistentShape::Capsule:
			hShape = EngineInterface::CallOffset<DWORD>(physicsSim, EngineInterface::PhysicsSim_CreateCapsuleShape, (const float*)record.shapeData, (const float*)(record.shapeData + 3), record.shapeData[6], record.mass, record.density);
			break;
	}

	if (!hShape) return 0;

	// The pieces of the same debris don't collide with each other
	uint32_t system = record.system;
	if (system)
	{
		auto [it, isNew] = systems.try_emplace(system);
		if (isNew)
		{
			EngineInterface::CallOffset<int>(physicsSim, EngineInterface::PhysicsSim_GetUniqueSystemGroup, &it->second);
		}

		system = it->second;
	}

	DWORD hRigidBody = EngineInterface::CallOffset<DWORD>(physicsSim, EngineInterface::PhysicsSim_CreateRigidBody, hShape, (const float*)record.transform, false, record.group, system, record.friction, record.cor);
	EngineInterface::CallOffset<int>(physicsSim, EngineInterface::PhysicsSim_ReleaseShape, hShape);

	if (hRigidBody)
	{
		EngineInterface::CallOffset<int>(physicsSim, EngineInterface::PhysicsSim_SetRigidBodyVelocity, hRigidBody, (const float*)record.velocity);
		EngineInterface::CallOffset<int>(physicsSim, EngineInterface::PhysicsSim_SetRigidBodyAngularVelocity, hRigidBody, (const float*)record.angularVelocity);
	}

	return hRigidBody;
}

static void CreatePersistentFX(const PersistentFXRecord& record, DWORD hParent, int hNode, DWORD hRigidBody)
{
	// CLIENTFX_CREATESTRUCT
	alignas(4) uint8_t createStruct[0xC4];

	memset(createStruct, 0, sizeof(createStruct));
	memcpy(createStruct, record.name.data(), record.name.size()); // m_sName
	*(uint32_t*)(createStruct + 0x80) = record.flags; // m_dwFlags
	*(DWORD*)(createStruct + 0x84) = hParent; // m_hParentObject
	*(DWORD*)(createStruct + 0x88) = hRigidBody; // m_hParentRigidBody
	*(int*)(createStruct + 0x8C) = hNode; // m_hNode
	*(int*)(createStruct + 0x90) = hParent && record.parent == PersistentFXParent::Object ? (int)record.socket : -1; // m_hSocket
	memcpy(createStruct + 0x94, hParent || hRigidBody ? record.offset : record.transform, sizeof(record.transform)); // m_tTransform

	restoringFXRecord = &record;
	restoringCreateStruct = createStruct;

	CreateClientFX(*(int*)pGameClientShellAddr + simulationFXMgrOffset, 0, createStruct, true, false);

	restoringFXRecord = nullptr;
	restoringCreateStruct = nullptr;
}

struct PersistentFXParentSearch
{
	const PersistentFXRecord* record;
	DWORD hPlayer;
	DWORD hResult;
	int hNode;
	float distance;
};

static void FindPersistentFXParentCB(DWORD hObject, void* pUserData)
{
	PersistentFXParentSearch* search = (PersistentFXParentSearch*)pUserData;
	const PersistentFXRecord& record = *search->record;
	DWORD client = EngineInterface::GetClient();
	DWORD physics = *(DWORD*)pPhysicsLTAddr;
	if (hObject == search->hPlayer || !IsServerObject(hObject) || !client || !physics) return;

	float pos[3] = {}, dims[3] = {};
	EngineInterface::Call<int>(client, EngineInterface::Slot::GetObjectPos, hObject, (void*)pos);
	EngineInterface::CallOffset<int>(physics, EngineInterface::Physics_GetObjectDims, hObject, (void*)dims);

	float distance = 0.0f;
	float dimsDistance = 0.0f;
	for (int i = 0; i < 3; i++)
	{
		distance = std::max(distance, fabsf(pos[i] - record.parentPos[i]));
		dimsDistance = std::max(dimsDistance, fabsf(dims[i] - record.parentDims[i]));
	}

	// The closest one, a world model that was moving while saving is further away and has the same dims, like a lift
	float maxDistance = record.parent == PersistentFXParent::Object && dimsDistance < 0.1f ? 32.0f : 4.0f;
	if (dimsDistance > 4.0f || distance > maxDistance || (search->hResult && distance >= search->distance)) return;

	int hNode = -1;
	if (record.parent == PersistentFXParent::Node)
	{
		DWORD modelLT = EngineInterface::Call<DWORD>(client, EngineInterface::Slot::GetModelLT);
		if (!modelLT || EngineInterface::CallOffset<int>(modelLT, EngineInterface::Model_GetNode, hObject, record.node.c_str(), &hNode) != 0) return;
	}

	*search = { search->record, search->hPlayer, hObject, hNode, distance };
}

static void RestorePersistentFX()
{
	DWORD client = EngineInterface::GetClient();
	DWORD hPlayer = client ? EngineInterface::CallMember<DWORD>(client, EngineInterface::Client_GetClientObject) : 0;

	// Only while in the world
	if (!hPlayer) return;

	if (!pendingFXTime)
	{
		pendingFXTime = GetTickCount64();
	}

	bool isLastTry = GetTickCount64() - pendingFXTime > 3000;
	std::unordered_map<uint32_t, DWORD> rigidBodies;
	std::unordered_map<uint32_t, uint32_t> systems;

	std::erase_if(pendingFX, [&](const PersistentFXRecord& record)
	{
		// FXFLAG_LOOP, started again by the level
		if (record.flags & 1) return true;

		PersistentFXParentSearch search{ &record, hPlayer, 0, -1, 0.0f };
		DWORD hRigidBody = 0;

		if (record.parent == PersistentFXParent::RigidBody)
		{
			// Debris, its body is created once for all its effects
			auto [it, isNew] = rigidBodies.try_emplace(record.rigidBody.body);
			if (isNew)
			{
				it->second = CreatePersistentRigidBody(record.rigidBody, systems);
			}

			hRigidBody = it->second;
		}
		else if (record.parent == PersistentFXParent::Object || record.parent == PersistentFXParent::Node)
		{
			float halfDims[3] = { record.parentDims[0] + 32.0f, record.parentDims[1] + 32.0f, record.parentDims[2] + 32.0f };
			EngineInterface::CallOffset<int>(client, findObjectsInBoxOffset, (const float*)record.parentPos, (const float*)halfDims, &FindPersistentFXParentCB, (void*)&search);

			// The objects still not found after a few seconds are gone
			if (!search.hResult && !isLastTry) return false;
		}

		CreatePersistentFX(record, search.hResult, search.hNode, hRigidBody);
		return true;
	});

	// The effects keep their own reference
	for (const auto& [body, hRigidBody] : rigidBodies)
	{
		if (hRigidBody)
		{
			EngineInterface::CallOffset<int>(GetPhysicsSim(), EngineInterface::PhysicsSim_ReleaseRigidBody, hRigidBody);
		}
	}
}

static void RestorePersistentShellCasings(const std::vector<PersistentShellCasingRecord>& records)
{
	// SHELLCREATESTRUCT
	alignas(4) uint8_t createStruct[0x40];

	for (const auto& record : records)
	{
		DWORD hAmmo = FindDatabaseRecord(record.category, record.ammo);
		if (!hAmmo) continue;

		memset(createStruct, 0, sizeof(createStruct));
		memcpy(createStruct + 0x8, record.transform + 3, sizeof(float) * 4); // rRot
		memcpy(createStruct + 0x18, record.transform, sizeof(float) * 3); // vStartPos
		*(DWORD*)(createStruct + 0x34) = hAmmo; // hAmmo
		*(uint32_t*)(createStruct + 0x38) = record.flags; // dwFlags
		createStruct[0x3C] = 1; // b3rdPerson

		int shellCasing = CreateSFX(*(int*)pGameClientShellAddr + sfxMgrOffset, shellCasingSFXId, createStruct, 0, 0);

		// Already on the ground, 'm_bResting' and full scale
		if (shellCasing)
		{
			*(bool*)(shellCasing + 0x82) = true;
			*(float*)(shellCasing + 0x8C) = 1000.0f;
		}
	}
}

static void RestorePersistentDecals(const std::vector<uint8_t>& decalData, uint32_t decalBits)
{
	int modelDecalMgr = *(int*)(*(int*)pGameClientShellAddr + modelDecalMgrOffset);
	if (!modelDecalMgr || decalBits == 0) return;

	DWORD message = CreateEngineMessage();
	if (!message) return;

	EngineInterface::CallOffset<void>(message, EngineInterface::Message_WriteData, (const void*)decalData.data(), decalBits);
	DWORD readMessage = EngineInterface::CallOffset<DWORD>(message, EngineInterface::Message_Read);

	if (readMessage)
	{
		EngineInterface::CallOffset<void>(readMessage, EngineInterface::Message_AddRef);
		ModelDecalMgrLoad(modelDecalMgr, readMessage, 0);
		EngineInterface::CallOffset<void>(readMessage, EngineInterface::Message_Release);
	}

	EngineInterface::CallOffset<void>(message, EngineInterface::Message_Release);
}

// Replaces the rand of the game while a shatter effect is created, same algorithm as the CRT
static int __cdecl ShatterRand()
{
	shatterRandState = shatterRandState * 214013 + 2531011;
	return (shatterRandState >> 16) & 0x7FFF;
}

static bool CreateSeededShatterEffect(int shatterMgr, const PersistentShatterInfo& info, DWORD hShatterType)
{
	// The pieces are randomly cut, the same seed gives back the same pieces
	DWORD gameRand = *(DWORD*)randImportAddr;
	shatterRandState = info.seed;
	MemoryHelper::WriteMemory<DWORD>(randImportAddr, (DWORD)&ShatterRand);

	bool result = CreateShatterEffect(shatterMgr, info.dataId, info.transform, info.hitPos, info.hitDir, hShatterType);

	MemoryHelper::WriteMemory<DWORD>(randImportAddr, gameRand);

	// Added at the end of 'm_ShatterList'
	if (result)
	{
		persistentShatterInfos[*(*(int**)(shatterMgr + 0x8) - 1)] = info;
	}

	return result;
}

static void RestorePersistentShatters(const std::vector<PersistentShatterRecord>& records)
{
	int shatterMgr = *(int*)pGameClientShellAddr + shatterEffectMgrOffset;

	for (const auto& record : records)
	{
		DWORD hType = FindDatabaseRecord(record.category, record.type);
		if (!hType || !CreateSeededShatterEffect(shatterMgr, record.info, hType)) continue;

		int shatter = *(*(int**)(shatterMgr + 0x8) - 1);
		uint32_t pieceCount = *(uint32_t*)(shatter + 0x14);
		DWORD* pieces = *(DWORD**)(shatter + 0x1C);
		if (!pieces || pieceCount != record.pieces.size()) continue;

		// Put the pieces back where they were, 'm_fTotalElapsed' and 'm_DebrisList'
		*(float*)shatter = record.elapsed;

		for (uint32_t i = 0; i < pieceCount; i++)
		{
			memcpy((void*)pieces[i], record.pieces[i].transform, sizeof(record.pieces[i].transform));
			memcpy((void*)(pieces[i] + 0x20), record.pieces[i].motion, sizeof(record.pieces[i].motion));
		}
	}
}

static void RestorePersistentWorldState()
{
	std::string savePath = std::move(g_State.loadedSaveFilePath);
	g_State.loadedSaveFilePath.clear();
	pendingFX.clear();
	pendingFXTime = 0;
	restoredDecalMaterials.clear();
	if (!savePath.ends_with(".sav")) return;

	PersistentWorldState state;
	ReadPersistentWorldStateFile(savePath, state);

	// Restored on the next update, once the objects are back in the world, like the model decals
	pendingFX = std::move(state.fx);
	RestorePersistentShellCasings(state.shellCasings);
	RestorePersistentDecals(state.decalData, state.decalBits);
	RestorePersistentShatters(state.shatters);
	restoredDecalMaterials = std::move(state.decalMaterials);
}

static void __fastcall BuildClientSaveMsg_Hook(int thisPtr, int, int* pMsg, int eSaveDataState)
{
	persistentWorldState = {};

	// Written next to the save file once the server is done with it
	if (eSaveDataState > 2)
	{
		CapturePersistentShellCasings();
		CapturePersistentShatters();
		CapturePersistentFX();
	}

	BuildClientSaveMsg(thisPtr, pMsg, eSaveDataState);
}

static void __fastcall ModelDecalMgrAddDecal_Hook(int thisPtr, int, DWORD hObject, uint32_t nDecalType, void* pProjection)
{
	DWORD typesBegin = *(DWORD*)(thisPtr + 0x8);
	DWORD typesEnd = *(DWORD*)(thisPtr + 0xC);

	// 'm_aMaterials' of the decal type
	DWORD* pMaterialsBegin = typesBegin && nDecalType < (typesEnd - typesBegin) / 0x28 ? (DWORD*)(typesBegin + nDecalType * 0x28 + 0x4) : nullptr;
	DWORD materialsBegin = pMaterialsBegin ? pMaterialsBegin[0] : 0;
	DWORD materialsEnd = pMaterialsBegin ? pMaterialsBegin[1] : 0;
	uint32_t materialCount = materialsBegin ? (materialsEnd - materialsBegin) / 4 : 0;

	if (materialCount == 0)
	{
		ModelDecalMgrAddDecal(thisPtr, hObject, nDecalType, pProjection);
		return;
	}

	uint32_t material = GameRand() % materialCount;

	// Loaded from a save, 'm_aLoadRecords' are in the same order as the saved decals
	DWORD recordsBegin = *(DWORD*)(thisPtr + 0x38);
	DWORD record = (DWORD)pProjection - 0x1C;

	if (recordsBegin && record >= recordsBegin && record < *(DWORD*)(thisPtr + 0x3C))
	{
		uint32_t index = (record - recordsBegin) / 0x4C;
		if (index < restoredDecalMaterials.size() && restoredDecalMaterials[index] < materialCount)
		{
			material = restoredDecalMaterials[index];
		}
	}

	// Only leave the material to use, it's then saved with the decal
	DWORD decalCount = (*(DWORD*)(thisPtr + 0x1C) - *(DWORD*)(thisPtr + 0x18)) / 0x28;
	pMaterialsBegin[0] = materialsBegin + material * 4;
	pMaterialsBegin[1] = pMaterialsBegin[0] + 4;

	ModelDecalMgrAddDecal(thisPtr, hObject, nDecalType, pProjection);

	pMaterialsBegin[0] = materialsBegin;
	pMaterialsBegin[1] = materialsEnd;

	// 'm_hDecal' of the added decal
	if ((*(DWORD*)(thisPtr + 0x1C) - *(DWORD*)(thisPtr + 0x18)) / 0x28 > decalCount)
	{
		persistentDecalMaterials[*(DWORD*)(*(DWORD*)(thisPtr + 0x1C) - 0x28 + 0x14)] = (uint8_t)material;
	}
}

static void __fastcall ModelDecalMgrUpdate_Hook(int thisPtr, int)
{
	// The decals loaded from the save are added here
	ModelDecalMgrUpdate(thisPtr);
	restoredDecalMaterials.clear();

	// The effects too, retried until the objects they are attached to are back in the world
	if (!pendingFX.empty())
	{
		RestorePersistentFX();
	}
}

static bool __fastcall CreateShatterEffect_Hook(int thisPtr, int, uint32_t nShatterDataID, const float* tObjTransform, const float* vHitPos, const float* vHitDir, DWORD hShatterType)
{
	// Everything needed to shatter it again from a save
	PersistentShatterInfo info{ ((uint32_t)GameRand() << 16) ^ (uint32_t)GameRand(), nShatterDataID };
	memcpy(info.transform, tObjTransform, sizeof(info.transform));
	memcpy(info.hitPos, vHitPos, sizeof(info.hitPos));
	memcpy(info.hitDir, vHitDir, sizeof(info.hitDir));

	return CreateSeededShatterEffect(thisPtr, info, hShatterType);
}
