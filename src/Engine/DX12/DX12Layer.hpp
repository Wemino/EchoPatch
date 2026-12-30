#pragma once

#include "../../Globals.cpp"

#include <d3d9.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <vector>
#include <deque>
#include <string>
#include <memory>
#include <mutex>
#include <atomic>
#include <condition_variable>
#include <functional>
#include <bitset>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <share.h>
#include <cstdarg>
#include <cmath>
#include <type_traits>

// ===========================
// DX12Mode
// ===========================

// Direct3D 9 on top of Direct3D 12, FEAR's Direct3DCreate9 import is redirected to CreateDirect3D9
namespace DX12
{
    // ========================
    // Log
    // ========================

    void Log(const char* format, ...);
    void LogOpen();
    void SetFolder(const std::wstring& folder, const std::wstring& sharedFolder);
    std::wstring FolderPath(const wchar_t* name);
    void LogFailure(HRESULT hr, const char* call, const char* site);
    void LogOnce(const char* key, const char* format, ...);

    // ========================
    // Constants
    // ========================

    constexpr UINT MaxSamplers = 16;
    constexpr UINT MaxVertexSamplers = 4;

    // The vertex texture samplers follow the pixel samplers in the device state
    constexpr UINT TextureSlotCount = MaxSamplers + MaxVertexSamplers;
    constexpr UINT MaxStreams = 16;
    constexpr UINT MaxRenderTargets = 4;
    constexpr UINT MaxVSConstants = 256;
    constexpr UINT MaxPSConstants = 224;
    constexpr UINT MaxTextureStages = 8;
    constexpr UINT MaxClipPlanes = 6;
    constexpr UINT NullStreamSlot = 31;

    // Only compiled into the pixel shaders that need them, discard turns off the early depth and stencil tests
    constexpr UINT PixelAlphaTest = 1;
    constexpr UINT PixelClipPlanes = 2;
    constexpr UINT PixelFeatureCount = 4;

    // ps_1_1 to 1_3 variants for D3DTTFF_PROJECTED stages, 2 bits per stage give the coordinate tex divides by
    constexpr UINT PixelProjectedShift = 8;

    constexpr UINT SwapChainBufferCount = 3;
    constexpr UINT MaxSwapChainBuffers = DXGI_MAX_SWAP_CHAIN_BUFFERS;

    enum RootParameter : UINT
    {
        ROOT_VS_CONSTANTS,
        ROOT_PS_CONSTANTS,
        ROOT_FF_CONSTANTS,
        ROOT_PS_TEXTURES,
        ROOT_PS_SAMPLERS,
        ROOT_VS_TEXTURES,
        ROOT_VS_SAMPLERS,
        ROOT_COUNT
    };

    // ========================
    // Formats
    // ========================

    struct FormatInfo
    {
        D3DFORMAT d3d;
        DXGI_FORMAT resource;
        DXGI_FORMAT srv;
        DXGI_FORMAT rtv;
        DXGI_FORMAT dsv;
        UINT bytesPerBlock;     // Bytes per pixel, or per 4x4 block when compressed
        bool isCompressed;
        UINT d3dBytesPerPixel;  // What LockRect returns, differs from the storage for 16-bit formats
        UINT componentMapping;
        bool isDepth;
    };

    const FormatInfo* GetFormatInfo(D3DFORMAT format);
    bool CanGenerateMips(const FormatInfo* format);
    DXGI_FORMAT GetSrgbFormat(DXGI_FORMAT format);

    // ========================
    // Shader Translation
    // ========================

    struct ShaderInstruction
    {
        UINT opcode;
        UINT control;
        bool hasDst;
        UINT dstType, dstNum, dstMask, dstMod, dstShift;
        UINT srcCount;
        struct Source
        {
            UINT type, num;
            UINT swizzle[4];
            UINT modifier;
            bool isRelative;
            UINT relComponent;
            UINT relType;
        } src[4];
        UINT dclUsage, dclIndex, dclTexType;

        // defi and defb keep their integers here
        float defValues[4];
    };

    struct DecodedShader
    {
        bool isVertexShader = false;
        UINT major = 0, minor = 0;
        std::vector<ShaderInstruction> instructions;

        // Highest constant register read, without the ones set by def
        int maxConstant = -1;

        // Integer and boolean constants, or the bump mapping states of ps_1_x, go after the float constants
        bool usesIntegerConstants = false;
        bool usesBumpStates = false;

        // Constants set by def that relative addressing can reach, D3D9 gives relative reads their values too
        struct Constant { UINT reg; float values[4]; };
        std::vector<Constant> relativeDefines;

        bool hasExtraConstants = false;

        UINT samplerTypes[MaxSamplers] = {};
        UINT samplerMask = 0;
        struct Input { UINT reg, usage, index, mask; };

        // Inputs of vertex shaders and ps_3_0 and outputs of vs_3_0 declared by dcl
        std::vector<Input> inputs, outputs;

        UINT64 hash = 0;
        std::string error;
    };

    bool DecodeShader(const DWORD* bytecode, DecodedShader& out, std::vector<DWORD>& copy);

    // options are the integer inputs or the projected stages, samplerTypes the types ps_1_x doesn't declare
    std::string TranslateShader(const DecodedShader& shader, UINT options, const UINT* samplerTypes);
    std::string PixelFeatureDefines(UINT features);

    const char* GetFixedFunctionVSSource(bool isPretransformed);
    const char* GetFixedFunctionPSSource();
    const char* GetBlitSource();

    // Fixed-function constants in b2, shared by all stages
    struct FixedFunctionConstants
    {
        float clipPlanes[MaxClipPlanes][4];
        float clipEnable[2][4];
        float alphaTest[4];         // x = enabled, y = D3DCMPFUNC, z = reference from 0 to 255
        float fog[4];               // x = enabled, y = start, z = end, w = 1 / (end - start)
        float fogColor[4];
        float textureFactor[4];
        float stage[2][4];          // Color op, arg1, arg2, alpha op
        // Alpha arg1, alpha arg2, texture bound, w = declaration has COLOR0 for stage 0 or COLOR1 for stage 1
        float stageArgs[2][4];
        float viewport[4];          // x, y, 1 / width, 1 / height
        float worldViewProj[4][4];  // Fixed-function vertex path, rows of the transposed matrix
        float blit[4];              // Source rectangle for blits, in texture coordinates
    };

    // ========================
    // D3D12 Core
    // ========================

    struct GpuResource
    {
        ID3D12Resource* resource = nullptr;
        D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COMMON;
    };

    struct UploadAllocation
    {
        uint8_t* cpu = nullptr;
        D3D12_GPU_VIRTUAL_ADDRESS gpu = 0;
        ID3D12Resource* resource = nullptr;
        UINT64 offset = 0;
        bool isDedicated = false;
    };

    struct PipelineKey
    {
        UINT vsId;
        UINT psId;
        UINT layoutId;
        UINT8 topologyType;
        UINT8 renderTargetCount;
        UINT8 renderTargetFormats[MaxRenderTargets];
        UINT8 depthFormat;
        UINT8 sampleCount;
        UINT8 blendEnable, srcBlend, destBlend, blendOp, srcBlendAlpha, destBlendAlpha, blendOpAlpha;
        UINT8 writeMask[MaxRenderTargets];
        UINT8 depthEnable, depthWrite, depthFunc;
        UINT8 stencilEnable, twoSided;
        UINT8 stencilFunc, stencilFail, stencilDepthFail, stencilPass;
        UINT8 ccwFunc, ccwFail, ccwDepthFail, ccwPass;
        UINT8 stencilReadMask, stencilWriteMask;
        UINT8 cullMode, fillMode;

        // FEAR's NVDB render state, only set on GPUs with the depth bounds test
        UINT8 depthBounds;

        INT32 depthBias;
        float slopeScaledDepthBias;
    };

    // Keys are zeroed before they are filled, so their padding bytes always match
    template <typename T>
    struct BytesHash
    {
        size_t operator()(const T& value) const
        {
            static_assert(sizeof(T) % 4 == 0, "keys are hashed by 32-bit words");
            const uint32_t* words = reinterpret_cast<const uint32_t*>(&value);
            uint32_t hash = HashHelper::FNV_OFFSET_BASIS;
            for (size_t i = 0; i < sizeof(T) / 4; i++)
            {
                hash = (hash ^ words[i]) * HashHelper::FNV_PRIME;
            }

            return hash;
        }
    };

    template <typename T>
    struct BytesEqual
    {
        bool operator()(const T& a, const T& b) const { return memcmp(&a, &b, sizeof(T)) == 0; }
    };

    struct SamplerTableKey
    {
        D3D12_SAMPLER_DESC samplers[MaxSamplers];
    };

    class Core
    {
    public:
        ~Core();
        bool Initialize();
        void Start();
        bool LoadModules();

        HMODULE d3d12Module = nullptr;
        HMODULE dxgiModule = nullptr;
        HMODULE compilerModule = nullptr;
        PFN_D3D12_CREATE_DEVICE pD3D12CreateDevice = nullptr;
        HRESULT(WINAPI* pD3D12SerializeRootSignature)(const D3D12_ROOT_SIGNATURE_DESC*, D3D_ROOT_SIGNATURE_VERSION, ID3DBlob**, ID3DBlob**) = nullptr;
        HRESULT(WINAPI* pCreateDXGIFactory2)(UINT, REFIID, void**) = nullptr;
        HRESULT(WINAPI* pD3DCompile)(LPCVOID, SIZE_T, LPCSTR, const void*, void*, LPCSTR, LPCSTR, UINT, UINT, ID3DBlob**, ID3DBlob**) = nullptr;
        HRESULT(WINAPI* pD3DCreateBlob)(SIZE_T, ID3DBlob**) = nullptr;

        IDXGIFactory4* factory = nullptr;
        UINT64 samplerGeneration = 0;
        IDXGIAdapter1* adapter = nullptr;
        DXGI_ADAPTER_DESC1 adapterDesc = {};
        ID3D12Device* device = nullptr;
        ID3D12CommandQueue* queue = nullptr;
        ID3D12RootSignature* rootSignature = nullptr;
        bool isTearingSupported = false;
        bool isDepthBoundsSupported = false;
        bool isSrgbSupported = false;
        std::recursive_mutex mutex;

        // One command list is always open, Submit executes it and opens the next
        ID3D12GraphicsCommandList* list = nullptr;

        // The same list, set only with the depth bounds test
        ID3D12GraphicsCommandList1* list1 = nullptr;

        bool bindingsDirty = true;
        UINT64 Submit();
        void WaitForFence(UINT64 value);
        bool WaitForFence(UINT64 value, DWORD milliseconds);
        void WaitIdle();
        UINT64 CompletedFence();
        UINT64 PendingFence() const { return m_nextFence; }
        UINT64 SignalRecorded();

        void DeferRelease(IUnknown* object);

        // Transient memory, valid until the list it is used in has completed
        UploadAllocation AllocateUpload(UINT64 size, UINT64 alignment);

        // Called once an upload is written and copied, never during the allocations of a draw
        void FinishUpload(const UploadAllocation& upload);

        D3D12_CPU_DESCRIPTOR_HANDLE AllocateCpuDescriptor(D3D12_DESCRIPTOR_HEAP_TYPE type);
        void FreeCpuDescriptor(D3D12_DESCRIPTOR_HEAP_TYPE type, D3D12_CPU_DESCRIPTOR_HANDLE handle);
        D3D12_GPU_DESCRIPTOR_HANDLE AllocateShaderVisible(UINT count, D3D12_CPU_DESCRIPTOR_HANDLE& cpuStart);
        D3D12_GPU_DESCRIPTOR_HANDLE GetSamplerTable(const D3D12_SAMPLER_DESC* samplers, UINT count);
        D3D12_CPU_DESCRIPTOR_HANDLE nullSrv2D = {}, nullSrvCube = {}, nullSrv3D = {};
        UINT srvDescriptorSize = 0, samplerDescriptorSize = 0;

        void Transition(GpuResource& resource, D3D12_RESOURCE_STATES state);
        bool ReadbackSubresource(GpuResource& resource, UINT subresource, std::vector<uint8_t>& data, UINT& rowPitch);
        GpuResource nullVertexBuffer;

        ID3DBlob* Compile(const std::string& source, const char* target, const char* name);

        struct PendingShader
        {
            std::string source, name;
            const char* target = nullptr;
            UINT64 key = 0;
            std::mutex mutex;
            std::condition_variable done;
            bool isStarted = false, isDone = false;
            ID3DBlob* blob = nullptr;
            ~PendingShader() { if (blob) blob->Release(); }
        };

        // Later jobs only start once no other job waits
        std::shared_ptr<PendingShader> CompileInBackground(const std::string& source, const char* target, const char* name, bool isLater = false);
        ID3DBlob* WaitForShader(PendingShader& pending);
        void RunInBackground(std::function<void()> job, bool isLater = false);
        UINT RegisterShaderBlob(ID3DBlob* blob);

        // An id of 0 with pending set is a variant still being compiled
        bool FindVariant(UINT64 shader, UINT64 key, UINT& id, std::shared_ptr<PendingShader>& pending) const;
        void KeepVariant(UINT64 shader, UINT64 key, UINT id, std::shared_ptr<PendingShader> pending = nullptr);
        void ForgetVariant(UINT64 shader, UINT64 key, const PendingShader& pending);

        ID3DBlob* GetShaderBlob(UINT id) { return id < m_shaderBlobs.size() ? m_shaderBlobs[id] : nullptr; }
        UINT RegisterInputLayout(const std::vector<D3D12_INPUT_ELEMENT_DESC>& elements, const std::vector<std::string>& names, const std::string& key);
        UINT RegisterLayoutFromKey(const std::string& key);
        ID3D12PipelineState* GetPipeline(const PipelineKey& key);
        void PrepareSampleCount(UINT samples, DXGI_FORMAT depthFormat);
        UINT FixedFunctionPixelShader(UINT features) const { return m_ffPixelShaders[features % PixelFeatureCount]; }
        UINT ResolvePixelShader() const { return m_resolvePixelShader; }
        UINT ScalePixelShader(bool gamma) const { return m_scalePixelShader[gamma]; }
        UINT ffVertexShader[2] = {}, blitVertexShader = 0, blitPixelShader = 0;

        void HandleDeviceRemoved(const char* site);
        void SavePipelineCache();
        void BindHeaps();

        // Counts the barriers, a draw keeps its texture table when none was recorded since
        UINT64 transitions = 0;

        // A freed descriptor can come back for another texture or target
        UINT64 srvFrees = 0;
        UINT64 targetFrees = 0;

        // D3DUSAGE_AUTOGENMIPMAP textures whose top level changed
        std::atomic<UINT> staleMipImages = 0;

        std::atomic<bool> isDeviceRemoved = false;

        // Before this is set a failure falls back to Direct3D 9, after it the process ends
        std::atomic<bool> isReady = false;

    private:
        struct Page
        {
            ID3D12Resource* resource = nullptr;
            uint8_t* cpu = nullptr;
            D3D12_GPU_VIRTUAL_ADDRESS gpu = 0;
            UINT64 size = 0;
            UINT64 used = 0;
            UINT64 fence = 0;
        };

        struct DescriptorPage
        {
            UINT start = 0;
            UINT used = 0;
            UINT64 fence = 0;
        };

        struct CpuHeap
        {
            ID3D12DescriptorHeap* heap = nullptr;
            UINT size = 0;
            UINT next = 0;
            std::vector<UINT> freeList;
        };

        bool CreateDeviceAndQueue();
        bool CreateRootSignature();
        bool CreateHeaps();
        bool CreateBuiltInShaders();
        void RetireCompleted();
        Page* NewUploadPage(UINT64 size);

        UINT m_ffPixelShaders[PixelFeatureCount] = {};
        UINT m_resolvePixelShader = 0;
        UINT m_scalePixelShader[2] = {};
        void BuildPendingShader(PendingShader& pending);
        static DWORD WINAPI BackgroundThread(LPVOID parameter);
        std::mutex m_shaderCacheMutex;
        std::unordered_map<UINT64, std::shared_ptr<PendingShader>> m_pendingShaders;
        std::mutex m_jobMutex;
        std::condition_variable m_jobReady;
        std::deque<std::function<void()>> m_jobs, m_laterJobs;
        UINT m_backgroundThreads = 0;
        bool m_isListEmpty = true;
        ID3D12Device2* m_device2 = nullptr;
        ID3D12Fence* m_fence = nullptr;
        HANDLE m_fenceEvent = nullptr;
        HANDLE m_queryEvent = nullptr;
        UINT64 m_nextFence = 1;

        struct Allocator { ID3D12CommandAllocator* allocator; UINT64 fence; };
        std::deque<Allocator> m_allocators;
        ID3D12CommandAllocator* m_currentAllocator = nullptr;

        std::deque<std::pair<UINT64, IUnknown*>> m_deferred;

        static constexpr UINT64 UploadPageSize = 4 * 1024 * 1024;
        std::vector<Page*> m_uploadPages;
        std::vector<Page*> m_freeUploadPages;
        std::deque<Page*> m_retiredUploadPages;
        Page* m_currentUpload = nullptr;

        // Fence and size of each large upload not released yet, vkd3d-proton keeps them mapped until then
        static constexpr UINT64 MaxDedicatedUploadBytes = 256 * 1024 * 1024;
        std::deque<std::pair<UINT64, UINT64>> m_dedicatedUploads;
        UINT64 m_dedicatedUploadBytes = 0;

        // Under 16MB of descriptors, ReShade's add-on support stores heap offsets in 24 bits in 32-bit games
        static constexpr UINT ShaderVisibleDescriptors = 131072;
        static constexpr UINT DescriptorPageSize = 4096;
        ID3D12DescriptorHeap* m_srvHeap = nullptr;
        std::vector<DescriptorPage> m_descriptorPages;
        std::vector<UINT> m_freeDescriptorPages;
        std::deque<UINT> m_retiredDescriptorPages;
        int m_currentDescriptorPage = -1;

        // The tables are made in one half while the GPU finishes with the other
        static constexpr UINT SamplerHeapSize = 2048;
        static constexpr UINT SamplerHalfSize = SamplerHeapSize / 2;
        ID3D12DescriptorHeap* m_samplerHeap = nullptr;
        UINT m_samplerHalf = 0;
        UINT m_samplerNext = 0;
        UINT64 m_samplerHalfFence[2] = {};
        std::unordered_map<SamplerTableKey, UINT, BytesHash<SamplerTableKey>, BytesEqual<SamplerTableKey>> m_samplerTables;

        CpuHeap m_cpuHeaps[D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES];

        std::vector<ID3DBlob*> m_shaderBlobs;
        struct VariantId { UINT64 shader, key; };
        struct Variant
        {
            UINT id;
            std::shared_ptr<PendingShader> pending;
        };
        std::unordered_map<VariantId, Variant, BytesHash<VariantId>, BytesEqual<VariantId>> m_variants;
        struct InputLayout
        {
            std::vector<D3D12_INPUT_ELEMENT_DESC> elements;
            std::vector<std::string> names;
        };
        std::vector<std::unique_ptr<InputLayout>> m_inputLayouts;
        std::unordered_map<std::string, UINT> m_inputLayoutIds;
        std::unordered_map<PipelineKey, ID3D12PipelineState*, BytesHash<PipelineKey>, BytesEqual<PipelineKey>> m_pipelines;
        std::mutex m_pipelineMutex;

        std::unordered_set<PipelineKey, BytesHash<PipelineKey>, BytesEqual<PipelineKey>> m_buildingPipelines;
        std::condition_variable m_pipelineBuilt;

        static constexpr UINT MaxPipelineRetries = 16;
        struct FailedPipeline
        {
            UINT64 retryFence = 0;
            UINT attempts = 0;
            HRESULT result = S_OK;
        };
        std::unordered_map<PipelineKey, FailedPipeline, BytesHash<PipelineKey>, BytesEqual<PipelineKey>> m_failedPipelines;

        struct PreparedPipeline
        {
            PipelineKey key;
            ID3DBlob* vs;
            ID3DBlob* ps;
            const InputLayout* layout;
            UINT64 name;
        };

        ID3D12PipelineState* BuildPipeline(const PipelineKey& key, ID3DBlob* vs, ID3DBlob* ps, const InputLayout* layout, UINT64 name, HRESULT& result);
        UINT64 PipelineName(const PipelineKey& key);
        void LoadPipelineCache();
        void LoadPipelineLibrary(bool isUsable);
        void RecordPipeline(const PipelineKey& key);
        static DWORD WINAPI PreparePipelines(LPVOID parameter);
        void PreparePipeline(const PreparedPipeline& prepared);
        std::vector<UINT64> m_shaderHashes;
        std::unordered_map<UINT64, UINT> m_shaderIds;
        std::vector<std::string> m_layoutKeys;
        std::vector<PreparedPipeline> m_prepared;
        std::atomic<size_t> m_nextPrepared = 0;
        std::unordered_set<UINT64> m_recordedShaders, m_recordedLayouts;
        std::unordered_map<UINT64, PipelineKey> m_recordedPipelines;
        FILE* m_pipelineFile = nullptr;
        ID3D12PipelineLibrary* m_pipelineLibrary = nullptr;
        ID3D12PipelineLibrary1* m_pipelineLibrary1 = nullptr;
        std::vector<uint8_t> m_libraryData;

        // Read without a lock, not changed after LoadPipelineCache
        std::unordered_set<UINT64> m_libraryNames;
        std::mutex m_libraryMutex;
        bool m_hasLibraryChanged = false;

        void LoadShaderCache();
        std::unordered_map<UINT64, std::vector<uint8_t>> m_shaderCache;
        FILE* m_shaderCacheFile = nullptr;
        bool m_isShaderCacheHeld = false;
        bool m_isShaderCacheLoaded = false;
        uint32_t m_compilerIdentity[3] = {};
    };

    inline Core* g_Core = nullptr;

    // Windows 10 1909 or later and an adapter with feature level 11_0
    bool CheckRequirements(std::string& reason);

    std::string DescribeModule(HMODULE module);
    std::string DescribeFile(const wchar_t* path);
    std::string DescribeVersion(const wchar_t* path);
    bool IsSystemModule(HMODULE module);
    void UseSystemModules();
    IDXGIAdapter1* PickAdapter(IDXGIFactory4* factory);
    bool GetPrimaryDisplay(MONITORINFOEXW& info);
    std::string DescribeAdapter(IDXGIAdapter1* adapter);

    class Device9;

    bool ReadSession(std::string& state, UINT& failures, std::string& adapter, std::string& reason);
    bool StartSession(const std::string& adapter, UINT failures);
    void KeepSessionFailed(const std::string& adapter, UINT failures, const std::string& reason);
    void MarkSession(const char* state);
    void EndSession();
    void SetSessionDevice(Device9* device);
    void ForgetSessionDevice(Device9* device);
    bool IsSessionDevice(IDirect3DDevice9* device);
    bool KeepFailedLog(const wchar_t* name);
    [[noreturn]] void FailSession(const char* reason, bool isDefinite);

    // ========================
    // Direct3D 9 Objects
    // ========================

    class Direct3D9;
    class Surface9;

    struct Image
    {
        GpuResource gpu;
        const FormatInfo* format = nullptr;
        D3DFORMAT d3dFormat = D3DFMT_UNKNOWN;
        D3DRESOURCETYPE type = D3DRTYPE_SURFACE;
        D3DPOOL pool = D3DPOOL_DEFAULT;
        DWORD usage = 0;
        UINT width = 0, height = 0, depth = 1, levels = 1, faces = 1;
        UINT samples = 1;

        // SYSTEMMEM and SCRATCH surfaces have no GPU resource, cpuData has their subresources one after another
        bool isCpuOnly = false;
        std::vector<uint8_t> cpuData;
        std::vector<UINT> cpuOffsets;

        D3D12_CPU_DESCRIPTOR_HANDLE srv = {};
        D3D12_CPU_DESCRIPTOR_HANDLE srgbSrv = {};
        bool hasSrv = false;

        // RTV or DSV of each subresource, created on first use
        std::vector<D3D12_CPU_DESCRIPTOR_HANDLE> views;

        // Like D3D9 drivers, a 2D texture with D3DUSAGE_AUTOGENMIPMAP keeps all its levels
        bool hasAutoMips = false;
        bool hasStaleMips = false;
        std::vector<D3D12_CPU_DESCRIPTOR_HANDLE> levelSrvs;

        struct LockState
        {
            bool isLocked = false;
            std::vector<uint8_t> data;
            UINT pitch = 0;
            RECT rect = {};
            DWORD flags = 0;
            UINT count = 0;
            std::vector<uint8_t> shadow;
        };
        std::vector<LockState> locks;

        ~Image();
        bool Create(D3DRESOURCETYPE resourceType, UINT w, UINT h, UINT d, UINT levelCount, DWORD resourceUsage, D3DFORMAT resourceFormat, D3DPOOL resourcePool, UINT sampleCount, const char* site);
        UINT LevelWidth(UINT level) const { return std::max(1u, width >> level); }
        UINT LevelHeight(UINT level) const { return std::max(1u, height >> level); }
        UINT LevelDepth(UINT level) const { return std::max(1u, depth >> level); }
        UINT Subresource(UINT level, UINT face) const { return level + face * levels; }
        bool IsRenderTarget() const { return (usage & D3DUSAGE_RENDERTARGET) != 0; }
        bool IsDepthStencil() const { return (usage & D3DUSAGE_DEPTHSTENCIL) != 0; }
        D3D12_CPU_DESCRIPTOR_HANDLE CreateSrv(DXGI_FORMAT viewFormat);
        D3D12_CPU_DESCRIPTOR_HANDLE GetSrv(bool isSrgb);
        D3D12_CPU_DESCRIPTOR_HANDLE GetView(UINT subresource, bool isSrgb = false);
        D3D12_CPU_DESCRIPTOR_HANDLE GetLevelSrv(UINT level);
        void MarkMipsStale();
        HRESULT Lock(UINT subresource, D3DLOCKED_RECT* locked, const RECT* rect, DWORD flags);
        HRESULT Unlock(UINT subresource);
        void Upload(UINT subresource, const uint8_t* data, UINT pitch, const RECT& rect, UINT slices = 1, UINT slicePitch = 0);
        bool Read(UINT subresource, uint8_t* data, UINT pitch, const RECT& rect);
    };

    template <typename T>
    static void ReplaceReference(T*& slot, T* value)
    {
        if (slot == value) return;

        if (value) value->AddRef();
        if (slot) slot->Release();
        slot = value;
    }

    // A large CPU copy can fail when the 32-bit address space is full
    template <typename T>
    static bool TryResize(std::vector<T>& vector, size_t size)
    {
        try
        {
            vector.resize(size);
            return true;
        }
        catch (...)
        {
            LogOnce("OutOfMemory", "Out of memory for a copy of %llu bytes, the call returns an error", (unsigned long long)size * sizeof(T));
            return false;
        }
    }

    template <typename Interface>
    class Resource9 : public Interface
    {
    public:
        Resource9(Device9* device, D3DRESOURCETYPE type) : m_device(device), m_type(type) {}
        virtual ~Resource9() = default;

        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** object) override;
        ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&m_refCount); }
        ULONG STDMETHODCALLTYPE Release() override
        {
            ULONG count = InterlockedDecrement(&m_refCount);
            if (count == 0) delete this;
            return count;
        }

        HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice9** device) override;
        HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID guid, const void* data, DWORD size, DWORD flags) override;
        HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID guid, void* data, DWORD* size) override;
        HRESULT STDMETHODCALLTYPE FreePrivateData(REFGUID guid) override;
        DWORD STDMETHODCALLTYPE SetPriority(DWORD priority) override { DWORD old = m_priority; m_priority = priority; return old; }
        DWORD STDMETHODCALLTYPE GetPriority() override { return m_priority; }
        void STDMETHODCALLTYPE PreLoad() override {}
        D3DRESOURCETYPE STDMETHODCALLTYPE GetType() override { return m_type; }

    protected:
        Device9* m_device;
        D3DRESOURCETYPE m_type;
        LONG m_refCount = 1;
        DWORD m_priority = 0;
        struct PrivateData { GUID guid; std::vector<uint8_t> data; bool isInterface; };
        std::vector<PrivateData> m_privateData;
    };

    class Surface9 : public Resource9<IDirect3DSurface9>
    {
    public:
        Surface9(Device9* device, std::shared_ptr<Image> surfaceImage, UINT surfaceLevel, UINT surfaceFace, IUnknown* container);

        ULONG STDMETHODCALLTYPE AddRef() override;
        ULONG STDMETHODCALLTYPE Release() override;
        HRESULT STDMETHODCALLTYPE GetContainer(REFIID riid, void** container) override;
        HRESULT STDMETHODCALLTYPE GetDesc(D3DSURFACE_DESC* desc) override;
        HRESULT STDMETHODCALLTYPE LockRect(D3DLOCKED_RECT* locked, const RECT* rect, DWORD flags) override;
        HRESULT STDMETHODCALLTYPE UnlockRect() override;
        HRESULT STDMETHODCALLTYPE GetDC(HDC* dc) override;
        HRESULT STDMETHODCALLTYPE ReleaseDC(HDC dc) override;

        std::shared_ptr<Image> image;
        UINT level, face;
        UINT Subresource() const { return image->Subresource(level, face); }
        UINT Width() const { return image->LevelWidth(level); }
        UINT Height() const { return image->LevelHeight(level); }

    private:
        IUnknown* m_container;
    };

    class Texture9 : public Resource9<IDirect3DTexture9>
    {
    public:
        Texture9(Device9* device, std::shared_ptr<Image> textureImage);
        ~Texture9();

        DWORD STDMETHODCALLTYPE SetLOD(DWORD lod) override { DWORD old = m_lod; m_lod = lod; return old; }
        DWORD STDMETHODCALLTYPE GetLOD() override { return m_lod; }
        DWORD STDMETHODCALLTYPE GetLevelCount() override { return (DWORD)m_surfaces.size(); }
        HRESULT STDMETHODCALLTYPE SetAutoGenFilterType(D3DTEXTUREFILTERTYPE type) override { m_autoGenFilter = type; return D3D_OK; }
        D3DTEXTUREFILTERTYPE STDMETHODCALLTYPE GetAutoGenFilterType() override { return m_autoGenFilter; }
        void STDMETHODCALLTYPE GenerateMipSubLevels() override;
        HRESULT STDMETHODCALLTYPE GetLevelDesc(UINT level, D3DSURFACE_DESC* desc) override;
        HRESULT STDMETHODCALLTYPE GetSurfaceLevel(UINT level, IDirect3DSurface9** surface) override;
        HRESULT STDMETHODCALLTYPE LockRect(UINT level, D3DLOCKED_RECT* locked, const RECT* rect, DWORD flags) override;
        HRESULT STDMETHODCALLTYPE UnlockRect(UINT level) override;
        HRESULT STDMETHODCALLTYPE AddDirtyRect(const RECT* rect) override { return D3D_OK; }

        std::shared_ptr<Image> image;

    private:
        std::vector<Surface9*> m_surfaces;
        DWORD m_lod = 0;
        D3DTEXTUREFILTERTYPE m_autoGenFilter = D3DTEXF_LINEAR;
    };

    class CubeTexture9 : public Resource9<IDirect3DCubeTexture9>
    {
    public:
        CubeTexture9(Device9* device, std::shared_ptr<Image> textureImage);
        ~CubeTexture9();

        DWORD STDMETHODCALLTYPE SetLOD(DWORD lod) override { DWORD old = m_lod; m_lod = lod; return old; }
        DWORD STDMETHODCALLTYPE GetLOD() override { return m_lod; }
        DWORD STDMETHODCALLTYPE GetLevelCount() override { return image->levels; }
        HRESULT STDMETHODCALLTYPE SetAutoGenFilterType(D3DTEXTUREFILTERTYPE type) override { m_autoGenFilter = type; return D3D_OK; }
        D3DTEXTUREFILTERTYPE STDMETHODCALLTYPE GetAutoGenFilterType() override { return m_autoGenFilter; }
        void STDMETHODCALLTYPE GenerateMipSubLevels() override;
        HRESULT STDMETHODCALLTYPE GetLevelDesc(UINT level, D3DSURFACE_DESC* desc) override;
        HRESULT STDMETHODCALLTYPE GetCubeMapSurface(D3DCUBEMAP_FACES face, UINT level, IDirect3DSurface9** surface) override;
        HRESULT STDMETHODCALLTYPE LockRect(D3DCUBEMAP_FACES face, UINT level, D3DLOCKED_RECT* locked, const RECT* rect, DWORD flags) override;
        HRESULT STDMETHODCALLTYPE UnlockRect(D3DCUBEMAP_FACES face, UINT level) override;
        HRESULT STDMETHODCALLTYPE AddDirtyRect(D3DCUBEMAP_FACES face, const RECT* rect) override { return D3D_OK; }

        std::shared_ptr<Image> image;

    private:
        std::vector<Surface9*> m_surfaces;
        DWORD m_lod = 0;
        D3DTEXTUREFILTERTYPE m_autoGenFilter = D3DTEXF_LINEAR;
    };

    class VolumeTexture9 : public Resource9<IDirect3DVolumeTexture9>
    {
    public:
        VolumeTexture9(Device9* device, std::shared_ptr<Image> textureImage);

        DWORD STDMETHODCALLTYPE SetLOD(DWORD lod) override { DWORD old = m_lod; m_lod = lod; return old; }
        DWORD STDMETHODCALLTYPE GetLOD() override { return m_lod; }
        DWORD STDMETHODCALLTYPE GetLevelCount() override { return image->levels; }
        HRESULT STDMETHODCALLTYPE SetAutoGenFilterType(D3DTEXTUREFILTERTYPE type) override { return D3D_OK; }
        D3DTEXTUREFILTERTYPE STDMETHODCALLTYPE GetAutoGenFilterType() override { return D3DTEXF_LINEAR; }
        void STDMETHODCALLTYPE GenerateMipSubLevels() override {}
        HRESULT STDMETHODCALLTYPE GetLevelDesc(UINT level, D3DVOLUME_DESC* desc) override;
        HRESULT STDMETHODCALLTYPE GetVolumeLevel(UINT level, IDirect3DVolume9** volume) override;
        HRESULT STDMETHODCALLTYPE LockBox(UINT level, D3DLOCKED_BOX* locked, const D3DBOX* box, DWORD flags) override;
        HRESULT STDMETHODCALLTYPE UnlockBox(UINT level) override;
        HRESULT STDMETHODCALLTYPE AddDirtyBox(const D3DBOX* box) override { return D3D_OK; }

        std::shared_ptr<Image> image;

    private:
        DWORD m_lod = 0;
    };

    template <typename Interface, typename Desc>
    class Buffer9 : public Resource9<Interface>
    {
    public:
        Buffer9(Device9* device, D3DRESOURCETYPE type, UINT bufferLength, DWORD bufferUsage, D3DFORMAT bufferFormat, D3DPOOL bufferPool, DWORD bufferFvf);
        ~Buffer9();
        bool CreateGpu();

        HRESULT STDMETHODCALLTYPE Lock(UINT offset, UINT size, void** pointer, DWORD flags) override;
        HRESULT STDMETHODCALLTYPE Unlock() override;
        HRESULT STDMETHODCALLTYPE GetDesc(Desc* desc) override;

        bool HasGpu() const { return isDynamic ? !m_slices.empty() : gpu.resource != nullptr; }
        D3D12_GPU_VIRTUAL_ADDRESS GpuAddress() const;
        const uint8_t* Contents() const { return data.data(); }
        void MarkUsed();

        GpuResource gpu;
        std::vector<uint8_t> data;
        UINT length;
        DWORD usage;
        D3DFORMAT format;
        D3DPOOL pool;
        DWORD fvf;
        bool isDynamic = false;

    private:
        // Dynamic buffers are copied to upload memory read by the GPU
        // A lock moves to another copy while the GPU still reads this one
        struct Slice
        {
            ID3D12Resource* resource;
            uint8_t* cpu;
            UINT64 fence;
        };

        bool AddSlice();
        void NextSlice(bool keepContents);

        std::vector<Slice> m_slices;
        UINT m_current = 0;
        UINT m_lockCount = 0;
        UINT m_dirtyStart = UINT_MAX, m_dirtyEnd = 0;
    };

    using VertexBuffer9 = Buffer9<IDirect3DVertexBuffer9, D3DVERTEXBUFFER_DESC>;
    using IndexBuffer9 = Buffer9<IDirect3DIndexBuffer9, D3DINDEXBUFFER_DESC>;

    template <typename Interface>
    class Object9 : public Interface
    {
    public:
        Object9(Device9* device) : m_device(device) {}
        virtual ~Object9() = default;

        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** object) override;
        ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&m_refCount); }
        ULONG STDMETHODCALLTYPE Release() override
        {
            ULONG count = InterlockedDecrement(&m_refCount);
            if (count == 0) delete this;
            return count;
        }

        HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice9** device) override;

    protected:
        Device9* m_device;
        LONG m_refCount = 1;
    };

    class VertexDeclaration9 : public Object9<IDirect3DVertexDeclaration9>
    {
    public:
        VertexDeclaration9(Device9* device, const D3DVERTEXELEMENT9* declaration, DWORD declarationFvf);
        HRESULT STDMETHODCALLTYPE GetDeclaration(D3DVERTEXELEMENT9* declaration, UINT* count) override;

        // Without the end marker
        std::vector<D3DVERTEXELEMENT9> elements;

        DWORD fvf;
        UINT id;
        bool isPretransformed = false;
    };

    class Shader9Base
    {
    public:
        DecodedShader decoded;
        std::vector<DWORD> bytecode;

        // Variant key to compiled blob id, 0 when the compilation failed
        std::unordered_map<UINT64, UINT> variants;
        UINT64 lastVariantKey = UINT64_MAX;
        UINT lastVariantId = 0;
        std::unordered_map<UINT64, std::shared_ptr<Core::PendingShader>> pending;

        // Options are a vertex shader's integer inputs, or a pixel shader's features and projected stages
        UINT GetVariant(UINT options, const UINT* samplerTypes);
        void PrepareVariants();

    private:
        bool UsesBoundTypes(const UINT* samplerTypes) const { return !decoded.isVertexShader && decoded.major == 1 && samplerTypes; }
        UINT64 VariantKey(UINT options, const UINT* samplerTypes) const;
        std::string VariantSource(UINT options, const UINT* samplerTypes) const;
        std::string Name() const;
        void PrepareVariant(UINT options, bool isLater, const UINT* samplerTypes = nullptr);
        UINT TakeVariant(UINT64 key, Core::PendingShader& shader);
    };

    class VertexShader9 : public Object9<IDirect3DVertexShader9>, public Shader9Base
    {
    public:
        VertexShader9(Device9* device) : Object9(device) {}
        HRESULT STDMETHODCALLTYPE GetFunction(void* data, UINT* size) override;
    };

    class PixelShader9 : public Object9<IDirect3DPixelShader9>, public Shader9Base
    {
    public:
        PixelShader9(Device9* device) : Object9(device) {}
        HRESULT STDMETHODCALLTYPE GetFunction(void* data, UINT* size) override;
    };

    class Query9 : public Object9<IDirect3DQuery9>
    {
    public:
        Query9(Device9* device, D3DQUERYTYPE type) : Object9(device), m_type(type) {}
        D3DQUERYTYPE STDMETHODCALLTYPE GetType() override { return m_type; }
        DWORD STDMETHODCALLTYPE GetDataSize() override;
        HRESULT STDMETHODCALLTYPE Issue(DWORD flags) override;
        HRESULT STDMETHODCALLTYPE GetData(void* data, DWORD size, DWORD flags) override;

    private:
        D3DQUERYTYPE m_type;
        UINT64 m_fence = 0;
        bool m_isIssued = false;
    };

    struct DeviceState
    {
        DWORD renderStates[256];
        DWORD samplerStates[TextureSlotCount][14];
        DWORD stageStates[MaxTextureStages][33];
        IDirect3DBaseTexture9* textures[TextureSlotCount];
        VertexShader9* vertexShader;
        PixelShader9* pixelShader;
        VertexDeclaration9* declaration;
        DWORD fvf;
        struct Stream { VertexBuffer9* buffer; UINT offset; UINT stride; UINT frequency; } streams[MaxStreams];
        IndexBuffer9* indices;
        float vsConstants[MaxVSConstants][4];
        float psConstants[MaxPSConstants][4];
        int vsConstantsI[16][4];
        int psConstantsI[16][4];
        BOOL vsConstantsB[16];
        BOOL psConstantsB[16];
        D3DVIEWPORT9 viewport;
        RECT scissor;
        float clipPlanes[MaxClipPlanes][4];
        D3DMATERIAL9 material;
    };

    struct StateMask
    {
        std::bitset<256> renderStates;
        std::bitset<TextureSlotCount * 14> samplerStates;
        std::bitset<MaxTextureStages * 33> stageStates;
        std::bitset<TextureSlotCount> textures;
        std::bitset<MaxVSConstants> vsConstants;
        std::bitset<MaxPSConstants> psConstants;
        std::bitset<16> vsConstantsI, psConstantsI, vsConstantsB, psConstantsB;
        std::bitset<MaxStreams> streams;
        std::bitset<MaxClipPlanes> clipPlanes;
        bool vertexShader = false, pixelShader = false, declaration = false, indices = false;
        bool viewport = false, scissor = false, material = false;
    };

    class StateBlock9 : public Object9<IDirect3DStateBlock9>
    {
    public:
        StateBlock9(Device9* device);
        ~StateBlock9();
        HRESULT STDMETHODCALLTYPE Capture() override;
        HRESULT STDMETHODCALLTYPE Apply() override;

        void SetAll();
        void SetType(D3DSTATEBLOCKTYPE type);
        void ReleaseReferences();

        DeviceState state;
        StateMask mask;
        std::vector<std::pair<D3DTRANSFORMSTATETYPE, D3DMATRIX>> transforms;

    private:
        // Made from the mask at the first Capture or Apply, D3DX uses hundreds of small state blocks per frame
        struct Contents
        {
            std::vector<UINT16> renderStates, samplerStates, stageStates;

            // First register and count
            std::vector<std::pair<UINT16, UINT16>> vsConstants, psConstants;

            UINT textures = 0, streams = 0, clipPlanes = 0;
            UINT vsConstantsI = 0, psConstantsI = 0, vsConstantsB = 0, psConstantsB = 0;
        };
        void BuildContents();
        Contents m_contents;
        bool m_hasContents = false;
    };

    class SwapChain9 : public Object9<IDirect3DSwapChain9>
    {
    public:
        SwapChain9(Device9* device) : Object9(device) {}
        HRESULT STDMETHODCALLTYPE Present(const RECT* source, const RECT* dest, HWND window, const RGNDATA* dirty, DWORD flags) override;
        HRESULT STDMETHODCALLTYPE GetFrontBufferData(IDirect3DSurface9* surface) override;
        HRESULT STDMETHODCALLTYPE GetBackBuffer(UINT index, D3DBACKBUFFER_TYPE type, IDirect3DSurface9** surface) override;
        HRESULT STDMETHODCALLTYPE GetRasterStatus(D3DRASTER_STATUS* status) override;
        HRESULT STDMETHODCALLTYPE GetDisplayMode(D3DDISPLAYMODE* mode) override;
        HRESULT STDMETHODCALLTYPE GetPresentParameters(D3DPRESENT_PARAMETERS* parameters) override;
    };

    class Device9 final : public IDirect3DDevice9
    {
    public:
        Device9(Direct3D9* direct3D, HWND focusWindow, DWORD behaviorFlags, D3DDEVTYPE type);
        virtual ~Device9();
        HRESULT Initialize(D3DPRESENT_PARAMETERS* parameters);

        // IUnknown
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** object) override;
        ULONG STDMETHODCALLTYPE AddRef() override;
        ULONG STDMETHODCALLTYPE Release() override;

        // IDirect3DDevice9
        HRESULT STDMETHODCALLTYPE TestCooperativeLevel() override;
        UINT STDMETHODCALLTYPE GetAvailableTextureMem() override;
        HRESULT STDMETHODCALLTYPE EvictManagedResources() override;
        HRESULT STDMETHODCALLTYPE GetDirect3D(IDirect3D9** direct3D) override;
        HRESULT STDMETHODCALLTYPE GetDeviceCaps(D3DCAPS9* caps) override;
        HRESULT STDMETHODCALLTYPE GetDisplayMode(UINT swapChain, D3DDISPLAYMODE* mode) override;
        HRESULT STDMETHODCALLTYPE GetCreationParameters(D3DDEVICE_CREATION_PARAMETERS* parameters) override;
        HRESULT STDMETHODCALLTYPE SetCursorProperties(UINT x, UINT y, IDirect3DSurface9* bitmap) override;
        void STDMETHODCALLTYPE SetCursorPosition(int x, int y, DWORD flags) override;
        BOOL STDMETHODCALLTYPE ShowCursor(BOOL show) override;
        HRESULT STDMETHODCALLTYPE CreateAdditionalSwapChain(D3DPRESENT_PARAMETERS* parameters, IDirect3DSwapChain9** swapChain) override;
        HRESULT STDMETHODCALLTYPE GetSwapChain(UINT index, IDirect3DSwapChain9** swapChain) override;
        UINT STDMETHODCALLTYPE GetNumberOfSwapChains() override;
        HRESULT STDMETHODCALLTYPE Reset(D3DPRESENT_PARAMETERS* parameters) override;
        HRESULT STDMETHODCALLTYPE Present(const RECT* source, const RECT* dest, HWND window, const RGNDATA* dirty) override;
        HRESULT STDMETHODCALLTYPE GetBackBuffer(UINT swapChain, UINT index, D3DBACKBUFFER_TYPE type, IDirect3DSurface9** surface) override;
        HRESULT STDMETHODCALLTYPE GetRasterStatus(UINT swapChain, D3DRASTER_STATUS* status) override;
        HRESULT STDMETHODCALLTYPE SetDialogBoxMode(BOOL enable) override;
        void STDMETHODCALLTYPE SetGammaRamp(UINT swapChain, DWORD flags, const D3DGAMMARAMP* ramp) override;
        void STDMETHODCALLTYPE GetGammaRamp(UINT swapChain, D3DGAMMARAMP* ramp) override;
        HRESULT STDMETHODCALLTYPE CreateTexture(UINT width, UINT height, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DTexture9** texture, HANDLE* shared) override;
        HRESULT STDMETHODCALLTYPE CreateVolumeTexture(UINT width, UINT height, UINT depth, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DVolumeTexture9** texture, HANDLE* shared) override;
        HRESULT STDMETHODCALLTYPE CreateCubeTexture(UINT edge, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DCubeTexture9** texture, HANDLE* shared) override;
        HRESULT STDMETHODCALLTYPE CreateVertexBuffer(UINT length, DWORD usage, DWORD fvf, D3DPOOL pool, IDirect3DVertexBuffer9** buffer, HANDLE* shared) override;
        HRESULT STDMETHODCALLTYPE CreateIndexBuffer(UINT length, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DIndexBuffer9** buffer, HANDLE* shared) override;
        HRESULT STDMETHODCALLTYPE CreateRenderTarget(UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE multiSample, DWORD quality, BOOL lockable, IDirect3DSurface9** surface, HANDLE* shared) override;
        HRESULT STDMETHODCALLTYPE CreateDepthStencilSurface(UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE multiSample, DWORD quality, BOOL discard, IDirect3DSurface9** surface, HANDLE* shared) override;
        HRESULT STDMETHODCALLTYPE UpdateSurface(IDirect3DSurface9* source, const RECT* sourceRect, IDirect3DSurface9* dest, const POINT* destPoint) override;
        HRESULT STDMETHODCALLTYPE UpdateTexture(IDirect3DBaseTexture9* source, IDirect3DBaseTexture9* dest) override;
        HRESULT STDMETHODCALLTYPE GetRenderTargetData(IDirect3DSurface9* renderTarget, IDirect3DSurface9* dest) override;
        HRESULT STDMETHODCALLTYPE GetFrontBufferData(UINT swapChain, IDirect3DSurface9* dest) override;
        HRESULT STDMETHODCALLTYPE StretchRect(IDirect3DSurface9* source, const RECT* sourceRect, IDirect3DSurface9* dest, const RECT* destRect, D3DTEXTUREFILTERTYPE filter) override;
        HRESULT STDMETHODCALLTYPE ColorFill(IDirect3DSurface9* surface, const RECT* rect, D3DCOLOR color) override;
        HRESULT STDMETHODCALLTYPE CreateOffscreenPlainSurface(UINT width, UINT height, D3DFORMAT format, D3DPOOL pool, IDirect3DSurface9** surface, HANDLE* shared) override;
        HRESULT STDMETHODCALLTYPE SetRenderTarget(DWORD index, IDirect3DSurface9* surface) override;
        HRESULT STDMETHODCALLTYPE GetRenderTarget(DWORD index, IDirect3DSurface9** surface) override;
        HRESULT STDMETHODCALLTYPE SetDepthStencilSurface(IDirect3DSurface9* surface) override;
        HRESULT STDMETHODCALLTYPE GetDepthStencilSurface(IDirect3DSurface9** surface) override;
        HRESULT STDMETHODCALLTYPE BeginScene() override;
        HRESULT STDMETHODCALLTYPE EndScene() override;
        HRESULT STDMETHODCALLTYPE Clear(DWORD count, const D3DRECT* rects, DWORD flags, D3DCOLOR color, float z, DWORD stencil) override;
        HRESULT STDMETHODCALLTYPE SetTransform(D3DTRANSFORMSTATETYPE type, const D3DMATRIX* matrix) override;
        HRESULT STDMETHODCALLTYPE GetTransform(D3DTRANSFORMSTATETYPE type, D3DMATRIX* matrix) override;
        HRESULT STDMETHODCALLTYPE MultiplyTransform(D3DTRANSFORMSTATETYPE type, const D3DMATRIX* matrix) override;
        HRESULT STDMETHODCALLTYPE SetViewport(const D3DVIEWPORT9* viewport) override;
        HRESULT STDMETHODCALLTYPE GetViewport(D3DVIEWPORT9* viewport) override;
        HRESULT STDMETHODCALLTYPE SetMaterial(const D3DMATERIAL9* material) override;
        HRESULT STDMETHODCALLTYPE GetMaterial(D3DMATERIAL9* material) override;
        HRESULT STDMETHODCALLTYPE SetLight(DWORD index, const D3DLIGHT9* light) override;
        HRESULT STDMETHODCALLTYPE GetLight(DWORD index, D3DLIGHT9* light) override;
        HRESULT STDMETHODCALLTYPE LightEnable(DWORD index, BOOL enable) override;
        HRESULT STDMETHODCALLTYPE GetLightEnable(DWORD index, BOOL* enable) override;
        HRESULT STDMETHODCALLTYPE SetClipPlane(DWORD index, const float* plane) override;
        HRESULT STDMETHODCALLTYPE GetClipPlane(DWORD index, float* plane) override;
        HRESULT STDMETHODCALLTYPE SetRenderState(D3DRENDERSTATETYPE type, DWORD value) override;
        HRESULT STDMETHODCALLTYPE GetRenderState(D3DRENDERSTATETYPE type, DWORD* value) override;
        HRESULT STDMETHODCALLTYPE CreateStateBlock(D3DSTATEBLOCKTYPE type, IDirect3DStateBlock9** block) override;
        HRESULT STDMETHODCALLTYPE BeginStateBlock() override;
        HRESULT STDMETHODCALLTYPE EndStateBlock(IDirect3DStateBlock9** block) override;
        HRESULT STDMETHODCALLTYPE SetClipStatus(const D3DCLIPSTATUS9* status) override;
        HRESULT STDMETHODCALLTYPE GetClipStatus(D3DCLIPSTATUS9* status) override;
        HRESULT STDMETHODCALLTYPE GetTexture(DWORD stage, IDirect3DBaseTexture9** texture) override;
        HRESULT STDMETHODCALLTYPE SetTexture(DWORD stage, IDirect3DBaseTexture9* texture) override;
        HRESULT STDMETHODCALLTYPE GetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD* value) override;
        HRESULT STDMETHODCALLTYPE SetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD value) override;
        HRESULT STDMETHODCALLTYPE GetSamplerState(DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD* value) override;
        HRESULT STDMETHODCALLTYPE SetSamplerState(DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD value) override;
        HRESULT STDMETHODCALLTYPE ValidateDevice(DWORD* passes) override;
        HRESULT STDMETHODCALLTYPE SetPaletteEntries(UINT palette, const PALETTEENTRY* entries) override;
        HRESULT STDMETHODCALLTYPE GetPaletteEntries(UINT palette, PALETTEENTRY* entries) override;
        HRESULT STDMETHODCALLTYPE SetCurrentTexturePalette(UINT palette) override;
        HRESULT STDMETHODCALLTYPE GetCurrentTexturePalette(UINT* palette) override;
        HRESULT STDMETHODCALLTYPE SetScissorRect(const RECT* rect) override;
        HRESULT STDMETHODCALLTYPE GetScissorRect(RECT* rect) override;
        HRESULT STDMETHODCALLTYPE SetSoftwareVertexProcessing(BOOL software) override;
        BOOL STDMETHODCALLTYPE GetSoftwareVertexProcessing() override;
        HRESULT STDMETHODCALLTYPE SetNPatchMode(float segments) override;
        float STDMETHODCALLTYPE GetNPatchMode() override;
        HRESULT STDMETHODCALLTYPE DrawPrimitive(D3DPRIMITIVETYPE type, UINT startVertex, UINT primitiveCount) override;
        HRESULT STDMETHODCALLTYPE DrawIndexedPrimitive(D3DPRIMITIVETYPE type, INT baseVertex, UINT minVertex, UINT numVertices, UINT startIndex, UINT primitiveCount) override;
        HRESULT STDMETHODCALLTYPE DrawPrimitiveUP(D3DPRIMITIVETYPE type, UINT primitiveCount, const void* data, UINT stride) override;
        HRESULT STDMETHODCALLTYPE DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE type, UINT minVertex, UINT numVertices, UINT primitiveCount, const void* indexData, D3DFORMAT indexFormat, const void* vertexData, UINT stride) override;
        HRESULT STDMETHODCALLTYPE ProcessVertices(UINT sourceStart, UINT destIndex, UINT count, IDirect3DVertexBuffer9* dest, IDirect3DVertexDeclaration9* declaration, DWORD flags) override;
        HRESULT STDMETHODCALLTYPE CreateVertexDeclaration(const D3DVERTEXELEMENT9* elements, IDirect3DVertexDeclaration9** declaration) override;
        HRESULT STDMETHODCALLTYPE SetVertexDeclaration(IDirect3DVertexDeclaration9* declaration) override;
        HRESULT STDMETHODCALLTYPE GetVertexDeclaration(IDirect3DVertexDeclaration9** declaration) override;
        HRESULT STDMETHODCALLTYPE SetFVF(DWORD fvf) override;
        HRESULT STDMETHODCALLTYPE GetFVF(DWORD* fvf) override;
        HRESULT STDMETHODCALLTYPE CreateVertexShader(const DWORD* function, IDirect3DVertexShader9** shader) override;
        HRESULT STDMETHODCALLTYPE SetVertexShader(IDirect3DVertexShader9* shader) override;
        HRESULT STDMETHODCALLTYPE GetVertexShader(IDirect3DVertexShader9** shader) override;
        HRESULT STDMETHODCALLTYPE SetVertexShaderConstantF(UINT start, const float* data, UINT count) override;
        HRESULT STDMETHODCALLTYPE GetVertexShaderConstantF(UINT start, float* data, UINT count) override;
        HRESULT STDMETHODCALLTYPE SetVertexShaderConstantI(UINT start, const int* data, UINT count) override;
        HRESULT STDMETHODCALLTYPE GetVertexShaderConstantI(UINT start, int* data, UINT count) override;
        HRESULT STDMETHODCALLTYPE SetVertexShaderConstantB(UINT start, const BOOL* data, UINT count) override;
        HRESULT STDMETHODCALLTYPE GetVertexShaderConstantB(UINT start, BOOL* data, UINT count) override;
        HRESULT STDMETHODCALLTYPE SetStreamSource(UINT stream, IDirect3DVertexBuffer9* buffer, UINT offset, UINT stride) override;
        HRESULT STDMETHODCALLTYPE GetStreamSource(UINT stream, IDirect3DVertexBuffer9** buffer, UINT* offset, UINT* stride) override;
        HRESULT STDMETHODCALLTYPE SetStreamSourceFreq(UINT stream, UINT divider) override;
        HRESULT STDMETHODCALLTYPE GetStreamSourceFreq(UINT stream, UINT* divider) override;
        HRESULT STDMETHODCALLTYPE SetIndices(IDirect3DIndexBuffer9* indices) override;
        HRESULT STDMETHODCALLTYPE GetIndices(IDirect3DIndexBuffer9** indices) override;
        HRESULT STDMETHODCALLTYPE CreatePixelShader(const DWORD* function, IDirect3DPixelShader9** shader) override;
        HRESULT STDMETHODCALLTYPE SetPixelShader(IDirect3DPixelShader9* shader) override;
        HRESULT STDMETHODCALLTYPE GetPixelShader(IDirect3DPixelShader9** shader) override;
        HRESULT STDMETHODCALLTYPE SetPixelShaderConstantF(UINT start, const float* data, UINT count) override;
        HRESULT STDMETHODCALLTYPE GetPixelShaderConstantF(UINT start, float* data, UINT count) override;
        HRESULT STDMETHODCALLTYPE SetPixelShaderConstantI(UINT start, const int* data, UINT count) override;
        HRESULT STDMETHODCALLTYPE GetPixelShaderConstantI(UINT start, int* data, UINT count) override;
        HRESULT STDMETHODCALLTYPE SetPixelShaderConstantB(UINT start, const BOOL* data, UINT count) override;
        HRESULT STDMETHODCALLTYPE GetPixelShaderConstantB(UINT start, BOOL* data, UINT count) override;
        HRESULT STDMETHODCALLTYPE DrawRectPatch(UINT handle, const float* segments, const D3DRECTPATCH_INFO* info) override;
        HRESULT STDMETHODCALLTYPE DrawTriPatch(UINT handle, const float* segments, const D3DTRIPATCH_INFO* info) override;
        HRESULT STDMETHODCALLTYPE DeletePatch(UINT handle) override;
        HRESULT STDMETHODCALLTYPE CreateQuery(D3DQUERYTYPE type, IDirect3DQuery9** query) override;

        DeviceState state;
        D3DMATRIX transforms[512] = {};
        StateBlock9* recording = nullptr;
        D3DPRESENT_PARAMETERS presentParameters = {};
        Surface9* backBuffer = nullptr;
        Direct3D9* d3d;
        VertexDeclaration9* GetFVFDeclaration(DWORD fvf);
        void SetTextureInternal(DWORD stage, IDirect3DBaseTexture9* texture);
        void SetSamplerStateInternal(DWORD slot, UINT type, DWORD value);
        void ReleaseStateReferences();

        bool ResolveSupersampling(Texture9* source, Surface9* dest);
        void MapToBackBuffer(POINT& point) const;
        void LeaveForMessage();
        bool HasPresented() const { return m_presentedFrames != 0; }

    private:
        struct DrawCall
        {
            UINT primitiveCount;
            bool indexed;
            UINT startVertex;
            INT baseVertex;
            UINT startIndex;
            const void* vertexData;
            UINT vertexDataSize;
            UINT vertexStride;
            const void* indexData;
            D3DFORMAT indexFormat;
            bool isRepeated;
        };

        struct LayoutEntry
        {
            UINT id;
            UINT integerInputs;
            UINT streams;
        };

        void NormalizePresentParameters(D3DPRESENT_PARAMETERS& parameters);
        HRESULT CreateSwapChainAndBuffers();
        void ReleaseSwapChainAndBuffers();
        void SetSurface(Surface9*& slot, Surface9* surface);
        DeviceState& Target();
        HRESULT Draw(D3DPRIMITIVETYPE type, const DrawCall& call);
        UINT GetInputLayout(VertexShader9* shader, VertexDeclaration9* declaration, UINT& integerInputs, UINT& streams);
        void FillPipelineKey(PipelineKey& key, Surface9* depth, UINT targetCount);
        void FillFixedFunctionConstants(FixedFunctionConstants& constants, VertexDeclaration9* declaration);
        void BindRenderTargets(UINT targetCount, Surface9* depth);
        D3D12_GPU_DESCRIPTOR_HANDLE GetTextureTable(const D3D12_CPU_DESCRIPTOR_HANDLE* textures);
        D3D12_CPU_DESCRIPTOR_HANDLE PrepareTexture(UINT slot, UINT declaredType, UINT targetCount, D3D12_RESOURCE_STATES resourceState);
        D3D12_GPU_DESCRIPTOR_HANDLE GetVertexSamplerTable(UINT samplerMask);
        D3D12_SAMPLER_DESC BuildSampler(UINT sampler);
        D3D12_GPU_VIRTUAL_ADDRESS UploadExtraConstants(const DecodedShader& decoded, const float (*constants)[4], const int (*integers)[4], const BOOL* booleans);
        Image* GetResolveImage(Image* source);
        Image* Resolve(Image* source, UINT& subresource);
        void BlitImage(Image* source, UINT sourceSubresource, const RECT& sourceRect, Image* dest, UINT destSubresource, const RECT& destRect, bool linear);
        bool DrawBlit(Image* source, Image* dest, UINT destSubresource, const RECT& destRect, UINT pixelShader, const float constants[4], bool linear);
        bool DrawBlit(Image* source, GpuResource& dest, D3D12_CPU_DESCRIPTOR_HANDLE view, DXGI_FORMAT format, const RECT& destRect, UINT pixelShader, const float constants[4], bool linear, Image* second = nullptr, bool isRepeated = false, D3D12_CPU_DESCRIPTOR_HANDLE sourceView = {});
        void GenerateMips(Image* image);
        void SetDefaultState();

        LONG m_refCount = 1;
        HWND m_focusWindow;
        HWND m_deviceWindow = nullptr;
        DWORD m_behaviorFlags;
        D3DDEVTYPE m_deviceType;
        IDXGISwapChain3* m_swapChain = nullptr;
        GpuResource m_swapBuffers[MaxSwapChainBuffers];
        D3D12_CPU_DESCRIPTOR_HANDLE m_swapViews[MaxSwapChainBuffers] = {};
        UINT m_swapBufferCount = 0;
        UINT m_swapChainFlags = 0;
        HANDLE m_frameLatencyWaitable = nullptr;

        // The game thread waits for a Present a frame later
        static DWORD WINAPI PresentThread(LPVOID parameter);
        void StartPresentThread();
        bool StopPresentThread();
        bool WaitForPresent();

        bool CheckFullscreenLost(HRESULT previousPresent);
        void SetDisplayMode(UINT width, UINT height, UINT refreshRate);
        bool FindTargetMode(UINT width, UINT height, UINT refreshRate, DXGI_MODE_DESC& mode);
        void RestoreDisplayMode();
        void LogDisplayMode();

        static LRESULT CALLBACK MessageHook(int code, WPARAM wParam, LPARAM lParam);
        void UpdateMouseHook();
        static LRESULT CALLBACK WindowHook(int code, WPARAM wParam, LPARAM lParam);
        void UpdateWindowHook();
        void EnterFullscreen(UINT width, UINT height, UINT refreshRate, UINT& outputWidth, UINT& outputHeight);
        void LeaveFullscreen();
        bool CanKeepExclusive(UINT refreshRate);
        void LeaveExclusive();
        void LeaveExclusiveWithin(DWORD timeout);
        bool TakeForeground();
        void LoseFullscreen(bool minimize = true);
        void MapToPicture(POINT& point) const;
        void DrawScaledPicture(Image* image, UINT bufferIndex);

        // Shared with the present thread, which may still be in Present when the device goes away
        struct PresentState
        {
            LONG refCount = 2;
            IDXGISwapChain3* swapChain = nullptr;
            HANDLE requested = nullptr;
            HANDLE done = nullptr;
            UINT sync = 0;
            UINT flags = 0;
            HRESULT result = S_OK;
            bool isStopping = false;

            ~PresentState()
            {
                if (requested) CloseHandle(requested);
                if (done) CloseHandle(done);
            }

            void Release()
            {
                if (InterlockedDecrement(&refCount) == 0) delete this;
            }
        };

        HANDLE m_presentThread = nullptr;
        PresentState* m_present = nullptr;
        HRESULT m_presentResult = S_OK;
        UINT m_swapChainWidth = 0, m_swapChainHeight = 0;
        bool m_isFullscreen = false;
        bool m_isExclusive = false;
        bool m_isLost = false;

        // Like D3D9, only a window that was in front is minimized when it loses fullscreen
        bool m_wasInFront = false;

        bool m_isSwapChainChanging = false;

        WCHAR m_displayDevice[32] = {};
        bool m_isDisplayModeSet = false;

        // The rate the game asked for, the display can be at another one, 0 is the desktop rate
        UINT m_fullscreenRate = 0;

        // The rate of the last ResizeTarget made in a window, DXVK keeps it for the next fullscreen
        UINT m_targetRate = 0;

        RECT m_picture = {};
        bool m_isScaled = false;
        std::shared_ptr<Image> m_gammaImage;
        bool m_isGammaActive = false;
        bool m_gammaDirty = false;
        LONG m_windowedStyle = 0, m_windowedExStyle = 0;
        bool m_isStyleChanged = false;
        Surface9* m_autoDepthStencil = nullptr;
        Surface9* m_renderTargets[MaxRenderTargets] = {};
        Surface9* m_depthStencil = nullptr;
        SwapChain9* m_implicitSwapChain = nullptr;
        std::unordered_map<DWORD, VertexDeclaration9*> m_fvfDeclarations;
        std::unordered_map<UINT64, LayoutEntry> m_inputLayouts;
        UINT64 m_lastLayoutKey = 0;
        LayoutEntry m_lastLayout = {};
        std::unordered_map<UINT64, std::shared_ptr<Image>> m_resolveImages;
        std::unordered_map<DWORD, D3DLIGHT9> m_lights;
        std::unordered_map<DWORD, BOOL> m_lightsEnabled;
        D3DGAMMARAMP m_gammaRamp = {};
        BOOL m_cursorVisible = FALSE;
        BOOL m_softwareVertexProcessing = FALSE;
        float m_nPatchSegments = 0.0f;
        UINT64 m_frameCount = 0;
        LONGLONG m_lastPresent = 0;
        UINT64 m_listFence = 0;
        UINT m_listDraws = 0;

        UINT64 m_presentedFrames = 0;
        ULONGLONG m_presentedSince = 0;
        bool m_isSessionRunning = false;

        D3D12_GPU_VIRTUAL_ADDRESS m_vsConstantsGpu = 0;
        bool m_vsConstantsDirty = true;
        UINT m_vsConstantsSize = 0;
        D3D12_GPU_VIRTUAL_ADDRESS m_psConstantsGpu = 0;
        bool m_psConstantsDirty = true;
        UINT m_psConstantsSize = 0;
        UINT64 m_cacheFence = 0;

        PipelineKey m_lastKey = {};
        ID3D12PipelineState* m_lastPipeline = nullptr;

        // Anything else that binds on the open list has to set m_boundFence to 0
        struct BoundState
        {
            ID3D12PipelineState* pipeline;
            D3D12_GPU_VIRTUAL_ADDRESS constants[ROOT_PS_TEXTURES];
            D3D12_GPU_DESCRIPTOR_HANDLE textures, samplers, vertexTextures, vertexSamplers;
            UINT targetCount;
            D3D12_CPU_DESCRIPTOR_HANDLE targets[MaxRenderTargets], depth;
            D3D12_VIEWPORT viewport;
            D3D12_RECT scissor;
            UINT stencilRef;
            float depthBounds[2];
            DWORD blendFactor;
            D3D_PRIMITIVE_TOPOLOGY topology;
            D3D12_INDEX_BUFFER_VIEW indices;
            D3D12_VERTEX_BUFFER_VIEW streams[NullStreamSlot + 1];
        };
        BoundState m_bound;
        UINT64 m_boundFence = 0;
        UINT64 m_boundTargetFrees = 0;
        bool m_targetsDirty = true;
        D3D12_SAMPLER_DESC m_lastSamplers[MaxSamplers] = {};
        D3D12_GPU_DESCRIPTOR_HANDLE m_lastSamplerTable = {};
        UINT64 m_lastSamplerGeneration = UINT64_MAX;
        UINT m_lastSamplerMask = UINT_MAX;
        bool m_samplersDirty = true;
        D3D12_GPU_DESCRIPTOR_HANDLE m_lastTextureTable = {};
        UINT64 m_textureFence = 0;
        UINT m_lastTextureShader = 0;
        UINT64 m_lastTransitions = UINT64_MAX;
        bool m_texturesDirty = true;

        struct TextureTable
        {
            D3D12_CPU_DESCRIPTOR_HANDLE textures[MaxSamplers];
            D3D12_GPU_DESCRIPTOR_HANDLE table;
            UINT stamp;
        };
        static constexpr UINT TextureTableCount = 256;
        TextureTable m_textureTables[TextureTableCount] = {};
        UINT m_textureTablesStamp = 0;
        UINT64 m_textureTablesFence = 0;
        UINT64 m_textureTablesFrees = 0;

        FixedFunctionConstants m_lastFixedFunction = {};
        D3D12_GPU_VIRTUAL_ADDRESS m_lastFixedFunctionGpu = 0;
        UINT64 m_fixedFunctionFence = 0;

        bool m_drawStateDirty = true;
        PipelineKey m_stateKey = {};
        FixedFunctionConstants m_drawConstants = {};
        bool m_fixedFunctionChanged = true;
        VertexDeclaration9* m_drawDeclaration = nullptr;
        Surface9* m_drawDepth = nullptr;
        UINT m_drawTargetCount = 0;
    };

    class Direct3D9 : public IDirect3D9
    {
    public:
        Direct3D9();
        virtual ~Direct3D9() = default;

        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** object) override;
        ULONG STDMETHODCALLTYPE AddRef() override;
        ULONG STDMETHODCALLTYPE Release() override;
        HRESULT STDMETHODCALLTYPE RegisterSoftwareDevice(void* initialize) override;
        UINT STDMETHODCALLTYPE GetAdapterCount() override;
        HRESULT STDMETHODCALLTYPE GetAdapterIdentifier(UINT adapter, DWORD flags, D3DADAPTER_IDENTIFIER9* identifier) override;
        UINT STDMETHODCALLTYPE GetAdapterModeCount(UINT adapter, D3DFORMAT format) override;
        HRESULT STDMETHODCALLTYPE EnumAdapterModes(UINT adapter, D3DFORMAT format, UINT mode, D3DDISPLAYMODE* displayMode) override;
        HRESULT STDMETHODCALLTYPE GetAdapterDisplayMode(UINT adapter, D3DDISPLAYMODE* mode) override;
        HRESULT STDMETHODCALLTYPE CheckDeviceType(UINT adapter, D3DDEVTYPE type, D3DFORMAT adapterFormat, D3DFORMAT backBufferFormat, BOOL windowed) override;
        HRESULT STDMETHODCALLTYPE CheckDeviceFormat(UINT adapter, D3DDEVTYPE type, D3DFORMAT adapterFormat, DWORD usage, D3DRESOURCETYPE resourceType, D3DFORMAT checkFormat) override;
        HRESULT STDMETHODCALLTYPE CheckDeviceMultiSampleType(UINT adapter, D3DDEVTYPE type, D3DFORMAT surfaceFormat, BOOL windowed, D3DMULTISAMPLE_TYPE multiSample, DWORD* qualityLevels) override;
        HRESULT STDMETHODCALLTYPE CheckDepthStencilMatch(UINT adapter, D3DDEVTYPE type, D3DFORMAT adapterFormat, D3DFORMAT renderTargetFormat, D3DFORMAT depthStencilFormat) override;
        HRESULT STDMETHODCALLTYPE CheckDeviceFormatConversion(UINT adapter, D3DDEVTYPE type, D3DFORMAT sourceFormat, D3DFORMAT targetFormat) override;
        HRESULT STDMETHODCALLTYPE GetDeviceCaps(UINT adapter, D3DDEVTYPE type, D3DCAPS9* caps) override;
        HMONITOR STDMETHODCALLTYPE GetAdapterMonitor(UINT adapter) override;
        HRESULT STDMETHODCALLTYPE CreateDevice(UINT adapter, D3DDEVTYPE type, HWND focusWindow, DWORD behaviorFlags, D3DPRESENT_PARAMETERS* parameters, IDirect3DDevice9** device) override;

        void FillCaps(D3DCAPS9* caps);

    private:
        void BuildModeList();

        LONG m_refCount = 1;
        std::vector<D3DDISPLAYMODE> m_modes;
        D3DDISPLAYMODE m_desktopMode = {};
    };

    Image* GetTextureImage(IDirect3DBaseTexture9* texture);
    const char* UsageSemantic(UINT usage);
    std::vector<D3DVERTEXELEMENT9> ElementsFromFVF(DWORD fvf);

    IDirect3D9* WINAPI CreateDirect3D9(UINT sdkVersion);
}
