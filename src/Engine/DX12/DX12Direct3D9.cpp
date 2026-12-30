#pragma once

#include "DX12Layer.hpp"

namespace DX12
{
    // ========================
    // Direct3D9
    // ========================

    Direct3D9::Direct3D9()
    {
        BuildModeList();
    }

    HRESULT STDMETHODCALLTYPE Direct3D9::QueryInterface(REFIID riid, void** object)
    {
        if (!object) return E_POINTER;

        if (riid == __uuidof(IUnknown) || riid == __uuidof(IDirect3D9))
        {
            *object = static_cast<IDirect3D9*>(this);
            AddRef();
            return S_OK;
        }

        *object = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE Direct3D9::AddRef()
    {
        return InterlockedIncrement(&m_refCount);
    }

    ULONG STDMETHODCALLTYPE Direct3D9::Release()
    {
        ULONG count = InterlockedDecrement(&m_refCount);
        if (count == 0) delete this;
        return count;
    }

    HRESULT STDMETHODCALLTYPE Direct3D9::RegisterSoftwareDevice(void* initialize)
    {
        return D3DERR_NOTAVAILABLE;
    }

    UINT STDMETHODCALLTYPE Direct3D9::GetAdapterCount()
    {
        return 1;
    }

    // FastVRAMDetection asks DXGI for the display's adapter, DX12 mode can render on another one
    SIZE_T GetDedicatedVideoMemory()
    {
        return g_Core ? g_Core->adapterDesc.DedicatedVideoMemory : 0;
    }

    HRESULT STDMETHODCALLTYPE Direct3D9::GetAdapterIdentifier(UINT adapter, DWORD flags, D3DADAPTER_IDENTIFIER9* identifier)
    {
        if (adapter != 0 || !identifier) return D3DERR_INVALIDCALL;

        memset(identifier, 0, sizeof(*identifier));
        const DXGI_ADAPTER_DESC1& desc = g_Core->adapterDesc;
        strcpy_s(identifier->Driver, "dxgi.dll");
        WideCharToMultiByte(CP_ACP, 0, desc.Description, -1, identifier->Description, sizeof(identifier->Description), nullptr, nullptr);
        strcpy_s(identifier->DeviceName, "\\\\.\\DISPLAY1");

        MONITORINFOEXW monitor;
        if (GetPrimaryDisplay(monitor))
        {
            WideCharToMultiByte(CP_ACP, 0, monitor.szDevice, -1, identifier->DeviceName, sizeof(identifier->DeviceName), nullptr, nullptr);
        }

        LARGE_INTEGER version = {};
        if (SUCCEEDED(g_Core->adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice), &version)))
        {
            identifier->DriverVersion = version;
        }

        identifier->VendorId = desc.VendorId;
        identifier->DeviceId = desc.DeviceId;
        identifier->SubSysId = desc.SubSysId;
        identifier->Revision = desc.Revision;
        memcpy(&identifier->DeviceIdentifier, &desc.AdapterLuid, sizeof(desc.AdapterLuid));
        identifier->WHQLLevel = 1;
        return D3D_OK;
    }

    // Adapter 0 is the primary display as with D3D9, whichever GPU renders
    bool GetPrimaryDisplay(MONITORINFOEXW& info)
    {
        info = {};
        info.cbSize = sizeof(info);
        return GetMonitorInfoW(MonitorFromPoint({ 0, 0 }, MONITOR_DEFAULTTOPRIMARY), &info) != FALSE;
    }

    // The display modes of Windows, as D3D9 lists them
    // The GPU that renders can have no output of its own on a laptop
    void Direct3D9::BuildModeList()
    {
        DEVMODEW devMode = {};
        devMode.dmSize = sizeof(devMode);
        if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &devMode))
        {
            m_desktopMode = { devMode.dmPelsWidth, devMode.dmPelsHeight, devMode.dmDisplayFrequency, D3DFMT_X8R8G8B8 };
        }
        else
        {
            m_desktopMode = { (UINT)GetSystemMetrics(SM_CXSCREEN), (UINT)GetSystemMetrics(SM_CYSCREEN), 60, D3DFMT_X8R8G8B8 };
        }

        MONITORINFOEXW monitor;
        DEVMODEW mode = {};
        mode.dmSize = sizeof(mode);
        bool hasDisplay = GetPrimaryDisplay(monitor);
        for (DWORD i = 0; hasDisplay && EnumDisplaySettingsW(monitor.szDevice, i, &mode); i++)
        {
            if (mode.dmBitsPerPel != 32 || (mode.dmDisplayFlags & DM_INTERLACED)) continue;

            D3DDISPLAYMODE entry = { mode.dmPelsWidth, mode.dmPelsHeight, mode.dmDisplayFrequency, D3DFMT_X8R8G8B8 };
            bool isDuplicate = std::any_of(m_modes.begin(), m_modes.end(), [&](const D3DDISPLAYMODE& other)
            {
                return other.Width == entry.Width && other.Height == entry.Height && other.RefreshRate == entry.RefreshRate;
            });

            if (!isDuplicate)
            {
                m_modes.push_back(entry);
            }
        }

        if (m_modes.empty())
        {
            Log("No display modes from Windows, using the desktop mode");
            m_modes.push_back(m_desktopMode);
        }

        std::sort(m_modes.begin(), m_modes.end(), [](const D3DDISPLAYMODE& a, const D3DDISPLAYMODE& b)
        {
            if (a.Width != b.Width) return a.Width < b.Width;
            if (a.Height != b.Height) return a.Height < b.Height;
            return a.RefreshRate < b.RefreshRate;
        });

        Log("%u display modes, desktop %ux%u at %u Hz", (unsigned)m_modes.size(), m_desktopMode.Width, m_desktopMode.Height, m_desktopMode.RefreshRate);
    }

    UINT STDMETHODCALLTYPE Direct3D9::GetAdapterModeCount(UINT adapter, D3DFORMAT format)
    {
        if (adapter != 0 || format != D3DFMT_X8R8G8B8) return 0;

        return (UINT)m_modes.size();
    }

    HRESULT STDMETHODCALLTYPE Direct3D9::EnumAdapterModes(UINT adapter, D3DFORMAT format, UINT mode, D3DDISPLAYMODE* displayMode)
    {
        if (adapter != 0 || format != D3DFMT_X8R8G8B8 || !displayMode) return D3DERR_INVALIDCALL;
        if (mode >= m_modes.size()) return D3DERR_INVALIDCALL;

        *displayMode = m_modes[mode];
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Direct3D9::GetAdapterDisplayMode(UINT adapter, D3DDISPLAYMODE* mode)
    {
        if (adapter != 0 || !mode) return D3DERR_INVALIDCALL;

        *mode = m_desktopMode;
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Direct3D9::CheckDeviceType(UINT adapter, D3DDEVTYPE type, D3DFORMAT adapterFormat, D3DFORMAT backBufferFormat, BOOL windowed)
    {
        if (adapter != 0 || type != D3DDEVTYPE_HAL) return D3DERR_NOTAVAILABLE;
        if (adapterFormat != D3DFMT_X8R8G8B8 && adapterFormat != D3DFMT_UNKNOWN) return D3DERR_NOTAVAILABLE;
        if (backBufferFormat != D3DFMT_X8R8G8B8 && backBufferFormat != D3DFMT_A8R8G8B8 && backBufferFormat != D3DFMT_UNKNOWN) return D3DERR_NOTAVAILABLE;

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Direct3D9::CheckDeviceFormat(UINT adapter, D3DDEVTYPE type, D3DFORMAT adapterFormat, DWORD usage, D3DRESOURCETYPE resourceType, D3DFORMAT checkFormat)
    {
        if (adapter != 0 || type != D3DDEVTYPE_HAL) return D3DERR_NOTAVAILABLE;

        // FEAR asks for NVIDIA's NVDB format before it uses the depth bounds test
        if (checkFormat == (D3DFORMAT)MAKEFOURCC('N', 'V', 'D', 'B')) return g_Core->isDepthBoundsSupported ? D3D_OK : D3DERR_NOTAVAILABLE;

        const FormatInfo* format = GetFormatInfo(checkFormat);
        if (!format) return D3DERR_NOTAVAILABLE;

        // Displacement maps and sampling depth buffers aren't implemented
        if (usage & D3DUSAGE_DMAP) return D3DERR_NOTAVAILABLE;
        if ((usage & (D3DUSAGE_QUERY_SRGBREAD | D3DUSAGE_QUERY_SRGBWRITE)) && GetSrgbFormat(format->srv) == format->srv) return D3DERR_NOTAVAILABLE;
        if (format->isDepth && (resourceType != D3DRTYPE_SURFACE || !(usage & D3DUSAGE_DEPTHSTENCIL))) return D3DERR_NOTAVAILABLE;
        if ((usage & D3DUSAGE_DEPTHSTENCIL) && !format->isDepth) return D3DERR_NOTAVAILABLE;
        if ((usage & D3DUSAGE_RENDERTARGET) && (format->rtv == DXGI_FORMAT_UNKNOWN || resourceType == D3DRTYPE_VOLUMETEXTURE)) return D3DERR_NOTAVAILABLE;

        D3D12_FEATURE_DATA_FORMAT_SUPPORT support = { format->isDepth ? format->dsv : format->srv };
        if (FAILED(g_Core->device->CheckFeatureSupport(D3D12_FEATURE_FORMAT_SUPPORT, &support, sizeof(support)))) return D3DERR_NOTAVAILABLE;

        D3D12_FORMAT_SUPPORT1 required = format->isDepth ? D3D12_FORMAT_SUPPORT1_DEPTH_STENCIL : D3D12_FORMAT_SUPPORT1_SHADER_SAMPLE;
        if (resourceType == D3DRTYPE_CUBETEXTURE) required |= D3D12_FORMAT_SUPPORT1_TEXTURECUBE;
        if (resourceType == D3DRTYPE_VOLUMETEXTURE) required |= D3D12_FORMAT_SUPPORT1_TEXTURE3D;
        if (usage & D3DUSAGE_RENDERTARGET) required |= D3D12_FORMAT_SUPPORT1_RENDER_TARGET;
        if (usage & D3DUSAGE_QUERY_POSTPIXELSHADER_BLENDING) required |= D3D12_FORMAT_SUPPORT1_BLENDABLE;
        if ((support.Support1 & required) != required) return D3DERR_NOTAVAILABLE;

        // Only 2D textures get their levels drawn, FEAR takes D3DOK_NOAUTOGEN for a yes
        if ((usage & D3DUSAGE_AUTOGENMIPMAP) && (resourceType != D3DRTYPE_TEXTURE || !CanGenerateMips(format))) return D3DERR_NOTAVAILABLE;
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Direct3D9::CheckDeviceMultiSampleType(UINT adapter, D3DDEVTYPE type, D3DFORMAT surfaceFormat, BOOL windowed, D3DMULTISAMPLE_TYPE multiSample, DWORD* qualityLevels)
    {
        if (adapter != 0 || type != D3DDEVTYPE_HAL) return D3DERR_NOTAVAILABLE;

        if (multiSample == D3DMULTISAMPLE_NONE || multiSample == D3DMULTISAMPLE_NONMASKABLE)
        {
            if (qualityLevels)
            {
                *qualityLevels = 1;
            }

            return multiSample == D3DMULTISAMPLE_NONE ? D3D_OK : D3DERR_NOTAVAILABLE;
        }

        const FormatInfo* format = GetFormatInfo(surfaceFormat);
        if (!format) return D3DERR_NOTAVAILABLE;

        D3D12_FEATURE_DATA_MULTISAMPLE_QUALITY_LEVELS levels = {};
        levels.Format = format->isDepth ? format->dsv : format->rtv;
        levels.SampleCount = (UINT)multiSample;
        if (levels.Format == DXGI_FORMAT_UNKNOWN || FAILED(g_Core->device->CheckFeatureSupport(D3D12_FEATURE_MULTISAMPLE_QUALITY_LEVELS, &levels, sizeof(levels))) || levels.NumQualityLevels == 0)
            return D3DERR_NOTAVAILABLE;

        if (qualityLevels)
        {
            *qualityLevels = 1;
        }

        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Direct3D9::CheckDepthStencilMatch(UINT adapter, D3DDEVTYPE type, D3DFORMAT adapterFormat, D3DFORMAT renderTargetFormat, D3DFORMAT depthStencilFormat)
    {
        const FormatInfo* format = GetFormatInfo(depthStencilFormat);
        return format && format->isDepth ? D3D_OK : D3DERR_NOTAVAILABLE;
    }

    HRESULT STDMETHODCALLTYPE Direct3D9::CheckDeviceFormatConversion(UINT adapter, D3DDEVTYPE type, D3DFORMAT sourceFormat, D3DFORMAT targetFormat)
    {
        const FormatInfo* source = GetFormatInfo(sourceFormat);
        const FormatInfo* target = GetFormatInfo(targetFormat);
        return source && target && !source->isDepth && !target->isDepth && target->rtv != DXGI_FORMAT_UNKNOWN ? D3D_OK : D3DERR_NOTAVAILABLE;
    }

    HRESULT STDMETHODCALLTYPE Direct3D9::GetDeviceCaps(UINT adapter, D3DDEVTYPE type, D3DCAPS9* caps)
    {
        if (adapter != 0 || !caps) return D3DERR_INVALIDCALL;

        FillCaps(caps);
        return D3D_OK;
    }

    void Direct3D9::FillCaps(D3DCAPS9* caps)
    {
        memset(caps, 0, sizeof(*caps));
        caps->DeviceType = D3DDEVTYPE_HAL;
        caps->AdapterOrdinal = 0;
        caps->Caps2 = D3DCAPS2_DYNAMICTEXTURES | D3DCAPS2_CANAUTOGENMIPMAP;
        caps->Caps3 = D3DCAPS3_ALPHA_FULLSCREEN_FLIP_OR_DISCARD | D3DCAPS3_COPY_TO_VIDMEM | D3DCAPS3_COPY_TO_SYSTEMMEM;
        caps->PresentationIntervals = D3DPRESENT_INTERVAL_IMMEDIATE | D3DPRESENT_INTERVAL_ONE | D3DPRESENT_INTERVAL_TWO | D3DPRESENT_INTERVAL_THREE | D3DPRESENT_INTERVAL_FOUR;
        caps->CursorCaps = D3DCURSORCAPS_COLOR;
        caps->DevCaps = D3DDEVCAPS_EXECUTESYSTEMMEMORY | D3DDEVCAPS_EXECUTEVIDEOMEMORY | D3DDEVCAPS_TLVERTEXSYSTEMMEMORY | D3DDEVCAPS_TLVERTEXVIDEOMEMORY |
            D3DDEVCAPS_TEXTURESYSTEMMEMORY | D3DDEVCAPS_TEXTUREVIDEOMEMORY | D3DDEVCAPS_DRAWPRIMTLVERTEX | D3DDEVCAPS_CANRENDERAFTERFLIP |
            D3DDEVCAPS_TEXTURENONLOCALVIDMEM | D3DDEVCAPS_DRAWPRIMITIVES2 | D3DDEVCAPS_DRAWPRIMITIVES2EX | D3DDEVCAPS_HWTRANSFORMANDLIGHT |
            D3DDEVCAPS_CANBLTSYSTONONLOCAL | D3DDEVCAPS_HWRASTERIZATION | D3DDEVCAPS_PUREDEVICE;
        caps->PrimitiveMiscCaps = D3DPMISCCAPS_MASKZ | D3DPMISCCAPS_CULLNONE | D3DPMISCCAPS_CULLCW | D3DPMISCCAPS_CULLCCW | D3DPMISCCAPS_COLORWRITEENABLE |
            D3DPMISCCAPS_CLIPPLANESCALEDPOINTS | D3DPMISCCAPS_CLIPTLVERTS | D3DPMISCCAPS_TSSARGTEMP | D3DPMISCCAPS_BLENDOP | D3DPMISCCAPS_INDEPENDENTWRITEMASKS |
            D3DPMISCCAPS_PERSTAGECONSTANT | D3DPMISCCAPS_SEPARATEALPHABLEND | D3DPMISCCAPS_MRTINDEPENDENTBITDEPTHS | D3DPMISCCAPS_MRTPOSTPIXELSHADERBLENDING |
            D3DPMISCCAPS_FOGVERTEXCLAMPED;
        caps->RasterCaps = D3DPRASTERCAPS_DITHER | D3DPRASTERCAPS_ZTEST | D3DPRASTERCAPS_FOGVERTEX | D3DPRASTERCAPS_FOGTABLE | D3DPRASTERCAPS_MIPMAPLODBIAS |
            D3DPRASTERCAPS_FOGRANGE | D3DPRASTERCAPS_ANISOTROPY | D3DPRASTERCAPS_WFOG | D3DPRASTERCAPS_ZFOG | D3DPRASTERCAPS_COLORPERSPECTIVE |
            D3DPRASTERCAPS_SCISSORTEST | D3DPRASTERCAPS_SLOPESCALEDEPTHBIAS | D3DPRASTERCAPS_DEPTHBIAS | D3DPRASTERCAPS_MULTISAMPLE_TOGGLE;
        caps->ZCmpCaps = 0xFF;
        caps->AlphaCmpCaps = 0xFF;
        caps->SrcBlendCaps = 0x3FFF;
        caps->DestBlendCaps = 0x3FFF;
        caps->ShadeCaps = D3DPSHADECAPS_COLORGOURAUDRGB | D3DPSHADECAPS_SPECULARGOURAUDRGB | D3DPSHADECAPS_ALPHAGOURAUDBLEND | D3DPSHADECAPS_FOGGOURAUD;
        caps->TextureCaps = D3DPTEXTURECAPS_PERSPECTIVE | D3DPTEXTURECAPS_ALPHA | D3DPTEXTURECAPS_PROJECTED | D3DPTEXTURECAPS_CUBEMAP | D3DPTEXTURECAPS_VOLUMEMAP |
            D3DPTEXTURECAPS_MIPMAP | D3DPTEXTURECAPS_MIPVOLUMEMAP | D3DPTEXTURECAPS_MIPCUBEMAP;

        DWORD filters = D3DPTFILTERCAPS_MINFPOINT | D3DPTFILTERCAPS_MINFLINEAR | D3DPTFILTERCAPS_MINFANISOTROPIC | D3DPTFILTERCAPS_MIPFPOINT |
            D3DPTFILTERCAPS_MIPFLINEAR | D3DPTFILTERCAPS_MAGFPOINT | D3DPTFILTERCAPS_MAGFLINEAR | D3DPTFILTERCAPS_MAGFANISOTROPIC;
        caps->TextureFilterCaps = filters;
        caps->CubeTextureFilterCaps = filters;
        caps->VolumeTextureFilterCaps = filters;
        caps->VertexTextureFilterCaps = filters & ~(D3DPTFILTERCAPS_MINFANISOTROPIC | D3DPTFILTERCAPS_MAGFANISOTROPIC);

        DWORD addressing = D3DPTADDRESSCAPS_WRAP | D3DPTADDRESSCAPS_MIRROR | D3DPTADDRESSCAPS_CLAMP | D3DPTADDRESSCAPS_BORDER | D3DPTADDRESSCAPS_INDEPENDENTUV | D3DPTADDRESSCAPS_MIRRORONCE;
        caps->TextureAddressCaps = addressing;
        caps->VolumeTextureAddressCaps = addressing;

        caps->LineCaps = D3DLINECAPS_TEXTURE | D3DLINECAPS_ZTEST | D3DLINECAPS_BLEND | D3DLINECAPS_ALPHACMP | D3DLINECAPS_FOG;
        caps->MaxTextureWidth = 16384;
        caps->MaxTextureHeight = 16384;
        caps->MaxVolumeExtent = 2048;
        caps->MaxTextureRepeat = 8192;
        caps->MaxTextureAspectRatio = 16384;
        caps->MaxAnisotropy = 16;
        caps->MaxVertexW = 1e10f;
        caps->GuardBandLeft = -32768.0f;
        caps->GuardBandTop = -32768.0f;
        caps->GuardBandRight = 32768.0f;
        caps->GuardBandBottom = 32768.0f;
        caps->StencilCaps = D3DSTENCILCAPS_KEEP | D3DSTENCILCAPS_ZERO | D3DSTENCILCAPS_REPLACE | D3DSTENCILCAPS_INCRSAT | D3DSTENCILCAPS_DECRSAT |
            D3DSTENCILCAPS_INVERT | D3DSTENCILCAPS_INCR | D3DSTENCILCAPS_DECR | D3DSTENCILCAPS_TWOSIDED;
        caps->FVFCaps = 8 | D3DFVFCAPS_PSIZE;
        caps->TextureOpCaps = D3DTEXOPCAPS_DISABLE | D3DTEXOPCAPS_SELECTARG1 | D3DTEXOPCAPS_SELECTARG2 | D3DTEXOPCAPS_MODULATE | D3DTEXOPCAPS_MODULATE2X |
            D3DTEXOPCAPS_MODULATE4X | D3DTEXOPCAPS_ADD | D3DTEXOPCAPS_ADDSIGNED | D3DTEXOPCAPS_ADDSIGNED2X | D3DTEXOPCAPS_SUBTRACT | D3DTEXOPCAPS_ADDSMOOTH |
            D3DTEXOPCAPS_BLENDDIFFUSEALPHA | D3DTEXOPCAPS_BLENDTEXTUREALPHA | D3DTEXOPCAPS_BLENDFACTORALPHA | D3DTEXOPCAPS_BLENDCURRENTALPHA;
        caps->MaxTextureBlendStages = 8;
        caps->MaxSimultaneousTextures = 8;
        caps->VertexProcessingCaps = D3DVTXPCAPS_TEXGEN | D3DVTXPCAPS_MATERIALSOURCE7 | D3DVTXPCAPS_DIRECTIONALLIGHTS | D3DVTXPCAPS_POSITIONALLIGHTS | D3DVTXPCAPS_LOCALVIEWER;
        caps->MaxActiveLights = 8;
        caps->MaxUserClipPlanes = MaxClipPlanes;
        caps->MaxVertexBlendMatrices = 4;
        caps->MaxPointSize = 256.0f;
        caps->MaxPrimitiveCount = 0xFFFFFF;
        caps->MaxVertexIndex = 0xFFFFFF;
        caps->MaxStreams = MaxStreams;
        caps->MaxStreamStride = 2048;
        caps->VertexShaderVersion = D3DVS_VERSION(3, 0);
        caps->MaxVertexShaderConst = MaxVSConstants;
        caps->PixelShaderVersion = D3DPS_VERSION(3, 0);
        caps->PixelShader1xMaxValue = 65504.0f;
        caps->DevCaps2 = D3DDEVCAPS2_STREAMOFFSET | D3DDEVCAPS2_VERTEXELEMENTSCANSHARESTREAMOFFSET;
        caps->MasterAdapterOrdinal = 0;
        caps->AdapterOrdinalInGroup = 0;
        caps->NumberOfAdaptersInGroup = 1;
        caps->DeclTypes = D3DDTCAPS_UBYTE4 | D3DDTCAPS_UBYTE4N | D3DDTCAPS_SHORT2N | D3DDTCAPS_SHORT4N | D3DDTCAPS_USHORT2N | D3DDTCAPS_USHORT4N |
            D3DDTCAPS_UDEC3 | D3DDTCAPS_DEC3N | D3DDTCAPS_FLOAT16_2 | D3DDTCAPS_FLOAT16_4;
        caps->NumSimultaneousRTs = MaxRenderTargets;
        caps->StretchRectFilterCaps = D3DPTFILTERCAPS_MINFPOINT | D3DPTFILTERCAPS_MAGFPOINT | D3DPTFILTERCAPS_MINFLINEAR | D3DPTFILTERCAPS_MAGFLINEAR;
        caps->VS20Caps.DynamicFlowControlDepth = D3DVS20_MAX_DYNAMICFLOWCONTROLDEPTH;
        caps->VS20Caps.NumTemps = D3DVS20_MAX_NUMTEMPS;
        caps->VS20Caps.StaticFlowControlDepth = D3DVS20_MAX_STATICFLOWCONTROLDEPTH;
        caps->PS20Caps.DynamicFlowControlDepth = D3DPS20_MAX_DYNAMICFLOWCONTROLDEPTH;
        caps->PS20Caps.NumTemps = D3DPS20_MAX_NUMTEMPS;
        caps->PS20Caps.StaticFlowControlDepth = D3DPS20_MAX_STATICFLOWCONTROLDEPTH;
        caps->PS20Caps.NumInstructionSlots = D3DPS20_MAX_NUMINSTRUCTIONSLOTS;
        caps->MaxVShaderInstructionsExecuted = 65535;
        caps->MaxPShaderInstructionsExecuted = 65535;
        caps->MaxVertexShader30InstructionSlots = D3DMAX30SHADERINSTRUCTIONS;
        caps->MaxPixelShader30InstructionSlots = D3DMAX30SHADERINSTRUCTIONS;
    }

    HMONITOR STDMETHODCALLTYPE Direct3D9::GetAdapterMonitor(UINT adapter)
    {
        return MonitorFromPoint({ 0, 0 }, MONITOR_DEFAULTTOPRIMARY);
    }

    HRESULT STDMETHODCALLTYPE Direct3D9::CreateDevice(UINT adapter, D3DDEVTYPE type, HWND focusWindow, DWORD behaviorFlags, D3DPRESENT_PARAMETERS* parameters, IDirect3DDevice9** device)
    {
        if (!device || !parameters) return D3DERR_INVALIDCALL;
        *device = nullptr;

        if (adapter != 0 || type != D3DDEVTYPE_HAL) return D3DERR_NOTAVAILABLE;

        Log("CreateDevice %ux%u %s, format %u, %u samples, flags 0x%X", parameters->BackBufferWidth, parameters->BackBufferHeight,
            parameters->Windowed ? "windowed" : "fullscreen", (unsigned)parameters->BackBufferFormat, (unsigned)parameters->MultiSampleType, behaviorFlags);

        Device9* created = new Device9(this, focusWindow, behaviorFlags, type);
        HRESULT hr = created->Initialize(parameters);
        if (FAILED(hr))
        {
            Log("CreateDevice failed (0x%08X)", (unsigned)hr);
            created->Release();
            return hr;
        }

        *device = created;
        return D3D_OK;
    }

    IDirect3D9* WINAPI CreateDirect3D9(UINT sdkVersion)
    {
        if (!g_Core) return nullptr;

        return new Direct3D9();
    }
}
