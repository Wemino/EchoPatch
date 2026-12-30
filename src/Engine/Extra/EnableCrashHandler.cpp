#pragma once

#include "../../Globals.cpp"

#include "CrashHandler.hpp"

// The game unpacks its DLLs to temporary files with a random name
static const wchar_t* GetGameModuleName(HMODULE module, const wchar_t* fileName)
{
	const wchar_t* extension = wcsrchr(fileName, L'.');
	if (!extension || _wcsicmp(extension, L".tmp") != 0)
	{
		return fileName;
	}

	if (module == g_State.GameClient)
	{
		return L"GameClient.dll";
	}
	if (module == g_State.GameServer)
	{
		return L"GameServer.dll";
	}
	if (module == g_State.GameClientFX)
	{
		return L"ClientFX.fxd";
	}

	return fileName;
}

static void WriteMissingSignatures(HANDLE file)
{
	if (missingSignatures.empty()) return;

	CrashHandler::WriteStr(file, "\r\n=== Signatures not found ===\r\n");
	CrashHandler::WriteStr(file, missingSignatures.c_str());
}

static void ApplyEnableCrashHandler()
{
	if (!EnableCrashHandler) return;

	CrashHandler::g_getModuleName = GetGameModuleName;
	CrashHandler::g_writeExtra = WriteMissingSignatures;
	CrashHandler::Install(true, true);
}
