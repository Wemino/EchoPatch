#pragma once

#include "../../Globals.cpp"
#include "../Client.cpp"
#include "../../Core/EngineInterface.cpp"

// The save file holds the same number of effects
static constexpr size_t MAX_PERSISTENT_FX = 4096;

static float bulletHoleCount = 1.0f;
static uint32_t persistentFXCount = 0;
static DWORD pGameClientShellAddr = 0;
static DWORD simulationFXMgrOffset = 0;
static uint8_t shellCasingSFXId = 0;

bool CapturePersistentDecals(int modelDecalMgr, int eSaveDataState);
int CreatePersistentFXPart(char* effectType, int fxData, int prop, bool isPersistent);

// ==========================
// EnablePersistentWorldState
// ==========================

static float __stdcall GetShatterLifetime_Hook(int shatterType)
{
	return FLT_MAX;
}

static void __fastcall ModelDecalMgrSave_Hook(int thisPtr, int, int* pMsg, int eSaveDataState)
{
	DWORD* pBegin = (DWORD*)(thisPtr + 0x18);
	DWORD* pEnd = (DWORD*)(thisPtr + 0x1C);

	// Remove the decals of the deleted objects, one pass can skip some
	DWORD decalsSize;
	do
	{
		decalsSize = *pEnd - *pBegin;
		ModelDecalMgrCleanDecalList(thisPtr);
	} while (*pEnd - *pBegin != decalsSize);

	// Saved in the persistent world state file instead, the client save data only gets an empty list
	if (SavePersistentWorldState && CapturePersistentDecals(thisPtr, eSaveDataState))
	{
		EngineInterface::CallOffset<void>((DWORD)pMsg, EngineInterface::Message_WriteBits, (uint32_t)0, (uint32_t)32);
		EngineInterface::CallOffset<void>((DWORD)pMsg, EngineInterface::Message_WriteBits, (uint32_t)0, (uint32_t)32);
		return;
	}

	// The client save data is stored with a 16 bits size, 608 bits per decal
	DWORD typeCount = (*(DWORD*)(thisPtr + 0xC) - *(DWORD*)(thisPtr + 0x8)) / 0x28;
	DWORD usedBits = EngineInterface::CallOffset<DWORD>((DWORD)pMsg, EngineInterface::Message_Size) + typeCount * 512 + 1088;
	DWORD maxDecals = usedBits < 0xFFFF ? (0xFFFF - usedBits) / 608 : 0;

	// Only save the newest decals
	DWORD realBegin = *pBegin;
	if ((*pEnd - *pBegin) / 0x28 > maxDecals)
	{
		*pBegin = *pEnd - maxDecals * 0x28;
	}

	ModelDecalMgrSave(thisPtr, pMsg, eSaveDataState);

	*pBegin = realBegin;
}

static bool IsPersistentFX(std::string_view effectType, std::string_view name, int prop)
{
	if (effectType == "Decal")
	{
		return !name.starts_with("Exp_ChainLightning");
	}

	if (effectType == "LTBModel")
	{
		// 'm_tmLifetime' and 'm_pszModelName', the spheres of explosions use DD_Ball1
		const char* modelName = *(const char**)(prop + 0x3C);
		if (*(float*)(prop + 0xC) <= 3.0f || (modelName && StrStrIA(modelName, "DD_Ball1")))
			return false;

		return !name.starts_with("HRocket_Debris") && !name.starts_with("TRocket_Debris") && !name.starts_with("Spike_Base");
	}

	if (effectType == "Sprite")
	{
		static constexpr std::string_view persistentSprites[] =
		{
			"Stone_bullethole",
			"Flesh_splat6",
			"Debris_Electronic",
			"Debris_Wood",
			"Debris_Mug",
			"Debris_Vase1"
		};

		return std::any_of(std::begin(persistentSprites), std::end(persistentSprites), [&name](std::string_view sprite) { return name.starts_with(sprite); });
	}

	return false;
}

template <typename Fn>
static void ForEachFX(Fn&& function)
{
	int fxMgr = *(int*)pGameClientShellAddr + simulationFXMgrOffset;

	// 'm_FXInstanceList' and 'm_NextUpdateFXList'
	for (int listHead : { fxMgr + 0x20, fxMgr + 0x28 })
	{
		for (int link = *(int*)(listHead + 0x4); link != listHead; link = *(int*)(link + 0x4))
		{
			int instance = *(int*)(link + 0x8);

			// Skip if 'm_bShutdown'
			if (*(bool*)(instance + 0x42)) continue;

			int fxListHead = instance + 0x4;

			for (int fxLink = *(int*)(fxListHead + 0x4); fxLink != fxListHead; fxLink = *(int*)(fxLink + 0x4))
			{
				int fx = *(int*)(fxLink + 0x8);

				// Skip if FS_SHUTTINGDOWN
				if (!(*(DWORD*)(fx + 0x18) & 0x4))
				{
					function(instance, fx);
				}
			}
		}
	}
}

static void LimitPersistentFX()
{
	std::vector<int> parts;

	ForEachFX([&parts](int instance, int fx)
	{
		// 'm_tmEnd', skip the groups with 'm_bLoop', they start their parts again
		if (*(float*)(*(int*)(fx + 0x14) + 0x8) == FLT_MAX && !*(bool*)(instance + 0x40))
		{
			parts.push_back(fx);
		}
	});

	// The game removes a part with FS_SHUTTINGDOWN in its next update
	for (size_t i = 0; i + MAX_PERSISTENT_FX < parts.size(); i++)
	{
		*(DWORD*)(parts[i] + 0x18) |= 0x4;
	}
}

static int __stdcall CreateFX_Hook(char* effectType, int fxData, int prop)
{
	bool isPersistent = prop && IsPersistentFX(effectType, *(const char**)(fxData + 0x74), prop);

	if (isPersistent)
	{
		MemoryHelper::WriteMemory<float>(prop + 0x8, FLT_MAX, false); // m_tmEnd
		MemoryHelper::WriteMemory<float>(prop + 0xC, FLT_MAX, false); // m_tmLifetime

		if (pGameClientShellAddr && ++persistentFXCount % 64 == 0)
		{
			LimitPersistentFX();
		}
	}

	return SavePersistentWorldState ? CreatePersistentFXPart(effectType, fxData, prop, isPersistent) : CreateFX(effectType, fxData, prop);
}
