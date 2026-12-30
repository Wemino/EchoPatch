#pragma once

#include "DX12Layer.hpp"

namespace DX12
{
    // ========================
    // Helpers
    // ========================

    static float DwordToFloat(DWORD value)
    {
        float result;
        memcpy(&result, &value, sizeof(result));
        return result;
    }

    static DWORD FloatToDword(float value)
    {
        DWORD result;
        memcpy(&result, &value, sizeof(result));
        return result;
    }

    static void ColorToFloat(D3DCOLOR color, float* out)
    {
        out[0] = ((color >> 16) & 255) / 255.0f;
        out[1] = ((color >> 8) & 255) / 255.0f;
        out[2] = (color & 255) / 255.0f;
        out[3] = (color >> 24) / 255.0f;
    }

    static UINT VertexCount(D3DPRIMITIVETYPE type, UINT primitives)
    {
        switch (type)
        {
            case D3DPT_POINTLIST: return primitives;
            case D3DPT_LINELIST: return primitives * 2;
            case D3DPT_LINESTRIP: return primitives + 1;
            case D3DPT_TRIANGLELIST: return primitives * 3;
            case D3DPT_TRIANGLESTRIP: return primitives + 2;
            case D3DPT_TRIANGLEFAN: return primitives + 2;
            default: return 0;
        }
    }

    static DXGI_FORMAT DeclarationTypeFormat(BYTE type)
    {
        switch (type)
        {
            case D3DDECLTYPE_FLOAT1: return DXGI_FORMAT_R32_FLOAT;
            case D3DDECLTYPE_FLOAT2: return DXGI_FORMAT_R32G32_FLOAT;
            case D3DDECLTYPE_FLOAT3: return DXGI_FORMAT_R32G32B32_FLOAT;
            case D3DDECLTYPE_FLOAT4: return DXGI_FORMAT_R32G32B32A32_FLOAT;
            case D3DDECLTYPE_D3DCOLOR: return DXGI_FORMAT_B8G8R8A8_UNORM;
            case D3DDECLTYPE_UBYTE4: return DXGI_FORMAT_R8G8B8A8_UINT;
            case D3DDECLTYPE_SHORT2: return DXGI_FORMAT_R16G16_SINT;
            case D3DDECLTYPE_SHORT4: return DXGI_FORMAT_R16G16B16A16_SINT;
            case D3DDECLTYPE_UBYTE4N: return DXGI_FORMAT_R8G8B8A8_UNORM;
            case D3DDECLTYPE_SHORT2N: return DXGI_FORMAT_R16G16_SNORM;
            case D3DDECLTYPE_SHORT4N: return DXGI_FORMAT_R16G16B16A16_SNORM;
            case D3DDECLTYPE_USHORT2N: return DXGI_FORMAT_R16G16_UNORM;
            case D3DDECLTYPE_USHORT4N: return DXGI_FORMAT_R16G16B16A16_UNORM;
            case D3DDECLTYPE_UDEC3: return DXGI_FORMAT_R10G10B10A2_UINT;
            case D3DDECLTYPE_DEC3N: return DXGI_FORMAT_R10G10B10A2_UNORM;
            case D3DDECLTYPE_FLOAT16_2: return DXGI_FORMAT_R16G16_FLOAT;
            case D3DDECLTYPE_FLOAT16_4: return DXGI_FORMAT_R16G16B16A16_FLOAT;
            default: return DXGI_FORMAT_R32G32B32A32_FLOAT;
        }
    }

    static D3D12_CPU_DESCRIPTOR_HANDLE NullSrv(UINT declaredType)
    {
        return declaredType == 3 ? g_Core->nullSrvCube : declaredType == 4 ? g_Core->nullSrv3D : g_Core->nullSrv2D;
    }

    static UINT TextureTypeOf(Image* image)
    {
        if (!image) return 2;

        return image->type == D3DRTYPE_CUBETEXTURE ? 3 : image->type == D3DRTYPE_VOLUMETEXTURE ? 4 : 2;
    }

    static D3D12_SAMPLER_DESC DefaultSampler()
    {
        D3D12_SAMPLER_DESC desc = {};
        desc.Filter = D3D12_FILTER_MIN_MAG_MIP_POINT;
        desc.AddressU = desc.AddressV = desc.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        desc.MaxAnisotropy = 1;
        desc.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
        desc.MaxLOD = D3D12_FLOAT32_MAX;
        return desc;
    }

    static void IdentityMatrix(D3DMATRIX& matrix)
    {
        memset(&matrix, 0, sizeof(matrix));
        matrix._11 = matrix._22 = matrix._33 = matrix._44 = 1.0f;
    }

    static D3DMATRIX MultiplyMatrix(const D3DMATRIX& a, const D3DMATRIX& b)
    {
        D3DMATRIX result;
        for (int row = 0; row < 4; row++)
        {
            for (int column = 0; column < 4; column++)
            {
                result.m[row][column] = a.m[row][0] * b.m[0][column] + a.m[row][1] * b.m[1][column] + a.m[row][2] * b.m[2][column] + a.m[row][3] * b.m[3][column];
            }
        }

        return result;
    }

    // ========================
    // Device
    // ========================

    Device9::Device9(Direct3D9* direct3D, HWND focusWindow, DWORD behaviorFlags, D3DDEVTYPE type) : d3d(direct3D), m_focusWindow(focusWindow), m_behaviorFlags(behaviorFlags), m_deviceType(type)
    {
        d3d->AddRef();
        memset(&state, 0, sizeof(state));
    }

    Device9::~Device9()
    {
        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

        ForgetSessionDevice(this);
        m_isSwapChainChanging = true;

        bool isPresented = StopPresentThread() && HasPresented();
        g_Core->WaitIdle();
        ReleaseStateReferences();

        for (Surface9*& target : m_renderTargets)
        {
            if (target) target->Release();
            target = nullptr;
        }

        if (m_depthStencil) m_depthStencil->Release();
        m_depthStencil = nullptr;

        ReleaseSwapChainAndBuffers();
        if (m_isFullscreen)
        {
            LeaveFullscreen();
        }
        else
        {
            // A windowed Reset can leave the swap chain in fullscreen when DXGI refused to leave it
            LeaveExclusive();
        }

        // DXGI can't go on after a swap chain is released in fullscreen
        if (m_swapChain && !m_isExclusive) m_swapChain->Release();
        for (D3D12_CPU_DESCRIPTOR_HANDLE view : m_swapViews)
        {
            if (view.ptr)
            {
                g_Core->FreeCpuDescriptor(D3D12_DESCRIPTOR_HEAP_TYPE_RTV, view);
            }
        }

        if (m_frameLatencyWaitable) CloseHandle(m_frameLatencyWaitable);

        for (auto& entry : m_fvfDeclarations) entry.second->Release();
        for (auto& entry : m_resolveImages) entry.second.reset();
        if (m_implicitSwapChain) delete m_implicitSwapChain;
        if (recording) recording->Release();

        g_Core->SavePipelineCache();
        if (isPresented)
        {
            MarkSession("ok");
        }

        d3d->Release();
    }

    HRESULT Device9::Initialize(D3DPRESENT_PARAMETERS* parameters)
    {
        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

        m_deviceWindow = parameters->hDeviceWindow ? parameters->hDeviceWindow : m_focusWindow;
        presentParameters = *parameters;
        NormalizePresentParameters(presentParameters);

        HRESULT hr = CreateSwapChainAndBuffers();
        if (FAILED(hr)) return hr;

        m_implicitSwapChain = new SwapChain9(this);
        SetDefaultState();
        *parameters = presentParameters;
        return D3D_OK;
    }

    void Device9::NormalizePresentParameters(D3DPRESENT_PARAMETERS& parameters)
    {
        if (parameters.hDeviceWindow)
        {
            m_deviceWindow = parameters.hDeviceWindow;
        }

        if (parameters.BackBufferWidth == 0 || parameters.BackBufferHeight == 0)
        {
            RECT client = {};
            GetClientRect(m_deviceWindow, &client);
            if (parameters.BackBufferWidth == 0)
            {
                parameters.BackBufferWidth = std::max<LONG>(1, client.right - client.left);
            }

            if (parameters.BackBufferHeight == 0)
            {
                parameters.BackBufferHeight = std::max<LONG>(1, client.bottom - client.top);
            }
        }

        if (parameters.BackBufferFormat == D3DFMT_UNKNOWN)
        {
            parameters.BackBufferFormat = D3DFMT_X8R8G8B8;
        }

        if (parameters.BackBufferCount == 0)
        {
            parameters.BackBufferCount = 1;
        }
    }

    // ========================
    // Swap Chain
    // ========================

    // Present can send messages to the game thread's window, a long wait handles them instead of deadlocking
    // Like the wait itself, the timeout doesn't count the time the PC sleeps
    static bool WaitHandlingSentMessages(HANDLE handle, DWORD timeout)
    {
        if (WaitForSingleObject(handle, 100) == WAIT_OBJECT_0) return true;

        ULONGLONG start = 0, now = 0;
        QueryUnbiasedInterruptTime(&start);
        for (;;)
        {
            QueryUnbiasedInterruptTime(&now);
            DWORD elapsed = (DWORD)((now - start) / 10000);
            if (elapsed >= timeout) return false;

            DWORD result = MsgWaitForMultipleObjectsEx(1, &handle, timeout - elapsed, QS_SENDMESSAGE, MWMO_INPUTAVAILABLE);
            if (result == WAIT_OBJECT_0) return true;
            if (result != WAIT_OBJECT_0 + 1) return false;

            MSG message;
            PeekMessageW(&message, nullptr, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE);
        }
    }

    static void ReportPresent(HRESULT hr)
    {
        if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET)
        {
            LogFailure(hr, "IDXGISwapChain::Present", "Present");
        }
        else if (FAILED(hr))
        {
            LogOnce("PresentFailed", "IDXGISwapChain::Present failed with 0x%08X", (unsigned)hr);
        }
    }

    DWORD WINAPI Device9::PresentThread(LPVOID parameter)
    {
        PresentState* present = static_cast<PresentState*>(parameter);
        for (;;)
        {
            WaitForSingleObject(present->requested, INFINITE);
            if (present->isStopping) break;

            present->result = present->swapChain->Present(present->sync, present->flags);
            SetEvent(present->done);
        }

        present->Release();
        return 0;
    }

    void Device9::StartPresentThread()
    {
        if (m_presentThread) return;

        m_present = new PresentState();
        m_present->swapChain = m_swapChain;
        m_present->requested = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        m_present->done = CreateEventW(nullptr, TRUE, TRUE, nullptr);
        if (m_present->requested && m_present->done)
        {
            m_presentThread = CreateThread(nullptr, 0, PresentThread, m_present, 0, nullptr);
        }

        if (!m_presentThread)
        {
            delete m_present;
            m_present = nullptr;
            Log("The present thread could not be started, presenting on the game thread");
            return;
        }

        SetThreadPriority(m_presentThread, THREAD_PRIORITY_ABOVE_NORMAL);
    }

    // A thread still in Present keeps its state and the swap chain, which is never used or released again
    bool Device9::StopPresentThread()
    {
        if (!m_presentThread) return true;

        bool isPresented = WaitHandlingSentMessages(m_present->done, 10000);
        m_present->isStopping = true;
        SetEvent(m_present->requested);
        bool isStopped = WaitHandlingSentMessages(m_presentThread, 5000);
        CloseHandle(m_presentThread);
        m_present->Release();
        m_presentThread = nullptr;
        m_present = nullptr;

        if (!isStopped)
        {
            Log("Present didn't return, the swap chain is left as it is until the game closes");
            m_swapChain = nullptr;
            m_isExclusive = false;
        }

        return isPresented;
    }

    // The swap chain can't be used during Present
    bool Device9::WaitForPresent()
    {
        if (!m_presentThread) return true;

        for (UINT seconds = 1; !WaitHandlingSentMessages(m_present->done, 1000); seconds++)
        {
            if (seconds == 10)
            {
                LogOnce("PresentTimeout", "Present took more than 10 seconds on the present thread");
            }

            if (g_Core->isDeviceRemoved) return false;
            if (FAILED(g_Core->device->GetDeviceRemovedReason()))
            {
                g_Core->HandleDeviceRemoved("Present");
                return false;
            }
        }

        if (m_present->result != S_OK)
        {
            m_presentResult = m_present->result;
            m_present->result = S_OK;
        }

        return true;
    }

    // The rate of the primary display, ENUM_REGISTRY_SETTINGS gives the one of the desktop
    static UINT GetDisplayRate(DWORD settings)
    {
        MONITORINFOEXW monitor;
        DEVMODEW mode = {};
        mode.dmSize = sizeof(mode);
        if (!GetPrimaryDisplay(monitor) || !EnumDisplaySettingsW(monitor.szDevice, settings, &mode)) return 0;
        return mode.dmDisplayFrequency;
    }

    // GDI gives whole rates, the mode DXGI sets for 144Hz can be 143.998Hz
    static bool IsRateNear(UINT rate, UINT refreshRate)
    {
        return rate + 1 >= refreshRate && rate <= refreshRate + 1;
    }

    static bool FindDisplayMode(const wchar_t* device, UINT width, UINT height, UINT refreshRate, DEVMODEW& mode)
    {
        DEVMODEW desktop = {}, current = {};
        desktop.dmSize = current.dmSize = sizeof(DEVMODEW);
        UINT rate = refreshRate;
        if (!rate && EnumDisplaySettingsW(device, ENUM_REGISTRY_SETTINGS, &desktop))
        {
            rate = desktop.dmDisplayFrequency;
        }

        bool isCurrentSize = EnumDisplaySettingsW(device, ENUM_CURRENT_SETTINGS, &current) && current.dmPelsWidth == width && current.dmPelsHeight == height;
        if (isCurrentSize && current.dmDisplayFrequency == rate) return false;

        bool hasRate = false;
        mode = {};
        mode.dmSize = sizeof(mode);
        for (DWORD i = 0; !hasRate && EnumDisplaySettingsW(device, i, &mode); i++)
        {
            hasRate = mode.dmPelsWidth == width && mode.dmPelsHeight == height && mode.dmDisplayFrequency == rate;
        }

        if (isCurrentSize && !hasRate) return false;

        mode = {};
        mode.dmSize = sizeof(mode);
        mode.dmPelsWidth = width;
        mode.dmPelsHeight = height;
        mode.dmDisplayFrequency = rate;
        mode.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT | (hasRate ? DM_DISPLAYFREQUENCY : 0);
        return true;
    }

    void Device9::SetDisplayMode(UINT width, UINT height, UINT refreshRate)
    {
        // Fullscreen is on the primary display like in D3D9, where it is adapter 0
        MONITORINFOEXW monitor;
        DEVMODEW mode;
        if (!GetPrimaryDisplay(monitor) || !FindDisplayMode(monitor.szDevice, width, height, refreshRate, mode)) return;

        LONG result = ChangeDisplaySettingsExW(monitor.szDevice, &mode, nullptr, CDS_FULLSCREEN, nullptr);
        if (result != DISP_CHANGE_SUCCESSFUL)
        {
            Log("ChangeDisplaySettingsEx to %ux%u failed (%ld), the display keeps its mode", width, height, result);
            return;
        }

        wcscpy_s(m_displayDevice, monitor.szDevice);
        m_isDisplayModeSet = true;
    }

    // DXGI's mode for the rate the game asked, with the exact rate of the display such as 143.998Hz for 144
    bool Device9::FindTargetMode(UINT width, UINT height, UINT refreshRate, DXGI_MODE_DESC& mode)
    {
        IDXGIOutput* output = nullptr;
        if (FAILED(m_swapChain->GetContainingOutput(&output)) || !output) return false;

        DXGI_MODE_DESC wanted = {};
        wanted.Width = width;
        wanted.Height = height;
        wanted.RefreshRate = { refreshRate, 1 };
        wanted.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        mode = {};
        HRESULT hr = output->FindClosestMatchingMode(&wanted, &mode, nullptr);
        output->Release();

        return SUCCEEDED(hr) && mode.Width == width && mode.Height == height && mode.RefreshRate.Denominator && fabs((double)mode.RefreshRate.Numerator / mode.RefreshRate.Denominator - refreshRate) < 1.0;
    }

    void Device9::RestoreDisplayMode()
    {
        if (!m_isDisplayModeSet) return;

        ChangeDisplaySettingsExW(m_displayDevice, nullptr, nullptr, 0, nullptr);
        m_isDisplayModeSet = false;
    }

    void Device9::LogDisplayMode()
    {
        MONITORINFOEXW monitor;
        DEVMODEW current = {};
        current.dmSize = sizeof(current);
        if (!GetPrimaryDisplay(monitor) || !EnumDisplaySettingsW(monitor.szDevice, ENUM_CURRENT_SETTINGS, &current)) return;

        UINT refreshRate = presentParameters.FullScreen_RefreshRateInHz;
        Log(refreshRate && refreshRate != current.dmDisplayFrequency ? "Display mode %ux%u at %u Hz, the game asked %u Hz" : "Display mode %ux%u at %u Hz", (unsigned)current.dmPelsWidth, (unsigned)current.dmPelsHeight, (unsigned)current.dmDisplayFrequency, refreshRate);
    }

    // ========================
    // Fullscreen
    // ========================

    // Fullscreen is exclusive, a borderless window can present through the compositor and stall the GPU
    static Device9* s_fullscreenDevice = nullptr;
    static HHOOK s_messageHook = nullptr;

    // Focus changes and the requests of other threads are sent messages, which the message hook never sees
    static Device9* s_windowHookDevice = nullptr;
    static HHOOK s_windowHook = nullptr;
    static UINT s_leaveFullscreenMessage = 0;

    LRESULT CALLBACK Device9::MessageHook(int code, WPARAM wParam, LPARAM lParam)
    {
        Device9* device = s_fullscreenDevice;
        MSG* message = reinterpret_cast<MSG*>(lParam);
        if (code == HC_ACTION && device && device->m_isScaled && message->hwnd == device->m_deviceWindow && message->message >= WM_MOUSEFIRST && message->message <= WM_MOUSELAST)
        {
            // The wheel messages are in screen coordinates, the others in client coordinates
            bool isWheel = message->message == WM_MOUSEWHEEL || message->message == WM_MOUSEHWHEEL;
            POINT point = { (short)LOWORD(message->lParam), (short)HIWORD(message->lParam) };
            if (isWheel)
            {
                ScreenToClient(message->hwnd, &point);
            }

            device->MapToPicture(point);
            if (isWheel)
            {
                ClientToScreen(message->hwnd, &point);
            }

            message->lParam = MAKELPARAM(point.x, point.y);
        }

        return CallNextHookEx(nullptr, code, wParam, lParam);
    }

    void Device9::MapToPicture(POINT& point) const
    {
        LONG width = m_picture.right - m_picture.left, height = m_picture.bottom - m_picture.top;
        LONG gameWidth = (LONG)presentParameters.BackBufferWidth, gameHeight = (LONG)presentParameters.BackBufferHeight;
        LONGLONG x = ((LONGLONG)(point.x - m_picture.left) * 2 + 1) * gameWidth / (2LL * width);
        LONGLONG y = ((LONGLONG)(point.y - m_picture.top) * 2 + 1) * gameHeight / (2LL * height);
        point.x = (LONG)std::clamp<LONGLONG>(x, 0, gameWidth - 1);
        point.y = (LONG)std::clamp<LONGLONG>(y, 0, gameHeight - 1);
    }

    void Device9::MapToBackBuffer(POINT& point) const
    {
        if (m_isScaled)
        {
            MapToPicture(point);
        }
    }

    void MapToBackBuffer(IDirect3DDevice9* device, POINT& point)
    {
        if (!g_Core || !IsSessionDevice(device)) return;

        static_cast<Device9*>(device)->MapToBackBuffer(point);
    }

    bool GetFullscreenSize(UINT& width, UINT& height)
    {
        MONITORINFOEXW monitor;
        DEVMODEW desktop = {};
        desktop.dmSize = sizeof(desktop);
        if (!GetPrimaryDisplay(monitor) || !EnumDisplaySettingsW(monitor.szDevice, ENUM_REGISTRY_SETTINGS, &desktop)) return false;

        width = desktop.dmPelsWidth;
        height = desktop.dmPelsHeight;
        return true;
    }

    // The display keeps the desktop rate, DXGI would set it back when entering fullscreen
    void Device9::EnterFullscreen(UINT width, UINT height, UINT refreshRate, UINT& outputWidth, UINT& outputHeight)
    {
        UINT modeWidth = width, modeHeight = height;
        GetFullscreenSize(modeWidth, modeHeight);
        UINT currentRate = GetDisplayRate(ENUM_CURRENT_SETTINGS);
        bool isRateKept = m_isDisplayModeSet && refreshRate && IsRateNear(currentRate, refreshRate);
        SetDisplayMode(modeWidth, modeHeight, isRateKept ? currentRate : 0);

        MONITORINFOEXW monitor;
        GetPrimaryDisplay(monitor);
        const RECT& area = monitor.rcMonitor;
        outputWidth = (UINT)(area.right - area.left);
        outputHeight = (UINT)(area.bottom - area.top);

        LONG style = GetWindowLongW(m_deviceWindow, GWL_STYLE);
        if (style & (WS_CAPTION | WS_THICKFRAME))
        {
            LONG exStyle = GetWindowLongW(m_deviceWindow, GWL_EXSTYLE);
            if (!m_isStyleChanged)
            {
                m_windowedStyle = style;
                m_windowedExStyle = exStyle;
                m_isStyleChanged = true;
            }

            SetWindowLongW(m_deviceWindow, GWL_STYLE, (style & ~(WS_CAPTION | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX)) | WS_POPUP);
            SetWindowLongW(m_deviceWindow, GWL_EXSTYLE, exStyle & ~(WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE | WS_EX_DLGMODALFRAME | WS_EX_STATICEDGE));
        }

        SetWindowPos(m_deviceWindow, nullptr, area.left, area.top, (int)outputWidth, (int)outputHeight, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);

        // DXGI only gives exclusive fullscreen to the window in front
        m_wasInFront = TakeForeground();
    }

    // Like D3D9, fullscreen takes the foreground, a launched game or one restarted by EchoPatch may lack it
    // Only the process with the last input may take it, D3D9 sends a mouse wheel event without movement first
    bool Device9::TakeForeground()
    {
        HWND foreground = GetForegroundWindow();
        if (foreground != m_deviceWindow && foreground != m_focusWindow)
        {
            DWORD timeout = 0;
            bool isTimeoutRead = SystemParametersInfoW(SPI_GETFOREGROUNDLOCKTIMEOUT, 0, &timeout, 0) != FALSE;
            if (isTimeoutRead)
            {
                SystemParametersInfoW(SPI_SETFOREGROUNDLOCKTIMEOUT, 0, nullptr, 0);
            }

            INPUT input = {};
            input.type = INPUT_MOUSE;
            input.mi.dwFlags = MOUSEEVENTF_WHEEL;
            SendInput(1, &input, sizeof(input));
            SetForegroundWindow(m_focusWindow ? m_focusWindow : m_deviceWindow);

            if (isTimeoutRead)
            {
                SystemParametersInfoW(SPI_SETFOREGROUNDLOCKTIMEOUT, 0, (PVOID)(UINT_PTR)timeout, 0);
            }

            foreground = GetForegroundWindow();
            bool isInFront = foreground == m_deviceWindow || foreground == m_focusWindow;
            Log(isInFront ? "The window was brought in front for fullscreen" : "The window couldn't be brought in front, fullscreen waits until it is clicked");
        }

        return (foreground == m_deviceWindow || foreground == m_focusWindow) && !IsIconic(m_deviceWindow);
    }

    void Device9::UpdateMouseHook()
    {
        bool isHookNeeded = m_isFullscreen && m_isScaled;
        if (isHookNeeded && s_fullscreenDevice != this)
        {
            if (!s_messageHook)
            {
                s_messageHook = SetWindowsHookExW(WH_GETMESSAGE, MessageHook, nullptr, GetWindowThreadProcessId(m_deviceWindow, nullptr));
            }

            if (!s_messageHook)
            {
                Log("Message hook not installed (%u), the mouse is not moved to the picture", GetLastError());
            }

            s_fullscreenDevice = this;
        }
        else if (!isHookNeeded && s_fullscreenDevice == this)
        {
            if (s_messageHook)
            {
                UnhookWindowsHookEx(s_messageHook);
            }

            s_messageHook = nullptr;
            s_fullscreenDevice = nullptr;
        }
    }

    // Like D3D9, fullscreen is left when the window loses focus or is minimized, the game may stop presenting
    LRESULT CALLBACK Device9::WindowHook(int code, WPARAM wParam, LPARAM lParam)
    {
        Device9* device = s_windowHookDevice;
        const CWPSTRUCT* message = reinterpret_cast<const CWPSTRUCT*>(lParam);
        if (code == HC_ACTION && device && !device->m_isSwapChainChanging && (message->hwnd == device->m_deviceWindow || message->hwnd == device->m_focusWindow))
        {
            bool isDeactivated = message->message == WM_ACTIVATEAPP && !message->wParam;
            bool isMinimized = message->message == WM_SIZE && message->wParam == SIZE_MINIMIZED;
            bool isRequested = s_leaveFullscreenMessage && message->message == s_leaveFullscreenMessage;
            if (isDeactivated || isMinimized || isRequested)
            {
                std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

                // DestroyWindow hides the window before it deactivates it, leaving fullscreen shows it again
                bool isVisible = IsWindowVisible(device->m_deviceWindow) != FALSE;

                // A failed Reset or a loss whose Present didn't return in time can keep exclusive fullscreen
                if ((isDeactivated || isRequested) && device->m_isLost)
                {
                    device->LeaveExclusiveWithin(5000);
                    device->RestoreDisplayMode();
                }

                device->LoseFullscreen();

                if (isDeactivated && device->m_isLost && device->m_isFullscreen && isVisible && !IsIconic(device->m_deviceWindow))
                {
                    ShowWindow(device->m_deviceWindow, SW_MINIMIZE);
                }
            }
        }

        return CallNextHookEx(nullptr, code, wParam, lParam);
    }

    void Device9::UpdateWindowHook()
    {
        if (m_isFullscreen && s_windowHookDevice != this)
        {
            if (!s_windowHook)
            {
                s_leaveFullscreenMessage = RegisterWindowMessageW(L"EchoPatchLeaveFullscreen");
                s_windowHook = SetWindowsHookExW(WH_CALLWNDPROC, WindowHook, nullptr, GetWindowThreadProcessId(m_deviceWindow, nullptr));
            }

            if (!s_windowHook)
            {
                Log("Window hook not installed (%u), fullscreen is only left at the next Present", GetLastError());
            }

            s_windowHookDevice = this;
        }
        else if (!m_isFullscreen && s_windowHookDevice == this)
        {
            if (s_windowHook)
            {
                UnhookWindowsHookEx(s_windowHook);
            }

            s_windowHook = nullptr;
            s_windowHookDevice = nullptr;
        }
    }

    // Like D3D9, a Reset that keeps the display mode stays in fullscreen, leaving would switch the mode twice
    bool Device9::CanKeepExclusive(UINT refreshRate)
    {
        if (!m_isFullscreen || !m_isExclusive || m_isLost || !m_swapChain) return false;

        BOOL isFullscreen = FALSE;
        if (FAILED(m_swapChain->GetFullscreenState(&isFullscreen, nullptr)) || !isFullscreen) return false;
        if (GetWindowLongW(m_deviceWindow, GWL_STYLE) & (WS_CAPTION | WS_THICKFRAME)) return false;

        MONITORINFOEXW monitor;
        UINT width = 0, height = 0;
        if (!GetPrimaryDisplay(monitor) || !GetFullscreenSize(width, height)) return false;

        const RECT& area = monitor.rcMonitor;
        RECT window;
        if ((UINT)(area.right - area.left) != width || (UINT)(area.bottom - area.top) != height ||
            (UINT)(area.right - area.left) != m_swapChainWidth || (UINT)(area.bottom - area.top) != m_swapChainHeight ||
            !GetWindowRect(m_deviceWindow, &window) || !EqualRect(&window, &area))
            return false;

        UINT desktopRate = GetDisplayRate(ENUM_REGISTRY_SETTINGS);
        return (refreshRate ? refreshRate : desktopRate) == (m_fullscreenRate ? m_fullscreenRate : desktopRate);
    }

    // DXGI can refuse to leave fullscreen, a swap chain still in it is left again at the next Reset
    void Device9::LeaveExclusive()
    {
        if (!m_isExclusive || !WaitForPresent()) return;

        BOOL isFullscreen = FALSE;
        HRESULT hr = m_swapChain->SetFullscreenState(FALSE, nullptr);
        if (FAILED(m_swapChain->GetFullscreenState(&isFullscreen, nullptr)))
        {
            isFullscreen = FAILED(hr);
        }

        m_isExclusive = isFullscreen != FALSE;
        if (m_isExclusive)
        {
            Log("Leaving fullscreen failed (0x%08X), the swap chain stays in it", (unsigned)hr);
        }
    }

    // The window hook can run while Present waits on this thread, one stuck there leaves fullscreen to Reset
    void Device9::LeaveExclusiveWithin(DWORD timeout)
    {
        if (!m_isExclusive) return;

        if (m_presentThread && !WaitHandlingSentMessages(m_present->done, timeout))
        {
            Log("Present didn't return, fullscreen is left at the next Reset");
            return;
        }

        LeaveExclusive();
    }

    void Device9::LeaveFullscreen()
    {
        LeaveExclusive();
        RestoreDisplayMode();
        m_isScaled = false;
        m_isFullscreen = false;
        UpdateMouseHook();
        UpdateWindowHook();

        if (m_isStyleChanged)
        {
            LONG style = GetWindowLongW(m_deviceWindow, GWL_STYLE);
            if (!(style & (WS_CAPTION | WS_THICKFRAME)))
            {
                const LONG keptStyle = WS_VISIBLE | WS_MINIMIZE | WS_MAXIMIZE;
                SetWindowLongW(m_deviceWindow, GWL_STYLE, (m_windowedStyle & ~keptStyle) | (style & keptStyle));
                SetWindowLongW(m_deviceWindow, GWL_EXSTYLE, m_windowedExStyle);
                SetWindowPos(m_deviceWindow, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
            }

            m_isStyleChanged = false;
        }
    }

    void Device9::LoseFullscreen(bool minimize)
    {
        if (!m_isFullscreen || m_isLost) return;

        // DestroyWindow hides the window before it deactivates it, leaving fullscreen shows it again
        bool isVisible = IsWindowVisible(m_deviceWindow) != FALSE;
        Log(!isVisible ? "Fullscreen left, the window was hidden" : minimize ? "Fullscreen lost, the device is lost until Reset" : "Fullscreen lost, the device is lost until Reset, the window is left as it is");

        // Lost first, leaving fullscreen and minimizing send messages that reach the window hook
        m_isLost = true;
        LeaveExclusiveWithin(5000);
        RestoreDisplayMode();
        if (!isVisible)
        {
            SetWindowPos(m_deviceWindow, nullptr, 0, 0, 0, 0, SWP_HIDEWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            return;
        }

        if (minimize)
        {
            ShowWindow(m_deviceWindow, SW_MINIMIZE);
        }
    }

    // Exclusive fullscreen hides a message box, only the window's thread can leave it since DXGI waits on it
    void Device9::LeaveForMessage()
    {
        if (GetWindowThreadProcessId(m_deviceWindow, nullptr) == GetCurrentThreadId())
        {
            if (m_isLost)
            {
                LeaveExclusiveWithin(5000);
                RestoreDisplayMode();
            }

            LoseFullscreen();
        }
        else if (s_windowHookDevice == this && s_windowHook)
        {
            SendMessageTimeoutW(m_deviceWindow, s_leaveFullscreenMessage, 0, 0, SMTO_ABORTIFHUNG, 1000, nullptr);
        }

        ShowWindowAsync(m_deviceWindow, SW_MINIMIZE);
    }

    void Device9::DrawScaledPicture(Image* image, UINT bufferIndex)
    {
        if (m_isGammaActive && m_gammaDirty)
        {
            if (!m_gammaImage)
            {
                m_gammaImage = std::make_shared<Image>();
                if (!m_gammaImage->Create(D3DRTYPE_TEXTURE, 256, 1, 1, 1, 0, D3DFMT_A16B16G16R16, D3DPOOL_DEFAULT, 1, "gamma ramp"))
                {
                    m_gammaImage.reset();
                }
            }

            if (m_gammaImage)
            {
                WORD ramp[256][4];
                for (UINT i = 0; i < 256; i++)
                {
                    ramp[i][0] = m_gammaRamp.red[i];
                    ramp[i][1] = m_gammaRamp.green[i];
                    ramp[i][2] = m_gammaRamp.blue[i];
                    ramp[i][3] = 0xFFFF;
                }

                const RECT rect = { 0, 0, 256, 1 };
                m_gammaImage->Upload(0, reinterpret_cast<const uint8_t*>(ramp), sizeof(ramp), rect, 1, 0);
            }

            m_gammaDirty = false;
        }

        bool hasGamma = m_isGammaActive && (m_isFullscreen || WindowedFixes) && m_gammaImage;

        GpuResource& target = m_swapBuffers[bufferIndex];
        g_Core->Transition(target, D3D12_RESOURCE_STATE_RENDER_TARGET);

        LONG width = (LONG)m_swapChainWidth, height = (LONG)m_swapChainHeight;
        const D3D12_RECT candidates[4] =
        {
            { 0, 0, width, m_picture.top }, { 0, m_picture.bottom, width, height },
            { 0, m_picture.top, m_picture.left, m_picture.bottom }, { m_picture.right, m_picture.top, width, m_picture.bottom }
        };
        D3D12_RECT bars[4];
        UINT barCount = 0;
        for (const D3D12_RECT& bar : candidates)
        {
            if (bar.right > bar.left && bar.bottom > bar.top)
            {
                bars[barCount++] = bar;
            }
        }

        const float black[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        if (barCount)
        {
            g_Core->list->ClearRenderTargetView(m_swapViews[bufferIndex], black, barCount, bars);
        }

        UINT subresource = 0;
        Image* source = Resolve(image, subresource);
        const float constants[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
        if (!source || !DrawBlit(source, target, m_swapViews[bufferIndex], DXGI_FORMAT_B8G8R8A8_UNORM, m_picture, g_Core->ScalePixelShader(hasGamma), constants, true, hasGamma ? m_gammaImage.get() : nullptr))
        {
            LogOnce("ScaleFailed", "The fullscreen picture could not be scaled");
            if (!source || !DrawBlit(source, target, m_swapViews[bufferIndex], DXGI_FORMAT_B8G8R8A8_UNORM, m_picture, g_Core->blitPixelShader, constants, true))
            {
                D3D12_RECT picture = { m_picture.left, m_picture.top, m_picture.right, m_picture.bottom };
                g_Core->list->ClearRenderTargetView(m_swapViews[bufferIndex], black, 1, &picture);
            }
        }
    }

    HRESULT Device9::CreateSwapChainAndBuffers()
    {
        D3DPRESENT_PARAMETERS& parameters = presentParameters;
        UINT width = parameters.BackBufferWidth, height = parameters.BackBufferHeight;
        bool wantsFullscreen = !parameters.Windowed;
        HRESULT hr;

        if (!WaitForPresent()) return D3DERR_DEVICELOST;

        UINT outputWidth = width, outputHeight = height;
        bool isExclusiveKept = wantsFullscreen && CanKeepExclusive(parameters.FullScreen_RefreshRateInHz);
        if (isExclusiveKept)
        {
            outputWidth = m_swapChainWidth;
            outputHeight = m_swapChainHeight;
        }
        else
        {
            LeaveExclusive();
            if (wantsFullscreen)
            {
                EnterFullscreen(width, height, parameters.FullScreen_RefreshRateInHz, outputWidth, outputHeight);
            }
            else if (m_isFullscreen)
            {
                LeaveFullscreen();
            }
        }

        m_isFullscreen = wantsFullscreen;

        if (!m_swapChain)
        {
            DXGI_SWAP_CHAIN_DESC1 desc = {};
            desc.Width = outputWidth;
            desc.Height = outputHeight;
            desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            desc.SampleDesc.Count = 1;
            desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
            desc.BufferCount = SwapChainBufferCount;
            desc.Scaling = DXGI_SCALING_STRETCH;
            desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
            desc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
            desc.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT | (g_Core->isTearingSupported ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0);

            // Unlike D3D9, DXGI refuses a window that is neither a popup nor has a caption
            // FEAR's fullscreen window is one without WindowStylePerMode
            LONG style = GetWindowLongW(m_deviceWindow, GWL_STYLE);
            if (!(style & (WS_POPUP | WS_CAPTION | WS_CHILD)))
            {
                Log("The window has no style DXGI accepts (0x%08X), making it a popup", (unsigned)style);
                SetWindowLongW(m_deviceWindow, GWL_STYLE, style | WS_POPUP);
                SetWindowPos(m_deviceWindow, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
            }

            // A device without a swap chain still works, FEAR's performance check only creates resources
            IDXGISwapChain1* swapChain = nullptr;
            hr = g_Core->factory->CreateSwapChainForHwnd(g_Core->queue, m_deviceWindow, &desc, nullptr, nullptr, &swapChain);
            if (SUCCEEDED(hr))
            {
                hr = swapChain->QueryInterface(IID_PPV_ARGS(&m_swapChain));
                swapChain->Release();
            }

            if (FAILED(hr))
            {
                char className[64] = {};
                GetClassNameA(m_deviceWindow, className, sizeof(className));
                Log("Window %p: valid %d, visible %d, class \"%s\", focus window %p", (void*)m_deviceWindow, IsWindow(m_deviceWindow), IsWindowVisible(m_deviceWindow), className, (void*)m_focusWindow);
                LogFailure(hr, "CreateSwapChainForHwnd", "CreateDevice, the device has no swap chain");
                m_swapChain = nullptr;
            }
            else
            {
                g_Core->factory->MakeWindowAssociation(m_deviceWindow, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES);

                // Two frames in flight keep latency low and let the CPU prepare a frame while the GPU draws
                m_swapChain->SetMaximumFrameLatency(2);
                m_frameLatencyWaitable = m_swapChain->GetFrameLatencyWaitableObject();
                m_swapChainFlags = desc.Flags;
                StartPresentThread();

                SetSessionDevice(this);
            }
        }
        // A Reset that keeps exclusive fullscreen keeps the buffers, a resize stalled for several refreshes
        else if (!wantsFullscreen)
        {
            hr = m_swapChain->ResizeBuffers(0, outputWidth, outputHeight, DXGI_FORMAT_B8G8R8A8_UNORM, m_swapChainFlags);
            if (FAILED(hr))
            {
                LogFailure(hr, "IDXGISwapChain::ResizeBuffers", "Reset");
                return D3DERR_NOTAVAILABLE;
            }
        }

        // DXGI enters fullscreen at the desktop mode, ResizeTarget sets the rate the game asks once in it
        // Success doesn't always mean fullscreen was entered, GetFullscreenState decides as in LeaveExclusive
        if (m_swapChain && wantsFullscreen && !isExclusiveKept)
        {
            UINT refreshRate = parameters.FullScreen_RefreshRateInHz, desktopRate = GetDisplayRate(ENUM_REGISTRY_SETTINGS);
            DXGI_MODE_DESC mode;
            bool isOtherRate = refreshRate && refreshRate != desktopRate && FindTargetMode(outputWidth, outputHeight, refreshRate, mode);

            // Microsoft ties the mode changes of ResizeTarget to ALLOW_MODE_SWITCH
            // With it DXGI and newer DXVK take the size of the mode from the buffers
            UINT flags = isOtherRate ? m_swapChainFlags | DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH : m_swapChainFlags & ~DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
            if (flags != m_swapChainFlags || (isOtherRate && (m_swapChainWidth != outputWidth || m_swapChainHeight != outputHeight)))
            {
                hr = m_swapChain->ResizeBuffers(0, outputWidth, outputHeight, DXGI_FORMAT_B8G8R8A8_UNORM, flags);
                if (SUCCEEDED(hr))
                {
                    m_swapChainFlags = flags;
                }
                else if (m_swapChainFlags & DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH)
                {
                    // With the flag DXGI would enter fullscreen at the size of the buffers
                    LogFailure(hr, "IDXGISwapChain::ResizeBuffers", "before entering fullscreen");
                    return D3DERR_NOTAVAILABLE;
                }
                else
                {
                    LogFailure(hr, "IDXGISwapChain::ResizeBuffers", "adding ALLOW_MODE_SWITCH");
                    isOtherRate = false;
                }
            }

            // DXVK enters fullscreen at the rate of the last ResizeTarget, even one made in a window
            // Windows ignores a ResizeTarget made in a window
            UINT targetRate = isOtherRate ? refreshRate : desktopRate;
            if (isOtherRate || (m_targetRate && targetRate && m_targetRate != targetRate))
            {
                if (!isOtherRate)
                {
                    mode = {};
                    mode.Width = outputWidth;
                    mode.Height = outputHeight;
                    mode.RefreshRate = { targetRate, 1 };
                    mode.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
                }

                hr = m_swapChain->ResizeTarget(&mode);
                if (SUCCEEDED(hr))
                {
                    m_targetRate = targetRate;
                }
                else
                {
                    LogFailure(hr, "IDXGISwapChain::ResizeTarget", "before entering fullscreen");
                }
            }

            BOOL isFullscreen = FALSE;
            hr = m_swapChain->SetFullscreenState(TRUE, nullptr);
            if (FAILED(m_swapChain->GetFullscreenState(&isFullscreen, nullptr)))
            {
                isFullscreen = hr == S_OK;
            }

            m_isExclusive = isFullscreen != FALSE;
            if (!m_isExclusive)
            {
                LogFailure(hr, "IDXGISwapChain::SetFullscreenState", "entering fullscreen, presenting as a window over the display");
            }

            // The flip model needs it after entering fullscreen, without it the next Present fails
            hr = m_swapChain->ResizeBuffers(0, outputWidth, outputHeight, DXGI_FORMAT_B8G8R8A8_UNORM, m_swapChainFlags);
            if (FAILED(hr))
            {
                LogFailure(hr, "IDXGISwapChain::ResizeBuffers", "entering fullscreen");
                return D3DERR_NOTAVAILABLE;
            }

            // In fullscreen ResizeTarget changes the mode, it is what sets the rate on Windows
            bool isTargetIgnored = false;
            if (m_isExclusive && isOtherRate && !IsRateNear(GetDisplayRate(ENUM_CURRENT_SETTINGS), refreshRate) && SUCCEEDED(m_swapChain->ResizeTarget(&mode)))
            {
                hr = m_swapChain->ResizeBuffers(0, outputWidth, outputHeight, DXGI_FORMAT_B8G8R8A8_UNORM, m_swapChainFlags);
                if (FAILED(hr))
                {
                    LogFailure(hr, "IDXGISwapChain::ResizeBuffers", "after ResizeTarget");
                    return D3DERR_NOTAVAILABLE;
                }

                isTargetIgnored = !IsRateNear(GetDisplayRate(ENUM_CURRENT_SETTINGS), refreshRate);
            }

            // Wine's dxgi ignores ResizeTarget's mode and a window over the display has none, the rate is set
            // A window not in front loses fullscreen at its first Present, which would set the mode back
            if (refreshRate && ((!m_isExclusive && m_wasInFront) || isTargetIgnored) && !IsRateNear(GetDisplayRate(ENUM_CURRENT_SETTINGS), refreshRate))
            {
                SetDisplayMode(outputWidth, outputHeight, refreshRate);
            }

            m_fullscreenRate = refreshRate;
        }

        // ReShade add-ons can change the buffer count that was asked for
        DXGI_SWAP_CHAIN_DESC1 swapDesc = {};
        m_swapBufferCount = m_swapChain && SUCCEEDED(m_swapChain->GetDesc1(&swapDesc)) ? std::min(swapDesc.BufferCount, MaxSwapChainBuffers) : SwapChainBufferCount;
        for (UINT i = 0; m_swapChain && i < m_swapBufferCount; i++)
        {
            hr = m_swapChain->GetBuffer(i, IID_PPV_ARGS(&m_swapBuffers[i].resource));
            if (FAILED(hr))
            {
                LogFailure(hr, "IDXGISwapChain::GetBuffer", "CreateSwapChainAndBuffers");
                return D3DERR_NOTAVAILABLE;
            }

            m_swapBuffers[i].state = D3D12_RESOURCE_STATE_PRESENT;

            if (!m_swapViews[i].ptr)
            {
                m_swapViews[i] = g_Core->AllocateCpuDescriptor(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
            }

            g_Core->device->CreateRenderTargetView(m_swapBuffers[i].resource, nullptr, m_swapViews[i]);
        }

        m_swapChainWidth = outputWidth;
        m_swapChainHeight = outputHeight;

        m_picture = { 0, 0, (LONG)outputWidth, (LONG)outputHeight };
        m_isScaled = m_swapChain && (outputWidth != width || outputHeight != height);
        if (m_isScaled)
        {
            if ((UINT64)width * outputHeight > (UINT64)height * outputWidth)
            {
                m_picture.bottom = (LONG)((UINT64)outputWidth * height / width);
            }
            else
            {
                m_picture.right = (LONG)((UINT64)outputHeight * width / height);
            }

            LONG left = ((LONG)outputWidth - m_picture.right) / 2, top = ((LONG)outputHeight - m_picture.bottom) / 2;
            OffsetRect(&m_picture, left, top);
        }

        UpdateMouseHook();
        UpdateWindowHook();

        UINT samples = parameters.MultiSampleType >= D3DMULTISAMPLE_2_SAMPLES ? (UINT)parameters.MultiSampleType : 1;
        auto image = std::make_shared<Image>();
        if (!image->Create(D3DRTYPE_SURFACE, width, height, 1, 1, D3DUSAGE_RENDERTARGET, parameters.BackBufferFormat, D3DPOOL_DEFAULT, samples, "back buffer"))
            return D3DERR_OUTOFVIDEOMEMORY;

        backBuffer = new Surface9(this, image, 0, 0, nullptr);
        if (backBuffer->image->format->resource != DXGI_FORMAT_B8G8R8A8_UNORM)
        {
            LogOnce("BackBufferFormat", "Back buffer format %u is presented without conversion", (unsigned)parameters.BackBufferFormat);
        }

        if (parameters.EnableAutoDepthStencil)
        {
            auto depth = std::make_shared<Image>();
            if (!depth->Create(D3DRTYPE_SURFACE, width, height, 1, 1, D3DUSAGE_DEPTHSTENCIL, parameters.AutoDepthStencilFormat, D3DPOOL_DEFAULT, samples, "depth buffer"))
                return D3DERR_OUTOFVIDEOMEMORY;

            m_autoDepthStencil = new Surface9(this, depth, 0, 0, nullptr);
        }

        SetSurface(m_renderTargets[0], backBuffer);
        SetSurface(m_depthStencil, m_autoDepthStencil);
        m_drawStateDirty = true;
        m_texturesDirty = true;
        m_targetsDirty = true;

        Log("Swap chain %ux%u %s, back buffer format %u, %u samples, depth format %u, interval 0x%X, tearing %s",
            width, height, m_isFullscreen ? "fullscreen" : "windowed", (unsigned)parameters.BackBufferFormat, samples,
            parameters.EnableAutoDepthStencil ? (unsigned)parameters.AutoDepthStencilFormat : 0u, parameters.PresentationInterval,
            g_Core->isTearingSupported ? "supported" : "unsupported");
        if (m_isFullscreen)
        {
            LogDisplayMode();
        }

        if (m_isScaled)
        {
            Log("The picture is scaled to %ldx%ld at (%ld, %ld) of the %ux%u display", m_picture.right - m_picture.left, m_picture.bottom - m_picture.top,
                m_picture.left, m_picture.top, m_swapChainWidth, m_swapChainHeight);
        }

        return D3D_OK;
    }

    void Device9::ReleaseSwapChainAndBuffers()
    {
        if (!WaitForPresent()) return;

        for (GpuResource& buffer : m_swapBuffers)
        {
            if (buffer.resource) buffer.resource->Release();
            buffer.resource = nullptr;
        }

        if (backBuffer) backBuffer->Release();
        if (m_autoDepthStencil) m_autoDepthStencil->Release();
        backBuffer = nullptr;
        m_autoDepthStencil = nullptr;
    }

    void Device9::SetSurface(Surface9*& slot, Surface9* surface)
    {
        if (surface) surface->AddRef();
        if (slot) slot->Release();
        slot = surface;
    }

    HRESULT STDMETHODCALLTYPE Device9::Present(const RECT* source, const RECT* dest, HWND window, const RGNDATA* dirty)
    {
        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

        if (!backBuffer && !m_isLost) return D3DERR_INVALIDCALL;

        if (source || dest || window)
        {
            LogOnce("PresentRects", "Present rectangles and override windows are ignored");
        }

        if (!m_swapChain)
        {
            SetSessionDevice(this);
            FailSession("the swap chain could not be created, the FAILED lines of the log say why", true);
        }

        if (m_isLost)
        {
            g_Core->Submit();
            return D3DERR_DEVICELOST;
        }

        if (!WaitForPresent())
        {
            m_presentedFrames = 0;
            g_Core->Submit();
            return D3DERR_DEVICELOST;
        }

        HRESULT previousPresent = m_presentResult;
        ReportPresent(previousPresent);
        m_presentResult = S_OK;

        if (!m_frameCount || FAILED(previousPresent))
        {
            m_presentedFrames = 0;
        }
        else if (++m_presentedFrames == 1)
        {
            m_presentedSince = GetTickCount64();
        }
        else if (!m_isSessionRunning && m_presentedFrames >= 120 && GetTickCount64() - m_presentedSince >= 3000)
        {
            m_isSessionRunning = true;
            MarkSession("running");
        }

        if (m_isFullscreen && CheckFullscreenLost(previousPresent))
        {
            g_Core->Submit();
            return D3DERR_DEVICELOST;
        }

        ID3D12GraphicsCommandList* list = g_Core->list;
        UINT bufferIndex = m_swapChain->GetCurrentBackBufferIndex() % m_swapBufferCount;
        GpuResource& target = m_swapBuffers[bufferIndex];
        Image* image = backBuffer->image.get();

        // D3D9 ignores the gamma ramp in windowed mode
        if (m_isScaled || (m_isGammaActive && (m_isFullscreen || WindowedFixes)))
        {
            DrawScaledPicture(image, bufferIndex);
        }
        else if (image->samples > 1)
        {
            g_Core->Transition(image->gpu, D3D12_RESOURCE_STATE_RESOLVE_SOURCE);
            g_Core->Transition(target, D3D12_RESOURCE_STATE_RESOLVE_DEST);
            list->ResolveSubresource(target.resource, 0, image->gpu.resource, 0, DXGI_FORMAT_B8G8R8A8_UNORM);
        }
        else
        {
            g_Core->Transition(image->gpu, D3D12_RESOURCE_STATE_COPY_SOURCE);
            g_Core->Transition(target, D3D12_RESOURCE_STATE_COPY_DEST);
            list->CopyResource(target.resource, image->gpu.resource);
        }

        g_Core->Transition(target, D3D12_RESOURCE_STATE_PRESENT);
        g_Core->Submit();

        UINT interval = presentParameters.PresentationInterval;
        UINT syncInterval = interval == D3DPRESENT_INTERVAL_IMMEDIATE ? 0 : interval == D3DPRESENT_INTERVAL_TWO ? 2 : interval == D3DPRESENT_INTERVAL_THREE ? 3 : interval == D3DPRESENT_INTERVAL_FOUR ? 4 : 1;
        UINT flags = (syncInterval == 0 && g_Core->isTearingSupported && !m_isExclusive) ? DXGI_PRESENT_ALLOW_TEARING : 0;

        if (m_presentThread)
        {
            m_present->sync = syncInterval;
            m_present->flags = flags;
            ResetEvent(m_present->done);
            SetEvent(m_present->requested);
        }
        else
        {
            m_presentResult = m_swapChain->Present(syncInterval, flags);
        }

        if (++m_frameCount == 1)
        {
            Log("First frame presented");
        }

        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        m_lastPresent = now.QuadPart;

        // A frame that never reaches the screen never signals, the wait is kept short
        if (m_frameLatencyWaitable)
        {
            WaitHandlingSentMessages(m_frameLatencyWaitable, 250);
        }

        return D3D_OK;
    }

    // Catches what the window hook misses, such as the secure desktop or DXGI leaving fullscreen on its own
    bool Device9::CheckFullscreenLost(HRESULT previousPresent)
    {
        HWND foreground = GetForegroundWindow();
        bool isActive = !m_isLost && (foreground == m_deviceWindow || foreground == m_focusWindow) && !IsIconic(m_deviceWindow);

        bool isLateInFront = isActive && !m_wasInFront && !m_isExclusive;
        m_wasInFront = m_wasInFront || isActive;

        bool isPaused = false;
        if (m_lastPresent)
        {
            LARGE_INTEGER now, frequency;
            QueryPerformanceCounter(&now);
            QueryPerformanceFrequency(&frequency);
            isPaused = (now.QuadPart - m_lastPresent) * 1000 / frequency.QuadPart > 100;
        }

        // GetFullscreenState isn't free and only runs after a pause or every 64 frames
        // Present fails with DXGI_ERROR_INVALID_CALL after a fullscreen transition without ResizeBuffers
        BOOL isFullscreen = TRUE;
        bool checksState = m_isExclusive && isActive && (isPaused || (m_frameCount % 64) == 0);
        if (isActive && !isLateInFront && previousPresent != DXGI_ERROR_INVALID_CALL &&
            (!checksState || FAILED(m_swapChain->GetFullscreenState(&isFullscreen, nullptr)) || isFullscreen))
            return false;

        LoseFullscreen(m_wasInFront && !isLateInFront);
        return true;
    }

    HRESULT STDMETHODCALLTYPE Device9::Reset(D3DPRESENT_PARAMETERS* parameters)
    {
        if (!parameters) return D3DERR_INVALIDCALL;

        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

        Log("Reset to %ux%u %s", parameters->BackBufferWidth, parameters->BackBufferHeight, parameters->Windowed ? "windowed" : "fullscreen");
        m_lastPresent = 0;

        // Set before the waits, the window hook runs in them and would leave fullscreen
        m_isSwapChainChanging = true;
        WaitForPresent();

        m_presentResult = S_OK;
        g_Core->WaitIdle();
        g_Core->SavePipelineCache();

        ReleaseStateReferences();
        for (Surface9*& target : m_renderTargets)
        {
            if (target) target->Release();
            target = nullptr;
        }

        if (m_depthStencil) m_depthStencil->Release();
        m_depthStencil = nullptr;
        if (recording) recording->Release();
        recording = nullptr;
        m_resolveImages.clear();

        ReleaseSwapChainAndBuffers();
        presentParameters = *parameters;
        NormalizePresentParameters(presentParameters);

        HRESULT hr = CreateSwapChainAndBuffers();
        m_isSwapChainChanging = false;

        // Like D3D9, a failed Reset leaves the device lost with its fullscreen until the next one
        if (FAILED(hr))
        {
            m_isLost = true;
            UpdateWindowHook();
            return hr;
        }

        m_isLost = false;
        SetDefaultState();
        g_Core->PrepareSampleCount(backBuffer->image->samples, m_autoDepthStencil ? m_autoDepthStencil->image->format->dsv : DXGI_FORMAT_UNKNOWN);
        *parameters = presentParameters;
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::TestCooperativeLevel()
    {
        if (g_Core->isDeviceRemoved) return D3DERR_DEVICELOST;
        if (!m_isLost) return D3D_OK;

        HWND foreground = GetForegroundWindow();
        bool isActive = foreground == m_deviceWindow || foreground == m_focusWindow;
        return (isActive && !IsIconic(m_deviceWindow)) ? D3DERR_DEVICENOTRESET : D3DERR_DEVICELOST;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetBackBuffer(UINT swapChain, UINT index, D3DBACKBUFFER_TYPE type, IDirect3DSurface9** surface)
    {
        if (!surface || swapChain != 0 || index != 0 || !backBuffer) return D3DERR_INVALIDCALL;

        *surface = backBuffer;
        backBuffer->AddRef();
        return D3D_OK;
    }

    // The front buffer of D3D9 is the whole display, so the picture goes where the window is on it
    // In windowed mode FEAR's screenshot makes a desktop-sized surface and keeps the part of the window
    HRESULT STDMETHODCALLTYPE Device9::GetFrontBufferData(UINT swapChain, IDirect3DSurface9* dest)
    {
        if (!backBuffer || !dest) return D3DERR_INVALIDCALL;

        Surface9* to = static_cast<Surface9*>(dest);
        UINT width = backBuffer->Width(), height = backBuffer->Height();
        if (to->Width() == width && to->Height() == height) return GetRenderTargetData(backBuffer, dest);

        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

        Image* target = to->image.get();
        if (!target->isCpuOnly || D3DPitch(target->format, 1) != 4 || D3DPitch(backBuffer->image->format, 1) != 4) return D3DERR_INVALIDCALL;

        UINT subresource = backBuffer->Subresource();
        Image* source = Resolve(backBuffer->image.get(), subresource);
        std::vector<uint8_t> pixels;
        if (!TryResize(pixels, (size_t)width * height * 4)) return E_OUTOFMEMORY;

        RECT area = { 0, 0, (LONG)width, (LONG)height };
        if (!source || !source->Read(subresource, pixels.data(), width * 4, area)) return D3DERR_INVALIDCALL;

        POINT origin = { 0, 0 };
        ClientToScreen(m_deviceWindow, &origin);
        MONITORINFOEXW monitor;
        if (GetPrimaryDisplay(monitor))
        {
            origin.x -= monitor.rcMonitor.left;
            origin.y -= monitor.rcMonitor.top;
        }

        uint8_t* data = target->cpuData.data() + target->cpuOffsets[to->Subresource()];
        UINT pitch = D3DPitch(target->format, to->Width());
        memset(data, 0, (size_t)pitch * to->Height());
        LONG first = std::max<LONG>(0, -origin.x), last = std::min<LONG>((LONG)width, (LONG)to->Width() - origin.x);
        for (UINT y = 0; y < height && last > first; y++)
        {
            LONG row = origin.y + (LONG)y;
            if (row < 0 || row >= (LONG)to->Height()) continue;

            uint32_t* out = reinterpret_cast<uint32_t*>(data + (size_t)row * pitch) + origin.x + first;
            const uint32_t* in = reinterpret_cast<const uint32_t*>(pixels.data() + (size_t)y * width * 4) + first;
            for (LONG x = first; x < last; x++)
            {
                *out++ = *in++ | 0xFF000000;
            }
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetRasterStatus(UINT swapChain, D3DRASTER_STATUS* status)
    {
        if (!status) return D3DERR_INVALIDCALL;

        status->InVBlank = FALSE;
        status->ScanLine = 0;
        return D3D_OK;
    }

    // FEAR's brightness, D3D9 gives the ramp to the display, DX12 mode applies it in the swap chain
    void STDMETHODCALLTYPE Device9::SetGammaRamp(UINT swapChain, DWORD flags, const D3DGAMMARAMP* ramp)
    {
        if (!ramp) return;

        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

        // A ramp close enough to identity changes no 8-bit value and is left out
        bool isIdentity = true;
        for (int i = 0; i < 256 && isIdentity; i++)
        {
            int value = i * 257;
            isIdentity = abs(ramp->red[i] - value) <= 64 && abs(ramp->green[i] - value) <= 64 && abs(ramp->blue[i] - value) <= 64;
        }

        if (m_isGammaActive != !isIdentity)
        {
            Log("Gamma ramp %s (middle %u %u %u)", isIdentity ? "off" : "on", ramp->red[128], ramp->green[128], ramp->blue[128]);
        }

        m_gammaRamp = *ramp;
        m_isGammaActive = !isIdentity;
        m_gammaDirty = true;
    }

    void STDMETHODCALLTYPE Device9::GetGammaRamp(UINT swapChain, D3DGAMMARAMP* ramp)
    {
        if (ramp)
        {
            *ramp = m_gammaRamp;
        }
    }

    HRESULT STDMETHODCALLTYPE Device9::CreateAdditionalSwapChain(D3DPRESENT_PARAMETERS* parameters, IDirect3DSwapChain9** swapChain)
    {
        LogOnce("CreateAdditionalSwapChain", "CreateAdditionalSwapChain is not supported");
        return D3DERR_NOTAVAILABLE;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetSwapChain(UINT index, IDirect3DSwapChain9** swapChain)
    {
        if (!swapChain || index != 0) return D3DERR_INVALIDCALL;

        *swapChain = m_implicitSwapChain;
        m_implicitSwapChain->AddRef();
        return D3D_OK;
    }

    UINT STDMETHODCALLTYPE Device9::GetNumberOfSwapChains()
    {
        return 1;
    }

    // ========================
    // Device Information
    // ========================

    HRESULT STDMETHODCALLTYPE Device9::QueryInterface(REFIID riid, void** object)
    {
        if (!object) return E_POINTER;

        if (riid == __uuidof(IUnknown) || riid == __uuidof(IDirect3DDevice9))
        {
            *object = static_cast<IDirect3DDevice9*>(this);
            AddRef();
            return S_OK;
        }

        *object = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE Device9::AddRef()
    {
        return InterlockedIncrement(&m_refCount);
    }

    ULONG STDMETHODCALLTYPE Device9::Release()
    {
        ULONG count = InterlockedDecrement(&m_refCount);
        if (count == 0) delete this;
        return count;
    }

    // Like D3D9, the shared system memory counts, an integrated GPU has little or no memory of its own
    UINT STDMETHODCALLTYPE Device9::GetAvailableTextureMem()
    {
        UINT64 memory = (UINT64)g_Core->adapterDesc.DedicatedVideoMemory + g_Core->adapterDesc.SharedSystemMemory;
        return (UINT)std::min<UINT64>(memory ? memory : 0x40000000ull, 0xFFF00000ull);
    }

    HRESULT STDMETHODCALLTYPE Device9::EvictManagedResources()
    {
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetDirect3D(IDirect3D9** direct3D)
    {
        if (!direct3D) return D3DERR_INVALIDCALL;

        *direct3D = d3d;
        d3d->AddRef();
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetDeviceCaps(D3DCAPS9* caps)
    {
        if (!caps) return D3DERR_INVALIDCALL;

        d3d->FillCaps(caps);
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetDisplayMode(UINT swapChain, D3DDISPLAYMODE* mode)
    {
        if (!mode) return D3DERR_INVALIDCALL;

        if (m_isFullscreen)
        {
            mode->Width = presentParameters.BackBufferWidth;
            mode->Height = presentParameters.BackBufferHeight;
            mode->RefreshRate = presentParameters.FullScreen_RefreshRateInHz;
            mode->Format = D3DFMT_X8R8G8B8;
            return D3D_OK;
        }

        return d3d->GetAdapterDisplayMode(D3DADAPTER_DEFAULT, mode);
    }

    HRESULT STDMETHODCALLTYPE Device9::GetCreationParameters(D3DDEVICE_CREATION_PARAMETERS* parameters)
    {
        if (!parameters) return D3DERR_INVALIDCALL;

        parameters->AdapterOrdinal = D3DADAPTER_DEFAULT;
        parameters->DeviceType = m_deviceType;
        parameters->hFocusWindow = m_focusWindow;
        parameters->BehaviorFlags = m_behaviorFlags;
        return D3D_OK;
    }

    // FEAR draws its cursor with Win32, the D3D9 cursor is only tracked
    HRESULT STDMETHODCALLTYPE Device9::SetCursorProperties(UINT x, UINT y, IDirect3DSurface9* bitmap)
    {
        return D3D_OK;
    }

    void STDMETHODCALLTYPE Device9::SetCursorPosition(int x, int y, DWORD flags)
    {
    }

    BOOL STDMETHODCALLTYPE Device9::ShowCursor(BOOL show)
    {
        BOOL previous = m_cursorVisible;
        m_cursorVisible = show;
        return previous;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetDialogBoxMode(BOOL enable)
    {
        return D3D_OK;
    }

    // ========================
    // Resource Creation
    // ========================

    HRESULT STDMETHODCALLTYPE Device9::CreateTexture(UINT width, UINT height, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DTexture9** texture, HANDLE* shared)
    {
        if (!texture) return D3DERR_INVALIDCALL;
        *texture = nullptr;

        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

        auto image = std::make_shared<Image>();
        if (!image->Create(D3DRTYPE_TEXTURE, width, height, 1, levels, usage, format, pool, 1, "CreateTexture"))
            return image->format ? D3DERR_OUTOFVIDEOMEMORY : D3DERR_INVALIDCALL;

        *texture = new Texture9(this, image);
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::CreateVolumeTexture(UINT width, UINT height, UINT depth, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DVolumeTexture9** texture, HANDLE* shared)
    {
        if (!texture) return D3DERR_INVALIDCALL;
        *texture = nullptr;

        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

        auto image = std::make_shared<Image>();
        if (!image->Create(D3DRTYPE_VOLUMETEXTURE, width, height, depth, levels, usage, format, pool, 1, "CreateVolumeTexture"))
            return image->format ? D3DERR_OUTOFVIDEOMEMORY : D3DERR_INVALIDCALL;

        *texture = new VolumeTexture9(this, image);
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::CreateCubeTexture(UINT edge, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DCubeTexture9** texture, HANDLE* shared)
    {
        if (!texture) return D3DERR_INVALIDCALL;
        *texture = nullptr;

        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

        auto image = std::make_shared<Image>();
        if (!image->Create(D3DRTYPE_CUBETEXTURE, edge, edge, 1, levels, usage, format, pool, 1, "CreateCubeTexture"))
            return image->format ? D3DERR_OUTOFVIDEOMEMORY : D3DERR_INVALIDCALL;

        *texture = new CubeTexture9(this, image);
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::CreateVertexBuffer(UINT length, DWORD usage, DWORD fvf, D3DPOOL pool, IDirect3DVertexBuffer9** buffer, HANDLE* shared)
    {
        if (!buffer || length == 0) return D3DERR_INVALIDCALL;
        *buffer = nullptr;

        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

        VertexBuffer9* vertexBuffer = new VertexBuffer9(this, D3DRTYPE_VERTEXBUFFER, length, usage, D3DFMT_VERTEXDATA, pool, fvf);
        if (!vertexBuffer->CreateGpu())
        {
            vertexBuffer->Release();
            return D3DERR_OUTOFVIDEOMEMORY;
        }

        *buffer = vertexBuffer;
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::CreateIndexBuffer(UINT length, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DIndexBuffer9** buffer, HANDLE* shared)
    {
        if (!buffer || length == 0 || (format != D3DFMT_INDEX16 && format != D3DFMT_INDEX32)) return D3DERR_INVALIDCALL;
        *buffer = nullptr;

        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

        IndexBuffer9* indexBuffer = new IndexBuffer9(this, D3DRTYPE_INDEXBUFFER, length, usage, format, pool, 0);
        if (!indexBuffer->CreateGpu())
        {
            indexBuffer->Release();
            return D3DERR_OUTOFVIDEOMEMORY;
        }

        *buffer = indexBuffer;
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::CreateRenderTarget(UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE multiSample, DWORD quality, BOOL lockable, IDirect3DSurface9** surface, HANDLE* shared)
    {
        if (!surface) return D3DERR_INVALIDCALL;
        *surface = nullptr;

        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

        auto image = std::make_shared<Image>();
        UINT samples = multiSample >= D3DMULTISAMPLE_2_SAMPLES ? (UINT)multiSample : 1;
        if (!image->Create(D3DRTYPE_SURFACE, width, height, 1, 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, samples, "CreateRenderTarget"))
            return image->format ? D3DERR_OUTOFVIDEOMEMORY : D3DERR_INVALIDCALL;

        *surface = new Surface9(this, image, 0, 0, nullptr);
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::CreateDepthStencilSurface(UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE multiSample, DWORD quality, BOOL discard, IDirect3DSurface9** surface, HANDLE* shared)
    {
        if (!surface) return D3DERR_INVALIDCALL;
        *surface = nullptr;

        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

        auto image = std::make_shared<Image>();
        UINT samples = multiSample >= D3DMULTISAMPLE_2_SAMPLES ? (UINT)multiSample : 1;
        if (!image->Create(D3DRTYPE_SURFACE, width, height, 1, 1, D3DUSAGE_DEPTHSTENCIL, format, D3DPOOL_DEFAULT, samples, "CreateDepthStencilSurface"))
            return image->format ? D3DERR_OUTOFVIDEOMEMORY : D3DERR_INVALIDCALL;

        *surface = new Surface9(this, image, 0, 0, nullptr);
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::CreateOffscreenPlainSurface(UINT width, UINT height, D3DFORMAT format, D3DPOOL pool, IDirect3DSurface9** surface, HANDLE* shared)
    {
        if (!surface || pool == D3DPOOL_MANAGED) return D3DERR_INVALIDCALL;
        *surface = nullptr;

        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

        auto image = std::make_shared<Image>();
        if (!image->Create(D3DRTYPE_SURFACE, width, height, 1, 1, 0, format, pool, 1, "CreateOffscreenPlainSurface"))
            return image->format ? D3DERR_OUTOFVIDEOMEMORY : D3DERR_INVALIDCALL;

        *surface = new Surface9(this, image, 0, 0, nullptr);
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::CreateVertexDeclaration(const D3DVERTEXELEMENT9* elements, IDirect3DVertexDeclaration9** declaration)
    {
        if (!elements || !declaration) return D3DERR_INVALIDCALL;

        *declaration = new VertexDeclaration9(this, elements, 0);
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::CreateVertexShader(const DWORD* function, IDirect3DVertexShader9** shader)
    {
        if (!function || !shader) return D3DERR_INVALIDCALL;
        *shader = nullptr;

        VertexShader9* vertexShader = new VertexShader9(this);
        if (!DecodeShader(function, vertexShader->decoded, vertexShader->bytecode) || !vertexShader->decoded.isVertexShader)
        {
            Log("CreateVertexShader failed: %s", vertexShader->decoded.error.c_str());
            vertexShader->Release();
            return D3DERR_INVALIDCALL;
        }

        vertexShader->PrepareVariants();
        *shader = vertexShader;
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::CreatePixelShader(const DWORD* function, IDirect3DPixelShader9** shader)
    {
        if (!function || !shader) return D3DERR_INVALIDCALL;
        *shader = nullptr;

        PixelShader9* pixelShader = new PixelShader9(this);
        if (!DecodeShader(function, pixelShader->decoded, pixelShader->bytecode) || pixelShader->decoded.isVertexShader)
        {
            Log("CreatePixelShader failed: %s", pixelShader->decoded.error.c_str());
            pixelShader->Release();
            return D3DERR_INVALIDCALL;
        }

        pixelShader->PrepareVariants();
        *shader = pixelShader;
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::CreateQuery(D3DQUERYTYPE type, IDirect3DQuery9** query)
    {
        bool isSupported = type == D3DQUERYTYPE_EVENT || type == D3DQUERYTYPE_OCCLUSION || type == D3DQUERYTYPE_TIMESTAMP ||
            type == D3DQUERYTYPE_TIMESTAMPDISJOINT || type == D3DQUERYTYPE_TIMESTAMPFREQ;
        if (!isSupported) return D3DERR_NOTAVAILABLE;
        if (!query) return D3D_OK;

        if (type != D3DQUERYTYPE_EVENT)
        {
            LogOnce("Query", "Query type %u always reports a fixed result", (unsigned)type);
        }

        *query = new Query9(this, type);
        return D3D_OK;
    }

    VertexDeclaration9* Device9::GetFVFDeclaration(DWORD fvf)
    {
        auto it = m_fvfDeclarations.find(fvf);
        if (it != m_fvfDeclarations.end()) return it->second;

        std::vector<D3DVERTEXELEMENT9> elements = ElementsFromFVF(fvf);
        VertexDeclaration9* declaration = new VertexDeclaration9(this, elements.data(), fvf);
        m_fvfDeclarations[fvf] = declaration;
        return declaration;
    }

    // ========================
    // Copies
    // ========================

    Image* Device9::GetResolveImage(Image* source)
    {
        UINT64 key = ((UINT64)source->width << 40) | ((UINT64)source->height << 16) | (UINT64)source->d3dFormat;
        std::shared_ptr<Image>& image = m_resolveImages[key];
        if (!image)
        {
            image = std::make_shared<Image>();
            if (!image->Create(D3DRTYPE_SURFACE, source->width, source->height, 1, 1, D3DUSAGE_RENDERTARGET, source->d3dFormat, D3DPOOL_DEFAULT, 1, "resolve"))
            {
                image.reset();
                return nullptr;
            }
        }

        return image.get();
    }

    Image* Device9::Resolve(Image* source, UINT& subresource)
    {
        if (source->samples == 1) return source;

        Image* resolved = GetResolveImage(source);
        if (!resolved) return nullptr;

        g_Core->Transition(source->gpu, D3D12_RESOURCE_STATE_RESOLVE_SOURCE);
        g_Core->Transition(resolved->gpu, D3D12_RESOURCE_STATE_RESOLVE_DEST);
        g_Core->list->ResolveSubresource(resolved->gpu.resource, 0, source->gpu.resource, subresource, source->format->rtv);
        subresource = 0;
        return resolved;
    }

    HRESULT STDMETHODCALLTYPE Device9::UpdateSurface(IDirect3DSurface9* source, const RECT* sourceRect, IDirect3DSurface9* dest, const POINT* destPoint)
    {
        if (!source || !dest) return D3DERR_INVALIDCALL;

        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

        Surface9* from = static_cast<Surface9*>(source);
        Surface9* to = static_cast<Surface9*>(dest);
        Image* sourceImage = from->image.get();
        if (!sourceImage->isCpuOnly || to->image->isCpuOnly || sourceImage->d3dFormat != to->image->d3dFormat) return D3DERR_INVALIDCALL;

        RECT area = sourceRect ? *sourceRect : RECT{ 0, 0, (LONG)from->Width(), (LONG)from->Height() };
        POINT point = destPoint ? *destPoint : POINT{ 0, 0 };
        RECT target = { point.x, point.y, point.x + (area.right - area.left), point.y + (area.bottom - area.top) };
        if (target.right > (LONG)to->Width() || target.bottom > (LONG)to->Height()) return D3DERR_INVALIDCALL;

        const FormatInfo* format = sourceImage->format;
        UINT pitch = D3DPitch(format, from->Width());
        UINT row = format->isCompressed ? area.top / 4 : area.top;
        UINT column = format->isCompressed ? (area.left / 4) * format->bytesPerBlock : area.left * format->d3dBytesPerPixel;
        const uint8_t* data = sourceImage->cpuData.data() + sourceImage->cpuOffsets[from->Subresource()] + row * pitch + column;

        to->image->Upload(to->Subresource(), data, pitch, target);
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::UpdateTexture(IDirect3DBaseTexture9* source, IDirect3DBaseTexture9* dest)
    {
        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

        Image* from = GetTextureImage(source);
        Image* to = GetTextureImage(dest);
        if (!from || !to || !from->isCpuOnly || to->isCpuOnly || from->type != to->type || from->d3dFormat != to->d3dFormat) return D3DERR_INVALIDCALL;

        // The source may have more levels, the destination starts at the level of its size
        UINT skippedLevels = 0;
        while (skippedLevels < from->levels && from->LevelWidth(skippedLevels) > to->width)
        {
            skippedLevels++;
        }

        if (skippedLevels >= from->levels) return D3DERR_INVALIDCALL;

        // Like D3D9, a destination with D3DUSAGE_AUTOGENMIPMAP only takes the top level
        UINT levels = to->hasAutoMips ? 1 : to->levels;
        for (UINT face = 0; face < to->faces; face++)
        {
            for (UINT level = 0; level < levels && level + skippedLevels < from->levels; level++)
            {
                UINT sourceLevel = level + skippedLevels;
                UINT pitch = D3DPitch(from->format, from->LevelWidth(sourceLevel));
                UINT slice = pitch * D3DRows(from->format, from->LevelHeight(sourceLevel));
                RECT area = { 0, 0, (LONG)to->LevelWidth(level), (LONG)to->LevelHeight(level) };
                const uint8_t* data = from->cpuData.data() + from->cpuOffsets[from->Subresource(sourceLevel, face)];
                to->Upload(to->Subresource(level, face), data, pitch, area, to->LevelDepth(level), slice);
            }
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetRenderTargetData(IDirect3DSurface9* renderTarget, IDirect3DSurface9* dest)
    {
        if (!renderTarget || !dest) return D3DERR_INVALIDCALL;

        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

        Surface9* from = static_cast<Surface9*>(renderTarget);
        Surface9* to = static_cast<Surface9*>(dest);
        if (!to->image->isCpuOnly || from->Width() != to->Width() || from->Height() != to->Height()) return D3DERR_INVALIDCALL;

        UINT subresource = from->Subresource();
        Image* source = Resolve(from->image.get(), subresource);
        if (!source) return D3DERR_INVALIDCALL;

        Image* target = to->image.get();
        RECT area = { 0, 0, (LONG)to->Width(), (LONG)to->Height() };
        uint8_t* data = target->cpuData.data() + target->cpuOffsets[to->Subresource()];
        return source->Read(subresource, data, D3DPitch(target->format, to->Width()), area) ? D3D_OK : D3DERR_INVALIDCALL;
    }

    HRESULT STDMETHODCALLTYPE Device9::StretchRect(IDirect3DSurface9* source, const RECT* sourceRect, IDirect3DSurface9* dest, const RECT* destRect, D3DTEXTUREFILTERTYPE filter)
    {
        if (!source || !dest || source == dest) return D3DERR_INVALIDCALL;

        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

        Surface9* from = static_cast<Surface9*>(source);
        Surface9* to = static_cast<Surface9*>(dest);
        Image* sourceImage = from->image.get();
        Image* destImage = to->image.get();
        if (sourceImage->isCpuOnly || destImage->isCpuOnly) return D3DERR_INVALIDCALL;

        destImage->MarkMipsStale();

        RECT sourceArea = sourceRect ? *sourceRect : RECT{ 0, 0, (LONG)from->Width(), (LONG)from->Height() };
        RECT destArea = destRect ? *destRect : RECT{ 0, 0, (LONG)to->Width(), (LONG)to->Height() };
        if (sourceArea.right > (LONG)from->Width() || sourceArea.bottom > (LONG)from->Height() || destArea.right > (LONG)to->Width() || destArea.bottom > (LONG)to->Height())
            return D3DERR_INVALIDCALL;

        LONG sourceWidth = sourceArea.right - sourceArea.left, sourceHeight = sourceArea.bottom - sourceArea.top;
        LONG destWidth = destArea.right - destArea.left, destHeight = destArea.bottom - destArea.top;
        bool isSameSize = sourceWidth == destWidth && sourceHeight == destHeight;
        bool isSameFormat = sourceImage->format->resource == destImage->format->resource;
        bool isWhole = isSameSize && sourceWidth == (LONG)from->Width() && sourceHeight == (LONG)from->Height() && destWidth == (LONG)to->Width() && destHeight == (LONG)to->Height();
        ID3D12GraphicsCommandList* list = g_Core->list;

        if (sourceImage->IsDepthStencil() || destImage->IsDepthStencil())
        {
            if (!isWhole || !isSameFormat || sourceImage->samples != destImage->samples) return D3DERR_INVALIDCALL;

            g_Core->Transition(sourceImage->gpu, D3D12_RESOURCE_STATE_COPY_SOURCE);
            g_Core->Transition(destImage->gpu, D3D12_RESOURCE_STATE_COPY_DEST);
            list->CopyResource(destImage->gpu.resource, sourceImage->gpu.resource);
            return D3D_OK;
        }

        UINT sourceSubresource = from->Subresource();
        if (sourceImage->samples > 1)
        {
            if (isWhole && isSameFormat && destImage->samples == 1)
            {
                g_Core->Transition(sourceImage->gpu, D3D12_RESOURCE_STATE_RESOLVE_SOURCE);
                g_Core->Transition(destImage->gpu, D3D12_RESOURCE_STATE_RESOLVE_DEST);
                list->ResolveSubresource(destImage->gpu.resource, to->Subresource(), sourceImage->gpu.resource, sourceSubresource, sourceImage->format->rtv);
                return D3D_OK;
            }

            sourceImage = Resolve(sourceImage, sourceSubresource);
            if (!sourceImage) return D3DERR_INVALIDCALL;
        }

        if (isSameSize && isSameFormat && destImage->samples == 1)
        {
            D3D12_TEXTURE_COPY_LOCATION target = {};
            target.pResource = destImage->gpu.resource;
            target.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
            target.SubresourceIndex = to->Subresource();

            D3D12_TEXTURE_COPY_LOCATION origin = {};
            origin.pResource = sourceImage->gpu.resource;
            origin.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
            origin.SubresourceIndex = sourceSubresource;

            D3D12_BOX box = { (UINT)sourceArea.left, (UINT)sourceArea.top, 0, (UINT)sourceArea.right, (UINT)sourceArea.bottom, 1 };
            g_Core->Transition(sourceImage->gpu, D3D12_RESOURCE_STATE_COPY_SOURCE);
            g_Core->Transition(destImage->gpu, D3D12_RESOURCE_STATE_COPY_DEST);
            list->CopyTextureRegion(&target, destArea.left, destArea.top, 0, &origin, &box);
            return D3D_OK;
        }

        BlitImage(sourceImage, sourceSubresource, sourceArea, destImage, to->Subresource(), destArea, filter != D3DTEXF_POINT && filter != D3DTEXF_NONE);
        return D3D_OK;
    }

    void Device9::BlitImage(Image* source, UINT sourceSubresource, const RECT& sourceRect, Image* dest, UINT destSubresource, const RECT& destRect, bool linear)
    {
        if (sourceSubresource != 0)
        {
            LogOnce("BlitLevel", "StretchRect from a texture level other than 0 reads level 0");
        }

        float width = (float)source->LevelWidth(0), height = (float)source->LevelHeight(0);
        const float area[4] =
        {
            sourceRect.left / width, sourceRect.top / height,
            (sourceRect.right - sourceRect.left) / width, (sourceRect.bottom - sourceRect.top) / height
        };
        DrawBlit(source, dest, destSubresource, destRect, g_Core->blitPixelShader, area, linear);
    }

    bool Device9::DrawBlit(Image* source, Image* dest, UINT destSubresource, const RECT& destRect, UINT pixelShader, const float constants[4], bool linear)
    {
        if (!source->hasSrv || !dest->IsRenderTarget() || dest->samples > 1)
        {
            LogOnce("BlitUnsupported", "StretchRect between formats %u and %u is not supported", (unsigned)source->d3dFormat, (unsigned)dest->d3dFormat);
            return false;
        }

        return DrawBlit(source, dest->gpu, dest->GetView(destSubresource), dest->format->rtv, destRect, pixelShader, constants, linear);
    }

    bool Device9::DrawBlit(Image* source, GpuResource& dest, D3D12_CPU_DESCRIPTOR_HANDLE view, DXGI_FORMAT format, const RECT& destRect, UINT pixelShader, const float constants[4], bool linear, Image* second, bool isRepeated, D3D12_CPU_DESCRIPTOR_HANDLE sourceView)
    {
        if (!source->hasSrv || (second && !second->hasSrv)) return false;

        PipelineKey key;
        memset(&key, 0, sizeof(key));
        key.vsId = g_Core->blitVertexShader;
        key.psId = pixelShader;
        key.topologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        key.renderTargetCount = 1;
        key.renderTargetFormats[0] = (UINT8)format;
        key.sampleCount = 1;
        key.srcBlend = key.srcBlendAlpha = D3D12_BLEND_ONE;
        key.destBlend = key.destBlendAlpha = D3D12_BLEND_ZERO;
        key.blendOp = key.blendOpAlpha = D3D12_BLEND_OP_ADD;
        key.writeMask[0] = D3D12_COLOR_WRITE_ENABLE_ALL;
        key.depthFunc = key.stencilFunc = key.ccwFunc = D3D12_COMPARISON_FUNC_ALWAYS;
        key.stencilFail = key.stencilDepthFail = key.stencilPass = D3D12_STENCIL_OP_KEEP;
        key.ccwFail = key.ccwDepthFail = key.ccwPass = D3D12_STENCIL_OP_KEEP;
        key.stencilReadMask = key.stencilWriteMask = 0xFF;
        key.cullMode = D3D12_CULL_MODE_NONE;
        key.fillMode = D3D12_FILL_MODE_SOLID;

        ID3D12PipelineState* pipeline = pixelShader ? g_Core->GetPipeline(key) : nullptr;
        if (!pipeline) return false;

        D3D12_SAMPLER_DESC samplers[MaxSamplers];
        for (D3D12_SAMPLER_DESC& sampler : samplers)
        {
            sampler = DefaultSampler();
        }

        samplers[0].Filter = linear ? D3D12_FILTER_MIN_MAG_MIP_LINEAR : D3D12_FILTER_MIN_MAG_MIP_POINT;
        samplers[0].MaxLOD = 0.0f;
        D3D12_GPU_DESCRIPTOR_HANDLE samplerTable = g_Core->GetSamplerTable(samplers, MaxSamplers);
        UINT64 allocationFence = g_Core->PendingFence();

        D3D12_CPU_DESCRIPTOR_HANDLE cpuStart;
        D3D12_GPU_DESCRIPTOR_HANDLE textureTable = g_Core->AllocateShaderVisible(MaxSamplers, cpuStart);
        for (UINT i = 0; i < MaxSamplers; i++)
        {
            D3D12_CPU_DESCRIPTOR_HANDLE slot = cpuStart;
            slot.ptr += (SIZE_T)i * g_Core->srvDescriptorSize;
            D3D12_CPU_DESCRIPTOR_HANDLE view = i == 0 ? (sourceView.ptr ? sourceView : source->srv) : (i == 1 && second) ? second->srv : g_Core->nullSrv2D;
            g_Core->device->CopyDescriptorsSimple(1, slot, view, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        }

        FixedFunctionConstants blitConstants = {};
        memcpy(blitConstants.blit, constants, sizeof(blitConstants.blit));
        UploadAllocation upload = g_Core->AllocateUpload(sizeof(blitConstants), D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);
        if (!upload.cpu) return false;

        memcpy(upload.cpu, &blitConstants, sizeof(blitConstants));

        // As in Draw, a GPU wait started a new command list that reuses the table, the second time both fit
        if (g_Core->PendingFence() != allocationFence)
        {
            if (isRepeated)
            {
                LogOnce("RepeatedDraw", "Draws that wait for the GPU twice while allocating are skipped");
                return false;
            }

            return DrawBlit(source, dest, view, format, destRect, pixelShader, constants, linear, second, true, sourceView);
        }

        g_Core->Transition(source->gpu, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        if (second)
        {
            g_Core->Transition(second->gpu, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        }

        g_Core->Transition(dest, D3D12_RESOURCE_STATE_RENDER_TARGET);

        ID3D12GraphicsCommandList* list = g_Core->list;
        g_Core->BindHeaps();
        list->SetPipelineState(pipeline);
        m_boundFence = 0;
        list->SetGraphicsRootConstantBufferView(ROOT_VS_CONSTANTS, upload.gpu);
        list->SetGraphicsRootConstantBufferView(ROOT_PS_CONSTANTS, upload.gpu);
        list->SetGraphicsRootConstantBufferView(ROOT_FF_CONSTANTS, upload.gpu);
        list->SetGraphicsRootDescriptorTable(ROOT_PS_TEXTURES, textureTable);
        list->SetGraphicsRootDescriptorTable(ROOT_PS_SAMPLERS, samplerTable);
        list->SetGraphicsRootDescriptorTable(ROOT_VS_TEXTURES, textureTable);
        list->SetGraphicsRootDescriptorTable(ROOT_VS_SAMPLERS, samplerTable);

        list->OMSetRenderTargets(1, &view, FALSE, nullptr);

        D3D12_VIEWPORT viewport = { (float)destRect.left, (float)destRect.top, (float)(destRect.right - destRect.left), (float)(destRect.bottom - destRect.top), 0.0f, 1.0f };
        D3D12_RECT scissor = { destRect.left, destRect.top, destRect.right, destRect.bottom };
        list->RSSetViewports(1, &viewport);
        list->RSSetScissorRects(1, &scissor);
        list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        list->DrawInstanced(3, 1, 0, 0);
        return true;
    }

    void Device9::GenerateMips(Image* image)
    {
        for (Surface9* target : m_renderTargets)
        {
            if (target && target->image.get() == image) return;
        }

        g_Core->Transition(image->gpu, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);

        D3D12_RESOURCE_BARRIER barrier = {};
        barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        barrier.Transition.pResource = image->gpu.resource;

        // DrawBlit doesn't transition the level it draws to, the barriers here do
        GpuResource untracked;
        const float area[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
        bool isDrawn = true;
        for (UINT i = 1; isDrawn && i < image->levels; i++)
        {
            barrier.Transition.Subresource = i;
            barrier.Transition.StateBefore = image->gpu.state;
            barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
            g_Core->list->ResourceBarrier(1, &barrier);

            // DrawBlit can start a new command list, the barrier back goes to the one it drew in
            RECT rect = { 0, 0, (LONG)image->LevelWidth(i), (LONG)image->LevelHeight(i) };
            isDrawn = DrawBlit(image, untracked, image->GetView(i), image->format->rtv, rect, g_Core->blitPixelShader, area, true, nullptr, false, image->GetLevelSrv(i - 1));
            std::swap(barrier.Transition.StateBefore, barrier.Transition.StateAfter);
            g_Core->list->ResourceBarrier(1, &barrier);
        }

        if (isDrawn)
        {
            image->hasStaleMips = false;
            g_Core->staleMipImages--;
        }
    }

    bool Device9::ResolveSupersampling(Texture9* source, Surface9* dest)
    {
        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

        Image* image = source->image.get();
        DXGI_FORMAT format = image->format->resource;
        bool isLinear = format == DXGI_FORMAT_B8G8R8A8_UNORM || format == DXGI_FORMAT_B8G8R8X8_UNORM || format == DXGI_FORMAT_R8G8B8A8_UNORM;
        const float constants[4] = { (float)image->LevelWidth(0) / dest->Width(), (float)image->LevelHeight(0) / dest->Height(), isLinear ? 1.0f : 0.0f, 0.0f };
        RECT area = { 0, 0, (LONG)dest->Width(), (LONG)dest->Height() };
        return DrawBlit(image, dest->image.get(), dest->Subresource(), area, g_Core->ResolvePixelShader(), constants, false);
    }

    bool ResolveSupersampling(IDirect3DDevice9* device, IDirect3DTexture9* source, IDirect3DSurface9* dest)
    {
        if (!g_Core || !IsSessionDevice(device) || !source || !dest) return false;
        return static_cast<Device9*>(device)->ResolveSupersampling(static_cast<Texture9*>(source), static_cast<Surface9*>(dest));
    }

    HRESULT STDMETHODCALLTYPE Device9::ColorFill(IDirect3DSurface9* surface, const RECT* rect, D3DCOLOR color)
    {
        if (!surface) return D3DERR_INVALIDCALL;

        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

        Surface9* target = static_cast<Surface9*>(surface);
        Image* image = target->image.get();
        RECT area = rect ? *rect : RECT{ 0, 0, (LONG)target->Width(), (LONG)target->Height() };

        if (image->IsRenderTarget() && !image->isCpuOnly)
        {
            float value[4];
            ColorToFloat(color, value);
            D3D12_RECT clear = { area.left, area.top, area.right, area.bottom };
            image->MarkMipsStale();
            g_Core->Transition(image->gpu, D3D12_RESOURCE_STATE_RENDER_TARGET);
            g_Core->list->ClearRenderTargetView(image->GetView(target->Subresource()), value, 1, &clear);
            return D3D_OK;
        }

        if (image->format->isCompressed || image->format->d3dBytesPerPixel != 4)
        {
            LogOnce("ColorFill", "ColorFill of format %u is not supported", (unsigned)image->d3dFormat);
            return D3DERR_INVALIDCALL;
        }

        UINT width = area.right - area.left, height = area.bottom - area.top;
        std::vector<uint32_t> pixels;
        if (!TryResize(pixels, (size_t)width * height)) return E_OUTOFMEMORY;

        std::fill(pixels.begin(), pixels.end(), color);
        image->Upload(target->Subresource(), reinterpret_cast<const uint8_t*>(pixels.data()), width * 4, area);
        return D3D_OK;
    }

    // ========================
    // Render Targets
    // ========================

    HRESULT STDMETHODCALLTYPE Device9::SetRenderTarget(DWORD index, IDirect3DSurface9* surface)
    {
        if (index >= MaxRenderTargets || (index == 0 && !surface)) return D3DERR_INVALIDCALL;

        Surface9* target = static_cast<Surface9*>(surface);
        if (target && !target->image->IsRenderTarget()) return D3DERR_INVALIDCALL;

        if (target)
        {
            target->image->MarkMipsStale();
        }

        SetSurface(m_renderTargets[index], target);
        m_texturesDirty = true;
        m_drawStateDirty = true;
        m_targetsDirty = true;

        // D3D9 resets the viewport and the scissor rectangle to the new render target
        if (index == 0)
        {
            state.viewport = { 0, 0, target->Width(), target->Height(), 0.0f, 1.0f };
            state.scissor = { 0, 0, (LONG)target->Width(), (LONG)target->Height() };
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetRenderTarget(DWORD index, IDirect3DSurface9** surface)
    {
        if (!surface || index >= MaxRenderTargets) return D3DERR_INVALIDCALL;

        *surface = m_renderTargets[index];
        if (!*surface) return D3DERR_NOTFOUND;

        (*surface)->AddRef();
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetDepthStencilSurface(IDirect3DSurface9* surface)
    {
        Surface9* depth = static_cast<Surface9*>(surface);
        if (depth && !depth->image->IsDepthStencil()) return D3DERR_INVALIDCALL;

        if (m_depthStencil != depth)
        {
            m_drawStateDirty = true;
            m_targetsDirty = true;
        }

        SetSurface(m_depthStencil, depth);
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetDepthStencilSurface(IDirect3DSurface9** surface)
    {
        if (!surface) return D3DERR_INVALIDCALL;

        *surface = m_depthStencil;
        if (!*surface) return D3DERR_NOTFOUND;

        (*surface)->AddRef();
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::BeginScene()
    {
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::EndScene()
    {
        return D3D_OK;
    }

    // D3D9 clears the viewport, and the scissor rectangle when the scissor test is on
    HRESULT STDMETHODCALLTYPE Device9::Clear(DWORD count, const D3DRECT* rects, DWORD flags, D3DCOLOR color, float z, DWORD stencil)
    {
        if (g_Core->isDeviceRemoved) return D3D_OK;

        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

        const D3DVIEWPORT9& viewport = state.viewport;
        RECT bounds = { (LONG)viewport.X, (LONG)viewport.Y, (LONG)(viewport.X + viewport.Width), (LONG)(viewport.Y + viewport.Height) };
        if (state.renderStates[D3DRS_SCISSORTESTENABLE])
        {
            IntersectRect(&bounds, &bounds, &state.scissor);
        }

        std::vector<D3D12_RECT> areas;
        if (count && rects)
        {
            for (DWORD i = 0; i < count; i++)
            {
                RECT area = { rects[i].x1, rects[i].y1, rects[i].x2, rects[i].y2 };
                if (IntersectRect(&area, &area, &bounds))
                {
                    areas.push_back({ area.left, area.top, area.right, area.bottom });
                }
            }
        }
        else if (!IsRectEmpty(&bounds))
        {
            areas.push_back({ bounds.left, bounds.top, bounds.right, bounds.bottom });
        }

        if (areas.empty()) return D3D_OK;

        // A clear of a whole surface goes without rectangles, drivers may keep their fastest clear for those
        auto isWholeSurface = [&areas](Surface9* surface)
        {
            return areas.size() == 1 && areas[0].left <= 0 && areas[0].top <= 0 && areas[0].right >= (LONG)surface->Width() && areas[0].bottom >= (LONG)surface->Height();
        };

        ID3D12GraphicsCommandList* list = g_Core->list;
        if (flags & D3DCLEAR_TARGET)
        {
            float value[4];
            ColorToFloat(color, value);
            for (Surface9* target : m_renderTargets)
            {
                if (!target) continue;

                bool isWhole = isWholeSurface(target);
                g_Core->Transition(target->image->gpu, D3D12_RESOURCE_STATE_RENDER_TARGET);
                list->ClearRenderTargetView(target->image->GetView(target->Subresource(), state.renderStates[D3DRS_SRGBWRITEENABLE] != 0), value, isWhole ? 0 : (UINT)areas.size(), isWhole ? nullptr : areas.data());
            }
        }

        D3D12_CLEAR_FLAGS depthFlags = (D3D12_CLEAR_FLAGS)0;
        if (flags & D3DCLEAR_ZBUFFER)
        {
            depthFlags |= D3D12_CLEAR_FLAG_DEPTH;
        }

        if (flags & D3DCLEAR_STENCIL)
        {
            depthFlags |= D3D12_CLEAR_FLAG_STENCIL;
        }

        if (depthFlags && m_depthStencil)
        {
            g_Core->Transition(m_depthStencil->image->gpu, D3D12_RESOURCE_STATE_DEPTH_WRITE);
            bool isWhole = isWholeSurface(m_depthStencil);
            list->ClearDepthStencilView(m_depthStencil->image->GetView(m_depthStencil->Subresource()), depthFlags, std::clamp(z, 0.0f, 1.0f), (UINT8)stencil,
                isWhole ? 0 : (UINT)areas.size(), isWhole ? nullptr : areas.data());
        }

        return D3D_OK;
    }

    // ========================
    // States
    // ========================

    DeviceState& Device9::Target()
    {
        return recording ? recording->state : state;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetTransform(D3DTRANSFORMSTATETYPE type, const D3DMATRIX* matrix)
    {
        if (!matrix || (UINT)type >= 512) return D3DERR_INVALIDCALL;

        if (recording)
        {
            recording->transforms.push_back({ type, *matrix });
            return D3D_OK;
        }

        if (memcmp(&transforms[type], matrix, sizeof(*matrix)) != 0)
        {
            transforms[type] = *matrix;
            m_drawStateDirty = true;
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetTransform(D3DTRANSFORMSTATETYPE type, D3DMATRIX* matrix)
    {
        if (!matrix || (UINT)type >= 512) return D3DERR_INVALIDCALL;

        *matrix = transforms[type];
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::MultiplyTransform(D3DTRANSFORMSTATETYPE type, const D3DMATRIX* matrix)
    {
        if (!matrix || (UINT)type >= 512) return D3DERR_INVALIDCALL;

        D3DMATRIX result = MultiplyMatrix(*matrix, transforms[type]);
        return SetTransform(type, &result);
    }

    HRESULT STDMETHODCALLTYPE Device9::SetViewport(const D3DVIEWPORT9* viewport)
    {
        if (!viewport) return D3DERR_INVALIDCALL;

        if (!recording && memcmp(&state.viewport, viewport, sizeof(*viewport)) != 0)
        {
            m_drawStateDirty = true;
            m_targetsDirty = true;
        }

        Target().viewport = *viewport;
        if (recording)
        {
            recording->mask.viewport = true;
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetViewport(D3DVIEWPORT9* viewport)
    {
        if (!viewport) return D3DERR_INVALIDCALL;

        *viewport = state.viewport;
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetMaterial(const D3DMATERIAL9* material)
    {
        if (!material) return D3DERR_INVALIDCALL;

        Target().material = *material;
        if (recording)
        {
            recording->mask.material = true;
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetMaterial(D3DMATERIAL9* material)
    {
        if (!material) return D3DERR_INVALIDCALL;

        *material = state.material;
        return D3D_OK;
    }

    // Fixed-function lighting is unused by FEAR, lights are only kept for the getters
    HRESULT STDMETHODCALLTYPE Device9::SetLight(DWORD index, const D3DLIGHT9* light)
    {
        if (!light) return D3DERR_INVALIDCALL;

        m_lights[index] = *light;
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetLight(DWORD index, D3DLIGHT9* light)
    {
        auto it = m_lights.find(index);
        if (!light || it == m_lights.end()) return D3DERR_INVALIDCALL;

        *light = it->second;
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::LightEnable(DWORD index, BOOL enable)
    {
        m_lightsEnabled[index] = enable;
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetLightEnable(DWORD index, BOOL* enable)
    {
        auto it = m_lightsEnabled.find(index);
        if (!enable || it == m_lightsEnabled.end()) return D3DERR_INVALIDCALL;

        *enable = it->second;
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetClipPlane(DWORD index, const float* plane)
    {
        if (!plane || index >= MaxClipPlanes) return D3DERR_INVALIDCALL;

        if (!recording && memcmp(state.clipPlanes[index], plane, sizeof(float) * 4) != 0)
        {
            m_drawStateDirty = true;
        }

        memcpy(Target().clipPlanes[index], plane, sizeof(float) * 4);
        if (recording)
        {
            recording->mask.clipPlanes.set(index);
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetClipPlane(DWORD index, float* plane)
    {
        if (!plane || index >= MaxClipPlanes) return D3DERR_INVALIDCALL;

        memcpy(plane, state.clipPlanes[index], sizeof(float) * 4);
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetRenderState(D3DRENDERSTATETYPE type, DWORD value)
    {
        if ((UINT)type >= 256) return D3DERR_INVALIDCALL;

        if (!recording && state.renderStates[type] != value)
        {
            m_drawStateDirty = true;
            if (type == D3DRS_SCISSORTESTENABLE || type == D3DRS_SRGBWRITEENABLE)
            {
                m_targetsDirty = true;
            }
        }

        Target().renderStates[type] = value;
        if (recording)
        {
            recording->mask.renderStates.set(type);
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetRenderState(D3DRENDERSTATETYPE type, DWORD* value)
    {
        if (!value || (UINT)type >= 256) return D3DERR_INVALIDCALL;

        *value = state.renderStates[type];
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::CreateStateBlock(D3DSTATEBLOCKTYPE type, IDirect3DStateBlock9** block)
    {
        if (!block) return D3DERR_INVALIDCALL;

        StateBlock9* stateBlock = new StateBlock9(this);
        stateBlock->SetType(type);
        stateBlock->Capture();
        *block = stateBlock;
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::BeginStateBlock()
    {
        if (recording) return D3DERR_INVALIDCALL;

        recording = new StateBlock9(this);
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::EndStateBlock(IDirect3DStateBlock9** block)
    {
        if (!block || !recording) return D3DERR_INVALIDCALL;

        *block = recording;
        recording = nullptr;
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetClipStatus(const D3DCLIPSTATUS9* status)
    {
        return status ? D3D_OK : D3DERR_INVALIDCALL;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetClipStatus(D3DCLIPSTATUS9* status)
    {
        if (!status) return D3DERR_INVALIDCALL;

        status->ClipUnion = 0;
        status->ClipIntersection = 0xFFFFFFFF;
        return D3D_OK;
    }

    static DWORD TextureSlot(DWORD stage)
    {
        if (stage < MaxSamplers) return stage;

        return stage >= D3DVERTEXTEXTURESAMPLER0 && stage <= D3DVERTEXTEXTURESAMPLER3 ? stage - D3DVERTEXTEXTURESAMPLER0 + MaxSamplers : TextureSlotCount;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetTexture(DWORD stage, IDirect3DBaseTexture9** texture)
    {
        if (!texture) return D3DERR_INVALIDCALL;

        DWORD slot = TextureSlot(stage);
        *texture = slot < TextureSlotCount ? state.textures[slot] : nullptr;
        if (*texture) (*texture)->AddRef();
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetTexture(DWORD stage, IDirect3DBaseTexture9* texture)
    {
        DWORD slot = TextureSlot(stage);
        if (slot >= TextureSlotCount) return D3D_OK;

        if (recording)
        {
            ReplaceReference(recording->state.textures[slot], texture);
            recording->mask.textures.set(slot);
            return D3D_OK;
        }

        SetTextureInternal(slot, texture);
        return D3D_OK;
    }

    void Device9::SetTextureInternal(DWORD stage, IDirect3DBaseTexture9* texture)
    {
        if (state.textures[stage] == texture) return;

        // The fixed-function constants depend on whether the first two stages have a texture
        if (stage < 2 && !state.textures[stage] != !texture)
        {
            m_drawStateDirty = true;
        }

        ReplaceReference(state.textures[stage], texture);
        m_texturesDirty = true;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD* value)
    {
        if (!value || stage >= MaxTextureStages || (UINT)type >= 33) return D3DERR_INVALIDCALL;

        *value = state.stageStates[stage][type];
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD value)
    {
        if (stage >= MaxTextureStages || (UINT)type >= 33) return D3DERR_INVALIDCALL;

        if (!recording && state.stageStates[stage][type] != value)
        {
            m_drawStateDirty = true;
        }

        Target().stageStates[stage][type] = value;
        if (recording)
        {
            recording->mask.stageStates.set(stage * 33 + type);
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetSamplerState(DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD* value)
    {
        if (!value || (UINT)type >= 14) return D3DERR_INVALIDCALL;

        DWORD slot = TextureSlot(sampler);
        *value = slot < TextureSlotCount ? state.samplerStates[slot][type] : 0;
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetSamplerState(DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD value)
    {
        if ((UINT)type >= 14) return D3DERR_INVALIDCALL;

        DWORD slot = TextureSlot(sampler);
        if (slot >= TextureSlotCount) return D3D_OK;

        if (recording)
        {
            recording->state.samplerStates[slot][type] = value;
            recording->mask.samplerStates.set(slot * 14 + type);
            return D3D_OK;
        }

        SetSamplerStateInternal(slot, type, value);
        return D3D_OK;
    }

    void Device9::SetSamplerStateInternal(DWORD slot, UINT type, DWORD value)
    {
        DWORD& current = state.samplerStates[slot][type];
        if (current != value)
        {
            current = value;
            (type == D3DSAMP_SRGBTEXTURE ? m_texturesDirty : m_samplersDirty) = true;
        }
    }

    HRESULT STDMETHODCALLTYPE Device9::ValidateDevice(DWORD* passes)
    {
        if (passes)
        {
            *passes = 1;
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetPaletteEntries(UINT palette, const PALETTEENTRY* entries)
    {
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetPaletteEntries(UINT palette, PALETTEENTRY* entries)
    {
        return D3DERR_INVALIDCALL;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetCurrentTexturePalette(UINT palette)
    {
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetCurrentTexturePalette(UINT* palette)
    {
        if (palette)
        {
            *palette = 0;
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetScissorRect(const RECT* rect)
    {
        if (!rect) return D3DERR_INVALIDCALL;

        if (!recording)
        {
            m_targetsDirty = true;
        }

        Target().scissor = *rect;
        if (recording)
        {
            recording->mask.scissor = true;
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetScissorRect(RECT* rect)
    {
        if (!rect) return D3DERR_INVALIDCALL;

        *rect = state.scissor;
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetSoftwareVertexProcessing(BOOL software)
    {
        m_softwareVertexProcessing = software;
        return D3D_OK;
    }

    BOOL STDMETHODCALLTYPE Device9::GetSoftwareVertexProcessing()
    {
        return m_softwareVertexProcessing;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetNPatchMode(float segments)
    {
        m_nPatchSegments = segments;
        return D3D_OK;
    }

    float STDMETHODCALLTYPE Device9::GetNPatchMode()
    {
        return m_nPatchSegments;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetVertexDeclaration(IDirect3DVertexDeclaration9* declaration)
    {
        VertexDeclaration9* vertexDeclaration = static_cast<VertexDeclaration9*>(declaration);
        DeviceState& target = Target();
        if (!recording && target.declaration != vertexDeclaration)
        {
            m_drawStateDirty = true;
        }

        ReplaceReference(target.declaration, vertexDeclaration);
        target.fvf = vertexDeclaration ? vertexDeclaration->fvf : 0;
        if (recording)
        {
            recording->mask.declaration = true;
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetVertexDeclaration(IDirect3DVertexDeclaration9** declaration)
    {
        if (!declaration) return D3DERR_INVALIDCALL;

        *declaration = state.declaration;
        if (*declaration) (*declaration)->AddRef();
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetFVF(DWORD fvf)
    {
        if (fvf == 0) return D3D_OK;

        DeviceState& target = Target();
        VertexDeclaration9* declaration = GetFVFDeclaration(fvf);
        if (!recording && target.declaration != declaration)
        {
            m_drawStateDirty = true;
        }

        ReplaceReference(target.declaration, declaration);
        target.fvf = fvf;
        if (recording)
        {
            recording->mask.declaration = true;
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetFVF(DWORD* fvf)
    {
        if (!fvf) return D3DERR_INVALIDCALL;

        *fvf = state.fvf;
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetVertexShader(IDirect3DVertexShader9* shader)
    {
        if (!recording && state.vertexShader != static_cast<VertexShader9*>(shader))
        {
            m_drawStateDirty = true;
        }

        ReplaceReference(Target().vertexShader, static_cast<VertexShader9*>(shader));
        if (recording)
        {
            recording->mask.vertexShader = true;
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetVertexShader(IDirect3DVertexShader9** shader)
    {
        if (!shader) return D3DERR_INVALIDCALL;

        *shader = state.vertexShader;
        if (*shader) (*shader)->AddRef();
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetVertexShaderConstantF(UINT start, const float* data, UINT count)
    {
        if (!data || start + count > MaxVSConstants) return D3DERR_INVALIDCALL;

        size_t size = count * sizeof(float) * 4;
        if (recording)
        {
            memcpy(recording->state.vsConstants[start], data, size);
            for (UINT i = 0; i < count; i++)
            {
                recording->mask.vsConstants.set(start + i);
            }
        }
        else if (memcmp(state.vsConstants[start], data, size) != 0)
        {
            memcpy(state.vsConstants[start], data, size);
            m_vsConstantsDirty = true;
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetVertexShaderConstantF(UINT start, float* data, UINT count)
    {
        if (!data || start + count > MaxVSConstants) return D3DERR_INVALIDCALL;

        memcpy(data, state.vsConstants[start], count * sizeof(float) * 4);
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetVertexShaderConstantI(UINT start, const int* data, UINT count)
    {
        if (!data || start + count > 16) return D3DERR_INVALIDCALL;

        memcpy(Target().vsConstantsI[start], data, count * sizeof(int) * 4);
        if (recording)
        {
            for (UINT i = 0; i < count; i++)
            {
                recording->mask.vsConstantsI.set(start + i);
            }
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetVertexShaderConstantI(UINT start, int* data, UINT count)
    {
        if (!data || start + count > 16) return D3DERR_INVALIDCALL;

        memcpy(data, state.vsConstantsI[start], count * sizeof(int) * 4);
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetVertexShaderConstantB(UINT start, const BOOL* data, UINT count)
    {
        if (!data || start + count > 16) return D3DERR_INVALIDCALL;

        memcpy(&Target().vsConstantsB[start], data, count * sizeof(BOOL));
        if (recording)
        {
            for (UINT i = 0; i < count; i++)
            {
                recording->mask.vsConstantsB.set(start + i);
            }
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetVertexShaderConstantB(UINT start, BOOL* data, UINT count)
    {
        if (!data || start + count > 16) return D3DERR_INVALIDCALL;

        memcpy(data, &state.vsConstantsB[start], count * sizeof(BOOL));
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetStreamSource(UINT stream, IDirect3DVertexBuffer9* buffer, UINT offset, UINT stride)
    {
        if (stream >= MaxStreams) return D3DERR_INVALIDCALL;

        DeviceState::Stream& target = Target().streams[stream];
        ReplaceReference(target.buffer, static_cast<VertexBuffer9*>(buffer));
        target.offset = offset;
        target.stride = stride;
        if (recording)
        {
            recording->mask.streams.set(stream);
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetStreamSource(UINT stream, IDirect3DVertexBuffer9** buffer, UINT* offset, UINT* stride)
    {
        if (stream >= MaxStreams || !buffer || !offset || !stride) return D3DERR_INVALIDCALL;

        const DeviceState::Stream& source = state.streams[stream];
        *buffer = source.buffer;
        if (*buffer) (*buffer)->AddRef();
        *offset = source.offset;
        *stride = source.stride;
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetStreamSourceFreq(UINT stream, UINT divider)
    {
        if (stream >= MaxStreams) return D3DERR_INVALIDCALL;

        if (divider != 1 && divider != 0)
        {
            LogOnce("Instancing", "SetStreamSourceFreq is not supported, draws ignore it");
        }

        Target().streams[stream].frequency = divider;
        if (recording)
        {
            recording->mask.streams.set(stream);
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetStreamSourceFreq(UINT stream, UINT* divider)
    {
        if (stream >= MaxStreams || !divider) return D3DERR_INVALIDCALL;

        *divider = state.streams[stream].frequency;
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetIndices(IDirect3DIndexBuffer9* indices)
    {
        ReplaceReference(Target().indices, static_cast<IndexBuffer9*>(indices));
        if (recording)
        {
            recording->mask.indices = true;
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetIndices(IDirect3DIndexBuffer9** indices)
    {
        if (!indices) return D3DERR_INVALIDCALL;

        *indices = state.indices;
        if (*indices) (*indices)->AddRef();
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetPixelShader(IDirect3DPixelShader9* shader)
    {
        ReplaceReference(Target().pixelShader, static_cast<PixelShader9*>(shader));
        if (recording)
        {
            recording->mask.pixelShader = true;
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetPixelShader(IDirect3DPixelShader9** shader)
    {
        if (!shader) return D3DERR_INVALIDCALL;

        *shader = state.pixelShader;
        if (*shader) (*shader)->AddRef();
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetPixelShaderConstantF(UINT start, const float* data, UINT count)
    {
        if (!data || start + count > MaxPSConstants) return D3DERR_INVALIDCALL;

        size_t size = count * sizeof(float) * 4;
        if (recording)
        {
            memcpy(recording->state.psConstants[start], data, size);
            for (UINT i = 0; i < count; i++)
            {
                recording->mask.psConstants.set(start + i);
            }
        }
        else if (memcmp(state.psConstants[start], data, size) != 0)
        {
            memcpy(state.psConstants[start], data, size);
            m_psConstantsDirty = true;
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetPixelShaderConstantF(UINT start, float* data, UINT count)
    {
        if (!data || start + count > MaxPSConstants) return D3DERR_INVALIDCALL;

        memcpy(data, state.psConstants[start], count * sizeof(float) * 4);
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetPixelShaderConstantI(UINT start, const int* data, UINT count)
    {
        if (!data || start + count > 16) return D3DERR_INVALIDCALL;

        memcpy(Target().psConstantsI[start], data, count * sizeof(int) * 4);
        if (recording)
        {
            for (UINT i = 0; i < count; i++)
            {
                recording->mask.psConstantsI.set(start + i);
            }
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetPixelShaderConstantI(UINT start, int* data, UINT count)
    {
        if (!data || start + count > 16) return D3DERR_INVALIDCALL;

        memcpy(data, state.psConstantsI[start], count * sizeof(int) * 4);
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::SetPixelShaderConstantB(UINT start, const BOOL* data, UINT count)
    {
        if (!data || start + count > 16) return D3DERR_INVALIDCALL;

        memcpy(&Target().psConstantsB[start], data, count * sizeof(BOOL));
        if (recording)
        {
            for (UINT i = 0; i < count; i++)
            {
                recording->mask.psConstantsB.set(start + i);
            }
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Device9::GetPixelShaderConstantB(UINT start, BOOL* data, UINT count)
    {
        if (!data || start + count > 16) return D3DERR_INVALIDCALL;

        memcpy(data, &state.psConstantsB[start], count * sizeof(BOOL));
        return D3D_OK;
    }

    void Device9::ReleaseStateReferences()
    {
        for (IDirect3DBaseTexture9*& texture : state.textures)
        {
            if (texture) texture->Release();
            texture = nullptr;
        }

        for (DeviceState::Stream& stream : state.streams)
        {
            if (stream.buffer) stream.buffer->Release();
            stream.buffer = nullptr;
        }

        if (state.indices) state.indices->Release();
        if (state.vertexShader) state.vertexShader->Release();
        if (state.pixelShader) state.pixelShader->Release();
        if (state.declaration) state.declaration->Release();
        state.indices = nullptr;
        state.vertexShader = nullptr;
        state.pixelShader = nullptr;
        state.declaration = nullptr;
    }

    void Device9::SetDefaultState()
    {
        m_samplersDirty = true;
        m_drawStateDirty = true;
        m_texturesDirty = true;
        m_targetsDirty = true;
        ReleaseStateReferences();
        memset(&state, 0, sizeof(state));

        DWORD* rs = state.renderStates;
        rs[D3DRS_ZENABLE] = presentParameters.EnableAutoDepthStencil ? D3DZB_TRUE : D3DZB_FALSE;
        rs[D3DRS_FILLMODE] = D3DFILL_SOLID;
        rs[D3DRS_SHADEMODE] = D3DSHADE_GOURAUD;
        rs[D3DRS_ZWRITEENABLE] = TRUE;
        rs[D3DRS_LASTPIXEL] = TRUE;
        rs[D3DRS_SRCBLEND] = D3DBLEND_ONE;
        rs[D3DRS_DESTBLEND] = D3DBLEND_ZERO;
        rs[D3DRS_CULLMODE] = D3DCULL_CCW;
        rs[D3DRS_ZFUNC] = D3DCMP_LESSEQUAL;
        rs[D3DRS_ALPHAFUNC] = D3DCMP_ALWAYS;
        rs[D3DRS_FOGEND] = FloatToDword(1.0f);
        rs[D3DRS_FOGDENSITY] = FloatToDword(1.0f);
        rs[D3DRS_STENCILFAIL] = D3DSTENCILOP_KEEP;
        rs[D3DRS_STENCILZFAIL] = D3DSTENCILOP_KEEP;
        rs[D3DRS_STENCILPASS] = D3DSTENCILOP_KEEP;
        rs[D3DRS_STENCILFUNC] = D3DCMP_ALWAYS;
        rs[D3DRS_STENCILMASK] = 0xFFFFFFFF;
        rs[D3DRS_STENCILWRITEMASK] = 0xFFFFFFFF;
        rs[D3DRS_TEXTUREFACTOR] = 0xFFFFFFFF;
        rs[D3DRS_CLIPPING] = TRUE;
        rs[D3DRS_LIGHTING] = TRUE;
        rs[D3DRS_COLORVERTEX] = TRUE;
        rs[D3DRS_LOCALVIEWER] = TRUE;
        rs[D3DRS_DIFFUSEMATERIALSOURCE] = D3DMCS_COLOR1;
        rs[D3DRS_SPECULARMATERIALSOURCE] = D3DMCS_COLOR2;
        rs[D3DRS_POINTSIZE] = FloatToDword(1.0f);
        rs[D3DRS_POINTSIZE_MIN] = FloatToDword(1.0f);
        rs[D3DRS_POINTSCALE_A] = FloatToDword(1.0f);
        rs[D3DRS_MULTISAMPLEANTIALIAS] = TRUE;
        rs[D3DRS_MULTISAMPLEMASK] = 0xFFFFFFFF;
        rs[D3DRS_DEBUGMONITORTOKEN] = 0xBAADCAFE;
        rs[D3DRS_POINTSIZE_MAX] = FloatToDword(64.0f);
        rs[D3DRS_COLORWRITEENABLE] = 0xF;
        rs[D3DRS_BLENDOP] = D3DBLENDOP_ADD;
        rs[D3DRS_POSITIONDEGREE] = D3DDEGREE_CUBIC;
        rs[D3DRS_NORMALDEGREE] = D3DDEGREE_LINEAR;
        rs[D3DRS_MINTESSELLATIONLEVEL] = FloatToDword(1.0f);
        rs[D3DRS_MAXTESSELLATIONLEVEL] = FloatToDword(1.0f);
        rs[D3DRS_ADAPTIVETESS_Z] = FloatToDword(1.0f);
        rs[D3DRS_CCW_STENCILFAIL] = D3DSTENCILOP_KEEP;
        rs[D3DRS_CCW_STENCILZFAIL] = D3DSTENCILOP_KEEP;
        rs[D3DRS_CCW_STENCILPASS] = D3DSTENCILOP_KEEP;
        rs[D3DRS_CCW_STENCILFUNC] = D3DCMP_ALWAYS;
        rs[D3DRS_COLORWRITEENABLE1] = 0xF;
        rs[D3DRS_COLORWRITEENABLE2] = 0xF;
        rs[D3DRS_COLORWRITEENABLE3] = 0xF;
        rs[D3DRS_BLENDFACTOR] = 0xFFFFFFFF;
        rs[D3DRS_SRCBLENDALPHA] = D3DBLEND_ONE;
        rs[D3DRS_DESTBLENDALPHA] = D3DBLEND_ZERO;
        rs[D3DRS_BLENDOPALPHA] = D3DBLENDOP_ADD;

        for (UINT stage = 0; stage < MaxTextureStages; stage++)
        {
            DWORD* ts = state.stageStates[stage];
            ts[D3DTSS_COLOROP] = stage == 0 ? D3DTOP_MODULATE : D3DTOP_DISABLE;
            ts[D3DTSS_COLORARG1] = D3DTA_TEXTURE;
            ts[D3DTSS_COLORARG2] = D3DTA_CURRENT;
            ts[D3DTSS_ALPHAOP] = stage == 0 ? D3DTOP_SELECTARG1 : D3DTOP_DISABLE;
            ts[D3DTSS_ALPHAARG1] = D3DTA_TEXTURE;
            ts[D3DTSS_ALPHAARG2] = D3DTA_CURRENT;
            ts[D3DTSS_TEXCOORDINDEX] = stage;
            ts[D3DTSS_COLORARG0] = D3DTA_CURRENT;
            ts[D3DTSS_ALPHAARG0] = D3DTA_CURRENT;
            ts[D3DTSS_RESULTARG] = D3DTA_CURRENT;
        }

        for (UINT sampler = 0; sampler < TextureSlotCount; sampler++)
        {
            DWORD* ss = state.samplerStates[sampler];
            ss[D3DSAMP_ADDRESSU] = D3DTADDRESS_WRAP;
            ss[D3DSAMP_ADDRESSV] = D3DTADDRESS_WRAP;
            ss[D3DSAMP_ADDRESSW] = D3DTADDRESS_WRAP;
            ss[D3DSAMP_MAGFILTER] = D3DTEXF_POINT;
            ss[D3DSAMP_MINFILTER] = D3DTEXF_POINT;
            ss[D3DSAMP_MIPFILTER] = D3DTEXF_NONE;
            ss[D3DSAMP_MAXANISOTROPY] = 1;
        }

        for (D3DMATRIX& matrix : transforms)
        {
            IdentityMatrix(matrix);
        }

        for (DeviceState::Stream& stream : state.streams)
        {
            stream.frequency = 1;
        }

        UINT width = backBuffer ? backBuffer->Width() : presentParameters.BackBufferWidth;
        UINT height = backBuffer ? backBuffer->Height() : presentParameters.BackBufferHeight;
        state.viewport = { 0, 0, width, height, 0.0f, 1.0f };
        state.scissor = { 0, 0, (LONG)width, (LONG)height };

        m_vsConstantsDirty = true;
        m_psConstantsDirty = true;
    }

    // ========================
    // Draws
    // ========================

    UINT Device9::GetInputLayout(VertexShader9* shader, VertexDeclaration9* declaration, UINT& integerInputs, UINT& streams)
    {
        UINT64 shaderKey = shader ? shader->decoded.hash : (declaration->isPretransformed ? 2 : 1);
        UINT64 key = (shaderKey * 0x9E3779B97F4A7C15ull) ^ declaration->id;

        if (key == m_lastLayoutKey && m_lastLayout.id)
        {
            integerInputs = m_lastLayout.integerInputs;
            streams = m_lastLayout.streams;
            return m_lastLayout.id;
        }

        auto it = m_inputLayouts.find(key);
        if (it != m_inputLayouts.end())
        {
            m_lastLayoutKey = key;
            m_lastLayout = it->second;
            integerInputs = it->second.integerInputs;
            streams = it->second.streams;
            return it->second.id;
        }

        std::vector<DecodedShader::Input> inputs;
        if (shader)
        {
            inputs = shader->decoded.inputs;
        }
        else
        {
            inputs =
            {
                { 0, (UINT)(declaration->isPretransformed ? D3DDECLUSAGE_POSITIONT : D3DDECLUSAGE_POSITION), 0 },
                { 1, D3DDECLUSAGE_COLOR, 0 }, { 2, D3DDECLUSAGE_COLOR, 1 },
                { 3, D3DDECLUSAGE_TEXCOORD, 0 }, { 4, D3DDECLUSAGE_TEXCOORD, 1 }, { 5, D3DDECLUSAGE_TEXCOORD, 2 }, { 6, D3DDECLUSAGE_TEXCOORD, 3 }
            };
        }

        // Inputs the declaration doesn't have read zeros from the null stream
        std::vector<D3D12_INPUT_ELEMENT_DESC> elements;
        std::vector<std::string> names;
        std::string layoutKey;
        integerInputs = 0;
        streams = 0;

        for (const DecodedShader::Input& input : inputs)
        {
            const D3DVERTEXELEMENT9* found = nullptr;
            for (const D3DVERTEXELEMENT9& element : declaration->elements)
            {
                if (element.Usage == input.usage && element.UsageIndex == input.index)
                {
                    found = &element;
                    break;
                }
            }

            D3D12_INPUT_ELEMENT_DESC element = {};
            element.SemanticIndex = input.index;
            element.InputSlotClass = D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA;
            if (found)
            {
                element.Format = DeclarationTypeFormat(found->Type);
                element.InputSlot = found->Stream;
                element.AlignedByteOffset = found->Offset;
                if (found->Type == D3DDECLTYPE_UBYTE4)
                {
                    integerInputs |= 1u << input.reg;
                }

                if (found->Type == D3DDECLTYPE_SHORT2 || found->Type == D3DDECLTYPE_SHORT4)
                {
                    integerInputs |= 0x10000u << input.reg;
                }
            }
            else
            {
                element.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
                element.InputSlot = NullStreamSlot;
            }

            streams |= 1u << element.InputSlot;

            names.push_back(UsageSemantic(input.usage));
            elements.push_back(element);

            char text[96];
            snprintf(text, sizeof(text), "%s%u:%u:%u:%u;", names.back().c_str(), element.SemanticIndex, (unsigned)element.Format, element.InputSlot, element.AlignedByteOffset);
            layoutKey += text;
        }

        UINT id = g_Core->RegisterInputLayout(elements, names, layoutKey);
        m_inputLayouts[key] = { id, integerInputs, streams };
        return id;
    }

    D3D12_SAMPLER_DESC Device9::BuildSampler(UINT sampler)
    {
        const DWORD* ss = state.samplerStates[sampler];
        D3D12_SAMPLER_DESC desc = DefaultSampler();

        DWORD minFilter = ss[D3DSAMP_MINFILTER], magFilter = ss[D3DSAMP_MAGFILTER], mipFilter = ss[D3DSAMP_MIPFILTER];
        if (minFilter == D3DTEXF_ANISOTROPIC || magFilter == D3DTEXF_ANISOTROPIC)
        {
            desc.Filter = D3D12_FILTER_ANISOTROPIC;
            desc.MaxAnisotropy = std::clamp<UINT>(ss[D3DSAMP_MAXANISOTROPY], 1, 16);
        }
        else
        {
            D3D12_FILTER_TYPE min = minFilter >= D3DTEXF_LINEAR ? D3D12_FILTER_TYPE_LINEAR : D3D12_FILTER_TYPE_POINT;
            D3D12_FILTER_TYPE mag = magFilter >= D3DTEXF_LINEAR ? D3D12_FILTER_TYPE_LINEAR : D3D12_FILTER_TYPE_POINT;
            D3D12_FILTER_TYPE mip = mipFilter == D3DTEXF_LINEAR ? D3D12_FILTER_TYPE_LINEAR : D3D12_FILTER_TYPE_POINT;
            desc.Filter = (D3D12_FILTER)((min << 4) | (mag << 2) | mip);
        }

        desc.AddressU = (D3D12_TEXTURE_ADDRESS_MODE)std::clamp<DWORD>(ss[D3DSAMP_ADDRESSU], 1, 5);
        desc.AddressV = (D3D12_TEXTURE_ADDRESS_MODE)std::clamp<DWORD>(ss[D3DSAMP_ADDRESSV], 1, 5);
        desc.AddressW = (D3D12_TEXTURE_ADDRESS_MODE)std::clamp<DWORD>(ss[D3DSAMP_ADDRESSW], 1, 5);
        desc.MipLODBias = std::clamp(DwordToFloat(ss[D3DSAMP_MIPMAPLODBIAS]), -16.0f, 15.99f);
        desc.MinLOD = (float)ss[D3DSAMP_MAXMIPLEVEL];
        desc.MaxLOD = mipFilter == D3DTEXF_NONE ? desc.MinLOD : D3D12_FLOAT32_MAX;
        if (desc.AddressU == D3D12_TEXTURE_ADDRESS_MODE_BORDER || desc.AddressV == D3D12_TEXTURE_ADDRESS_MODE_BORDER || desc.AddressW == D3D12_TEXTURE_ADDRESS_MODE_BORDER)
        {
            ColorToFloat(ss[D3DSAMP_BORDERCOLOR], desc.BorderColor);
        }

        return desc;
    }

    // Shaders with integer or boolean constants, bump mapping states or relatively addressed defs get a copy
    // One per draw, the extras follow the float constants in the order the translator declares them
    D3D12_GPU_VIRTUAL_ADDRESS Device9::UploadExtraConstants(const DecodedShader& decoded, const float (*constants)[4], const int (*integers)[4], const BOOL* booleans)
    {
        UINT floatCount = (UINT)(decoded.maxConstant + 1);
        UINT extraCount = decoded.usesIntegerConstants ? 20 : decoded.usesBumpStates ? MaxTextureStages * 2 : 0;
        UploadAllocation upload = g_Core->AllocateUpload(std::max(floatCount + extraCount, 1u) * 16, D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);
        if (!upload.cpu) return 0;

        memcpy(upload.cpu, constants, floatCount * 16);
        for (const DecodedShader::Constant& constant : decoded.relativeDefines)
        {
            memcpy(upload.cpu + constant.reg * 16, constant.values, 16);
        }

        uint8_t* extra = upload.cpu + floatCount * 16;
        if (decoded.usesIntegerConstants)
        {
            memcpy(extra, integers, 16 * 16);
            memcpy(extra + 16 * 16, booleans, 16 * sizeof(BOOL));
        }
        else if (decoded.usesBumpStates)
        {
            for (UINT stage = 0; stage < MaxTextureStages; stage++)
            {
                memcpy(extra + stage * 16, &state.stageStates[stage][D3DTSS_BUMPENVMAT00], 16);
                memcpy(extra + (MaxTextureStages + stage) * 16, &state.stageStates[stage][D3DTSS_BUMPENVLSCALE], 8);
            }
        }

        return upload.gpu;
    }

    void Device9::FillFixedFunctionConstants(FixedFunctionConstants& constants, VertexDeclaration9* declaration)
    {
        memset(&constants, 0, sizeof(constants));
        const DWORD* rs = state.renderStates;

        DWORD planes = rs[D3DRS_CLIPPLANEENABLE];
        for (UINT i = 0; i < MaxClipPlanes; i++)
        {
            memcpy(constants.clipPlanes[i], state.clipPlanes[i], sizeof(float) * 4);
            constants.clipEnable[i / 4][i % 4] = (planes & (1u << i)) ? 1.0f : 0.0f;
        }

        if (rs[D3DRS_ALPHATESTENABLE] && rs[D3DRS_ALPHAFUNC] != D3DCMP_ALWAYS)
        {
            constants.alphaTest[0] = 1.0f;
            constants.alphaTest[1] = (float)rs[D3DRS_ALPHAFUNC];
            constants.alphaTest[2] = (float)(rs[D3DRS_ALPHAREF] & 0xFF);
        }

        // FEAR relies on linear table fog after its shaders
        if (rs[D3DRS_FOGENABLE] && rs[D3DRS_FOGTABLEMODE] != D3DFOG_NONE)
        {
            if (rs[D3DRS_FOGTABLEMODE] != D3DFOG_LINEAR)
            {
                LogOnce("FogMode", "Fog mode %u is drawn as linear fog", (unsigned)rs[D3DRS_FOGTABLEMODE]);
            }

            float start = DwordToFloat(rs[D3DRS_FOGSTART]), end = DwordToFloat(rs[D3DRS_FOGEND]);
            constants.fog[0] = 1.0f;
            constants.fog[1] = start;
            constants.fog[2] = end;
            constants.fog[3] = end != start ? 1.0f / (end - start) : 1e30f;
        }

        ColorToFloat(rs[D3DRS_FOGCOLOR], constants.fogColor);
        ColorToFloat(rs[D3DRS_TEXTUREFACTOR], constants.textureFactor);

        for (UINT stage = 0; stage < 2; stage++)
        {
            const DWORD* ts = state.stageStates[stage];
            constants.stage[stage][0] = (float)ts[D3DTSS_COLOROP];
            constants.stage[stage][1] = (float)ts[D3DTSS_COLORARG1];
            constants.stage[stage][2] = (float)ts[D3DTSS_COLORARG2];
            constants.stage[stage][3] = (float)ts[D3DTSS_ALPHAOP];
            constants.stageArgs[stage][0] = (float)ts[D3DTSS_ALPHAARG1];
            constants.stageArgs[stage][1] = (float)ts[D3DTSS_ALPHAARG2];
            constants.stageArgs[stage][2] = state.textures[stage] ? 1.0f : 0.0f;
        }

        for (const D3DVERTEXELEMENT9& element : declaration->elements)
        {
            if (element.Usage == D3DDECLUSAGE_COLOR && element.UsageIndex < 2)
            {
                constants.stageArgs[element.UsageIndex][3] = 1.0f;
            }
        }

        const D3DVIEWPORT9& viewport = state.viewport;
        constants.viewport[0] = (float)viewport.X;
        constants.viewport[1] = (float)viewport.Y;
        constants.viewport[2] = viewport.Width ? 1.0f / viewport.Width : 0.0f;
        constants.viewport[3] = viewport.Height ? 1.0f / viewport.Height : 0.0f;

        if (!state.vertexShader && !declaration->isPretransformed)
        {
            D3DMATRIX matrix = MultiplyMatrix(MultiplyMatrix(transforms[D3DTS_WORLDMATRIX(0)], transforms[D3DTS_VIEW]), transforms[D3DTS_PROJECTION]);
            for (int row = 0; row < 4; row++)
            {
                for (int column = 0; column < 4; column++)
                {
                    constants.worldViewProj[row][column] = matrix.m[column][row];
                }
            }
        }
    }

    void Device9::FillPipelineKey(PipelineKey& key, Surface9* depth, UINT targetCount)
    {
        const DWORD* rs = state.renderStates;

        key.renderTargetCount = (UINT8)targetCount;
        for (UINT i = 0; i < targetCount; i++)
        {
            DXGI_FORMAT format = m_renderTargets[i]->image->format->rtv;
            key.renderTargetFormats[i] = (UINT8)(rs[D3DRS_SRGBWRITEENABLE] ? GetSrgbFormat(format) : format);
            key.writeMask[i] = (UINT8)((i == 0 ? rs[D3DRS_COLORWRITEENABLE] : rs[D3DRS_COLORWRITEENABLE1 + i - 1]) & 0xF);
        }

        key.sampleCount = (UINT8)m_renderTargets[0]->image->samples;

        // Disabled states are stored with fixed values, so they don't make new pipelines
        key.blendEnable = rs[D3DRS_ALPHABLENDENABLE] ? 1 : 0;
        key.srcBlend = key.srcBlendAlpha = D3D12_BLEND_ONE;
        key.destBlend = key.destBlendAlpha = D3D12_BLEND_ZERO;
        key.blendOp = key.blendOpAlpha = D3D12_BLEND_OP_ADD;
        if (key.blendEnable)
        {
            auto fillBlendFactors = [](DWORD source, DWORD dest, UINT8& outSource, UINT8& outDest)
            {
                if (source == D3DBLEND_BOTHSRCALPHA)
                {
                    source = D3DBLEND_SRCALPHA;
                    dest = D3DBLEND_INVSRCALPHA;
                }
                else if (source == D3DBLEND_BOTHINVSRCALPHA)
                {
                    source = D3DBLEND_INVSRCALPHA;
                    dest = D3DBLEND_SRCALPHA;
                }

                // D3D9 only defines the BOTH modes for the source and D3D12 has no value for them
                // As a destination they give the factor they are named after, like in DXVK
                if (dest == D3DBLEND_BOTHSRCALPHA)
                {
                    dest = D3DBLEND_SRCALPHA;
                }
                else if (dest == D3DBLEND_BOTHINVSRCALPHA)
                {
                    dest = D3DBLEND_INVSRCALPHA;
                }

                outSource = (UINT8)std::clamp<DWORD>(source, D3DBLEND_ZERO, D3DBLEND_INVBLENDFACTOR);
                outDest = (UINT8)std::clamp<DWORD>(dest, D3DBLEND_ZERO, D3DBLEND_INVBLENDFACTOR);
            };

            fillBlendFactors(rs[D3DRS_SRCBLEND], rs[D3DRS_DESTBLEND], key.srcBlend, key.destBlend);
            key.blendOp = (UINT8)std::clamp<DWORD>(rs[D3DRS_BLENDOP], D3DBLENDOP_ADD, D3DBLENDOP_MAX);
            if (rs[D3DRS_SEPARATEALPHABLENDENABLE])
            {
                fillBlendFactors(rs[D3DRS_SRCBLENDALPHA], rs[D3DRS_DESTBLENDALPHA], key.srcBlendAlpha, key.destBlendAlpha);
                key.blendOpAlpha = (UINT8)std::clamp<DWORD>(rs[D3DRS_BLENDOPALPHA], D3DBLENDOP_ADD, D3DBLENDOP_MAX);
            }
            else
            {
                key.srcBlendAlpha = key.srcBlend;
                key.destBlendAlpha = key.destBlend;
                key.blendOpAlpha = key.blendOp;
            }
        }

        key.depthFunc = key.stencilFunc = key.ccwFunc = D3D12_COMPARISON_FUNC_ALWAYS;
        key.stencilFail = key.stencilDepthFail = key.stencilPass = D3D12_STENCIL_OP_KEEP;
        key.ccwFail = key.ccwDepthFail = key.ccwPass = D3D12_STENCIL_OP_KEEP;
        key.stencilReadMask = key.stencilWriteMask = 0xFF;
        if (depth)
        {
            key.depthFormat = (UINT8)depth->image->format->dsv;
            key.depthEnable = rs[D3DRS_ZENABLE] != D3DZB_FALSE ? 1 : 0;
            key.depthWrite = key.depthEnable && rs[D3DRS_ZWRITEENABLE] ? 1 : 0;
            if (key.depthEnable)
            {
                key.depthFunc = (UINT8)std::clamp<DWORD>(rs[D3DRS_ZFUNC], D3DCMP_NEVER, D3DCMP_ALWAYS);
            }

            // FEAR turns the depth bounds test on with the NVDB render state while it draws a light
            // The render states 182 and 183 hold the depth range
            key.depthBounds = g_Core->isDepthBoundsSupported && rs[D3DRS_ADAPTIVETESS_X] == MAKEFOURCC('N', 'V', 'D', 'B') ? 1 : 0;

            key.stencilEnable = rs[D3DRS_STENCILENABLE] ? 1 : 0;
            if (key.stencilEnable)
            {
                key.stencilFunc = (UINT8)std::clamp<DWORD>(rs[D3DRS_STENCILFUNC], D3DCMP_NEVER, D3DCMP_ALWAYS);
                key.stencilFail = (UINT8)std::clamp<DWORD>(rs[D3DRS_STENCILFAIL], D3DSTENCILOP_KEEP, D3DSTENCILOP_DECR);
                key.stencilDepthFail = (UINT8)std::clamp<DWORD>(rs[D3DRS_STENCILZFAIL], D3DSTENCILOP_KEEP, D3DSTENCILOP_DECR);
                key.stencilPass = (UINT8)std::clamp<DWORD>(rs[D3DRS_STENCILPASS], D3DSTENCILOP_KEEP, D3DSTENCILOP_DECR);
                key.stencilReadMask = (UINT8)rs[D3DRS_STENCILMASK];
                key.stencilWriteMask = (UINT8)rs[D3DRS_STENCILWRITEMASK];

                // With D3DCULL_CCW the front faces are clockwise, the CCW states are for the back faces
                key.twoSided = rs[D3DRS_TWOSIDEDSTENCILMODE] ? 1 : 0;
                if (key.twoSided)
                {
                    key.ccwFunc = (UINT8)std::clamp<DWORD>(rs[D3DRS_CCW_STENCILFUNC], D3DCMP_NEVER, D3DCMP_ALWAYS);
                    key.ccwFail = (UINT8)std::clamp<DWORD>(rs[D3DRS_CCW_STENCILFAIL], D3DSTENCILOP_KEEP, D3DSTENCILOP_DECR);
                    key.ccwDepthFail = (UINT8)std::clamp<DWORD>(rs[D3DRS_CCW_STENCILZFAIL], D3DSTENCILOP_KEEP, D3DSTENCILOP_DECR);
                    key.ccwPass = (UINT8)std::clamp<DWORD>(rs[D3DRS_CCW_STENCILPASS], D3DSTENCILOP_KEEP, D3DSTENCILOP_DECR);
                }
            }
        }

        DWORD cull = rs[D3DRS_CULLMODE];
        key.cullMode = (UINT8)(cull == D3DCULL_CW ? D3D12_CULL_MODE_FRONT : cull == D3DCULL_CCW ? D3D12_CULL_MODE_BACK : D3D12_CULL_MODE_NONE);
        key.fillMode = (UINT8)(rs[D3DRS_FILLMODE] == D3DFILL_WIREFRAME ? D3D12_FILL_MODE_WIREFRAME : D3D12_FILL_MODE_SOLID);

        // D3D9 gives the depth bias in depth units, D3D12 in steps of the depth format
        if (depth)
        {
            D3DFORMAT format = depth->image->d3dFormat;
            float scale = (format == D3DFMT_D16 || format == D3DFMT_D16_LOCKABLE) ? 65535.0f : (format == D3DFMT_D32 || format == D3DFMT_D32F_LOCKABLE) ? 8388608.0f : 16777215.0f;
            key.depthBias = (INT32)std::lround(DwordToFloat(rs[D3DRS_DEPTHBIAS]) * scale);
            key.slopeScaledDepthBias = DwordToFloat(rs[D3DRS_SLOPESCALEDEPTHBIAS]);
        }
    }

    HRESULT Device9::Draw(D3DPRIMITIVETYPE type, const DrawCall& call)
    {
        if (call.primitiveCount == 0 || g_Core->isDeviceRemoved || m_isLost) return D3D_OK;

        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

        // Long frames are sent in parts, so the GPU starts before Present
        if (m_listFence != g_Core->PendingFence())
        {
            m_listFence = g_Core->PendingFence();
            m_listDraws = 0;
        }
        else if (++m_listDraws >= 1024 && (m_listDraws & 63) == 0 && (!m_presentThread || WaitForSingleObject(m_present->done, 0) == WAIT_OBJECT_0))
        {
            // Not while the previous frame still presents, ReShade's effects for it would follow this part
            g_Core->Submit();
        }

        VertexDeclaration9* declaration = state.declaration;
        Surface9* target = m_renderTargets[0];
        if (!declaration || !target)
        {
            LogOnce("DrawState", "Draws without a vertex declaration or render target are skipped");
            return D3D_OK;
        }

        // A D3DUSAGE_AUTOGENMIPMAP texture gets its levels before it is read, as with D3D9 drivers
        DWORD staleStages = g_Core->staleMipImages ? (state.pixelShader ? state.pixelShader->decoded.samplerMask : 0x3) : 0;
        DWORD stage = 0;
        while (_BitScanForward(&stage, staleStages))
        {
            staleStages &= staleStages - 1;
            Image* image = GetTextureImage(state.textures[stage]);
            if (image && image->hasStaleMips)
            {
                GenerateMips(image);
            }
        }

        D3D12_PRIMITIVE_TOPOLOGY topology;
        D3D12_PRIMITIVE_TOPOLOGY_TYPE topologyType;
        switch (type)
        {
            case D3DPT_POINTLIST: topology = D3D_PRIMITIVE_TOPOLOGY_POINTLIST; topologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT; break;
            case D3DPT_LINELIST: topology = D3D_PRIMITIVE_TOPOLOGY_LINELIST; topologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE; break;
            case D3DPT_LINESTRIP: topology = D3D_PRIMITIVE_TOPOLOGY_LINESTRIP; topologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE; break;
            case D3DPT_TRIANGLELIST: topology = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST; topologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE; break;
            case D3DPT_TRIANGLESTRIP: topology = D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP; topologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE; break;
            case D3DPT_TRIANGLEFAN: topology = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST; topologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE; break;
            default: return D3DERR_INVALIDCALL;
        }

        VertexShader9* vertexShader = state.vertexShader;
        PixelShader9* pixelShader = state.pixelShader;

        UINT integerInputs = 0, streams = 0;
        UINT layoutId = GetInputLayout(vertexShader, declaration, integerInputs, streams);
        UINT vsId = vertexShader ? vertexShader->GetVariant(integerInputs, nullptr) : g_Core->ffVertexShader[declaration->isPretransformed ? 1 : 0];

        // Same conditions as in FillFixedFunctionConstants
        const DWORD* rs = state.renderStates;
        UINT features = 0;
        if (rs[D3DRS_ALPHATESTENABLE] && rs[D3DRS_ALPHAFUNC] != D3DCMP_ALWAYS)
        {
            features |= PixelAlphaTest;
        }

        if (rs[D3DRS_CLIPPLANEENABLE] & ((1u << MaxClipPlanes) - 1))
        {
            features |= PixelClipPlanes;
        }

        // Only ps_1_x takes the texture types from what is bound
        UINT boundTypes[MaxSamplers];
        bool usesBoundTypes = pixelShader && pixelShader->decoded.major == 1;
        for (UINT i = 0; i < MaxSamplers; i++)
        {
            boundTypes[i] = usesBoundTypes ? TextureTypeOf(GetTextureImage(state.textures[i])) : 2;
        }

        // tex of ps_1_1 to 1_3 divides by the last coordinate with D3DTTFF_PROJECTED, D3DTTFF_COUNT1 has none
        // Stages the shader doesn't sample and cube maps are never divided, they make no variant of their own
        UINT psOptions = features;
        if (usesBoundTypes && pixelShader->decoded.minor < 4)
        {
            for (UINT i = 0; i < 4; i++)
            {
                DWORD flags = state.stageStates[i][D3DTSS_TEXTURETRANSFORMFLAGS];
                if ((flags & D3DTTFF_PROJECTED) && (pixelShader->decoded.samplerMask & (1u << i)) && boundTypes[i] != 3)
                {
                    DWORD count = flags & ~D3DTTFF_PROJECTED;
                    psOptions |= std::min<DWORD>(count ? count - 1 : 3, 3) << (PixelProjectedShift + i * 2);
                }
            }
        }

        UINT psId = pixelShader ? pixelShader->GetVariant(psOptions, boundTypes) : g_Core->FixedFunctionPixelShader(features);

        if (!vsId || !psId)
        {
            LogOnce("SkippedDraw", "Draws with shaders that failed to translate are skipped");
            return D3D_OK;
        }

        UINT targetCount = 1;
        while (targetCount < MaxRenderTargets && m_renderTargets[targetCount])
        {
            targetCount++;
        }

        Surface9* depth = m_depthStencil;
        if (depth && depth->image->samples != target->image->samples)
        {
            LogOnce("DepthSamples", "Depth buffer with a different sample count than the render target is not bound");
            depth = nullptr;
        }

        // D3D9 needs a depth buffer as large as the target and D3D12 leaves a smaller one undefined
        // Like Wine, a smaller one is left out
        if (depth && (depth->Width() < target->Width() || depth->Height() < target->Height()))
        {
            LogOnce("DepthSize", "Depth buffer smaller than the render target is not bound");
            depth = nullptr;
        }

        if (m_drawStateDirty || declaration != m_drawDeclaration || depth != m_drawDepth || targetCount != m_drawTargetCount)
        {
            memset(&m_stateKey, 0, sizeof(m_stateKey));
            FillPipelineKey(m_stateKey, depth, targetCount);
            FillFixedFunctionConstants(m_drawConstants, declaration);
            m_fixedFunctionChanged = true;
            m_drawDeclaration = declaration;
            m_drawDepth = depth;
            m_drawTargetCount = targetCount;
            m_drawStateDirty = false;
        }

        PipelineKey key = m_stateKey;
        key.vsId = vsId;
        key.psId = psId;
        key.layoutId = layoutId;
        key.topologyType = (UINT8)topologyType;

        ID3D12PipelineState* pipeline = m_lastPipeline;
        if (!pipeline || memcmp(&key, &m_lastKey, sizeof(key)) != 0)
        {
            pipeline = g_Core->GetPipeline(key);
            if (!pipeline) return D3D_OK;

            m_lastKey = key;
            m_lastPipeline = pipeline;
        }

        // Descriptor tables come first, a full sampler heap waits for the GPU and starts a new command list
        UINT vertexSamplerMask = vertexShader ? vertexShader->decoded.samplerMask & ((1u << MaxVertexSamplers) - 1) : 0;
        D3D12_GPU_DESCRIPTOR_HANDLE vertexSamplerTable = {};
        if (vertexSamplerMask)
        {
            vertexSamplerTable = GetVertexSamplerTable(vertexSamplerMask);
        }

        UINT64 vertexSamplerGeneration = g_Core->samplerGeneration;
        UINT samplerMask = pixelShader ? pixelShader->decoded.samplerMask : 0x3;
        if (m_samplersDirty || samplerMask != m_lastSamplerMask || m_lastSamplerGeneration != g_Core->samplerGeneration)
        {
            D3D12_SAMPLER_DESC samplers[MaxSamplers];
            for (UINT i = 0; i < MaxSamplers; i++)
            {
                samplers[i] = (samplerMask & (1u << i)) ? BuildSampler(i) : DefaultSampler();
            }

            if (m_lastSamplerGeneration != g_Core->samplerGeneration || memcmp(samplers, m_lastSamplers, sizeof(samplers)) != 0)
            {
                m_lastSamplerTable = g_Core->GetSamplerTable(samplers, MaxSamplers);
                m_lastSamplerGeneration = g_Core->samplerGeneration;
                memcpy(m_lastSamplers, samplers, sizeof(samplers));
            }

            m_lastSamplerMask = samplerMask;
            m_samplersDirty = false;
        }

        // The pixel samplers can start the other half of the heap
        if (vertexSamplerMask && vertexSamplerGeneration != g_Core->samplerGeneration)
        {
            vertexSamplerTable = GetVertexSamplerTable(vertexSamplerMask);
        }

        D3D12_GPU_DESCRIPTOR_HANDLE samplerTable = m_lastSamplerTable;
        UINT64 allocationFence = g_Core->PendingFence();

        D3D12_GPU_DESCRIPTOR_HANDLE vertexTextureTable = {};
        if (vertexSamplerMask)
        {
            D3D12_CPU_DESCRIPTOR_HANDLE vertexTextures[MaxSamplers];
            for (UINT i = 0; i < MaxSamplers; i++)
            {
                vertexTextures[i] = (vertexSamplerMask & (1u << i)) ? PrepareTexture(MaxSamplers + i, vertexShader->decoded.samplerTypes[i], targetCount, D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE) : g_Core->nullSrv2D;
            }

            vertexTextureTable = GetTextureTable(vertexTextures);
        }

        // Images only change state in barriers, with none since the last draw the bound ones stay readable
        bool texturesChanged = m_texturesDirty || psId != m_lastTextureShader || g_Core->transitions != m_lastTransitions || m_textureFence != g_Core->PendingFence();

        // Slots after the last sampler the shader reads keep the same null view, so more draws share a table
        DWORD lastSampler = 0;
        UINT samplerCount = _BitScanReverse(&lastSampler, samplerMask) ? lastSampler + 1 : 0;
        D3D12_CPU_DESCRIPTOR_HANDLE textures[MaxSamplers];
        for (UINT i = 0; texturesChanged && i < MaxSamplers; i++)
        {
            if (i >= samplerCount)
            {
                textures[i] = g_Core->nullSrv2D;
                continue;
            }

            UINT declaredType = 2;
            if (pixelShader)
            {
                declaredType = pixelShader->decoded.samplerTypes[i] ? pixelShader->decoded.samplerTypes[i] : boundTypes[i];
            }

            textures[i] = (samplerMask & (1u << i)) ? PrepareTexture(i, declaredType, targetCount, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE) : NullSrv(declaredType);
        }

        if (texturesChanged)
        {
            m_lastTextureTable = GetTextureTable(textures);
            m_textureFence = g_Core->PendingFence();
            m_texturesDirty = false;
            m_lastTextureShader = psId;
            m_lastTransitions = g_Core->transitions;
        }

        D3D12_GPU_DESCRIPTOR_HANDLE textureTable = m_lastTextureTable;

        UINT vertexCount = VertexCount(type, call.primitiveCount);
        D3D12_VERTEX_BUFFER_VIEW userVertices = {};
        if (call.vertexData)
        {
            UploadAllocation upload = g_Core->AllocateUpload(call.vertexDataSize, 16);
            if (!upload.cpu) return D3D_OK;

            memcpy(upload.cpu, call.vertexData, call.vertexDataSize);
            userVertices = { upload.gpu, call.vertexDataSize, call.vertexStride };
        }

        IndexBuffer9* indexBuffer = state.indices;
        const uint8_t* indexSource = nullptr;
        bool isIndex32 = false;
        if (call.indexData)
        {
            indexSource = static_cast<const uint8_t*>(call.indexData);
            isIndex32 = call.indexFormat == D3DFMT_INDEX32;
        }
        else if (call.indexed)
        {
            if (!indexBuffer || !indexBuffer->HasGpu()) return D3D_OK;

            indexSource = indexBuffer->Contents();
            isIndex32 = indexBuffer->format == D3DFMT_INDEX32;
        }

        bool isIndexedDraw = call.indexed;
        UINT indexCount = vertexCount, startIndex = call.startIndex;
        INT baseVertex = call.baseVertex;
        D3D12_INDEX_BUFFER_VIEW indexView = {};

        // D3D12 has no fans, they become lists of 32-bit indices
        if (type == D3DPT_TRIANGLEFAN)
        {
            UINT size = call.primitiveCount * 3 * sizeof(uint32_t);
            UploadAllocation upload = g_Core->AllocateUpload(size, 16);
            if (!upload.cpu) return D3D_OK;

            auto fanIndex = [&](UINT i) -> uint32_t
            {
                if (!call.indexed) return i;
                return isIndex32 ? reinterpret_cast<const uint32_t*>(indexSource)[call.startIndex + i] : reinterpret_cast<const uint16_t*>(indexSource)[call.startIndex + i];
            };

            uint32_t* out = reinterpret_cast<uint32_t*>(upload.cpu);
            for (UINT t = 0; t < call.primitiveCount; t++)
            {
                out[t * 3] = fanIndex(0);
                out[t * 3 + 1] = fanIndex(t + 1);
                out[t * 3 + 2] = fanIndex(t + 2);
            }

            indexView = { upload.gpu, size, DXGI_FORMAT_R32_UINT };
            indexCount = call.primitiveCount * 3;
            startIndex = 0;
            if (!call.indexed)
            {
                baseVertex = (INT)call.startVertex;
            }

            isIndexedDraw = true;
        }
        else if (call.indexData)
        {
            UINT size = indexCount * (isIndex32 ? 4 : 2);
            UploadAllocation upload = g_Core->AllocateUpload(size, 16);
            if (!upload.cpu) return D3D_OK;

            memcpy(upload.cpu, indexSource, size);
            indexView = { upload.gpu, size, isIndex32 ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT };
            startIndex = 0;
        }
        else if (call.indexed)
        {
            indexView = { indexBuffer->GpuAddress(), indexBuffer->length, isIndex32 ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT };
        }

        const FixedFunctionConstants& constants = m_drawConstants;
        if (m_fixedFunctionFence != g_Core->PendingFence() || (m_fixedFunctionChanged && memcmp(&constants, &m_lastFixedFunction, sizeof(constants)) != 0))
        {
            UploadAllocation upload = g_Core->AllocateUpload(sizeof(constants), D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);
            if (!upload.cpu) return D3D_OK;

            memcpy(upload.cpu, &constants, sizeof(constants));
            m_lastFixedFunction = constants;
            m_lastFixedFunctionGpu = upload.gpu;
            m_fixedFunctionFence = g_Core->PendingFence();
        }

        m_fixedFunctionChanged = false;
        UploadAllocation fixedFunction = {};
        fixedFunction.gpu = m_lastFixedFunctionGpu;

        if (m_cacheFence != g_Core->PendingFence())
        {
            m_vsConstantsDirty = true;
            m_psConstantsDirty = true;
        }

        D3D12_GPU_VIRTUAL_ADDRESS vsConstants = fixedFunction.gpu;
        UINT vsCount = vertexShader ? (UINT)(vertexShader->decoded.maxConstant + 1) : 0;
        if (vertexShader && vertexShader->decoded.hasExtraConstants)
        {
            vsConstants = UploadExtraConstants(vertexShader->decoded, state.vsConstants, state.vsConstantsI, state.vsConstantsB);
            if (!vsConstants) return D3D_OK;
        }
        else if (vsCount)
        {
            if (m_vsConstantsDirty || m_vsConstantsSize < vsCount)
            {
                UploadAllocation upload = g_Core->AllocateUpload(vsCount * 16, D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);
                if (!upload.cpu) return D3D_OK;

                memcpy(upload.cpu, state.vsConstants, vsCount * 16);
                m_vsConstantsGpu = upload.gpu;
                m_vsConstantsSize = vsCount;
                m_vsConstantsDirty = false;
            }

            vsConstants = m_vsConstantsGpu;
        }

        D3D12_GPU_VIRTUAL_ADDRESS psConstants = fixedFunction.gpu;
        UINT psCount = pixelShader ? (UINT)(pixelShader->decoded.maxConstant + 1) : 0;
        if (pixelShader && pixelShader->decoded.hasExtraConstants)
        {
            psConstants = UploadExtraConstants(pixelShader->decoded, state.psConstants, state.psConstantsI, state.psConstantsB);
            if (!psConstants) return D3D_OK;
        }
        else if (psCount)
        {
            if (m_psConstantsDirty || m_psConstantsSize < psCount)
            {
                UploadAllocation upload = g_Core->AllocateUpload(psCount * 16, D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);
                if (!upload.cpu) return D3D_OK;

                memcpy(upload.cpu, state.psConstants, psCount * 16);
                m_psConstantsGpu = upload.gpu;
                m_psConstantsSize = psCount;
                m_psConstantsDirty = false;
            }

            psConstants = m_psConstantsGpu;
        }

        m_cacheFence = g_Core->PendingFence();

        // An allocation that waited for the GPU started a new list, which reuses the memory of earlier lists
        // The second time the pools have room, the draw is only skipped if a large upload starts another list
        if (m_cacheFence != allocationFence)
        {
            m_texturesDirty = true;
            m_fixedFunctionFence = 0;
            m_vsConstantsDirty = true;
            m_psConstantsDirty = true;
            if (call.isRepeated)
            {
                LogOnce("RepeatedDraw", "Draws that wait for the GPU twice while allocating are skipped");
                return D3D_OK;
            }

            DrawCall repeated = call;
            repeated.isRepeated = true;
            return Draw(type, repeated);
        }

        ID3D12GraphicsCommandList* list = g_Core->list;
        for (UINT i = 0; i < targetCount; i++)
        {
            g_Core->Transition(m_renderTargets[i]->image->gpu, D3D12_RESOURCE_STATE_RENDER_TARGET);
        }

        if (depth)
        {
            g_Core->Transition(depth->image->gpu, D3D12_RESOURCE_STATE_DEPTH_WRITE);
        }

        g_Core->BindHeaps();
        if (m_boundFence != g_Core->PendingFence())
        {
            memset(&m_bound, 0xFF, sizeof(m_bound));
            m_boundFence = g_Core->PendingFence();
            m_targetsDirty = true;
        }

        if (m_bound.pipeline != pipeline)
        {
            list->SetPipelineState(pipeline);
            m_bound.pipeline = pipeline;
        }

        D3D12_GPU_VIRTUAL_ADDRESS buffers[ROOT_PS_TEXTURES] = { vsConstants, psConstants, fixedFunction.gpu };
        for (UINT i = 0; i < ROOT_PS_TEXTURES; i++)
        {
            if (m_bound.constants[i] == buffers[i]) continue;

            list->SetGraphicsRootConstantBufferView(i, buffers[i]);
            m_bound.constants[i] = buffers[i];
        }

        if (m_bound.textures.ptr != textureTable.ptr)
        {
            list->SetGraphicsRootDescriptorTable(ROOT_PS_TEXTURES, textureTable);
            m_bound.textures = textureTable;
        }

        if (m_bound.samplers.ptr != samplerTable.ptr)
        {
            list->SetGraphicsRootDescriptorTable(ROOT_PS_SAMPLERS, samplerTable);
            m_bound.samplers = samplerTable;
        }

        // GPUs of resource binding tier 1 need every table of the root signature set
        if (!vertexSamplerMask && m_bound.vertexTextures.ptr == UINT64_MAX)
        {
            vertexTextureTable = textureTable;
            vertexSamplerTable = samplerTable;
        }

        if (vertexTextureTable.ptr && m_bound.vertexTextures.ptr != vertexTextureTable.ptr)
        {
            list->SetGraphicsRootDescriptorTable(ROOT_VS_TEXTURES, vertexTextureTable);
            m_bound.vertexTextures = vertexTextureTable;
        }

        if (vertexSamplerTable.ptr && m_bound.vertexSamplers.ptr != vertexSamplerTable.ptr)
        {
            list->SetGraphicsRootDescriptorTable(ROOT_VS_SAMPLERS, vertexSamplerTable);
            m_bound.vertexSamplers = vertexSamplerTable;
        }

        if (m_targetsDirty)
        {
            BindRenderTargets(targetCount, depth);
            m_targetsDirty = false;
        }

        UINT stencilRef = state.renderStates[D3DRS_STENCILREF] & 0xFF;
        if (m_bound.stencilRef != stencilRef)
        {
            list->OMSetStencilRef(stencilRef);
            m_bound.stencilRef = stencilRef;
        }

        // The range FEAR gives for a light can reach past the depth buffer, D3D12 needs 0 <= min <= max <= 1
        if (key.depthBounds)
        {
            float minDepth = DwordToFloat(state.renderStates[D3DRS_ADAPTIVETESS_Z]);
            float maxDepth = DwordToFloat(state.renderStates[D3DRS_ADAPTIVETESS_W]);
            minDepth = minDepth > 0.0f ? std::min(minDepth, 1.0f) : 0.0f;
            maxDepth = maxDepth > minDepth ? std::min(maxDepth, 1.0f) : minDepth;
            if (m_bound.depthBounds[0] != minDepth || m_bound.depthBounds[1] != maxDepth)
            {
                g_Core->list1->OMSetDepthBounds(minDepth, maxDepth);
                m_bound.depthBounds[0] = minDepth;
                m_bound.depthBounds[1] = maxDepth;
            }
        }

        if (m_bound.blendFactor != state.renderStates[D3DRS_BLENDFACTOR])
        {
            float blendFactor[4];
            ColorToFloat(state.renderStates[D3DRS_BLENDFACTOR], blendFactor);
            list->OMSetBlendFactor(blendFactor);
            m_bound.blendFactor = state.renderStates[D3DRS_BLENDFACTOR];
        }

        DWORD slot = 0;
        for (UINT remaining = streams; _BitScanForward(&slot, remaining); remaining &= remaining - 1)
        {
            D3D12_VERTEX_BUFFER_VIEW view = {};
            if (slot == NullStreamSlot)
            {
                view = { g_Core->nullVertexBuffer.resource->GetGPUVirtualAddress(), 256, 0 };
            }
            else if (slot == 0 && call.vertexData)
            {
                view = userVertices;
            }
            else if (slot < MaxStreams)
            {
                const DeviceState::Stream& stream = state.streams[slot];
                if (stream.buffer && stream.buffer->HasGpu() && stream.offset < stream.buffer->length)
                {
                    if (stream.buffer->isDynamic)
                    {
                        stream.buffer->MarkUsed();
                    }
                    else
                    {
                        g_Core->Transition(stream.buffer->gpu, D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);
                    }

                    view = { stream.buffer->GpuAddress() + stream.offset, stream.buffer->length - stream.offset, stream.stride };
                }
            }

            if (memcmp(&m_bound.streams[slot], &view, sizeof(view)) != 0)
            {
                list->IASetVertexBuffers(slot, 1, &view);
                m_bound.streams[slot] = view;
            }
        }

        if (m_bound.topology != topology)
        {
            list->IASetPrimitiveTopology(topology);
            m_bound.topology = topology;
        }

        if (isIndexedDraw)
        {
            if (call.indexed && !call.indexData && type != D3DPT_TRIANGLEFAN)
            {
                if (indexBuffer->isDynamic)
                {
                    indexBuffer->MarkUsed();
                }
                else
                {
                    g_Core->Transition(indexBuffer->gpu, D3D12_RESOURCE_STATE_INDEX_BUFFER);
                }
            }

            if (memcmp(&m_bound.indices, &indexView, sizeof(indexView)) != 0)
            {
                list->IASetIndexBuffer(&indexView);
                m_bound.indices = indexView;
            }

            list->DrawIndexedInstanced(indexCount, 1, startIndex, baseVertex, 0);
        }
        else
        {
            list->DrawInstanced(vertexCount, 1, call.startVertex, 0);
        }

        return D3D_OK;
    }

    void Device9::BindRenderTargets(UINT targetCount, Surface9* depth)
    {
        ID3D12GraphicsCommandList* list = g_Core->list;

        D3D12_CPU_DESCRIPTOR_HANDLE views[MaxRenderTargets];
        for (UINT i = 0; i < targetCount; i++)
        {
            views[i] = m_renderTargets[i]->image->GetView(m_renderTargets[i]->Subresource(), state.renderStates[D3DRS_SRGBWRITEENABLE] != 0);
        }

        D3D12_CPU_DESCRIPTOR_HANDLE depthView = {};
        if (depth)
        {
            depthView = depth->image->GetView(depth->Subresource());
        }

        // A view freed since can have come back with the same handle for another surface
        if (m_boundTargetFrees != g_Core->targetFrees)
        {
            m_bound.targetCount = UINT_MAX;
            m_boundTargetFrees = g_Core->targetFrees;
        }

        if (m_bound.targetCount != targetCount || memcmp(m_bound.targets, views, targetCount * sizeof(views[0])) != 0 || m_bound.depth.ptr != depthView.ptr)
        {
            list->OMSetRenderTargets(targetCount, views, FALSE, depth ? &depthView : nullptr);
            m_bound.targetCount = targetCount;
            memcpy(m_bound.targets, views, targetCount * sizeof(views[0]));
            m_bound.depth = depthView;
        }

        const D3DVIEWPORT9& viewport = state.viewport;
        D3D12_VIEWPORT area = { (float)viewport.X, (float)viewport.Y, (float)viewport.Width, (float)viewport.Height, viewport.MinZ, viewport.MaxZ };
        if (memcmp(&m_bound.viewport, &area, sizeof(area)) != 0)
        {
            list->RSSetViewports(1, &area);
            m_bound.viewport = area;
        }

        // D3D9 clips to the viewport, D3D12 only to the scissor rectangle
        Surface9* target = m_renderTargets[0];
        RECT scissor = { (LONG)viewport.X, (LONG)viewport.Y, (LONG)(viewport.X + viewport.Width), (LONG)(viewport.Y + viewport.Height) };
        RECT bounds = { 0, 0, (LONG)target->Width(), (LONG)target->Height() };
        if (state.renderStates[D3DRS_SCISSORTESTENABLE])
        {
            IntersectRect(&scissor, &scissor, &state.scissor);
        }

        if (!IntersectRect(&scissor, &scissor, &bounds))
        {
            scissor = {};
        }

        D3D12_RECT rect = { scissor.left, scissor.top, scissor.right, scissor.bottom };
        if (memcmp(&m_bound.scissor, &rect, sizeof(rect)) != 0)
        {
            list->RSSetScissorRects(1, &rect);
            m_bound.scissor = rect;
        }
    }

    D3D12_CPU_DESCRIPTOR_HANDLE Device9::PrepareTexture(UINT slot, UINT declaredType, UINT targetCount, D3D12_RESOURCE_STATES resourceState)
    {
        // A texture that is also a render target of this draw is undefined in D3D9 and invalid in D3D12
        Image* image = GetTextureImage(state.textures[slot]);
        bool isUsable = image && image->hasSrv && TextureTypeOf(image) == declaredType;
        for (UINT t = 0; isUsable && t < targetCount; t++)
        {
            if (m_renderTargets[t]->image.get() == image)
            {
                isUsable = false;
            }
        }

        if (!isUsable) return NullSrv(declaredType);

        g_Core->Transition(image->gpu, resourceState);
        return image->GetSrv(state.samplerStates[slot][D3DSAMP_SRGBTEXTURE] != 0);
    }

    D3D12_GPU_DESCRIPTOR_HANDLE Device9::GetVertexSamplerTable(UINT samplerMask)
    {
        D3D12_SAMPLER_DESC samplers[MaxSamplers];
        for (UINT i = 0; i < MaxSamplers; i++)
        {
            samplers[i] = (samplerMask & (1u << i)) ? BuildSampler(MaxSamplers + i) : DefaultSampler();
        }

        return g_Core->GetSamplerTable(samplers, MaxSamplers);
    }

    // Shader-visible descriptors belong to a command list, a table is only reused in the list it was made in
    D3D12_GPU_DESCRIPTOR_HANDLE Device9::GetTextureTable(const D3D12_CPU_DESCRIPTOR_HANDLE* textures)
    {
        if (m_textureTablesFence != g_Core->PendingFence() || m_textureTablesFrees != g_Core->srvFrees)
        {
            m_textureTablesStamp++;
            m_textureTablesFence = g_Core->PendingFence();
            m_textureTablesFrees = g_Core->srvFrees;
        }

        UINT hash = HashHelper::FNV_OFFSET_BASIS;
        for (UINT i = 0; i < MaxSamplers; i++)
        {
            hash = (hash ^ (UINT)textures[i].ptr) * HashHelper::FNV_PRIME;
        }

        TextureTable& entry = m_textureTables[(hash ^ (hash >> 16)) % TextureTableCount];
        if (entry.stamp == m_textureTablesStamp && memcmp(entry.textures, textures, sizeof(entry.textures)) == 0) return entry.table;

        D3D12_CPU_DESCRIPTOR_HANDLE cpuStart;
        D3D12_GPU_DESCRIPTOR_HANDLE table = g_Core->AllocateShaderVisible(MaxSamplers, cpuStart);
        UINT sizes[MaxSamplers];
        for (UINT& size : sizes)
        {
            size = 1;
        }

        UINT destSize = MaxSamplers;
        g_Core->device->CopyDescriptors(1, &cpuStart, &destSize, MaxSamplers, textures, sizes, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

        // Waiting for a free page can start a new command list, the table belongs to that one
        if (m_textureTablesFence != g_Core->PendingFence())
        {
            m_textureTablesStamp++;
            m_textureTablesFence = g_Core->PendingFence();
        }

        memcpy(entry.textures, textures, sizeof(entry.textures));
        entry.table = table;
        entry.stamp = m_textureTablesStamp;
        return table;
    }

    HRESULT STDMETHODCALLTYPE Device9::DrawPrimitive(D3DPRIMITIVETYPE type, UINT startVertex, UINT primitiveCount)
    {
        DrawCall call = {};
        call.primitiveCount = primitiveCount;
        call.startVertex = startVertex;
        return Draw(type, call);
    }

    HRESULT STDMETHODCALLTYPE Device9::DrawIndexedPrimitive(D3DPRIMITIVETYPE type, INT baseVertex, UINT minVertex, UINT numVertices, UINT startIndex, UINT primitiveCount)
    {
        DrawCall call = {};
        call.primitiveCount = primitiveCount;
        call.indexed = true;
        call.baseVertex = baseVertex;
        call.startIndex = startIndex;
        return Draw(type, call);
    }

    // D3D9 unbinds stream 0 and the indices after user pointer draws
    HRESULT STDMETHODCALLTYPE Device9::DrawPrimitiveUP(D3DPRIMITIVETYPE type, UINT primitiveCount, const void* data, UINT stride)
    {
        if (!data || !stride) return D3DERR_INVALIDCALL;

        DrawCall call = {};
        call.primitiveCount = primitiveCount;
        call.vertexData = data;
        call.vertexDataSize = VertexCount(type, primitiveCount) * stride;
        call.vertexStride = stride;
        HRESULT hr = Draw(type, call);

        SetStreamSource(0, nullptr, 0, 0);
        return hr;
    }

    HRESULT STDMETHODCALLTYPE Device9::DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE type, UINT minVertex, UINT numVertices, UINT primitiveCount, const void* indexData, D3DFORMAT indexFormat, const void* vertexData, UINT stride)
    {
        if (!indexData || !vertexData || !stride) return D3DERR_INVALIDCALL;

        DrawCall call = {};
        call.primitiveCount = primitiveCount;
        call.indexed = true;
        call.vertexData = vertexData;
        call.vertexDataSize = (minVertex + numVertices) * stride;
        call.vertexStride = stride;
        call.indexData = indexData;
        call.indexFormat = indexFormat;
        HRESULT hr = Draw(type, call);

        SetStreamSource(0, nullptr, 0, 0);
        SetIndices(nullptr);
        return hr;
    }

    HRESULT STDMETHODCALLTYPE Device9::ProcessVertices(UINT sourceStart, UINT destIndex, UINT count, IDirect3DVertexBuffer9* dest, IDirect3DVertexDeclaration9* declaration, DWORD flags)
    {
        LogOnce("ProcessVertices", "ProcessVertices is not supported");
        return D3DERR_INVALIDCALL;
    }

    HRESULT STDMETHODCALLTYPE Device9::DrawRectPatch(UINT handle, const float* segments, const D3DRECTPATCH_INFO* info)
    {
        return D3DERR_INVALIDCALL;
    }

    HRESULT STDMETHODCALLTYPE Device9::DrawTriPatch(UINT handle, const float* segments, const D3DTRIPATCH_INFO* info)
    {
        return D3DERR_INVALIDCALL;
    }

    HRESULT STDMETHODCALLTYPE Device9::DeletePatch(UINT handle)
    {
        return D3DERR_INVALIDCALL;
    }
}
