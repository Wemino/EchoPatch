#pragma once

#include "DX12Layer.hpp"

namespace DX12
{
    // ========================
    // Pixel Conversion
    // ========================

    static UINT D3DPitch(const FormatInfo* format, UINT width)
    {
        return format->isCompressed ? std::max(1u, (width + 3) / 4) * format->bytesPerBlock : width * format->d3dBytesPerPixel;
    }

    static UINT D3DRows(const FormatInfo* format, UINT height)
    {
        return format->isCompressed ? std::max(1u, (height + 3) / 4) : height;
    }

    static UINT Align(UINT value, UINT alignment)
    {
        return (value + alignment - 1) & ~(alignment - 1);
    }

    static bool IsConverted(const FormatInfo* format)
    {
        return !format->isCompressed && format->d3dBytesPerPixel != format->bytesPerBlock;
    }

    // 16-bit formats are stored as B8G8R8A8, which every adapter supports
    static void ConvertRow(D3DFORMAT format, const uint8_t* source, uint8_t* dest, UINT width)
    {
        const uint16_t* in = reinterpret_cast<const uint16_t*>(source);
        uint32_t* out = reinterpret_cast<uint32_t*>(dest);

        for (UINT x = 0; x < width; x++)
        {
            uint32_t pixel = in[x], r = 0, g = 0, b = 0, a = 255;
            switch (format)
            {
                case D3DFMT_R5G6B5:
                    r = (pixel >> 11) & 31; g = (pixel >> 5) & 63; b = pixel & 31;
                    r = (r << 3) | (r >> 2); g = (g << 2) | (g >> 4); b = (b << 3) | (b >> 2);
                    break;
                case D3DFMT_X1R5G5B5:
                case D3DFMT_A1R5G5B5:
                    r = (pixel >> 10) & 31; g = (pixel >> 5) & 31; b = pixel & 31;
                    r = (r << 3) | (r >> 2); g = (g << 3) | (g >> 2); b = (b << 3) | (b >> 2);
                    if (format == D3DFMT_A1R5G5B5)
                    {
                        a = (pixel & 0x8000) ? 255 : 0;
                    }
                    break;
                case D3DFMT_A4R4G4B4:
                case D3DFMT_X4R4G4B4:
                    r = ((pixel >> 8) & 15) * 17; g = ((pixel >> 4) & 15) * 17; b = (pixel & 15) * 17;
                    if (format == D3DFMT_A4R4G4B4)
                    {
                        a = (pixel >> 12) * 17;
                    }
                    break;
                default:
                    break;
            }

            out[x] = (a << 24) | (r << 16) | (g << 8) | b;
        }
    }

    static void PackRow(D3DFORMAT format, const uint8_t* source, uint8_t* dest, UINT width)
    {
        const uint32_t* in = reinterpret_cast<const uint32_t*>(source);
        uint16_t* out = reinterpret_cast<uint16_t*>(dest);

        for (UINT x = 0; x < width; x++)
        {
            uint32_t pixel = in[x], a = pixel >> 24, r = (pixel >> 16) & 255, g = (pixel >> 8) & 255, b = pixel & 255;
            switch (format)
            {
                case D3DFMT_R5G6B5: out[x] = (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)); break;
                case D3DFMT_X1R5G5B5: out[x] = (uint16_t)(0x8000 | ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3)); break;
                case D3DFMT_A1R5G5B5: out[x] = (uint16_t)(((a >> 7) << 15) | ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3)); break;
                default: out[x] = (uint16_t)(((a >> 4) << 12) | ((r >> 4) << 8) | ((g >> 4) << 4) | (b >> 4)); break;
            }
        }
    }

    // ========================
    // Image
    // ========================

    Image::~Image()
    {
        if (!g_Core) return;

        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

        if (gpu.resource)
        {
            g_Core->DeferRelease(gpu.resource);
        }

        if (hasSrv)
        {
            g_Core->FreeCpuDescriptor(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, srv);
        }

        if (srgbSrv.ptr)
        {
            g_Core->FreeCpuDescriptor(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, srgbSrv);
        }

        for (const D3D12_CPU_DESCRIPTOR_HANDLE& view : levelSrvs)
        {
            if (view.ptr)
            {
                g_Core->FreeCpuDescriptor(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, view);
            }
        }

        if (hasStaleMips)
        {
            g_Core->staleMipImages--;
        }

        for (const D3D12_CPU_DESCRIPTOR_HANDLE& view : views)
        {
            if (view.ptr)
            {
                g_Core->FreeCpuDescriptor(IsDepthStencil() ? D3D12_DESCRIPTOR_HEAP_TYPE_DSV : D3D12_DESCRIPTOR_HEAP_TYPE_RTV, view);
            }
        }
    }

    // The levels of a D3DUSAGE_AUTOGENMIPMAP texture are drawn, its format must be a render target
    bool CanGenerateMips(const FormatInfo* format)
    {
        if (!format || format->isCompressed || format->isDepth || format->rtv == DXGI_FORMAT_UNKNOWN) return false;

        D3D12_FEATURE_DATA_FORMAT_SUPPORT support = { format->srv };
        D3D12_FORMAT_SUPPORT1 required = D3D12_FORMAT_SUPPORT1_SHADER_SAMPLE | D3D12_FORMAT_SUPPORT1_RENDER_TARGET | D3D12_FORMAT_SUPPORT1_MIP;
        return SUCCEEDED(g_Core->device->CheckFeatureSupport(D3D12_FEATURE_FORMAT_SUPPORT, &support, sizeof(support))) && (support.Support1 & required) == required;
    }

    bool Image::Create(D3DRESOURCETYPE resourceType, UINT w, UINT h, UINT d, UINT levelCount, DWORD resourceUsage, D3DFORMAT resourceFormat, D3DPOOL resourcePool, UINT sampleCount, const char* site)
    {
        format = GetFormatInfo(resourceFormat);
        if (!format)
        {
            Log("%s: format %u is not supported", site, (unsigned)resourceFormat);
            return false;
        }

        type = resourceType;
        d3dFormat = resourceFormat;
        usage = resourceUsage;
        pool = resourcePool;
        width = std::max(1u, w);
        height = std::max(1u, h);
        depth = std::max(1u, d);
        faces = resourceType == D3DRTYPE_CUBETEXTURE ? 6 : 1;
        samples = std::max(1u, sampleCount);

        UINT maxLevels = 1;
        for (UINT size = std::max({ width, height, depth }); size > 1; size >>= 1)
        {
            maxLevels++;
        }

        levels = (levelCount == 0 || levelCount > maxLevels) ? maxLevels : levelCount;
        isCpuOnly = pool == D3DPOOL_SYSTEMMEM || pool == D3DPOOL_SCRATCH;
        if (usage & D3DUSAGE_AUTOGENMIPMAP)
        {
            // Cube maps and volumes keep one level, CheckDeviceFormat refuses them
            hasAutoMips = type == D3DRTYPE_TEXTURE && !isCpuOnly && samples == 1 && maxLevels > 1 && CanGenerateMips(format);
            levels = hasAutoMips ? maxLevels : 1;
            hasStaleMips = hasAutoMips;
            if (hasStaleMips)
            {
                g_Core->staleMipImages++;
            }
        }

        if (samples > 1)
        {
            levels = 1;
        }

        locks.resize(levels * faces);

        if (isCpuOnly)
        {
            UINT offset = 0;
            for (UINT face = 0; face < faces; face++)
            {
                for (UINT level = 0; level < levels; level++)
                {
                    cpuOffsets.push_back(offset);
                    offset += D3DPitch(format, LevelWidth(level)) * D3DRows(format, LevelHeight(level)) * LevelDepth(level);
                }
            }

            return TryResize(cpuData, offset);
        }

        D3D12_RESOURCE_DESC desc = {};
        desc.Dimension = type == D3DRTYPE_VOLUMETEXTURE ? D3D12_RESOURCE_DIMENSION_TEXTURE3D : D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        desc.Width = format->isCompressed ? Align(width, 4) : width;
        desc.Height = format->isCompressed ? Align(height, 4) : height;
        desc.DepthOrArraySize = (UINT16)(type == D3DRTYPE_VOLUMETEXTURE ? depth : faces);
        desc.MipLevels = (UINT16)levels;
        desc.Format = format->resource;
        desc.SampleDesc.Count = samples;
        desc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;

        D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COPY_DEST;
        if (IsRenderTarget())
        {
            desc.Flags |= D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
            state = D3D12_RESOURCE_STATE_RENDER_TARGET;
        }
        else if (hasAutoMips)
        {
            // FEAR's video textures are locked, their levels are still drawn
            desc.Flags |= D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
        }
        else if (IsDepthStencil())
        {
            // Depth textures are refused as on most D3D9 drivers, without shader access they compress better
            // ReShade then knows it stays in the depth write state
            desc.Flags |= D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL | D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE;
            state = D3D12_RESOURCE_STATE_DEPTH_WRITE;
        }

        // Clears to black and to a depth of 1 are faster, the game uses them most
        D3D12_CLEAR_VALUE clear = {};
        if (IsRenderTarget())
        {
            clear.Format = format->rtv;
        }
        else if (IsDepthStencil())
        {
            clear.Format = format->dsv;
            clear.DepthStencil.Depth = 1.0f;
        }

        D3D12_HEAP_PROPERTIES heap = { D3D12_HEAP_TYPE_DEFAULT };
        HRESULT hr = g_Core->device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, state, clear.Format != DXGI_FORMAT_UNKNOWN ? &clear : nullptr, IID_PPV_ARGS(&gpu.resource));
        if (FAILED(hr))
        {
            char call[128];
            snprintf(call, sizeof(call), "CreateCommittedResource (%ux%ux%u, %u levels, format %u, usage 0x%X)", width, height, desc.DepthOrArraySize, levels, (unsigned)d3dFormat, (unsigned)usage);
            LogFailure(hr, call, site);
            return false;
        }

        gpu.state = state;

        // D3D9 can't sample multisampled surfaces, they are only resolved
        if (samples == 1 && !IsDepthStencil())
        {
            srv = CreateSrv(format->srv);
            hasSrv = true;
        }

        return true;
    }

    D3D12_CPU_DESCRIPTOR_HANDLE Image::CreateSrv(DXGI_FORMAT viewFormat)
    {
        D3D12_SHADER_RESOURCE_VIEW_DESC desc = {};
        desc.Format = viewFormat;
        desc.Shader4ComponentMapping = format->componentMapping;
        if (type == D3DRTYPE_CUBETEXTURE)
        {
            desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURECUBE;
            desc.TextureCube.MipLevels = levels;
        }
        else if (type == D3DRTYPE_VOLUMETEXTURE)
        {
            desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE3D;
            desc.Texture3D.MipLevels = levels;
        }
        else
        {
            desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
            desc.Texture2D.MipLevels = levels;
        }

        D3D12_CPU_DESCRIPTOR_HANDLE view = g_Core->AllocateCpuDescriptor(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        g_Core->device->CreateShaderResourceView(gpu.resource, &desc, view);
        return view;
    }

    D3D12_CPU_DESCRIPTOR_HANDLE Image::GetSrv(bool isSrgb)
    {
        if (!isSrgb || GetSrgbFormat(format->srv) == format->srv) return srv;

        if (!srgbSrv.ptr)
        {
            srgbSrv = CreateSrv(GetSrgbFormat(format->srv));
        }

        return srgbSrv;
    }

    D3D12_CPU_DESCRIPTOR_HANDLE Image::GetView(UINT subresource, bool isSrgb)
    {
        if (views.empty())
        {
            views.resize(levels * faces * 2);
        }

        UINT level = subresource % levels, face = subresource / levels;
        if (isSrgb)
        {
            subresource += levels * faces;
        }

        if (views[subresource].ptr) return views[subresource];

        if (IsDepthStencil())
        {
            D3D12_DEPTH_STENCIL_VIEW_DESC desc = {};
            desc.Format = format->dsv;
            if (samples > 1)
            {
                desc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2DMS;
            }
            else
            {
                desc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
                desc.Texture2D.MipSlice = level;
            }

            views[subresource] = g_Core->AllocateCpuDescriptor(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);
            g_Core->device->CreateDepthStencilView(gpu.resource, &desc, views[subresource]);
        }
        else
        {
            D3D12_RENDER_TARGET_VIEW_DESC desc = {};
            desc.Format = isSrgb ? GetSrgbFormat(format->rtv) : format->rtv;
            if (samples > 1)
            {
                desc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2DMS;
            }
            else if (faces > 1)
            {
                desc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2DARRAY;
                desc.Texture2DArray.MipSlice = level;
                desc.Texture2DArray.FirstArraySlice = face;
                desc.Texture2DArray.ArraySize = 1;
            }
            else
            {
                desc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
                desc.Texture2D.MipSlice = level;
            }

            views[subresource] = g_Core->AllocateCpuDescriptor(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
            g_Core->device->CreateRenderTargetView(gpu.resource, &desc, views[subresource]);
        }

        return views[subresource];
    }

    D3D12_CPU_DESCRIPTOR_HANDLE Image::GetLevelSrv(UINT level)
    {
        if (levelSrvs.empty())
        {
            levelSrvs.resize(levels);
        }

        if (levelSrvs[level].ptr) return levelSrvs[level];

        D3D12_SHADER_RESOURCE_VIEW_DESC desc = {};
        desc.Format = format->srv;

        // The levels copy what is stored, the mapping of the format is only for sampling
        desc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        desc.Texture2D.MostDetailedMip = level;
        desc.Texture2D.MipLevels = 1;
        levelSrvs[level] = g_Core->AllocateCpuDescriptor(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        g_Core->device->CreateShaderResourceView(gpu.resource, &desc, levelSrvs[level]);
        return levelSrvs[level];
    }

    // Writes go to the top level only, D3D9 hides the others
    void Image::MarkMipsStale()
    {
        if (hasAutoMips && !hasStaleMips)
        {
            hasStaleMips = true;
            g_Core->staleMipImages++;
        }
    }

    HRESULT Image::Lock(UINT subresource, D3DLOCKED_RECT* locked, const RECT* rect, DWORD flags)
    {
        if (!locked || subresource >= locks.size()) return D3DERR_INVALIDCALL;

        LockState& lock = locks[subresource];
        if (lock.isLocked) return D3DERR_INVALIDCALL;

        UINT level = subresource % levels;
        RECT area = { 0, 0, (LONG)LevelWidth(level), (LONG)LevelHeight(level) };
        if (rect)
        {
            if (rect->left < 0 || rect->top < 0 || rect->right > area.right || rect->bottom > area.bottom || rect->left >= rect->right || rect->top >= rect->bottom)
                return D3DERR_INVALIDCALL;

            area = *rect;
        }

        if (isCpuOnly)
        {
            UINT pitch = D3DPitch(format, LevelWidth(level));
            UINT row = format->isCompressed ? area.top / 4 : area.top;
            UINT column = format->isCompressed ? (area.left / 4) * format->bytesPerBlock : area.left * format->d3dBytesPerPixel;
            locked->pBits = cpuData.data() + cpuOffsets[subresource] + row * pitch + column;
            locked->Pitch = (INT)pitch;
        }
        else
        {
            std::lock_guard<std::recursive_mutex> guard(g_Core->mutex);

            // A lock returns the current contents, video frames only rewrite the blocks that changed
            bool isTarget = IsRenderTarget() || IsDepthStencil();
            lock.count++;
            if (!isTarget && lock.shadow.empty() && (lock.count > 1 || (usage & D3DUSAGE_DYNAMIC)))
            {
                UINT pitch = D3DPitch(format, LevelWidth(level));
                RECT whole = { 0, 0, (LONG)LevelWidth(level), (LONG)LevelHeight(level) };
                if (!TryResize(lock.shadow, (size_t)pitch * D3DRows(format, LevelHeight(level)))) return E_OUTOFMEMORY;

                if (lock.count > 1)
                {
                    Read(subresource, lock.shadow.data(), pitch, whole);
                }
            }

            if (!lock.shadow.empty())
            {
                lock.pitch = D3DPitch(format, LevelWidth(level));
                UINT row = format->isCompressed ? area.top / 4 : area.top;
                UINT column = format->isCompressed ? (area.left / 4) * format->bytesPerBlock : area.left * format->d3dBytesPerPixel;
                locked->pBits = lock.shadow.data() + (size_t)row * lock.pitch + column;
                locked->Pitch = (INT)lock.pitch;
            }
            else
            {
                lock.pitch = D3DPitch(format, area.right - area.left);
                if (!TryResize(lock.data, (size_t)lock.pitch * D3DRows(format, area.bottom - area.top))) return E_OUTOFMEMORY;

                if ((flags & D3DLOCK_READONLY) || (isTarget && !(flags & D3DLOCK_DISCARD)))
                {
                    Read(subresource, lock.data.data(), lock.pitch, area);
                }

                locked->pBits = lock.data.data();
                locked->Pitch = (INT)lock.pitch;
            }
        }

        lock.isLocked = true;
        lock.rect = area;
        lock.flags = flags;
        return D3D_OK;
    }

    HRESULT Image::Unlock(UINT subresource)
    {
        if (subresource >= locks.size() || !locks[subresource].isLocked) return D3DERR_INVALIDCALL;

        LockState& lock = locks[subresource];
        lock.isLocked = false;

        if (!isCpuOnly && !(lock.flags & D3DLOCK_READONLY))
        {
            std::lock_guard<std::recursive_mutex> guard(g_Core->mutex);
            if (!lock.shadow.empty())
            {
                UINT row = format->isCompressed ? lock.rect.top / 4 : lock.rect.top;
                UINT column = format->isCompressed ? (lock.rect.left / 4) * format->bytesPerBlock : lock.rect.left * format->d3dBytesPerPixel;
                Upload(subresource, lock.shadow.data() + (size_t)row * lock.pitch + column, lock.pitch, lock.rect);
            }
            else
            {
                Upload(subresource, lock.data.data(), lock.pitch, lock.rect);
            }
        }

        // Textures are uploaded once, keeping their copy would only use the address space
        std::vector<uint8_t>().swap(lock.data);
        return D3D_OK;
    }

    void Image::Upload(UINT subresource, const uint8_t* data, UINT pitch, const RECT& rect, UINT slices, UINT slicePitch)
    {
        MarkMipsStale();
        UINT level = subresource % levels;
        UINT w = rect.right - rect.left, h = rect.bottom - rect.top;
        UINT rows = D3DRows(format, h);

        if (isCpuOnly)
        {
            UINT destPitch = D3DPitch(format, LevelWidth(level));
            UINT row = format->isCompressed ? rect.top / 4 : rect.top;
            UINT column = format->isCompressed ? (rect.left / 4) * format->bytesPerBlock : rect.left * format->d3dBytesPerPixel;
            UINT bytes = D3DPitch(format, w);
            uint8_t* dest = cpuData.data() + cpuOffsets[subresource] + row * destPitch + column;
            for (UINT y = 0; y < rows; y++)
            {
                memcpy(dest + y * destPitch, data + y * pitch, bytes);
            }

            return;
        }

        // Locks return this copy, volumes always need one since LockBox reads nothing back from the GPU
        std::vector<uint8_t>& shadow = locks[subresource].shadow;
        if (type == D3DRTYPE_VOLUMETEXTURE && shadow.empty())
        {
            TryResize(shadow, (size_t)D3DPitch(format, LevelWidth(level)) * D3DRows(format, LevelHeight(level)) * LevelDepth(level));
        }

        if (!shadow.empty() && (data < shadow.data() || data >= shadow.data() + shadow.size()))
        {
            UINT shadowPitch = D3DPitch(format, LevelWidth(level));
            UINT shadowSlicePitch = shadowPitch * D3DRows(format, LevelHeight(level));
            UINT row = format->isCompressed ? rect.top / 4 : rect.top;
            UINT column = format->isCompressed ? (rect.left / 4) * format->bytesPerBlock : rect.left * format->d3dBytesPerPixel;
            for (UINT z = 0; z < slices; z++)
            {
                for (UINT y = 0; y < rows; y++)
                {
                    memcpy(shadow.data() + (size_t)z * shadowSlicePitch + (size_t)(row + y) * shadowPitch + column, data + (size_t)z * slicePitch + (size_t)y * pitch, D3DPitch(format, w));
                }
            }
        }

        UINT rowBytes = format->isCompressed ? D3DPitch(format, w) : w * format->bytesPerBlock;

        D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint = {};
        footprint.Footprint.Format = format->resource;
        footprint.Footprint.Width = format->isCompressed ? Align(w, 4) : w;
        footprint.Footprint.Height = format->isCompressed ? Align(h, 4) : h;
        footprint.Footprint.Depth = slices;
        footprint.Footprint.RowPitch = Align(rowBytes, D3D12_TEXTURE_DATA_PITCH_ALIGNMENT);

        UploadAllocation upload = g_Core->AllocateUpload((UINT64)footprint.Footprint.RowPitch * rows * slices, D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
        if (!upload.cpu) return;

        bool isConverted = IsConverted(format);
        for (UINT z = 0; z < slices; z++)
        {
            for (UINT y = 0; y < rows; y++)
            {
                const uint8_t* source = data + z * slicePitch + y * pitch;
                uint8_t* dest = upload.cpu + ((size_t)z * rows + y) * footprint.Footprint.RowPitch;
                if (isConverted)
                {
                    ConvertRow(d3dFormat, source, dest, w);
                }
                else
                {
                    memcpy(dest, source, rowBytes);
                }
            }
        }

        footprint.Offset = upload.offset;

        D3D12_TEXTURE_COPY_LOCATION dest = {};
        dest.pResource = gpu.resource;
        dest.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        dest.SubresourceIndex = subresource;

        D3D12_TEXTURE_COPY_LOCATION source = {};
        source.pResource = upload.resource;
        source.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        source.PlacedFootprint = footprint;

        g_Core->Transition(gpu, D3D12_RESOURCE_STATE_COPY_DEST);
        g_Core->list->CopyTextureRegion(&dest, rect.left, rect.top, 0, &source, nullptr);
        g_Core->FinishUpload(upload);
    }

    bool Image::Read(UINT subresource, uint8_t* data, UINT pitch, const RECT& rect)
    {
        UINT level = subresource % levels;
        UINT rows = D3DRows(format, rect.bottom - rect.top);

        if (isCpuOnly)
        {
            UINT sourcePitch = D3DPitch(format, LevelWidth(level));
            UINT row = format->isCompressed ? rect.top / 4 : rect.top;
            UINT column = format->isCompressed ? (rect.left / 4) * format->bytesPerBlock : rect.left * format->d3dBytesPerPixel;
            const uint8_t* source = cpuData.data() + cpuOffsets[subresource] + row * sourcePitch + column;
            for (UINT y = 0; y < rows; y++)
            {
                memcpy(data + y * pitch, source + y * sourcePitch, D3DPitch(format, rect.right - rect.left));
            }

            return true;
        }

        if (samples > 1)
        {
            LogOnce("ReadMultisampled", "Lock of a multisampled surface returns no data");
            return false;
        }

        std::vector<uint8_t> readback;
        UINT readbackPitch = 0;
        if (!g_Core->ReadbackSubresource(gpu, subresource, readback, readbackPitch)) return false;

        UINT row = format->isCompressed ? rect.top / 4 : rect.top;
        UINT column = format->isCompressed ? (rect.left / 4) * format->bytesPerBlock : rect.left * format->bytesPerBlock;
        UINT w = rect.right - rect.left;
        bool isConverted = IsConverted(format);
        for (UINT y = 0; y < rows; y++)
        {
            const uint8_t* source = readback.data() + (size_t)(row + y) * readbackPitch + column;
            if (isConverted)
            {
                PackRow(d3dFormat, source, data + y * pitch, w);
            }
            else
            {
                memcpy(data + y * pitch, source, D3DPitch(format, w));
            }
        }

        return true;
    }

    Image* GetTextureImage(IDirect3DBaseTexture9* texture)
    {
        if (!texture) return nullptr;

        switch (texture->GetType())
        {
            case D3DRTYPE_TEXTURE: return static_cast<Texture9*>(static_cast<IDirect3DTexture9*>(texture))->image.get();
            case D3DRTYPE_CUBETEXTURE: return static_cast<CubeTexture9*>(static_cast<IDirect3DCubeTexture9*>(texture))->image.get();
            case D3DRTYPE_VOLUMETEXTURE: return static_cast<VolumeTexture9*>(static_cast<IDirect3DVolumeTexture9*>(texture))->image.get();
            default: return nullptr;
        }
    }

    // ========================
    // Resource9
    // ========================

    template <typename Interface>
    HRESULT STDMETHODCALLTYPE Resource9<Interface>::QueryInterface(REFIID riid, void** object)
    {
        if (!object) return E_POINTER;

        if (riid == __uuidof(IUnknown) || riid == __uuidof(IDirect3DResource9) || riid == __uuidof(Interface) ||
            (riid == __uuidof(IDirect3DBaseTexture9) && std::is_base_of_v<IDirect3DBaseTexture9, Interface>))
        {
            *object = static_cast<Interface*>(this);
            AddRef();
            return S_OK;
        }

        *object = nullptr;
        return E_NOINTERFACE;
    }

    template <typename Interface>
    HRESULT STDMETHODCALLTYPE Resource9<Interface>::GetDevice(IDirect3DDevice9** device)
    {
        if (!device) return D3DERR_INVALIDCALL;

        *device = m_device;
        m_device->AddRef();
        return D3D_OK;
    }

    template <typename Interface>
    HRESULT STDMETHODCALLTYPE Resource9<Interface>::SetPrivateData(REFGUID guid, const void* data, DWORD size, DWORD flags)
    {
        FreePrivateData(guid);

        PrivateData entry = { guid, {}, (flags & D3DSPD_IUNKNOWN) != 0 };
        if (entry.isInterface)
        {
            if (size != sizeof(IUnknown*)) return D3DERR_INVALIDCALL;

            IUnknown* unknown = const_cast<IUnknown*>(static_cast<const IUnknown*>(data));
            unknown->AddRef();
            entry.data.resize(sizeof(IUnknown*));
            memcpy(entry.data.data(), &unknown, sizeof(IUnknown*));
        }
        else
        {
            entry.data.assign(static_cast<const uint8_t*>(data), static_cast<const uint8_t*>(data) + size);
        }

        m_privateData.push_back(std::move(entry));
        return D3D_OK;
    }

    template <typename Interface>
    HRESULT STDMETHODCALLTYPE Resource9<Interface>::GetPrivateData(REFGUID guid, void* data, DWORD* size)
    {
        if (!size) return D3DERR_INVALIDCALL;

        for (const PrivateData& entry : m_privateData)
        {
            if (entry.guid != guid) continue;

            if (!data || *size < entry.data.size())
            {
                *size = (DWORD)entry.data.size();
                return data ? D3DERR_MOREDATA : D3D_OK;
            }

            memcpy(data, entry.data.data(), entry.data.size());
            *size = (DWORD)entry.data.size();
            if (entry.isInterface) (*static_cast<IUnknown**>(data))->AddRef();
            return D3D_OK;
        }

        return D3DERR_NOTFOUND;
    }

    template <typename Interface>
    HRESULT STDMETHODCALLTYPE Resource9<Interface>::FreePrivateData(REFGUID guid)
    {
        for (auto it = m_privateData.begin(); it != m_privateData.end(); ++it)
        {
            if (it->guid != guid) continue;

            if (it->isInterface)
            {
                IUnknown* unknown = nullptr;
                memcpy(&unknown, it->data.data(), sizeof(IUnknown*));
                unknown->Release();
            }

            m_privateData.erase(it);
            return D3D_OK;
        }

        return D3DERR_NOTFOUND;
    }

    template <typename Interface>
    HRESULT STDMETHODCALLTYPE Object9<Interface>::QueryInterface(REFIID riid, void** object)
    {
        if (!object) return E_POINTER;

        if (riid == __uuidof(IUnknown) || riid == __uuidof(Interface))
        {
            *object = static_cast<Interface*>(this);
            AddRef();
            return S_OK;
        }

        *object = nullptr;
        return E_NOINTERFACE;
    }

    template <typename Interface>
    HRESULT STDMETHODCALLTYPE Object9<Interface>::GetDevice(IDirect3DDevice9** device)
    {
        if (!device) return D3DERR_INVALIDCALL;

        *device = m_device;
        m_device->AddRef();
        return D3D_OK;
    }

    // ========================
    // Surfaces and Textures
    // ========================

    Surface9::Surface9(Device9* device, std::shared_ptr<Image> surfaceImage, UINT surfaceLevel, UINT surfaceFace, IUnknown* container) : Resource9(device, D3DRTYPE_SURFACE), image(std::move(surfaceImage)), level(surfaceLevel), face(surfaceFace), m_container(container)
    {
    }

    // Surfaces of a texture live as long as the texture
    ULONG STDMETHODCALLTYPE Surface9::AddRef()
    {
        return m_container ? m_container->AddRef() : Resource9::AddRef();
    }

    ULONG STDMETHODCALLTYPE Surface9::Release()
    {
        return m_container ? m_container->Release() : Resource9::Release();
    }

    HRESULT STDMETHODCALLTYPE Surface9::GetContainer(REFIID riid, void** container)
    {
        if (!container) return D3DERR_INVALIDCALL;
        if (m_container) return m_container->QueryInterface(riid, container);

        return m_device->QueryInterface(riid, container);
    }

    HRESULT STDMETHODCALLTYPE Surface9::GetDesc(D3DSURFACE_DESC* desc)
    {
        if (!desc) return D3DERR_INVALIDCALL;

        desc->Format = image->d3dFormat;
        desc->Type = D3DRTYPE_SURFACE;
        desc->Usage = image->usage;
        desc->Pool = image->pool;
        desc->MultiSampleType = image->samples > 1 ? (D3DMULTISAMPLE_TYPE)image->samples : D3DMULTISAMPLE_NONE;
        desc->MultiSampleQuality = 0;
        desc->Width = Width();
        desc->Height = Height();
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Surface9::LockRect(D3DLOCKED_RECT* locked, const RECT* rect, DWORD flags)
    {
        return image->Lock(Subresource(), locked, rect, flags);
    }

    HRESULT STDMETHODCALLTYPE Surface9::UnlockRect()
    {
        return image->Unlock(Subresource());
    }

    HRESULT STDMETHODCALLTYPE Surface9::GetDC(HDC* dc)
    {
        LogOnce("GetDC", "IDirect3DSurface9::GetDC is not supported");
        return D3DERR_INVALIDCALL;
    }

    HRESULT STDMETHODCALLTYPE Surface9::ReleaseDC(HDC dc)
    {
        return D3DERR_INVALIDCALL;
    }

    Texture9::Texture9(Device9* device, std::shared_ptr<Image> textureImage) : Resource9(device, D3DRTYPE_TEXTURE), image(std::move(textureImage))
    {
        // Like D3D9, a texture with D3DUSAGE_AUTOGENMIPMAP shows only its top level
        UINT levels = image->hasAutoMips ? 1 : image->levels;
        for (UINT level = 0; level < levels; level++)
        {
            m_surfaces.push_back(new Surface9(device, image, level, 0, this));
        }
    }

    Texture9::~Texture9()
    {
        for (Surface9* surface : m_surfaces)
        {
            delete surface;
        }
    }

    // The levels are drawn before the texture is read next, D3D9 does nothing for other textures either
    void STDMETHODCALLTYPE Texture9::GenerateMipSubLevels()
    {
        image->MarkMipsStale();
    }

    HRESULT STDMETHODCALLTYPE Texture9::GetLevelDesc(UINT level, D3DSURFACE_DESC* desc)
    {
        if (level >= m_surfaces.size()) return D3DERR_INVALIDCALL;

        return m_surfaces[level]->GetDesc(desc);
    }

    HRESULT STDMETHODCALLTYPE Texture9::GetSurfaceLevel(UINT level, IDirect3DSurface9** surface)
    {
        if (!surface || level >= m_surfaces.size()) return D3DERR_INVALIDCALL;

        *surface = m_surfaces[level];
        AddRef();
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Texture9::LockRect(UINT level, D3DLOCKED_RECT* locked, const RECT* rect, DWORD flags)
    {
        if (level >= m_surfaces.size()) return D3DERR_INVALIDCALL;

        return image->Lock(level, locked, rect, flags);
    }

    HRESULT STDMETHODCALLTYPE Texture9::UnlockRect(UINT level)
    {
        if (level >= m_surfaces.size()) return D3DERR_INVALIDCALL;

        return image->Unlock(level);
    }

    CubeTexture9::CubeTexture9(Device9* device, std::shared_ptr<Image> textureImage) : Resource9(device, D3DRTYPE_CUBETEXTURE), image(std::move(textureImage))
    {
        for (UINT face = 0; face < 6; face++)
        {
            for (UINT level = 0; level < image->levels; level++)
            {
                m_surfaces.push_back(new Surface9(device, image, level, face, this));
            }
        }
    }

    CubeTexture9::~CubeTexture9()
    {
        for (Surface9* surface : m_surfaces)
        {
            delete surface;
        }
    }

    void STDMETHODCALLTYPE CubeTexture9::GenerateMipSubLevels()
    {
        LogOnce("GenerateMipSubLevels", "GenerateMipSubLevels is not supported");
    }

    HRESULT STDMETHODCALLTYPE CubeTexture9::GetLevelDesc(UINT level, D3DSURFACE_DESC* desc)
    {
        if (level >= image->levels) return D3DERR_INVALIDCALL;

        return m_surfaces[level]->GetDesc(desc);
    }

    HRESULT STDMETHODCALLTYPE CubeTexture9::GetCubeMapSurface(D3DCUBEMAP_FACES face, UINT level, IDirect3DSurface9** surface)
    {
        if (!surface || (UINT)face >= 6 || level >= image->levels) return D3DERR_INVALIDCALL;

        *surface = m_surfaces[image->Subresource(level, face)];
        AddRef();
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE CubeTexture9::LockRect(D3DCUBEMAP_FACES face, UINT level, D3DLOCKED_RECT* locked, const RECT* rect, DWORD flags)
    {
        if ((UINT)face >= 6 || level >= image->levels) return D3DERR_INVALIDCALL;

        return image->Lock(image->Subresource(level, face), locked, rect, flags);
    }

    HRESULT STDMETHODCALLTYPE CubeTexture9::UnlockRect(D3DCUBEMAP_FACES face, UINT level)
    {
        if ((UINT)face >= 6 || level >= image->levels) return D3DERR_INVALIDCALL;

        return image->Unlock(image->Subresource(level, face));
    }

    VolumeTexture9::VolumeTexture9(Device9* device, std::shared_ptr<Image> textureImage) : Resource9(device, D3DRTYPE_VOLUMETEXTURE), image(std::move(textureImage))
    {
    }

    HRESULT STDMETHODCALLTYPE VolumeTexture9::GetLevelDesc(UINT level, D3DVOLUME_DESC* desc)
    {
        if (!desc || level >= image->levels) return D3DERR_INVALIDCALL;

        desc->Format = image->d3dFormat;
        desc->Type = D3DRTYPE_VOLUME;
        desc->Usage = image->usage;
        desc->Pool = image->pool;
        desc->Width = image->LevelWidth(level);
        desc->Height = image->LevelHeight(level);
        desc->Depth = image->LevelDepth(level);
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE VolumeTexture9::GetVolumeLevel(UINT level, IDirect3DVolume9** volume)
    {
        LogOnce("GetVolumeLevel", "IDirect3DVolumeTexture9::GetVolumeLevel is not supported");
        return D3DERR_INVALIDCALL;
    }

    HRESULT STDMETHODCALLTYPE VolumeTexture9::LockBox(UINT level, D3DLOCKED_BOX* locked, const D3DBOX* box, DWORD flags)
    {
        if (!locked || level >= image->levels || image->locks[level].isLocked) return D3DERR_INVALIDCALL;

        UINT width = image->LevelWidth(level), height = image->LevelHeight(level), depth = image->LevelDepth(level);
        if (box && (box->Right > width || box->Bottom > height || box->Back > depth || box->Left >= box->Right || box->Top >= box->Bottom || box->Front >= box->Back))
            return D3DERR_INVALIDCALL;

        Image::LockState& lock = image->locks[level];
        UINT pitch = D3DPitch(image->format, width);
        UINT sliceSize = pitch * D3DRows(image->format, height);
        if (!image->isCpuOnly)
        {
            std::lock_guard<std::recursive_mutex> guard(g_Core->mutex);
            if (lock.shadow.empty() && !TryResize(lock.shadow, (size_t)sliceSize * depth)) return E_OUTOFMEMORY;
        }

        uint8_t* contents = image->isCpuOnly ? image->cpuData.data() + image->cpuOffsets[level] : lock.shadow.data();
        lock.pitch = pitch;
        lock.rect = { 0, 0, (LONG)width, (LONG)height };
        lock.flags = flags;
        lock.isLocked = true;

        size_t offset = 0;
        if (box)
        {
            UINT row = image->format->isCompressed ? box->Top / 4 : box->Top;
            UINT column = image->format->isCompressed ? (box->Left / 4) * image->format->bytesPerBlock : box->Left * image->format->d3dBytesPerPixel;
            offset = (size_t)box->Front * sliceSize + (size_t)row * pitch + column;
        }

        locked->pBits = contents + offset;
        locked->RowPitch = (INT)pitch;
        locked->SlicePitch = (INT)sliceSize;
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE VolumeTexture9::UnlockBox(UINT level)
    {
        if (level >= image->levels || !image->locks[level].isLocked) return D3DERR_INVALIDCALL;

        Image::LockState& lock = image->locks[level];
        lock.isLocked = false;
        if (!image->isCpuOnly && !(lock.flags & D3DLOCK_READONLY))
        {
            std::lock_guard<std::recursive_mutex> guard(g_Core->mutex);
            UINT sliceSize = lock.pitch * D3DRows(image->format, image->LevelHeight(level));
            image->Upload(level, lock.shadow.data(), lock.pitch, lock.rect, image->LevelDepth(level), sliceSize);
        }

        return D3D_OK;
    }

    // ========================
    // Buffers
    // ========================

    template <typename Interface, typename Desc>
    Buffer9<Interface, Desc>::Buffer9(Device9* device, D3DRESOURCETYPE type, UINT bufferLength, DWORD bufferUsage, D3DFORMAT bufferFormat, D3DPOOL bufferPool, DWORD bufferFvf) : Resource9<Interface>(device, type), length(bufferLength), usage(bufferUsage), format(bufferFormat), pool(bufferPool), fvf(bufferFvf)
    {
    }

    template <typename Interface, typename Desc>
    Buffer9<Interface, Desc>::~Buffer9()
    {
        if (!g_Core) return;

        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);
        if (gpu.resource)
        {
            g_Core->DeferRelease(gpu.resource);
        }

        for (Slice& slice : m_slices)
        {
            g_Core->DeferRelease(slice.resource);
        }
    }

    template <typename Interface, typename Desc>
    bool Buffer9<Interface, Desc>::AddSlice()
    {
        D3D12_RESOURCE_DESC desc = {};
        desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        desc.Width = std::max(length, 16u);
        desc.Height = 1;
        desc.DepthOrArraySize = 1;
        desc.MipLevels = 1;
        desc.SampleDesc.Count = 1;
        desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

        Slice slice = {};
        D3D12_HEAP_PROPERTIES heap = { D3D12_HEAP_TYPE_UPLOAD };
        const char* call = "CreateCommittedResource (dynamic buffer)";
        HRESULT hr = g_Core->device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&slice.resource));
        if (SUCCEEDED(hr))
        {
            D3D12_RANGE none = { 0, 0 };
            call = "Map (dynamic buffer)";
            hr = slice.resource->Map(0, &none, reinterpret_cast<void**>(&slice.cpu));
        }

        if (FAILED(hr) || !slice.cpu)
        {
            if (m_slices.empty())
            {
                LogFailure(hr, call, this->m_type == D3DRTYPE_VERTEXBUFFER ? "CreateVertexBuffer" : "CreateIndexBuffer");
            }
            else
            {
                LogOnce("DynamicBufferCopy", "FAILED 0x%08X %s (Lock), dynamic buffers wait for the GPU instead", (unsigned)hr, call);
            }

            if (slice.resource) slice.resource->Release();
            return false;
        }

        m_slices.push_back(slice);
        return true;
    }

    template <typename Interface, typename Desc>
    void Buffer9<Interface, Desc>::NextSlice(bool keepContents)
    {
        UINT previous = m_current;
        UINT64 completed = g_Core->CompletedFence();
        UINT found = UINT_MAX;
        for (UINT i = 0; i < m_slices.size(); i++)
        {
            if (i != previous && m_slices[i].fence <= completed)
            {
                found = i;
                break;
            }
        }

        if (found == UINT_MAX && m_slices.size() < 16 && AddSlice())
        {
            found = (UINT)m_slices.size() - 1;
        }

        if (found == UINT_MAX)
        {
            found = m_slices.size() == 1 ? 0 : previous == 0 ? 1 : 0;
            for (UINT i = 0; i < m_slices.size(); i++)
            {
                if (i != previous && m_slices[i].fence < m_slices[found].fence)
                {
                    found = i;
                }
            }

            g_Core->WaitForFence(m_slices[found].fence);
        }

        // The CPU copy has the latest contents, reading upload memory back is slow
        if (keepContents && found != previous)
        {
            memcpy(m_slices[found].cpu, data.data(), length);
        }

        m_current = found;
    }

    template <typename Interface, typename Desc>
    D3D12_GPU_VIRTUAL_ADDRESS Buffer9<Interface, Desc>::GpuAddress() const
    {
        return isDynamic ? m_slices[m_current].resource->GetGPUVirtualAddress() : gpu.resource->GetGPUVirtualAddress();
    }

    template <typename Interface, typename Desc>
    void Buffer9<Interface, Desc>::MarkUsed()
    {
        if (isDynamic)
        {
            m_slices[m_current].fence = g_Core->PendingFence();
        }
    }

    template <typename Interface, typename Desc>
    bool Buffer9<Interface, Desc>::CreateGpu()
    {
        if (!TryResize(data, length)) return false;

        isDynamic = (usage & D3DUSAGE_DYNAMIC) != 0;
        if (isDynamic)
        {
            return AddSlice();
        }

        D3D12_RESOURCE_DESC desc = {};
        desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        desc.Width = std::max(length, 16u);
        desc.Height = 1;
        desc.DepthOrArraySize = 1;
        desc.MipLevels = 1;
        desc.SampleDesc.Count = 1;
        desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

        D3D12_HEAP_PROPERTIES heap = { D3D12_HEAP_TYPE_DEFAULT };
        HRESULT hr = g_Core->device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_PPV_ARGS(&gpu.resource));
        if (FAILED(hr))
        {
            LogFailure(hr, "CreateCommittedResource (buffer)", this->m_type == D3DRTYPE_VERTEXBUFFER ? "CreateVertexBuffer" : "CreateIndexBuffer");
            return false;
        }

        gpu.state = D3D12_RESOURCE_STATE_COMMON;
        return true;
    }

    template <typename Interface, typename Desc>
    HRESULT STDMETHODCALLTYPE Buffer9<Interface, Desc>::Lock(UINT offset, UINT size, void** pointer, DWORD flags)
    {
        if (!pointer || offset > length) return D3DERR_INVALIDCALL;

        if (size == 0)
        {
            size = length - offset;
        }

        if (offset + size > length) size = length - offset;

        // D3DLOCK_NOOVERWRITE promises not to touch what the GPU reads, and D3DLOCK_DISCARD wants new memory
        if (isDynamic)
        {
            std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

            bool isInUse = m_slices[m_current].fence > g_Core->CompletedFence();
            if (isInUse && !(flags & (D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)))
            {
                NextSlice(!(flags & D3DLOCK_DISCARD));
            }
        }

        // The game always writes the CPU copy, upload memory is slow to write in small pieces
        *pointer = data.data() + offset;
        if (!(flags & D3DLOCK_READONLY))
        {
            m_dirtyStart = std::min(m_dirtyStart, offset);
            m_dirtyEnd = std::max(m_dirtyEnd, offset + size);
        }

        m_lockCount++;
        return D3D_OK;
    }

    // The changes are copied in command order, so draws already recorded keep the old contents
    template <typename Interface, typename Desc>
    HRESULT STDMETHODCALLTYPE Buffer9<Interface, Desc>::Unlock()
    {
        if (m_lockCount == 0) return D3DERR_INVALIDCALL;
        if (--m_lockCount > 0 || m_dirtyEnd <= m_dirtyStart) return D3D_OK;

        if (isDynamic)
        {
            memcpy(m_slices[m_current].cpu + m_dirtyStart, data.data() + m_dirtyStart, m_dirtyEnd - m_dirtyStart);
            m_dirtyStart = UINT_MAX;
            m_dirtyEnd = 0;
            return D3D_OK;
        }

        if (!gpu.resource) return D3D_OK;

        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);

        UINT size = m_dirtyEnd - m_dirtyStart;
        UploadAllocation upload = g_Core->AllocateUpload(size, 16);
        if (upload.cpu)
        {
            memcpy(upload.cpu, data.data() + m_dirtyStart, size);
            g_Core->Transition(gpu, D3D12_RESOURCE_STATE_COPY_DEST);
            g_Core->list->CopyBufferRegion(gpu.resource, m_dirtyStart, upload.resource, upload.offset, size);
            g_Core->FinishUpload(upload);
        }

        m_dirtyStart = UINT_MAX;
        m_dirtyEnd = 0;
        return D3D_OK;
    }

    template <>
    HRESULT STDMETHODCALLTYPE Buffer9<IDirect3DVertexBuffer9, D3DVERTEXBUFFER_DESC>::GetDesc(D3DVERTEXBUFFER_DESC* desc)
    {
        if (!desc) return D3DERR_INVALIDCALL;

        desc->Format = D3DFMT_VERTEXDATA;
        desc->Type = D3DRTYPE_VERTEXBUFFER;
        desc->Usage = usage;
        desc->Pool = pool;
        desc->Size = length;
        desc->FVF = fvf;
        return D3D_OK;
    }

    template <>
    HRESULT STDMETHODCALLTYPE Buffer9<IDirect3DIndexBuffer9, D3DINDEXBUFFER_DESC>::GetDesc(D3DINDEXBUFFER_DESC* desc)
    {
        if (!desc) return D3DERR_INVALIDCALL;

        desc->Format = format;
        desc->Type = D3DRTYPE_INDEXBUFFER;
        desc->Usage = usage;
        desc->Pool = pool;
        desc->Size = length;
        return D3D_OK;
    }

    template class Buffer9<IDirect3DVertexBuffer9, D3DVERTEXBUFFER_DESC>;
    template class Buffer9<IDirect3DIndexBuffer9, D3DINDEXBUFFER_DESC>;

    // ========================
    // Vertex Declarations
    // ========================

    static UINT s_nextDeclarationId = 1;

    VertexDeclaration9::VertexDeclaration9(Device9* device, const D3DVERTEXELEMENT9* declaration, DWORD declarationFvf) : Object9(device), fvf(declarationFvf), id(s_nextDeclarationId++)
    {
        for (const D3DVERTEXELEMENT9* element = declaration; element->Stream != 0xFF; element++)
        {
            elements.push_back(*element);
            if (element->Usage == D3DDECLUSAGE_POSITIONT)
            {
                isPretransformed = true;
            }
        }
    }

    HRESULT STDMETHODCALLTYPE VertexDeclaration9::GetDeclaration(D3DVERTEXELEMENT9* declaration, UINT* count)
    {
        if (!count) return D3DERR_INVALIDCALL;

        if (declaration)
        {
            memcpy(declaration, elements.data(), elements.size() * sizeof(D3DVERTEXELEMENT9));
            declaration[elements.size()] = D3DDECL_END();
        }

        *count = (UINT)elements.size() + 1;
        return D3D_OK;
    }

    std::vector<D3DVERTEXELEMENT9> ElementsFromFVF(DWORD fvf)
    {
        std::vector<D3DVERTEXELEMENT9> elements;
        WORD offset = 0;
        auto add = [&](BYTE type, BYTE usage, BYTE index, WORD size)
        {
            elements.push_back({ 0, offset, type, D3DDECLMETHOD_DEFAULT, usage, index });
            offset += size;
        };

        switch (fvf & D3DFVF_POSITION_MASK)
        {
            case D3DFVF_XYZ: add(D3DDECLTYPE_FLOAT3, D3DDECLUSAGE_POSITION, 0, 12); break;
            case D3DFVF_XYZRHW: add(D3DDECLTYPE_FLOAT4, D3DDECLUSAGE_POSITIONT, 0, 16); break;
            case D3DFVF_XYZW: add(D3DDECLTYPE_FLOAT4, D3DDECLUSAGE_POSITION, 0, 16); break;
            case D3DFVF_XYZB1: case D3DFVF_XYZB2: case D3DFVF_XYZB3: case D3DFVF_XYZB4: case D3DFVF_XYZB5:
            {
                add(D3DDECLTYPE_FLOAT3, D3DDECLUSAGE_POSITION, 0, 12);
                int weights = (((fvf & D3DFVF_POSITION_MASK) - D3DFVF_XYZB1) >> 1) + 1;
                if (fvf & D3DFVF_LASTBETA_UBYTE4) weights--;
                if (weights > 0) add((BYTE)(D3DDECLTYPE_FLOAT1 + weights - 1), D3DDECLUSAGE_BLENDWEIGHT, 0, (WORD)(weights * 4));
                if (fvf & D3DFVF_LASTBETA_UBYTE4) add(D3DDECLTYPE_UBYTE4, D3DDECLUSAGE_BLENDINDICES, 0, 4);
                else if (fvf & D3DFVF_LASTBETA_D3DCOLOR) add(D3DDECLTYPE_D3DCOLOR, D3DDECLUSAGE_BLENDINDICES, 0, 4);
                break;
            }
        }

        if (fvf & D3DFVF_NORMAL) add(D3DDECLTYPE_FLOAT3, D3DDECLUSAGE_NORMAL, 0, 12);
        if (fvf & D3DFVF_PSIZE) add(D3DDECLTYPE_FLOAT1, D3DDECLUSAGE_PSIZE, 0, 4);
        if (fvf & D3DFVF_DIFFUSE) add(D3DDECLTYPE_D3DCOLOR, D3DDECLUSAGE_COLOR, 0, 4);
        if (fvf & D3DFVF_SPECULAR) add(D3DDECLTYPE_D3DCOLOR, D3DDECLUSAGE_COLOR, 1, 4);

        UINT textures = (fvf & D3DFVF_TEXCOUNT_MASK) >> D3DFVF_TEXCOUNT_SHIFT;
        for (UINT i = 0; i < textures; i++)
        {
            UINT size = (fvf >> (16 + i * 2)) & 3;
            BYTE type = size == D3DFVF_TEXTUREFORMAT1 ? D3DDECLTYPE_FLOAT1 : size == D3DFVF_TEXTUREFORMAT3 ? D3DDECLTYPE_FLOAT3 : size == D3DFVF_TEXTUREFORMAT4 ? D3DDECLTYPE_FLOAT4 : D3DDECLTYPE_FLOAT2;
            add(type, D3DDECLUSAGE_TEXCOORD, (BYTE)i, (WORD)((type - D3DDECLTYPE_FLOAT1 + 1) * 4));
        }

        elements.push_back(D3DDECL_END());
        return elements;
    }

    // ========================
    // Shaders
    // ========================

    // ps_1_x declares no sampler types, so its variants follow the bound textures
    UINT64 Shader9Base::VariantKey(UINT options, const UINT* samplerTypes) const
    {
        UINT64 key = options;
        if (UsesBoundTypes(samplerTypes))
        {
            for (UINT i = 0; i < MaxSamplers; i++)
            {
                if (decoded.samplerMask & (1u << i))
                {
                    key |= (UINT64)((samplerTypes[i] - 2) & 3) << (32 + i * 2);
                }
            }
        }

        return key;
    }

    std::string Shader9Base::VariantSource(UINT options, const UINT* samplerTypes) const
    {
        if (decoded.isVertexShader) return TranslateShader(decoded, options, nullptr);

        std::string source = TranslateShader(decoded, options, UsesBoundTypes(samplerTypes) ? samplerTypes : nullptr);
        return source.empty() ? source : PixelFeatureDefines(options) + source;
    }

    std::string Shader9Base::Name() const
    {
        char name[48];
        snprintf(name, sizeof(name), "%s_%u_%u %016llX", decoded.isVertexShader ? "vs" : "ps", decoded.major, decoded.minor, (unsigned long long)decoded.hash);
        return name;
    }

    // Skinning indices are floats or UBYTE4, only the vertex declaration bound at the draw tells which
    void Shader9Base::PrepareVariants()
    {
        if (!decoded.isVertexShader)
        {
            PrepareVariant(0, false);
            PrepareVariant(PixelAlphaTest, false);

            // FEAR turns a clip plane on for whole passes like mirrors and refraction, these come last
            PrepareVariant(PixelClipPlanes, true);
            PrepareVariant(PixelAlphaTest | PixelClipPlanes, true);
            return;
        }

        PrepareVariant(0, false);
        UINT indices = 0;
        for (const DecodedShader::Input& input : decoded.inputs)
        {
            if (input.usage == D3DDECLUSAGE_BLENDINDICES)
            {
                indices |= 1u << input.reg;
            }
        }

        if (indices)
        {
            PrepareVariant(indices, false);
        }
    }

    // variants and pending need no lock, FEAR creates its shaders on the thread that draws
    void Shader9Base::PrepareVariant(UINT options, bool isLater, const UINT* samplerTypes)
    {
        UINT64 key = VariantKey(options, samplerTypes);
        if (variants.count(key) || pending.count(key)) return;

        std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);
        UINT id = 0;
        std::shared_ptr<Core::PendingShader> shader;
        if (g_Core->FindVariant(decoded.hash, key, id, shader))
        {
            if (!shader)
            {
                variants[key] = id;
                return;
            }

            bool isDone = false;
            {
                std::lock_guard<std::mutex> shaderLock(shader->mutex);
                isDone = shader->isDone;
            }

            if (!isDone)
            {
                pending[key] = shader;
                return;
            }

            id = TakeVariant(key, *shader);
            if (id)
            {
                variants[key] = id;
                return;
            }
        }

        std::string source = VariantSource(options, samplerTypes);
        if (source.empty())
        {
            variants[key] = 0;
            g_Core->KeepVariant(decoded.hash, key, 0);
            return;
        }

        const char* target = decoded.isVertexShader ? "vs_5_0" : "ps_5_0";
        shader = g_Core->CompileInBackground(source, target, Name().c_str(), isLater);
        if (shader)
        {
            pending[key] = shader;
            g_Core->KeepVariant(decoded.hash, key, 0, shader);
            return;
        }

        ID3DBlob* blob = g_Core->Compile(source, target, Name().c_str());
        id = blob ? g_Core->RegisterShaderBlob(blob) : 0;
        variants[key] = id;
        if (id) g_Core->KeepVariant(decoded.hash, key, id);
    }

    UINT Shader9Base::TakeVariant(UINT64 key, Core::PendingShader& shader)
    {
        ID3DBlob* blob = g_Core->WaitForShader(shader);
        UINT id = blob ? g_Core->RegisterShaderBlob(blob) : 0;
        if (id)
        {
            g_Core->KeepVariant(decoded.hash, key, id);
        }
        else
        {
            g_Core->ForgetVariant(decoded.hash, key, shader);
        }

        return id;
    }

    UINT Shader9Base::GetVariant(UINT options, const UINT* samplerTypes)
    {
        UINT64 key = VariantKey(options, samplerTypes);
        if (key == lastVariantKey) return lastVariantId;

        auto it = variants.find(key);
        if (it != variants.end())
        {
            lastVariantKey = key;
            lastVariantId = it->second;
            return it->second;
        }

        UINT id = 0;
        std::shared_ptr<Core::PendingShader> shader;
        auto prepared = pending.find(key);
        bool isPrepared = prepared != pending.end();
        if (isPrepared)
        {
            shader = prepared->second;
            pending.erase(prepared);
        }
        else
        {
            isPrepared = g_Core->FindVariant(decoded.hash, key, id, shader);
        }

        // ps_1_x gets its texture types and projection at the draw, creation doesn't prepare those variants
        bool isDrawVariant = UsesBoundTypes(samplerTypes) && key != (options & (PixelAlphaTest | PixelClipPlanes));
        if (shader)
        {
            id = TakeVariant(key, *shader);
        }

        if (!isPrepared || (!id && shader && isDrawVariant))
        {
            ID3DBlob* blob = nullptr;
            std::string source = VariantSource(options, samplerTypes);
            if (!source.empty())
            {
                blob = g_Core->Compile(source, decoded.isVertexShader ? "vs_5_0" : "ps_5_0", Name().c_str());
            }

            id = blob ? g_Core->RegisterShaderBlob(blob) : 0;
            if (id || source.empty()) g_Core->KeepVariant(decoded.hash, key, id);
        }

        variants[key] = id;
        lastVariantKey = key;
        lastVariantId = id;

        if (!isPrepared && isDrawVariant)
        {
            UINT projected = options & ~(PixelAlphaTest | PixelClipPlanes);
            for (UINT features = 0; features < PixelFeatureCount; features++)
            {
                PrepareVariant(projected | features, true, samplerTypes);
            }
        }

        return id;
    }

    HRESULT STDMETHODCALLTYPE VertexShader9::GetFunction(void* data, UINT* size)
    {
        if (!size) return D3DERR_INVALIDCALL;

        UINT bytes = (UINT)(bytecode.size() * sizeof(DWORD));
        if (data)
        {
            if (*size < bytes) return D3DERR_INVALIDCALL;

            memcpy(data, bytecode.data(), bytes);
        }

        *size = bytes;
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE PixelShader9::GetFunction(void* data, UINT* size)
    {
        if (!size) return D3DERR_INVALIDCALL;

        UINT bytes = (UINT)(bytecode.size() * sizeof(DWORD));
        if (data)
        {
            if (*size < bytes) return D3DERR_INVALIDCALL;

            memcpy(data, bytecode.data(), bytes);
        }

        *size = bytes;
        return D3D_OK;
    }

    // ========================
    // Queries
    // ========================

    DWORD STDMETHODCALLTYPE Query9::GetDataSize()
    {
        switch (m_type)
        {
            case D3DQUERYTYPE_EVENT: return sizeof(BOOL);
            case D3DQUERYTYPE_OCCLUSION: return sizeof(DWORD);
            case D3DQUERYTYPE_TIMESTAMP: return sizeof(UINT64);
            case D3DQUERYTYPE_TIMESTAMPDISJOINT: return sizeof(BOOL);
            case D3DQUERYTYPE_TIMESTAMPFREQ: return sizeof(UINT64);
            default: return 0;
        }
    }

    // Submits the commands before the query, FEAR waits after every Present for the query of the frame before
    // Tied to the next command list instead, the query would make FEAR wait for the GPU every frame
    HRESULT STDMETHODCALLTYPE Query9::Issue(DWORD flags)
    {
        if (flags & D3DISSUE_END)
        {
            // Only event queries wait for the GPU, the other types report a fixed result
            m_fence = 0;
            if (m_type == D3DQUERYTYPE_EVENT)
            {
                std::lock_guard<std::recursive_mutex> lock(g_Core->mutex);
                m_fence = g_Core->SignalRecorded();
            }

            m_isIssued = true;
        }

        return D3D_OK;
    }

    // FEAR polls with a Sleep of 0 in between until the GPU is done with the frame before
    // D3DGETDATA_FLUSH waits for it instead, up to 100ms so the timeout of the game still works
    HRESULT STDMETHODCALLTYPE Query9::GetData(void* data, DWORD size, DWORD flags)
    {
        if (m_isIssued && g_Core->CompletedFence() < m_fence)
        {
            if (!(flags & D3DGETDATA_FLUSH) || !g_Core->WaitForFence(m_fence, 100)) return S_FALSE;
        }

        if (data && size)
        {
            UINT64 value = 0;
            switch (m_type)
            {
                case D3DQUERYTYPE_EVENT: value = TRUE; break;
                case D3DQUERYTYPE_OCCLUSION: value = 1; break;
                case D3DQUERYTYPE_TIMESTAMPFREQ: value = 1000000; break;
                default: break;
            }

            memcpy(data, &value, std::min<DWORD>(size, sizeof(value)));
        }

        return S_OK;
    }

    // ========================
    // State Blocks
    // ========================

    static const D3DRENDERSTATETYPE s_pixelRenderStates[] =
    {
        D3DRS_ZENABLE, D3DRS_FILLMODE, D3DRS_SHADEMODE, D3DRS_ZWRITEENABLE, D3DRS_ALPHATESTENABLE, D3DRS_LASTPIXEL, D3DRS_SRCBLEND,
        D3DRS_DESTBLEND, D3DRS_ZFUNC, D3DRS_ALPHAREF, D3DRS_ALPHAFUNC, D3DRS_DITHERENABLE, D3DRS_FOGSTART, D3DRS_FOGEND, D3DRS_FOGDENSITY,
        D3DRS_ALPHABLENDENABLE, D3DRS_DEPTHBIAS, D3DRS_STENCILENABLE, D3DRS_STENCILFAIL, D3DRS_STENCILZFAIL, D3DRS_STENCILPASS,
        D3DRS_STENCILFUNC, D3DRS_STENCILREF, D3DRS_STENCILMASK, D3DRS_STENCILWRITEMASK, D3DRS_TEXTUREFACTOR, D3DRS_WRAP0, D3DRS_WRAP1,
        D3DRS_WRAP2, D3DRS_WRAP3, D3DRS_WRAP4, D3DRS_WRAP5, D3DRS_WRAP6, D3DRS_WRAP7, D3DRS_WRAP8, D3DRS_WRAP9, D3DRS_WRAP10, D3DRS_WRAP11,
        D3DRS_WRAP12, D3DRS_WRAP13, D3DRS_WRAP14, D3DRS_WRAP15, D3DRS_COLORWRITEENABLE, D3DRS_BLENDOP, D3DRS_SCISSORTESTENABLE,
        D3DRS_SLOPESCALEDEPTHBIAS, D3DRS_ANTIALIASEDLINEENABLE, D3DRS_TWOSIDEDSTENCILMODE, D3DRS_CCW_STENCILFAIL, D3DRS_CCW_STENCILZFAIL,
        D3DRS_CCW_STENCILPASS, D3DRS_CCW_STENCILFUNC, D3DRS_COLORWRITEENABLE1, D3DRS_COLORWRITEENABLE2, D3DRS_COLORWRITEENABLE3,
        D3DRS_BLENDFACTOR, D3DRS_SRGBWRITEENABLE, D3DRS_SEPARATEALPHABLENDENABLE, D3DRS_SRCBLENDALPHA, D3DRS_DESTBLENDALPHA, D3DRS_BLENDOPALPHA
    };

    static const D3DRENDERSTATETYPE s_vertexRenderStates[] =
    {
        D3DRS_CULLMODE, D3DRS_FOGENABLE, D3DRS_FOGCOLOR, D3DRS_FOGTABLEMODE, D3DRS_FOGSTART, D3DRS_FOGEND, D3DRS_FOGDENSITY,
        D3DRS_RANGEFOGENABLE, D3DRS_AMBIENT, D3DRS_COLORVERTEX, D3DRS_FOGVERTEXMODE, D3DRS_CLIPPING, D3DRS_LIGHTING, D3DRS_NORMALIZENORMALS,
        D3DRS_LOCALVIEWER, D3DRS_EMISSIVEMATERIALSOURCE, D3DRS_AMBIENTMATERIALSOURCE, D3DRS_DIFFUSEMATERIALSOURCE,
        D3DRS_SPECULARMATERIALSOURCE, D3DRS_VERTEXBLEND, D3DRS_CLIPPLANEENABLE, D3DRS_POINTSIZE, D3DRS_POINTSIZE_MIN,
        D3DRS_POINTSPRITEENABLE, D3DRS_POINTSCALEENABLE, D3DRS_POINTSCALE_A, D3DRS_POINTSCALE_B, D3DRS_POINTSCALE_C,
        D3DRS_MULTISAMPLEANTIALIAS, D3DRS_MULTISAMPLEMASK, D3DRS_PATCHEDGESTYLE, D3DRS_POINTSIZE_MAX, D3DRS_INDEXEDVERTEXBLENDENABLE,
        D3DRS_TWEENFACTOR, D3DRS_POSITIONDEGREE, D3DRS_NORMALDEGREE, D3DRS_MINTESSELLATIONLEVEL, D3DRS_MAXTESSELLATIONLEVEL,
        D3DRS_ADAPTIVETESS_X, D3DRS_ADAPTIVETESS_Y, D3DRS_ADAPTIVETESS_Z, D3DRS_ADAPTIVETESS_W, D3DRS_ENABLEADAPTIVETESSELLATION,
        D3DRS_SPECULARENABLE, D3DRS_SHADEMODE
    };

    static const D3DTEXTURESTAGESTATETYPE s_pixelStageStates[] =
    {
        D3DTSS_COLOROP, D3DTSS_COLORARG1, D3DTSS_COLORARG2, D3DTSS_ALPHAOP, D3DTSS_ALPHAARG1, D3DTSS_ALPHAARG2, D3DTSS_BUMPENVMAT00,
        D3DTSS_BUMPENVMAT01, D3DTSS_BUMPENVMAT10, D3DTSS_BUMPENVMAT11, D3DTSS_TEXCOORDINDEX, D3DTSS_BUMPENVLSCALE, D3DTSS_BUMPENVLOFFSET,
        D3DTSS_TEXTURETRANSFORMFLAGS, D3DTSS_COLORARG0, D3DTSS_ALPHAARG0, D3DTSS_RESULTARG, D3DTSS_CONSTANT
    };

    static const D3DSAMPLERSTATETYPE s_pixelSamplerStates[] =
    {
        D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV, D3DSAMP_ADDRESSW, D3DSAMP_BORDERCOLOR, D3DSAMP_MAGFILTER, D3DSAMP_MINFILTER, D3DSAMP_MIPFILTER,
        D3DSAMP_MIPMAPLODBIAS, D3DSAMP_MAXMIPLEVEL, D3DSAMP_MAXANISOTROPY, D3DSAMP_SRGBTEXTURE, D3DSAMP_ELEMENTINDEX
    };

    StateBlock9::StateBlock9(Device9* device) : Object9(device)
    {
        memset(&state, 0, sizeof(state));
    }

    StateBlock9::~StateBlock9()
    {
        ReleaseReferences();
    }

    void StateBlock9::SetAll()
    {
        m_hasContents = false;
        mask.renderStates.set();
        mask.samplerStates.set();
        mask.stageStates.set();
        mask.textures.set();
        mask.vsConstants.set();
        mask.psConstants.set();
        mask.vsConstantsI.set();
        mask.psConstantsI.set();
        mask.vsConstantsB.set();
        mask.psConstantsB.set();
        mask.streams.set();
        mask.clipPlanes.set();
        mask.vertexShader = mask.pixelShader = mask.declaration = mask.indices = true;
        mask.viewport = mask.scissor = mask.material = true;

        transforms.resize(512);
        for (UINT i = 0; i < transforms.size(); i++)
        {
            transforms[i].first = (D3DTRANSFORMSTATETYPE)i;
        }
    }

    void StateBlock9::SetType(D3DSTATEBLOCKTYPE type)
    {
        m_hasContents = false;
        if (type == D3DSBT_ALL)
        {
            SetAll();
            return;
        }

        if (type == D3DSBT_PIXELSTATE)
        {
            for (D3DRENDERSTATETYPE renderState : s_pixelRenderStates)
            {
                mask.renderStates.set(renderState);
            }

            for (UINT stage = 0; stage < MaxTextureStages; stage++)
            {
                for (D3DTEXTURESTAGESTATETYPE stageState : s_pixelStageStates)
                {
                    mask.stageStates.set(stage * 33 + stageState);
                }
            }

            for (UINT sampler = 0; sampler < TextureSlotCount; sampler++)
            {
                for (D3DSAMPLERSTATETYPE samplerState : s_pixelSamplerStates)
                {
                    mask.samplerStates.set(sampler * 14 + samplerState);
                }
            }

            mask.psConstants.set();
            mask.psConstantsI.set();
            mask.psConstantsB.set();
            mask.pixelShader = true;
        }
        else if (type == D3DSBT_VERTEXSTATE)
        {
            for (D3DRENDERSTATETYPE renderState : s_vertexRenderStates)
            {
                mask.renderStates.set(renderState);
            }

            for (UINT stage = 0; stage < MaxTextureStages; stage++)
            {
                mask.stageStates.set(stage * 33 + D3DTSS_TEXCOORDINDEX);
                mask.stageStates.set(stage * 33 + D3DTSS_TEXTURETRANSFORMFLAGS);
            }

            for (UINT sampler = 0; sampler < TextureSlotCount; sampler++)
            {
                mask.samplerStates.set(sampler * 14 + D3DSAMP_DMAPOFFSET);
            }

            mask.vsConstants.set();
            mask.vsConstantsI.set();
            mask.vsConstantsB.set();
            mask.vertexShader = mask.declaration = true;
        }
    }

    void StateBlock9::ReleaseReferences()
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

    void StateBlock9::BuildContents()
    {
        Contents& contents = m_contents;
        contents = Contents();

        auto addIndices = [](const auto& bits, std::vector<UINT16>& out)
        {
            for (UINT i = 0; i < bits.size(); i++)
            {
                if (bits.test(i))
                {
                    out.push_back((UINT16)i);
                }
            }
        };

        auto addRanges = [](const auto& bits, std::vector<std::pair<UINT16, UINT16>>& out)
        {
            for (UINT i = 0; i < bits.size();)
            {
                if (!bits.test(i))
                {
                    i++;
                    continue;
                }

                UINT first = i;
                while (i < bits.size() && bits.test(i))
                {
                    i++;
                }

                out.push_back({ (UINT16)first, (UINT16)(i - first) });
            }
        };

        addIndices(mask.renderStates, contents.renderStates);
        addIndices(mask.samplerStates, contents.samplerStates);
        addIndices(mask.stageStates, contents.stageStates);
        addRanges(mask.vsConstants, contents.vsConstants);
        addRanges(mask.psConstants, contents.psConstants);
        contents.textures = (UINT)mask.textures.to_ulong();
        contents.streams = (UINT)mask.streams.to_ulong();
        contents.clipPlanes = (UINT)mask.clipPlanes.to_ulong();
        contents.vsConstantsI = (UINT)mask.vsConstantsI.to_ulong();
        contents.psConstantsI = (UINT)mask.psConstantsI.to_ulong();
        contents.vsConstantsB = (UINT)mask.vsConstantsB.to_ulong();
        contents.psConstantsB = (UINT)mask.psConstantsB.to_ulong();
        m_hasContents = true;
    }

    HRESULT STDMETHODCALLTYPE StateBlock9::Capture()
    {
        if (!m_hasContents)
        {
            BuildContents();
        }

        const DeviceState& deviceState = m_device->state;
        const Contents& contents = m_contents;

        for (UINT16 i : contents.renderStates) state.renderStates[i] = deviceState.renderStates[i];
        for (UINT16 i : contents.samplerStates) state.samplerStates[i / 14][i % 14] = deviceState.samplerStates[i / 14][i % 14];
        for (UINT16 i : contents.stageStates) state.stageStates[i / 33][i % 33] = deviceState.stageStates[i / 33][i % 33];
        for (UINT i = 0; i < TextureSlotCount; i++)
        {
            if (contents.textures & (1u << i))
            {
                ReplaceReference(state.textures[i], deviceState.textures[i]);
            }
        }

        for (const auto& range : contents.vsConstants)
        {
            memcpy(state.vsConstants[range.first], deviceState.vsConstants[range.first], range.second * sizeof(float) * 4);
        }

        for (const auto& range : contents.psConstants)
        {
            memcpy(state.psConstants[range.first], deviceState.psConstants[range.first], range.second * sizeof(float) * 4);
        }

        for (UINT i = 0; i < 16; i++)
        {
            if (contents.vsConstantsI & (1u << i)) memcpy(state.vsConstantsI[i], deviceState.vsConstantsI[i], sizeof(int) * 4);
            if (contents.psConstantsI & (1u << i)) memcpy(state.psConstantsI[i], deviceState.psConstantsI[i], sizeof(int) * 4);
            if (contents.vsConstantsB & (1u << i)) state.vsConstantsB[i] = deviceState.vsConstantsB[i];
            if (contents.psConstantsB & (1u << i)) state.psConstantsB[i] = deviceState.psConstantsB[i];
        }

        for (UINT i = 0; i < MaxStreams; i++)
        {
            if (!(contents.streams & (1u << i))) continue;

            ReplaceReference(state.streams[i].buffer, deviceState.streams[i].buffer);
            state.streams[i].offset = deviceState.streams[i].offset;
            state.streams[i].stride = deviceState.streams[i].stride;
            state.streams[i].frequency = deviceState.streams[i].frequency;
        }

        for (auto& [type, matrix] : transforms)
        {
            matrix = m_device->transforms[type];
        }

        for (UINT i = 0; i < MaxClipPlanes; i++)
        {
            if (contents.clipPlanes & (1u << i))
            {
                memcpy(state.clipPlanes[i], deviceState.clipPlanes[i], sizeof(float) * 4);
            }
        }

        if (mask.vertexShader) ReplaceReference(state.vertexShader, deviceState.vertexShader);
        if (mask.pixelShader) ReplaceReference(state.pixelShader, deviceState.pixelShader);
        if (mask.indices) ReplaceReference(state.indices, deviceState.indices);
        if (mask.declaration)
        {
            ReplaceReference(state.declaration, deviceState.declaration);
            state.fvf = deviceState.fvf;
        }

        if (mask.viewport) state.viewport = deviceState.viewport;
        if (mask.scissor) state.scissor = deviceState.scissor;
        if (mask.material) state.material = deviceState.material;
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE StateBlock9::Apply()
    {
        if (!m_hasContents)
        {
            BuildContents();
        }

        Device9* device = m_device;
        const Contents& contents = m_contents;

        for (UINT16 i : contents.renderStates) device->SetRenderState((D3DRENDERSTATETYPE)i, state.renderStates[i]);
        for (UINT16 i : contents.samplerStates) device->SetSamplerStateInternal(i / 14, i % 14, state.samplerStates[i / 14][i % 14]);
        for (UINT16 i : contents.stageStates) device->SetTextureStageState(i / 33, (D3DTEXTURESTAGESTATETYPE)(i % 33), state.stageStates[i / 33][i % 33]);
        for (UINT i = 0; i < TextureSlotCount; i++)
        {
            if (contents.textures & (1u << i))
            {
                device->SetTextureInternal(i, state.textures[i]);
            }
        }

        for (const auto& range : contents.vsConstants)
        {
            device->SetVertexShaderConstantF(range.first, state.vsConstants[range.first], range.second);
        }

        for (const auto& range : contents.psConstants)
        {
            device->SetPixelShaderConstantF(range.first, state.psConstants[range.first], range.second);
        }

        for (UINT i = 0; i < 16; i++)
        {
            if (contents.vsConstantsI & (1u << i)) device->SetVertexShaderConstantI(i, state.vsConstantsI[i], 1);
            if (contents.psConstantsI & (1u << i)) device->SetPixelShaderConstantI(i, state.psConstantsI[i], 1);
            if (contents.vsConstantsB & (1u << i)) device->SetVertexShaderConstantB(i, &state.vsConstantsB[i], 1);
            if (contents.psConstantsB & (1u << i)) device->SetPixelShaderConstantB(i, &state.psConstantsB[i], 1);
        }

        for (UINT i = 0; i < MaxStreams; i++)
        {
            if (!(contents.streams & (1u << i))) continue;

            device->SetStreamSource(i, state.streams[i].buffer, state.streams[i].offset, state.streams[i].stride);
            device->SetStreamSourceFreq(i, state.streams[i].frequency);
        }

        for (const auto& [type, matrix] : transforms)
        {
            device->SetTransform(type, &matrix);
        }

        for (UINT i = 0; i < MaxClipPlanes; i++)
        {
            if (contents.clipPlanes & (1u << i))
            {
                device->SetClipPlane(i, state.clipPlanes[i]);
            }
        }

        if (mask.vertexShader) device->SetVertexShader(state.vertexShader);
        if (mask.pixelShader) device->SetPixelShader(state.pixelShader);
        if (mask.indices) device->SetIndices(state.indices);
        if (mask.declaration)
        {
            if (state.declaration)
            {
                device->SetVertexDeclaration(state.declaration);
            }
            else if (state.fvf)
            {
                device->SetFVF(state.fvf);
            }
        }

        if (mask.viewport) device->SetViewport(&state.viewport);
        if (mask.scissor) device->SetScissorRect(&state.scissor);
        if (mask.material) device->SetMaterial(&state.material);
        return D3D_OK;
    }

    // ========================
    // Swap Chain
    // ========================

    HRESULT STDMETHODCALLTYPE SwapChain9::Present(const RECT* source, const RECT* dest, HWND window, const RGNDATA* dirty, DWORD flags)
    {
        return m_device->Present(source, dest, window, dirty);
    }

    HRESULT STDMETHODCALLTYPE SwapChain9::GetFrontBufferData(IDirect3DSurface9* surface)
    {
        return m_device->GetFrontBufferData(0, surface);
    }

    HRESULT STDMETHODCALLTYPE SwapChain9::GetBackBuffer(UINT index, D3DBACKBUFFER_TYPE type, IDirect3DSurface9** surface)
    {
        return m_device->GetBackBuffer(0, index, type, surface);
    }

    HRESULT STDMETHODCALLTYPE SwapChain9::GetRasterStatus(D3DRASTER_STATUS* status)
    {
        return m_device->GetRasterStatus(0, status);
    }

    HRESULT STDMETHODCALLTYPE SwapChain9::GetDisplayMode(D3DDISPLAYMODE* mode)
    {
        return m_device->GetDisplayMode(0, mode);
    }

    HRESULT STDMETHODCALLTYPE SwapChain9::GetPresentParameters(D3DPRESENT_PARAMETERS* parameters)
    {
        if (!parameters) return D3DERR_INVALIDCALL;

        *parameters = m_device->presentParameters;
        return D3D_OK;
    }
}
