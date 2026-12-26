#pragma once

#include "../../Globals.cpp"

struct ScreenPass
{
    DWORD isLinear = FALSE;
    IDirect3DSurface9* renderTargets[4] = {};
    IDirect3DSurface9* depthStencil = nullptr;
    IDirect3DVertexShader9* vertexShader = nullptr;
    IDirect3DPixelShader9* pixelShader = nullptr;
    IDirect3DVertexDeclaration9* vertexDecl = nullptr;
    IDirect3DVertexBuffer9* streamSource = nullptr;
    IDirect3DBaseTexture9* texture = nullptr;
    UINT streamOffset = 0;
    UINT streamStride = 0;
    DWORD fvf = 0;
    D3DVIEWPORT9 viewport = {};
    RECT scissorRect = {};
    float psConstants[2][4] = {};

    DWORD renderStates[12][2] =
    {
        { D3DRS_ZENABLE, D3DZB_FALSE }, { D3DRS_ZWRITEENABLE, FALSE }, { D3DRS_ALPHABLENDENABLE, FALSE },
        { D3DRS_ALPHATESTENABLE, FALSE }, { D3DRS_STENCILENABLE, FALSE }, { D3DRS_CULLMODE, D3DCULL_NONE },
        { D3DRS_SCISSORTESTENABLE, FALSE }, { D3DRS_COLORWRITEENABLE, 0xF }, { D3DRS_FILLMODE, D3DFILL_SOLID },
        { D3DRS_CLIPPLANEENABLE, 0 }, { D3DRS_FOGENABLE, FALSE }, { D3DRS_SRGBWRITEENABLE, isLinear }
    };

    DWORD samplerStates[8][2] =
    {
        { D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP }, { D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP }, { D3DSAMP_MAGFILTER, D3DTEXF_POINT },
        { D3DSAMP_MINFILTER, D3DTEXF_POINT }, { D3DSAMP_MIPFILTER, D3DTEXF_NONE }, { D3DSAMP_MAXMIPLEVEL, 0 },
        { D3DSAMP_MIPMAPLODBIAS, 0 }, { D3DSAMP_SRGBTEXTURE, isLinear }
    };
};

// ===========================
// SSAAScale & WindowedFixes
// ===========================

static void BeginScreenPass(IDirect3DDevice9* device, IDirect3DSurface9* dest, const D3DSURFACE_DESC& desc, IDirect3DTexture9* source, ScreenPass& pass)
{
    device->GetDepthStencilSurface(&pass.depthStencil);
    device->GetViewport(&pass.viewport);
    device->GetScissorRect(&pass.scissorRect);
    device->GetVertexShader(&pass.vertexShader);
    device->GetPixelShader(&pass.pixelShader);
    device->GetVertexDeclaration(&pass.vertexDecl);
    device->GetFVF(&pass.fvf);
    device->GetStreamSource(0, &pass.streamSource, &pass.streamOffset, &pass.streamStride);
    device->GetTexture(0, &pass.texture);
    device->GetPixelShaderConstantF(0, &pass.psConstants[0][0], 2);

    for (auto& state : pass.renderStates)
    {
        DWORD value = state[1];
        device->GetRenderState((D3DRENDERSTATETYPE)state[0], &state[1]);
        device->SetRenderState((D3DRENDERSTATETYPE)state[0], value);
    }

    for (auto& state : pass.samplerStates)
    {
        DWORD value = state[1];
        device->GetSamplerState(0, (D3DSAMPLERSTATETYPE)state[0], &state[1]);
        device->SetSamplerState(0, (D3DSAMPLERSTATETYPE)state[0], value);
    }

    for (DWORD i = 0; i < std::size(pass.renderTargets); i++)
    {
        device->GetRenderTarget(i, &pass.renderTargets[i]);
        if (i > 0 && pass.renderTargets[i]) device->SetRenderTarget(i, nullptr);
    }

    D3DVIEWPORT9 viewport = { 0, 0, desc.Width, desc.Height, 0.0f, 1.0f };
    device->SetRenderTarget(0, dest);
    device->SetDepthStencilSurface(nullptr);
    device->SetViewport(&viewport);
    device->SetTexture(0, source);
}

static void EndScreenPass(IDirect3DDevice9* device, ScreenPass& pass)
{
    // SetRenderTarget resets the viewport and the scissor rect
    for (DWORD i = 0; i < std::size(pass.renderTargets); i++)
    {
        if (!pass.renderTargets[i]) continue;

        device->SetRenderTarget(i, pass.renderTargets[i]);
        pass.renderTargets[i]->Release();
    }

    device->SetDepthStencilSurface(pass.depthStencil);
    device->SetViewport(&pass.viewport);
    device->SetScissorRect(&pass.scissorRect);
    device->SetVertexShader(pass.vertexShader);
    device->SetPixelShader(pass.pixelShader);
    if (pass.vertexDecl) device->SetVertexDeclaration(pass.vertexDecl);
    if (pass.fvf) device->SetFVF(pass.fvf);
    device->SetStreamSource(0, pass.streamSource, pass.streamOffset, pass.streamStride);
    device->SetTexture(0, pass.texture);
    device->SetPixelShaderConstantF(0, &pass.psConstants[0][0], 2);

    for (const auto& state : pass.renderStates)
    {
        device->SetRenderState((D3DRENDERSTATETYPE)state[0], state[1]);
    }

    for (const auto& state : pass.samplerStates)
    {
        device->SetSamplerState(0, (D3DSAMPLERSTATETYPE)state[0], state[1]);
    }

    if (pass.depthStencil) pass.depthStencil->Release();
    if (pass.vertexShader) pass.vertexShader->Release();
    if (pass.pixelShader) pass.pixelShader->Release();
    if (pass.vertexDecl) pass.vertexDecl->Release();
    if (pass.streamSource) pass.streamSource->Release();
    if (pass.texture) pass.texture->Release();
}
