#pragma once

#include "../../Globals.cpp"

// ===========================
// WindowStylePerMode
// ===========================

static void ResizeClientArea(HWND hWnd, LONG width, LONG height, POINT center, UINT flags)
{
    // The new place can have another scaling, its WM_DPICHANGED ends here again
    static bool isResizing = false;

    RECT client{};
    GetClientRect(hWnd, &client);
    if (isResizing || IsIconic(hWnd) || (client.right == width && client.bottom == height)) return;

    // The frame is measured, 'AdjustWindowRectEx' uses the scaling of the main monitor
    RECT window{};
    POINT origin{};
    GetWindowRect(hWnd, &window);
    ClientToScreen(hWnd, &origin);
    LONG left = center.x - width / 2 - (origin.x - window.left);
    LONG top = center.y - height / 2 - (origin.y - window.top);
    LONG windowWidth = window.right - window.left + width - client.right;
    LONG windowHeight = window.bottom - window.top + height - client.bottom;

    // Keep the title bar on screen
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoA(MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST), &mi))
    {
        left = std::max(left, mi.rcWork.left);
        top = std::max(top, mi.rcWork.top);
    }

    // No longer topmost after leaving fullscreen
    isResizing = true;
    SetWindowPos(hWnd, HWND_NOTOPMOST, left, top, windowWidth, windowHeight, SWP_NOOWNERZORDER | flags);
    isResizing = false;
}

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

    // Borderless fullscreen, a window covering the screen, 'InitRender_Hook' takes the size from it
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (g_State.isBorderless && GetMonitorInfoA(MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST), &mi))
    {
        // The taskbar button only minimizes windows with WS_MINIMIZEBOX
        SetWindowLongA(hWnd, GWL_STYLE, WS_POPUP | WS_SYSMENU | WS_MINIMIZEBOX | visible);
        SetWindowPos(hWnd, HWND_NOTOPMOST, mi.rcMonitor.left, mi.rcMonitor.top, width, height, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        ShowWindow(hWnd, SW_SHOW);
        return;
    }

    LONG windowedStyle = WindowedFixes ? (WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX) : (WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX);

    RECT client{};
    GetClientRect(hWnd, &client);
    POINT center{ client.right / 2, client.bottom / 2 };
    ClientToScreen(hWnd, &center);

    // Restore the title bar when coming back from fullscreen
    if ((GetWindowLongA(hWnd, GWL_STYLE) & windowedStyle) != windowedStyle)
    {
        SetWindowLongA(hWnd, GWL_STYLE, windowedStyle | visible);
        SetWindowPos(hWnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }

    ResizeClientArea(hWnd, width, height, center, 0);
    ShowWindow(hWnd, SW_SHOW);
}
