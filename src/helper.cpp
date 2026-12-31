#pragma once

#include "ini.hpp"
#include "minhook/MinHook.h"

extern bool ShowErrors;

namespace MemoryHelper
{
	template <typename T> static bool WriteMemory(uintptr_t address, T value, bool disableProtection = true)
	{
		DWORD oldProtect;
		if (disableProtection)
		{
			if (!VirtualProtect(reinterpret_cast <LPVOID> (address), sizeof(T), PAGE_EXECUTE_READWRITE, &oldProtect)) return false;
		}
		*reinterpret_cast <T*> (address) = value;
		if (disableProtection)
		{
			VirtualProtect(reinterpret_cast <LPVOID> (address), sizeof(T), oldProtect, &oldProtect);
		}
		return true;
	}

	static bool WriteMemoryRaw(uintptr_t address, const void* data, size_t size)
	{
		DWORD oldProtect;
		if (!VirtualProtect(reinterpret_cast <LPVOID> (address), size, PAGE_EXECUTE_READWRITE, &oldProtect)) return false;
		std::memcpy(reinterpret_cast <void*> (address), data, size);
		VirtualProtect(reinterpret_cast <LPVOID> (address), size, oldProtect, &oldProtect);
		return true;
	}

	static bool MakeNOP(uintptr_t address, size_t count)
	{
		std::vector<uint8_t> nops(count, 0x90);
		return WriteMemoryRaw(address, nops.data(), count);
	}

	static bool WriteRelative(uintptr_t srcAddress, uintptr_t destAddress, uint8_t opcode)
	{
		uint8_t bytes[5] = { opcode };
		*reinterpret_cast<uintptr_t*>(bytes + 1) = destAddress - srcAddress - 5;
		return WriteMemoryRaw(srcAddress, bytes, sizeof(bytes));
	}

	static bool MakeCALL(uintptr_t srcAddress, uintptr_t destAddress)
	{
		return WriteRelative(srcAddress, destAddress, 0xE8);
	}

	static bool MakeJMP(uintptr_t srcAddress, uintptr_t destAddress)
	{
		return WriteRelative(srcAddress, destAddress, 0xE9);
	}

	template <typename T> static T ReadMemory(uintptr_t address)
	{
		return *reinterpret_cast<T*>(address);
	}

	static void ReplaceImport(HMODULE module, const char* functionName, void* replacement)
	{
		uintptr_t base = reinterpret_cast<uintptr_t>(module);
		auto ntHeaders = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
		DWORD importTable = ntHeaders->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
		if (!importTable) return;

		for (auto imports = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + importTable); imports->Name; imports++)
		{
			if (!imports->OriginalFirstThunk) continue;

			auto name = reinterpret_cast<IMAGE_THUNK_DATA*>(base + imports->OriginalFirstThunk);
			for (uintptr_t slot = base + imports->FirstThunk; name->u1.AddressOfData; name++, slot += sizeof(void*))
			{
				if (!IMAGE_SNAP_BY_ORDINAL(name->u1.Ordinal) && strcmp(reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + name->u1.AddressOfData)->Name, functionName) == 0)
				{
					WriteMemory<void*>(slot, replacement);
				}
			}
		}
	}

	static const uint32_t* GetModuleByteCounts(BYTE* base, DWORD imageSize)
	{
		static BYTE* countedBase = nullptr;
		static DWORD countedSize = 0;
		static uint32_t counts[256];

		if (countedBase != base || countedSize != imageSize)
		{
			memset(counts, 0, sizeof(counts));

			for (DWORD i = 0; i < imageSize; i += 7)
				counts[base[i]]++;

			countedBase = base;
			countedSize = imageSize;
		}

		return counts;
	}

	inline DWORD PatternScan(HMODULE hModule, std::string_view signature)
	{
		auto dosHeader = reinterpret_cast<PIMAGE_DOS_HEADER>(hModule);
		if (dosHeader->e_magic != IMAGE_DOS_SIGNATURE) return 0;

		auto ntHeaders = reinterpret_cast<PIMAGE_NT_HEADERS>(reinterpret_cast<BYTE*>(hModule) + dosHeader->e_lfanew);
		if (ntHeaders->Signature != IMAGE_NT_SIGNATURE) return 0;

		BYTE* base = reinterpret_cast<BYTE*>(hModule);
		DWORD imageSize = ntHeaders->OptionalHeader.SizeOfImage;

		uint8_t pat[256] = {};
		uint8_t msk[256] = {};
		size_t patSize = 0;

		for (size_t i = 0; i < signature.length() && patSize < 256; i++)
		{
			if (signature[i] == ' ') continue;
			if (signature[i] == '?')
			{
				patSize++;
				if (i + 1 < signature.length() && signature[i + 1] == '?') i++;
			}
			else
			{
				auto h = [](char c) -> uint8_t
				{
					if (c >= '0' && c <= '9') return c - '0';
					if (c >= 'A' && c <= 'F') return c - 'A' + 10;
					if (c >= 'a' && c <= 'f') return c - 'a' + 10;
					return 0;
				};

				pat[patSize] = (h(signature[i]) << 4) | h(signature[i + 1]);
				msk[patSize] = 0xFF;
				patSize++;
				i++;
			}
		}

		if (patSize == 0 || imageSize < patSize) return 0;

		const uint32_t* counts = GetModuleByteCounts(base, imageSize);

		size_t a1 = SIZE_MAX;
		for (size_t i = 0; i < patSize; i++)
		{
			if (msk[i] && (a1 == SIZE_MAX || counts[pat[i]] < counts[pat[a1]])) a1 = i;
		}

		if (a1 == SIZE_MAX) return reinterpret_cast<DWORD>(base);

		size_t a2 = a1;
		for (size_t i = 0; i < patSize; i++)
		{
			if (msk[i] && i != a1 && (a2 == a1 || counts[pat[i]] < counts[pat[a2]])) a2 = i;
		}

		const bool useDual = (a2 != a1);

		__m128i simPat = _mm_loadu_si128(reinterpret_cast<const __m128i*>(pat));
		__m128i simMask = _mm_loadu_si128(reinterpret_cast<const __m128i*>(msk));
		__m128i needle1 = _mm_set1_epi8(static_cast<char>(pat[a1]));
		__m128i needle2 = useDual ? _mm_set1_epi8(static_cast<char>(pat[a2])) : _mm_setzero_si128();

		BYTE* scanEnd = base + imageSize - patSize;

		size_t maxAnchor = useDual ? (a1 > a2 ? a1 : a2) : a1;
		size_t margin = maxAnchor + 16;
		if (margin < patSize + 15) margin = patSize + 15;
		if (margin < 31) margin = 31;

		BYTE* simdEnd = (imageSize > margin) ? base + imageSize - margin : base;
		BYTE* pos = base;

		while (pos <= simdEnd)
		{
			__m128i blk1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(pos + a1));
			int hits = _mm_movemask_epi8(_mm_cmpeq_epi8(blk1, needle1));

			if (hits && useDual)
			{
				__m128i blk2 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(pos + a2));
				hits &= _mm_movemask_epi8(_mm_cmpeq_epi8(blk2, needle2));
			}

			while (hits)
			{
				unsigned long bit;
				_BitScanForward(&bit, hits);
				hits &= hits - 1;

				BYTE* cand = pos + bit;

				__m128i mem = _mm_loadu_si128(reinterpret_cast<const __m128i*>(cand));
				__m128i masked = _mm_and_si128(mem, simMask);

				if (_mm_movemask_epi8(_mm_cmpeq_epi8(masked, simPat)) == 0xFFFF)
				{
					if (patSize <= 16)
						return reinterpret_cast<DWORD>(cand);

					bool ok = true;
					for (size_t k = 16; k < patSize; k++)
					{
						if (msk[k] && cand[k] != pat[k]) { ok = false; break; }
					}

					if (ok) return reinterpret_cast<DWORD>(cand);
				}
			}

			pos += 16;
		}

		while (pos <= scanEnd)
		{
			if (pos[a1] == pat[a1] && (!useDual || pos[a2] == pat[a2]))
			{
				bool ok = true;
				for (size_t k = 0; k < patSize; k++)
				{
					if (msk[k] && pos[k] != pat[k]) { ok = false; break; }
				}

				if (ok) return reinterpret_cast<DWORD>(pos);
			}

			pos++;
		}

		return 0;
	}

	inline DWORD FindFunctionStart(DWORD Address, int FunctionStartCheckCount)
	{
		// After a RET, compilers pad with INT3 (0xCC) to align the next function (often on a 16-byte boundary).
		// This padding also acts as a breakpoint if execution runs off the end of a function.
		// We backtrack past any 0xCC bytes to find the real function start.
		for (DWORD ScanAddress = Address; ScanAddress > Address - 0x1000; ScanAddress--)
		{
			bool IsValid = true;
			for (int OffsetIndex = 1; OffsetIndex <= FunctionStartCheckCount; OffsetIndex++)
			{
				if (ReadMemory<uint8_t>(ScanAddress - OffsetIndex) != 0xCC)
				{
					IsValid = false;
					break;
				}
			}
			if (IsValid)
				return ScanAddress;
		}

		return Address;
	}

	inline DWORD FindSignatureAddress(HMODULE Module, std::string_view Signature, int FunctionStartCheckCount = -1)
	{
		DWORD Address = static_cast<DWORD>(PatternScan(Module, Signature));
		if (Address == 0) 
			return 0;

		return FunctionStartCheckCount >= 0 ? FindFunctionStart(Address, FunctionStartCheckCount) : Address;
	}

	inline DWORD ResolveRelativeAddress(uintptr_t BaseAddress, size_t InstructionOffset)
	{
		if (BaseAddress == 0) return 0;

		int RelativeOffset = ReadMemory<int>(BaseAddress + InstructionOffset);
		return BaseAddress + InstructionOffset + sizeof(RelativeOffset) + RelativeOffset;
	}
};

namespace SystemHelper
{
	static DWORD GetCurrentDisplayFrequency()
	{
		DEVMODE devMode = {};
		devMode.dmSize = sizeof(DEVMODE);

		if (EnumDisplaySettings(NULL, ENUM_CURRENT_SETTINGS, &devMode))
		{
			return devMode.dmDisplayFrequency;
		}
		return 60;
	}

	static std::pair<DWORD, DWORD> GetScreenResolution()
	{
		DEVMODE devMode = {};
		devMode.dmSize = sizeof(DEVMODE);

		if (EnumDisplaySettings(NULL, ENUM_CURRENT_SETTINGS, &devMode))
		{
			return { devMode.dmPelsWidth, devMode.dmPelsHeight };
		}
		return { 0, 0 };
	}

	static std::filesystem::path GetModulePath()
	{
		HMODULE hModule = nullptr;

		// Get the module handle for the DLL containing this code
		GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&GetModulePath, &hModule);

		wchar_t path[FILENAME_MAX] = { 0 };
		GetModuleFileNameW(hModule, path, FILENAME_MAX);
		return std::filesystem::path(path).parent_path();
	}

	inline bool FileExists(const std::string& path)
	{
		struct stat buffer;
		return (stat(path.c_str(), &buffer) == 0);
	}

	inline double GetTimeSeconds()
	{
		LARGE_INTEGER counter;
		LARGE_INTEGER frequency;
		QueryPerformanceCounter(&counter);
		QueryPerformanceFrequency(&frequency);
		return static_cast<double>(counter.QuadPart) / frequency.QuadPart;
	}
};

namespace IniHelper
{
	inline std::unique_ptr<mINI::INIFile> iniFile;
	inline mINI::INIStructure iniReader;
	inline mINI::INIStructure iniSaved;

	inline void Init(bool lookUp)
	{
		std::string iniPath = "EchoPatch.ini";
		if (!SystemHelper::FileExists(iniPath) && lookUp)
		{
			std::string parentPath = "..\\EchoPatch.ini";
			if (SystemHelper::FileExists(parentPath))
			{
				iniPath = parentPath;
			}
		}
		iniFile = std::make_unique<mINI::INIFile>(std::filesystem::absolute(iniPath));
		iniFile->read(iniReader);
		iniSaved = iniReader;
	}

	inline bool Save()
	{
		if (!iniFile) return false;

		// The file can have been edited while the game was running
		mINI::INIStructure current;
		if (!iniFile->read(current))
		{
			current = iniReader;
		}

		for (const auto& [section, keys] : iniReader)
		{
			for (const auto& [key, value] : keys)
			{
				if (iniSaved[section][key] == value) continue;

				current[section][key] = value;
			}
		}

		if (!iniFile->write(current))
			return false;

		iniSaved = iniReader;
		return true;
	}

	inline float ReadFloat(const char* sectionName, const char* valueName, float defaultValue)
	{
		try
		{
			if (iniReader.has(sectionName) && iniReader.get(sectionName).has(valueName))
			{
				const std::string& s = iniReader.get(sectionName).get(valueName);
				if (!s.empty())
					return std::stof(s);
			}
		}
		catch (...) {}
		return defaultValue;
	}

	inline int ReadInteger(const char* sectionName, const char* valueName, int defaultValue)
	{
		try
		{
			if (iniReader.has(sectionName) && iniReader.get(sectionName).has(valueName))
			{
				const std::string& s = iniReader.get(sectionName).get(valueName);
				if (!s.empty())
					return std::stoi(s);
			}
		}
		catch (...) {}
		return defaultValue;
	}

	inline std::string ReadString(const char* sectionName, const char* valueName, const std::string& defaultValue)
	{
		if (iniReader.has(sectionName) && iniReader.get(sectionName).has(valueName))
		{
			const std::string& s = iniReader.get(sectionName).get(valueName);
			if (!s.empty())
				return s;
		}
		return defaultValue;
	}
};

namespace HookHelper
{
	struct ReplaceableHook
	{
		LPVOID hookFunc = nullptr;
		LPVOID originalFunc = nullptr;
		uint8_t code[20] = {};
	};

	inline bool isMHInitialized = false;
	inline int batchDepth = 0;
	inline std::unordered_map<LPVOID, ReplaceableHook> replaceableHooks;
	inline std::vector<LPVOID> reusedHooks;
	inline std::vector<LPVOID> gameHooks;
	inline std::unordered_set<LPVOID> unloadedHooks;
	inline bool isGameBatch = false;

	static bool CheckStatus(MH_STATUS status, const char* format, const void* target = nullptr)
	{
		if (status == MH_OK)
			return true;

		if (ShowErrors)
		{
			char errorMsg[0x100];
			int length = sprintf_s(errorMsg, format, target);
			sprintf_s(errorMsg + length, sizeof(errorMsg) - length, "\nError: %s", MH_StatusToString(status));
			MessageBoxA(NULL, errorMsg, "EchoPatch", MB_ICONERROR | MB_TOPMOST | MB_SETFOREGROUND);
		}
		return false;
	}

	static bool InitializeMinHook()
	{
		if (!isMHInitialized)
		{
			isMHInitialized = CheckStatus(MH_Initialize(), "Failed to initialize MinHook");
		}
		return isMHInitialized;
	}

	// FEAR: For the no-cd version that removes the EXECUTE flag
	static void EnsureExecutable(void* addr)
	{
		MEMORY_BASIC_INFORMATION mbi;
		if (!VirtualQuery(addr, &mbi, sizeof(mbi))) return;

		// Check if it already has any execution rights
		if (mbi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) return;

		// Add EXECUTE flag if needed
		DWORD oldProtect;
		VirtualProtect(mbi.BaseAddress, mbi.RegionSize, PAGE_EXECUTE_READWRITE, &oldProtect);
	}

	// Hooks are written by 'EndBatch', a signature can be searched again until then
	static void BeginBatch(bool isGameDLL = false)
	{
		batchDepth++;
		isGameBatch |= isGameDLL;
	}

	static void EndBatch()
	{
		if (--batchDepth > 0 || !isMHInitialized)
			return;

		isGameBatch = false;

		// MinHook has them as enabled, only the jump is missing
		for (LPVOID addr : reusedHooks)
		{
			MemoryHelper::MakeJMP(reinterpret_cast<uintptr_t>(addr), reinterpret_cast<uintptr_t>(replaceableHooks[addr].hookFunc));
		}
		reusedHooks.clear();

		CheckStatus(MH_ApplyQueued(), "Failed to enable the hooks");
	}

	static MH_STATUS EnableHook(LPVOID target)
	{
		return batchDepth > 0 ? MH_QueueEnableHook(target) : MH_EnableHook(target);
	}

	static void RemoveHook(LPVOID addr)
	{
		uint8_t code[5];
		memcpy(code, addr, sizeof(code));

		// 'MH_RemoveHook' writes the first bytes of the old function, another DLL can be at this address
		if (MH_RemoveHook(addr) == MH_OK && code[0] != 0xE9)
		{
			MemoryHelper::WriteMemoryRaw(reinterpret_cast<uintptr_t>(addr), code, sizeof(code));
		}
	}

	static void RemoveGameHooks()
	{
		for (LPVOID addr : gameHooks)
		{
			replaceableHooks.erase(addr);

			// MinHook can't remove a hook of an unloaded DLL
			HMODULE module = nullptr;
			if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCSTR>(addr), &module))
			{
				RemoveHook(addr);
			}
			else
			{
				unloadedHooks.insert(addr);
			}
		}
		gameHooks.clear();
	}

	static bool ApplyHook(void* addr, LPVOID hookFunc, LPVOID* originalFunc)
	{
		if (!InitializeMinHook()) return false;

		EnsureExecutable(addr);

		if (isGameBatch)
		{
			gameHooks.push_back(addr);
		}

		if (unloadedHooks.erase(addr))
		{
			RemoveHook(addr);
		}

		return CheckStatus(MH_CreateHook(addr, hookFunc, originalFunc), "Failed to create hook at address: %p", addr)
			&& CheckStatus(EnableHook(addr), "Failed to enable hook at address: %p", addr);
	}

	static bool ApplyHookReplaceable(void* addr, LPVOID hookFunc, LPVOID* originalFunc)
	{
		ReplaceableHook& hook = replaceableHooks[addr];

		// The DLL was loaded again at this address, MinHook still has its hook
		if (hook.hookFunc == hookFunc && memcmp(hook.code, addr, sizeof(hook.code)) == 0)
		{
			*originalFunc = hook.originalFunc;
			BeginBatch();
			reusedHooks.push_back(addr);
			EndBatch();
			return true;
		}

		RemoveHook(addr);
		memcpy(hook.code, addr, sizeof(hook.code));
		hook.hookFunc = ApplyHook(addr, hookFunc, originalFunc) ? hookFunc : nullptr;
		hook.originalFunc = *originalFunc;
		return hook.hookFunc != nullptr;
	}

	static bool ApplyHookAPI(LPCWSTR moduleName, LPCSTR apiName, LPVOID hookFunc, LPVOID* originalFunc)
	{
		if (!InitializeMinHook()) return false;

		LPVOID target = nullptr;

		return CheckStatus(MH_CreateHookApiEx(moduleName, apiName, hookFunc, originalFunc, &target), "Failed to create hook for API: %s", apiName) && CheckStatus(EnableHook(target), "Failed to enable hook for API: %s", apiName);
	}
};

namespace HashHelper
{
	constexpr uint32_t FNV_PRIME = 0x01000193;
	constexpr uint32_t FNV_OFFSET_BASIS = 0x811C9DC5;
};
