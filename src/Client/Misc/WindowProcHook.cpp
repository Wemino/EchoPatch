#pragma once

#include "../../Globals.cpp"
#include "../Client.cpp"
#include "../Menu/DisplayMenu.cpp"
#include "../../Controller/Controller.hpp"
#include "../../Engine/Console/ConsoleMgr.cpp"
#include "../../Engine/Display/WindowStylePerMode.cpp"

static int messageBoxOffset = 0;

// ===============================================================
//  SDLGamepadSupport & ConsoleEnabled & DisplayModeMenuOption & KeepRendererOnFocusLoss & WindowStylePerMode
// ===============================================================

static int __stdcall HookedWindowProc_Hook(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam)
{
	// Toggle key, first in the chain so its character never reaches the game UI
	if (ConsoleEnabled && Console::HandleKeyMessage(Msg, wParam, lParam))
		return 0;

	// Block input to game UI when console is visible, the game input itself is disabled from the main loop
	if (g_State.isConsoleOpen)
	{
		switch (Msg)
		{
			// The game handles these without passing them down, ImGui gets them here instead
			case WM_MOUSEMOVE:
			case WM_LBUTTONDOWN:
			case WM_LBUTTONUP:
			case WM_LBUTTONDBLCLK:
			case WM_RBUTTONDOWN:
			case WM_RBUTTONUP:
			case WM_RBUTTONDBLCLK:
			case WM_MBUTTONDOWN:
			case WM_MBUTTONUP:
			case WM_MBUTTONDBLCLK:
			case WM_MOUSEWHEEL:
			case WM_CHAR:
				Console::ForwardInput(hWnd, Msg, wParam, lParam);
				return 0;

			// ImGui cursor shapes (text input, resize)
			case WM_SETCURSOR:
				if (Console::ForwardInput(hWnd, Msg, wParam, lParam))
					return 1;
				break;
		}
	}

	if (DisplayModeMenuOption && !g_State.isConsoleOpen && Msg == WM_SYSKEYDOWN && wParam == VK_RETURN && (HIWORD(lParam) & KF_ALTDOWN))
	{
		if (!(HIWORD(lParam) & KF_REPEAT))
		{
			ScreenDisplayHook::RequestDisplayModeSwitch();
		}

		return 0;
	}

	// The title bar gets another size with the scaling
	if (WindowStylePerMode && g_State.isWindowed)
	{
		static bool isDragged = false;
		if (Msg == WM_ENTERSIZEMOVE) isDragged = true;
		if (Msg == WM_EXITSIZEMOVE) isDragged = false;

		if ((Msg == WM_DPICHANGED || Msg == WM_EXITSIZEMOVE) && !isDragged && !g_State.isBorderless)
		{
			ResizeClientArea(hWnd, g_State.displayWidth, g_State.displayHeight, {}, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
		}

		// Windows only proposes a scaled size, the picture keeps its size
		if (Msg == WM_DPICHANGED)
			return 0;
	}

	if (SDLGamepadSupport)
	{
		switch (Msg)
		{
			case WM_KEYDOWN:
				if ((lParam & SIMULATED_KEY_FLAG) != SIMULATED_KEY_FLAG)
					OnKeyboardMouseInput();
			break;
			case WM_LBUTTONDOWN:
			case WM_RBUTTONDOWN:
			case WM_MBUTTONDOWN:
			{
				if (!IsTouchpadRecentlyUsed())
					OnKeyboardMouseInput();
				break;
			}
		}
	}

	return HookedWindowProc(hWnd, Msg, wParam, lParam);
}

static bool __fastcall ChangeState_Hook(int thisPtr, int, int state, int screenId)
{
	bool result = ChangeState(thisPtr, state, screenId);

	// GS_PLAYING, GS_EXITINGLEVEL, GS_MENU
	int gameState = *(int*)(thisPtr + 0x8);
	g_State.isPlaying = gameState == 1;
	g_State.isPauseMenuOpen = gameState == 5;
	g_State.isInLevel = gameState == 1 || gameState == 2 || gameState == 5;
	g_State.pIsMsgBoxVisible = (bool*)(thisPtr + messageBoxOffset + 0x578);

	return result;
}
