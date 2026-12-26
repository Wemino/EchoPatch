#pragma once

#include <cmath>
#include "../../Globals.cpp"
#include "../../Addresses.cpp"
#include "../../Shaders/windowed_gamma_cso.hpp"
#include "../Graphics/ScreenPass.cpp"

BOOL(WINAPI* ori_AdjustWindowRect)(LPRECT, DWORD, BOOL);

static BOOL WINAPI AdjustWindowRect_Hook(LPRECT lpRect, DWORD dwStyle, BOOL bMenu)
{
    if (dwStyle == 0xCF0000)
    {
        dwStyle = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    }

    return ori_AdjustWindowRect(lpRect, dwStyle, bMenu);
}

// ===========================
// WindowedFixes
// ===========================

static constexpr float MIN_GAMMA_CHANGE = 0.001f;

static const float* s_gammaRed = nullptr;
static const float* s_gammaGreen = nullptr;
static const float* s_gammaBlue = nullptr;
static IDirect3DDevice9* s_gammaDevice = nullptr;
static IDirect3DTexture9* s_gammaTexture = nullptr;
static IDirect3DSurface9* s_gammaSurface = nullptr;
static IDirect3DPixelShader9* s_gammaPixelShader = nullptr;
static D3DFORMAT s_gammaFormat = D3DFMT_UNKNOWN;
static UINT s_gammaWidth = 0;
static UINT s_gammaHeight = 0;
static bool s_gammaFailed = false;
static const int* cursorCenter = nullptr;

// The game moves the cursor back to the center once per frame, a click in between can hit another window
static void KeepCursorInWindow()
{
    static bool isCursorClipped = false;
    static RECT clip{};

    bool isCursorLocked = cursorCenter && *cursorCenter != 0 && g_State.isWindowed && GetForegroundWindow() == g_State.hWnd;
    if (isCursorLocked)
    {
        RECT client{};
        GetClientRect(g_State.hWnd, &client);
        MapWindowPoints(g_State.hWnd, nullptr, reinterpret_cast<POINT*>(&client), 2);
        ClipCursor(&client);
        GetClipCursor(&clip);
    }
    else if (isCursorClipped && g_State.isWindowed)
    {
        // The program now in front can have its own clip
        RECT current{};
        if (GetClipCursor(&current) && EqualRect(&current, &clip))
        {
            ClipCursor(nullptr);
        }
    }

    isCursorClipped = isCursorLocked;
}

static void ReleaseWindowedGamma()
{
    if (s_gammaSurface) s_gammaSurface->Release();
    if (s_gammaTexture) s_gammaTexture->Release();
    if (s_gammaPixelShader) s_gammaPixelShader->Release();

    s_gammaDevice = nullptr;
    s_gammaSurface = nullptr;
    s_gammaTexture = nullptr;
    s_gammaPixelShader = nullptr;
    s_gammaFormat = D3DFMT_UNKNOWN;
    s_gammaWidth = 0;
    s_gammaHeight = 0;
    s_gammaFailed = false;
}

static bool CreateWindowedGamma(IDirect3DDevice9* device, const D3DSURFACE_DESC& desc)
{
    if (device == s_gammaDevice && desc.Format == s_gammaFormat && desc.Width == s_gammaWidth && desc.Height == s_gammaHeight)
        return !s_gammaFailed;

    ReleaseWindowedGamma();
    s_gammaDevice = device;
    s_gammaFormat = desc.Format;
    s_gammaWidth = desc.Width;
    s_gammaHeight = desc.Height;
    s_gammaFailed = true;

    D3DCAPS9 caps;
    if (FAILED(device->GetDeviceCaps(&caps)) || caps.PixelShaderVersion < D3DPS_VERSION(2, 0))
        return false;

    if (FAILED(device->CreateTexture(desc.Width, desc.Height, 1, D3DUSAGE_RENDERTARGET, desc.Format, D3DPOOL_DEFAULT, &s_gammaTexture, nullptr)) ||
        FAILED(s_gammaTexture->GetSurfaceLevel(0, &s_gammaSurface)) ||
        FAILED(device->CreatePixelShader(reinterpret_cast<const DWORD*>(WindowedGammaPS_cso), &s_gammaPixelShader)))
    {
        return false;
    }

    s_gammaFailed = false;
    return true;
}

static void DrawWindowedGamma()
{
    // Direct3D 9 ignores the gamma ramp in windowed mode, DX12 mode applies it itself
    if (EnableDX12 || !g_State.isWindowed) return;

    float gamma[3] = { *s_gammaRed, *s_gammaGreen, *s_gammaBlue };
    if (std::fabs(gamma[0] - 1.0f) < MIN_GAMMA_CHANGE && std::fabs(gamma[1] - 1.0f) < MIN_GAMMA_CHANGE && std::fabs(gamma[2] - 1.0f) < MIN_GAMMA_CHANGE)
        return;

    IDirect3DDevice9* device = GetRendererDevice();
    IDirect3DSurface9* backBuffer = nullptr;
    if (!device || FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backBuffer))) return;

    D3DSURFACE_DESC desc;
    if (FAILED(backBuffer->GetDesc(&desc)) ||
        !CreateWindowedGamma(device, desc) ||
        FAILED(device->StretchRect(backBuffer, nullptr, s_gammaSurface, nullptr, D3DTEXF_NONE)) ||
        FAILED(device->BeginScene()))
    {
        backBuffer->Release();
        return;
    }

    ScreenPass pass;
    BeginScreenPass(device, backBuffer, desc, s_gammaTexture, pass);
    device->SetVertexShader(nullptr);
    device->SetPixelShader(s_gammaPixelShader);
    device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);

    // The ramp of 'SetGamma' is pow(x, 1 / gamma)
    const float constants[4] = { 1.0f / gamma[0], 1.0f / gamma[1], 1.0f / gamma[2], 1.0f };
    device->SetPixelShaderConstantF(0, constants, 1);

    float right = desc.Width - 0.5f;
    float bottom = desc.Height - 0.5f;
    const float quad[4][6] =
    {
        { -0.5f, -0.5f, 0.0f, 1.0f, 0.0f, 0.0f },
        { right, -0.5f, 0.0f, 1.0f, 1.0f, 0.0f },
        { -0.5f, bottom, 0.0f, 1.0f, 0.0f, 1.0f },
        { right, bottom, 0.0f, 1.0f, 1.0f, 1.0f },
    };
    device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(quad[0]));
    device->EndScene();
    EndScreenPass(device, pass);
    backBuffer->Release();
}

static void ApplyWindowedFixes()
{
    if (!WindowedFixes) return;

    HookHelper::ApplyHookAPI(L"user32.dll", "AdjustWindowRect", &AdjustWindowRect_Hook, (LPVOID*)&ori_AdjustWindowRect);

    // Remove 'DISCL_NOWINKEY'
    MemoryHelper::WriteMemory<uint8_t>(GetAddress(Addr::DisableNoWinKey), 6);

    // The 'CursorCenter' variable, 1 while playing
    cursorCenter = reinterpret_cast<const int*>(GetAddress(Addr::Console_CursorLock));
}
