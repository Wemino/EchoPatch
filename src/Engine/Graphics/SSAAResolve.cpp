#pragma once

#include <algorithm>
#include <cmath>

#include "../../Globals.cpp"
#include "../../Shaders/ssaa_resolve_cso.hpp"
#include "ScreenPass.cpp"

// DX12 mode's own resolve, in DX12Device.cpp
namespace DX12 { bool ResolveSupersampling(IDirect3DDevice9* device, IDirect3DTexture9* source, IDirect3DSurface9* dest); }

// ===========================
// SSAAResolve
// ===========================

static const uint8_t* const ResolvePixelShaders[] = { SSAAResolvePS2_cso, SSAAResolvePS3_cso, SSAAResolvePS4_cso, SSAAResolvePS5_cso };
static constexpr int MinResolveTaps = 2;

static IDirect3DDevice9* s_resolveDevice = nullptr;
static IDirect3DVertexShader9* s_resolveVertexShader = nullptr;
static IDirect3DPixelShader9* s_resolvePixelShader = nullptr;
static IDirect3DVertexDeclaration9* s_resolveVertexDecl = nullptr;
static D3DFORMAT s_resolveFormat = D3DFMT_UNKNOWN;
static int s_resolveTaps = 0;
static bool s_resolveLinear = false;
static bool s_resolveFailed = false;

static void ReleaseSSAAResolve()
{
    if (s_resolveVertexShader) s_resolveVertexShader->Release();
    if (s_resolvePixelShader) s_resolvePixelShader->Release();
    if (s_resolveVertexDecl) s_resolveVertexDecl->Release();

    s_resolveDevice = nullptr;
    s_resolveVertexShader = nullptr;
    s_resolvePixelShader = nullptr;
    s_resolveVertexDecl = nullptr;
    s_resolveFormat = D3DFMT_UNKNOWN;
    s_resolveTaps = 0;
    s_resolveFailed = false;
}

static bool CreateSSAAResolve(IDirect3DDevice9* device, D3DFORMAT format, int taps)
{
    if (device == s_resolveDevice && format == s_resolveFormat && taps == s_resolveTaps)
        return !s_resolveFailed;

    ReleaseSSAAResolve();
    s_resolveDevice = device;
    s_resolveFormat = format;
    s_resolveTaps = taps;
    s_resolveFailed = true;

    D3DCAPS9 caps;
    if (taps < MinResolveTaps || taps >= MinResolveTaps + (int)std::size(ResolvePixelShaders))
        return false;

    if (FAILED(device->GetDeviceCaps(&caps)) || caps.PixelShaderVersion < D3DPS_VERSION(3, 0) || caps.VertexShaderVersion < D3DVS_VERSION(3, 0))
        return false;

    IDirect3D9* d3d = nullptr;
    D3DDEVICE_CREATION_PARAMETERS params;
    D3DDISPLAYMODE mode;
    s_resolveLinear = false;

    if (SUCCEEDED(device->GetDirect3D(&d3d)) && SUCCEEDED(device->GetCreationParameters(&params)) && SUCCEEDED(d3d->GetAdapterDisplayMode(params.AdapterOrdinal, &mode)))
    {
        s_resolveLinear = SUCCEEDED(d3d->CheckDeviceFormat(params.AdapterOrdinal, params.DeviceType, mode.Format, D3DUSAGE_RENDERTARGET | D3DUSAGE_QUERY_SRGBREAD | D3DUSAGE_QUERY_SRGBWRITE, D3DRTYPE_TEXTURE, format));
    }

    if (d3d) d3d->Release();

    const D3DVERTEXELEMENT9 elements[] =
    {
        { 0, 0, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
        D3DDECL_END()
    };

    if (FAILED(device->CreateVertexShader(reinterpret_cast<const DWORD*>(SSAAResolveVS_cso), &s_resolveVertexShader)) ||
        FAILED(device->CreatePixelShader(reinterpret_cast<const DWORD*>(ResolvePixelShaders[taps - MinResolveTaps]), &s_resolvePixelShader)) ||
        FAILED(device->CreateVertexDeclaration(elements, &s_resolveVertexDecl)))
    {
        return false;
    }

    s_resolveFailed = false;
    return true;
}

static bool ResolveSSAA(IDirect3DDevice9* device, IDirect3DTexture9* source, IDirect3DSurface9* dest)
{
    // The shaders below need Shader Model 3.0, which DX12 mode doesn't report
    if (EnableDX12) return DX12::ResolveSupersampling(device, source, dest);

    D3DSURFACE_DESC sourceDesc, destDesc;
    if (FAILED(source->GetLevelDesc(0, &sourceDesc)) || FAILED(dest->GetDesc(&destDesc)))
        return false;

    float ratioX = (float)sourceDesc.Width / destDesc.Width;
    float ratioY = (float)sourceDesc.Height / destDesc.Height;
    int taps = (int)std::ceil(std::max(ratioX, ratioY)) + 1;

    if (!CreateSSAAResolve(device, sourceDesc.Format, taps))
        return false;

    ScreenPass pass{ .isLinear = s_resolveLinear };
    BeginScreenPass(device, dest, destDesc, source, pass);
    device->SetVertexShader(s_resolveVertexShader);
    device->SetPixelShader(s_resolvePixelShader);
    device->SetVertexDeclaration(s_resolveVertexDecl);

    const float constants[2][4] =
    {
        { (float)sourceDesc.Width, (float)sourceDesc.Height, 1.0f / sourceDesc.Width, 1.0f / sourceDesc.Height },
        { ratioX, ratioY, ratioX * 0.5f, ratioY * 0.5f },
    };
    device->SetPixelShaderConstantF(0, &constants[0][0], 2);

    // Covers the whole target, the pixel shader works from VPOS
    const float quad[4][4] =
    {
        { -1.0f,  1.0f, 0.0f, 1.0f },
        {  1.0f,  1.0f, 0.0f, 1.0f },
        { -1.0f, -1.0f, 0.0f, 1.0f },
        {  1.0f, -1.0f, 0.0f, 1.0f },
    };
    device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(quad[0]));

    EndScreenPass(device, pass);
    return true;
}
