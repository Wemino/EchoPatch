#pragma once

#include "../../Globals.cpp"
#include "../Client.cpp"
#include "../../Controller/Controller.hpp"

static ULONGLONG lastCursorStateChangeTime = 0;
static ULONGLONG cursorActivityStartTime = 0;
static int cursorMovementAccum = 0;
static int lastCursorX = 0;
static int lastCursorY = 0;

// ===============
// HideMouseCursor
// ===============

static void __fastcall UseCursor_Hook(int thisPtr, int, bool bUseCursor, bool bLockCursorToCenter)
{
	if (!g_State.pUseCursor)
	{
		g_State.pUseCursor = thisPtr;
	}

	bool prevAllowed = g_State.isAllowedToUseCursor;
	g_State.isAllowedToUseCursor = bUseCursor;
	g_State.shouldLockCursorToCenter = bLockCursorToCenter;

	if (bUseCursor != prevAllowed)
	{
		lastCursorStateChangeTime = GetTickCount64();
	}

	if (ShouldShowControllerPrompts() && !g_Controller.touchpadCursorActive)
	{
		bUseCursor = false;
	}

	UseCursor(thisPtr, bUseCursor, bLockCursorToCenter);
}

static bool __fastcall OnMouseMove_Hook(int thisPtr, int, int x, int y)
{
	int deltaX = x - lastCursorX;
	int deltaY = y - lastCursorY;
	lastCursorX = x;
	lastCursorY = y;

	if (ShouldShowControllerPrompts())
	{
		if (!IsTouchpadRecentlyUsed())
		{
			if (g_State.isAllowedToUseCursor && (deltaX != 0 || deltaY != 0))
			{
				ULONGLONG now = GetTickCount64();

				if ((now - lastCursorStateChangeTime) > 500)
				{
					if (now - cursorActivityStartTime > 500)
					{
						cursorMovementAccum = 0;
						cursorActivityStartTime = now;
					}

					cursorMovementAccum += abs(deltaX) + abs(deltaY);

					if (cursorMovementAccum > 150)
					{
						cursorMovementAccum = 0;
						cursorActivityStartTime = 0;
						OnKeyboardMouseInput();
					}
				}
			}

			x = 0;
			y = 0;
		}
	}

	return OnMouseMove(thisPtr, x, y);
}

static void __fastcall ForceMouseUpdate_Hook(DWORD* thisPtr, int)
{
	if (ShouldShowControllerPrompts() && !g_Controller.touchpadCursorActive)
	{
		return;
	}

	return ForceMouseUpdate(thisPtr);
}
