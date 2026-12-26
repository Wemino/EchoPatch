#include "DInputProxy.hpp"
#include <stacktrace>

dinput8 g_dinput8{};

extern "C" 
{
	__declspec(naked) void Hook_DirectInput8Create() { __asm { jmp g_dinput8.DirectInput8Create } }
	__declspec(naked) void Hook_DllCanUnloadNow() { __asm { jmp g_dinput8.DllCanUnloadNow } }
	__declspec(naked) void Hook_DllGetClassObject() { __asm { jmp g_dinput8.DllGetClassObject } }
	__declspec(naked) void Hook_DllRegisterServer() { __asm { jmp g_dinput8.DllRegisterServer } }
	__declspec(naked) void Hook_DllUnregisterServer() { __asm { jmp g_dinput8.DllUnregisterServer } }
	__declspec(naked) void Hook_GetdfDIJoystick() { __asm { jmp g_dinput8.GetdfDIJoystick } }
}

void LoadProxyLibrary()
{
	// Attempt to load the chain-load DLL from the game's directory
	wchar_t modulePath[MAX_PATH];
	if (GetModuleFileNameW(NULL, modulePath, MAX_PATH))
	{
		wchar_t* lastBackslash = wcsrchr(modulePath, L'\\');
		if (lastBackslash != NULL)
		{
			*lastBackslash = L'\0';
			lstrcatW(modulePath, L"\\dinput8_hook.dll");

			HINSTANCE hChain = LoadLibraryExW(modulePath, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
			if (hChain)
			{
				// Set up proxies to use the chain-loaded DLL
				if (g_dinput8.ProxySetup(hChain))
				{
					return; // Successfully chained
				}
				else
				{
					// Handle missing exports in chain DLL
					FreeLibrary(hChain);
					// Fall through to system DLL
				}
			}
		}
	}

	// Fallback to system dinput8.dll
	wchar_t systemPath[MAX_PATH];
	GetSystemDirectoryW(systemPath, MAX_PATH);
	lstrcatW(systemPath, L"\\dinput8.dll");

	HINSTANCE hOriginal = LoadLibraryExW(systemPath, 0, LOAD_WITH_ALTERED_SEARCH_PATH);
	if (!hOriginal)
	{
		DWORD errorCode = GetLastError();
		wchar_t errorMessage[512];

		FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, errorCode, MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US), errorMessage, sizeof(errorMessage) / sizeof(wchar_t), NULL);
		MessageBoxW(NULL, errorMessage, L"Error Loading dinput8.dll", MB_ICONERROR);
		return;
	}

	// Set up proxies to system DLL
	g_dinput8.ProxySetup(hOriginal);
}

bool IsUALPresent()
{
	for (const auto& entry : std::stacktrace::current())
	{
		HMODULE hModule = NULL;
		if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)entry.native_handle(), &hModule))
		{
			if (GetProcAddress(hModule, "IsUltimateASILoader") != NULL)
				return true;
		}
	}

	return false;
}
