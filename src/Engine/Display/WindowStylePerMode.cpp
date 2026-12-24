#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"

// ===========================
// WindowStylePerMode
// ===========================

static void UpdateWindowStyle(HWND hWnd, UINT width, UINT height, bool windowed)
{
    if (!hWnd || width == 0 || height == 0) return;

    LONG visible = GetWindowLongA(hWnd, GWL_STYLE) & WS_VISIBLE;

    // Borderless in fullscreen
    if (!windowed)
    {
        // In DX12 mode a window already borderless and topmost is left alone
        // Restyling it in exclusive fullscreen was followed by stalls
        bool isTopmost = (GetWindowLongA(hWnd, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
        if (EnableDX12 && visible && isTopmost && !IsIconic(hWnd) && !(GetWindowLongA(hWnd, GWL_STYLE) & (WS_CAPTION | WS_THICKFRAME))) return;

        SetWindowLongA(hWnd, GWL_STYLE, WS_POPUP | visible);
        SetWindowPos(hWnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_FRAMECHANGED);
        ShowWindow(hWnd, SW_SHOW);
        return;
    }

    // Borderless fullscreen, a window covering the screen
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (g_State.isBorderless && GetMonitorInfoA(MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST), &mi))
    {
        SetWindowLongA(hWnd, GWL_STYLE, WS_POPUP | visible);
        SetWindowPos(hWnd, HWND_NOTOPMOST, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        ShowWindow(hWnd, SW_SHOW);
        return;
    }

    LONG windowedStyle = WindowedFixes ? (WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX) : (WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX);

    // Restore the title bar when coming back from fullscreen
    bool styleChanged = false;
    if ((GetWindowLongA(hWnd, GWL_STYLE) & windowedStyle) != windowedStyle)
    {
        SetWindowLongA(hWnd, GWL_STYLE, windowedStyle | visible);
        styleChanged = true;
    }

    RECT client{};
    GetClientRect(hWnd, &client);
    LONG clientWidth = client.right - client.left;
    LONG clientHeight = client.bottom - client.top;

    if (styleChanged || clientWidth != static_cast<LONG>(width) || clientHeight != static_cast<LONG>(height))
    {
        // Resize around the current center so the client area matches the resolution
        POINT center{ clientWidth / 2, clientHeight / 2 };
        ClientToScreen(hWnd, &center);

        RECT rc{};
        rc.left = center.x - static_cast<LONG>(width / 2);
        rc.top = center.y - static_cast<LONG>(height / 2);
        rc.right = rc.left + static_cast<LONG>(width);
        rc.bottom = rc.top + static_cast<LONG>(height);
        AdjustWindowRectEx(&rc, static_cast<DWORD>(GetWindowLongA(hWnd, GWL_STYLE)), FALSE, static_cast<DWORD>(GetWindowLongA(hWnd, GWL_EXSTYLE)));

        // Keep the title bar on screen
        if (GetMonitorInfoA(MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST), &mi))
        {
            if (rc.left < mi.rcWork.left) { rc.right += mi.rcWork.left - rc.left; rc.left = mi.rcWork.left; }
            if (rc.top < mi.rcWork.top) { rc.bottom += mi.rcWork.top - rc.top; rc.top = mi.rcWork.top; }
        }

        // No longer topmost after leaving fullscreen
        SetWindowPos(hWnd, HWND_NOTOPMOST, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }

    ShowWindow(hWnd, SW_SHOW);
}

int(__cdecl* InitRender)(int) = nullptr;

// CrashFixes
static int WaitForRenderer(int rMode, int result);
static bool isWaitingForRenderer = false;

// Borderless fullscreen renders at the screen size, the resolution chosen for the other modes is kept
static bool isScreenSizeForced = false;
static int forcedWidth = 0;
static int forcedHeight = 0;
static int chosenWidth = 0;
static int chosenHeight = 0;

static int __cdecl InitRender_Hook(int rMode)
{
    // The focus can come back while 'WaitForRenderer' handles window messages
    if (isWaitingForRenderer)
        return 0;

    // 0x84 = width, 0x88 = height
    int& width = *reinterpret_cast<int*>(rMode + 0x84);
    int& height = *reinterpret_cast<int*>(rMode + 0x88);

    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (g_State.isBorderless && GetMonitorInfoA(MonitorFromWindow(g_State.hWnd, MONITOR_DEFAULTTOPRIMARY), &mi))
    {
        forcedWidth = mi.rcMonitor.right - mi.rcMonitor.left;
        forcedHeight = mi.rcMonitor.bottom - mi.rcMonitor.top;
        if (width != forcedWidth || height != forcedHeight)
        {
            chosenWidth = width;
            chosenHeight = height;
        }

        width = forcedWidth;
        height = forcedHeight;
        isScreenSizeForced = true;
    }
    else if (isScreenSizeForced)
    {
        // 'RestartRender' passes the mode of the last start, a new resolution from the options is kept
        if (chosenWidth != 0 && width == forcedWidth && height == forcedHeight)
        {
            width = chosenWidth;
            height = chosenHeight;
        }

        isScreenSizeForced = false;
    }

    int result = InitRender(rMode);

    if (CrashFixes && result != 0)
    {
        isWaitingForRenderer = true;
        result = WaitForRenderer(rMode, result);
        isWaitingForRenderer = false;
    }

    return result;
}

static void ApplyWindowStylePerMode()
{
    if (!DisplayModeMenuOption && !ForceBorderlessFullscreen && !CrashFixes) return;

    HookHelper::ApplyHook((void*)GetAddress(Addr::InitRender), &InitRender_Hook, (LPVOID*)&InitRender, g_State.CurrentFEARGame == FEAR);
}
