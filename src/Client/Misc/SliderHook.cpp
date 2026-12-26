#pragma once

#include "../../Globals.cpp"
#include "../Client.cpp"

static bool crosshairSliderUpdated = false;

static void __fastcall SliderSetSliderPos_Hook(int thisPtr, int, int nPos)
{
	const char* sliderName = *reinterpret_cast<const char**>(thisPtr + 8);

	if (HUDScaling)
	{
		if (strcmp(sliderName, "IDS_HELP_PICKUP_MSG_DUR") == 0)
		{
			crosshairSliderUpdated = false;
		}

		if (strcmp(sliderName, "ScreenCrosshair_Size_Help") == 0 && !crosshairSliderUpdated && g_State.scalingFactorCrosshair > 1.0f)
		{
			float unscaledIndex = nPos / g_State.scalingFactorCrosshair;
			int newIndex = static_cast<int>((unscaledIndex / 2.0f) + 0.5f) * 2;
			nPos = std::clamp(newIndex, 4, 16);
			crosshairSliderUpdated = true;
		}
	}

	SliderSetSliderPos(thisPtr, nPos);
}
