#pragma once

#include <cmath>

#include "../../Globals.cpp"
#include "../../Addresses.cpp"
#include "../../Shaders/windowed_gamma_cso.hpp"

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

    IDirect3DSurface9* renderTarget = nullptr;
    IDirect3DSurface9* depthStencil = nullptr;
    IDirect3DVertexShader9* vertexShader = nullptr;
    IDirect3DPixelShader9* pixelShader = nullptr;
    IDirect3DVertexDeclaration9* vertexDecl = nullptr;
    IDirect3DVertexBuffer9* streamSource = nullptr;
    IDirect3DBaseTexture9* texture = nullptr;
    UINT streamOffset = 0, streamStride = 0;
    DWORD fvf = 0;
    D3DVIEWPORT9 viewport;
    RECT scissorRect;
    float psConstants[4];

    DWORD renderStates[][2] =
    {
        { D3DRS_ZENABLE, D3DZB_FALSE }, { D3DRS_ZWRITEENABLE, FALSE }, { D3DRS_ALPHABLENDENABLE, FALSE },
        { D3DRS_ALPHATESTENABLE, FALSE }, { D3DRS_STENCILENABLE, FALSE }, { D3DRS_CULLMODE, D3DCULL_NONE },
        { D3DRS_SCISSORTESTENABLE, FALSE }, { D3DRS_COLORWRITEENABLE, 0xF }, { D3DRS_FILLMODE, D3DFILL_SOLID },
        { D3DRS_CLIPPLANEENABLE, 0 }, { D3DRS_FOGENABLE, FALSE }, { D3DRS_SRGBWRITEENABLE, FALSE }
    };

    DWORD samplerStates[][2] =
    {
        { D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP }, { D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP }, { D3DSAMP_MAGFILTER, D3DTEXF_POINT },
        { D3DSAMP_MINFILTER, D3DTEXF_POINT }, { D3DSAMP_MIPFILTER, D3DTEXF_NONE }, { D3DSAMP_SRGBTEXTURE, FALSE }
    };

    device->GetRenderTarget(0, &renderTarget);
    device->GetDepthStencilSurface(&depthStencil);
    device->GetViewport(&viewport);
    device->GetScissorRect(&scissorRect);
    device->GetVertexShader(&vertexShader);
    device->GetPixelShader(&pixelShader);
    device->GetVertexDeclaration(&vertexDecl);
    device->GetFVF(&fvf);
    device->GetStreamSource(0, &streamSource, &streamOffset, &streamStride);
    device->GetTexture(0, &texture);
    device->GetPixelShaderConstantF(0, psConstants, 1);

    for (auto& state : renderStates)
    {
        DWORD value = state[1];
        device->GetRenderState((D3DRENDERSTATETYPE)state[0], &state[1]);
        device->SetRenderState((D3DRENDERSTATETYPE)state[0], value);
    }

    for (auto& state : samplerStates)
    {
        DWORD value = state[1];
        device->GetSamplerState(0, (D3DSAMPLERSTATETYPE)state[0], &state[1]);
        device->SetSamplerState(0, (D3DSAMPLERSTATETYPE)state[0], value);
    }

    D3DVIEWPORT9 backBufferViewport = { 0, 0, desc.Width, desc.Height, 0.0f, 1.0f };
    device->SetRenderTarget(0, backBuffer);
    device->SetDepthStencilSurface(nullptr);
    device->SetViewport(&backBufferViewport);
    device->SetVertexShader(nullptr);
    device->SetPixelShader(s_gammaPixelShader);
    device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);
    device->SetTexture(0, s_gammaTexture);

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

    // SetRenderTarget resets the viewport and the scissor rect
    device->SetRenderTarget(0, renderTarget);
    device->SetDepthStencilSurface(depthStencil);
    device->SetViewport(&viewport);
    device->SetScissorRect(&scissorRect);
    device->SetVertexShader(vertexShader);
    device->SetPixelShader(pixelShader);
    if (vertexDecl) device->SetVertexDeclaration(vertexDecl);
    if (fvf) device->SetFVF(fvf);
    device->SetStreamSource(0, streamSource, streamOffset, streamStride);
    device->SetTexture(0, texture);
    device->SetPixelShaderConstantF(0, psConstants, 1);

    for (const auto& state : renderStates)
    {
        device->SetRenderState((D3DRENDERSTATETYPE)state[0], state[1]);
    }

    for (const auto& state : samplerStates)
    {
        device->SetSamplerState(0, (D3DSAMPLERSTATETYPE)state[0], state[1]);
    }

    backBuffer->Release();
    if (renderTarget) renderTarget->Release();
    if (depthStencil) depthStencil->Release();
    if (vertexShader) vertexShader->Release();
    if (pixelShader) pixelShader->Release();
    if (vertexDecl) vertexDecl->Release();
    if (streamSource) streamSource->Release();
    if (texture) texture->Release();
}
