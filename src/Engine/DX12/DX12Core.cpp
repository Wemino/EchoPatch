#pragma once

#include "DX12Layer.hpp"

namespace DX12
{
    // ========================
    // Log
    // ========================

    static FILE* s_logFile = nullptr;
    static std::wstring s_folder;
    static std::wstring s_sharedFolder;
    static ULONGLONG s_logStart = 0;
    static std::mutex s_logMutex;
    static std::unordered_map<std::string, bool> s_logOnce;

    void SetFolder(const std::wstring& folder, const std::wstring& sharedFolder)
    {
        s_folder = folder;
        s_sharedFolder = sharedFolder;
    }

    std::wstring FolderPath(const wchar_t* name)
    {
        return s_folder + name;
    }

    static FILE* OpenFile(const std::wstring& path, const wchar_t* mode)
    {
        return _wfsopen(path.c_str(), mode, _SH_DENYWR);
    }

    void LogOpen()
    {
        if (s_logFile || s_folder.empty()) return;

        std::wstring path = FolderPath(L"Log.txt");
        MoveFileExW(path.c_str(), FolderPath(L"PreviousLog.txt").c_str(), MOVEFILE_REPLACE_EXISTING);
        s_logFile = OpenFile(path, L"w");
        s_logStart = GetTickCount64();
    }

    static void LogWrite(const char* format, va_list args)
    {
        if (!s_logFile) return;

        std::lock_guard<std::mutex> lock(s_logMutex);
        fprintf(s_logFile, "[%8.3f] ", (GetTickCount64() - s_logStart) / 1000.0);
        vfprintf(s_logFile, format, args);
        fputc('\n', s_logFile);
        fflush(s_logFile);
    }

    void Log(const char* format, ...)
    {
        if (!s_logFile) return;

        va_list args;
        va_start(args, format);
        LogWrite(format, args);
        va_end(args);
    }

    void LogOnce(const char* key, const char* format, ...)
    {
        if (!s_logFile) return;

        {
            std::lock_guard<std::mutex> lock(s_logMutex);
            if (s_logOnce[key]) return;
            s_logOnce[key] = true;
        }

        va_list args;
        va_start(args, format);
        LogWrite(format, args);
        va_end(args);
    }

    void LogFailure(HRESULT hr, const char* call, const char* site)
    {
        Log("FAILED 0x%08X %s (%s)", (unsigned)hr, call, site);
        if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET || hr == DXGI_ERROR_DEVICE_HUNG)
        {
            if (g_Core)
            {
                g_Core->HandleDeviceRemoved(site);
            }
        }
    }

    // ========================
    // Sessions
    // ========================

    static std::string s_sessionAdapter;
    static UINT s_sessionFailures = 0;
    static bool s_wasLastSessionFailed = false;
    static bool s_isSessionWritten = false;
    static Device9* s_sessionDevice = nullptr;
    static bool s_isSessionFailed = false;
    static std::mutex s_sessionMutex;

    static std::string TrimLine(const char* text)
    {
        std::string line = text;
        while (!line.empty() && (line.back() == '\n' || line.back() == '\r'))
        {
            line.pop_back();
        }

        return line;
    }

    bool ReadSession(std::string& state, UINT& failures, std::string& adapter, std::string& reason)
    {
        FILE* file = OpenFile(FolderPath(L"Session.txt"), L"r");
        if (!file) return false;

        char line[512] = {}, name[32] = {};
        int consumed = 0;
        bool isRead = fgets(line, sizeof(line), file) && sscanf_s(line, "%31s %u %n", name, (unsigned)sizeof(name), &failures, &consumed) == 2;
        if (isRead)
        {
            state = name;
            s_wasLastSessionFailed = state == "failed";
            adapter = TrimLine(line + consumed);
            reason = fgets(line, sizeof(line), file) ? TrimLine(line) : "";
        }

        fclose(file);
        return isRead;
    }

    static bool WriteSession(const char* state, UINT failures, const char* reason)
    {
        if (s_folder.empty()) return false;

        FILE* file = OpenFile(FolderPath(L"Session.txt"), L"w");
        if (!file) return false;

        fprintf(file, "%s %u %s\n%s\n", state, failures, s_sessionAdapter.c_str(), reason);
        return fclose(file) == 0;
    }

    bool StartSession(const std::string& adapter, UINT failures)
    {
        s_sessionAdapter = adapter;
        s_sessionFailures = failures;
        s_isSessionWritten = WriteSession("starting", failures, "");
        return s_isSessionWritten;
    }

    void KeepSessionFailed(const std::string& adapter, UINT failures, const std::string& reason)
    {
        s_sessionAdapter = adapter;
        WriteSession("failed", failures, reason.c_str());
    }

    bool KeepFailedLog(const wchar_t* name)
    {
        if (s_folder.empty() || !CopyFileW(FolderPath(name).c_str(), FolderPath(L"FailedLog.txt").c_str(), FALSE)) return false;

        Log("The log of the failed session is kept in FailedLog.txt");
        return true;
    }

    void MarkSession(const char* state)
    {
        std::lock_guard<std::mutex> lock(s_sessionMutex);
        if (s_isSessionFailed) return;

        if (strcmp(state, "running") != 0 || !s_wasLastSessionFailed)
        {
            s_sessionFailures = 0;
        }

        WriteSession(state, 0, "");
    }

    void EndSession()
    {
        if (!g_Core) return;

        g_Core->SavePipelineCache();
        if (s_sessionDevice && s_sessionDevice->HasPresented())
        {
            MarkSession("ok");
        }
    }

    void SetSessionDevice(Device9* device)
    {
        s_sessionDevice = device;
    }

    void ForgetSessionDevice(Device9* device)
    {
        if (s_sessionDevice == device)
        {
            s_sessionDevice = nullptr;
        }
    }

    // False for a real Direct3D 9 device, made through an import slot that isn't redirected
    bool IsSessionDevice(IDirect3DDevice9* device)
    {
        return device && device == s_sessionDevice;
    }

    void FailSession(const char* reason, bool isDefinite)
    {
        UINT failures = 0;
        bool isRecorded = false;
        {
            std::lock_guard<std::mutex> lock(s_sessionMutex);
            s_isSessionFailed = true;
            failures = std::max(s_sessionFailures + 1, isDefinite ? 2u : 1u);
            isRecorded = s_isSessionWritten && WriteSession("failed", failures, reason);
        }

        Log("DX12 mode failed: %s (%u failures in a row with this driver and EchoPatch), closing the game", reason, failures);
        bool isLogKept = KeepFailedLog(L"Log.txt");

        if (s_sessionDevice)
        {
            s_sessionDevice->LeaveForMessage();
        }

        const char* advice = "If this happens again, set EnableDX12 = 0 in EchoPatch.ini to play with Direct3D 9.";
        if (isRecorded)
        {
            advice = failures >= 2 ? "From now on the game will start with Direct3D 9, until the GPU driver or EchoPatch changes or DirectX 12 is turned on again in the EchoPatch menu." : "If this happens again, the game will switch to Direct3D 9.";
        }

        char details[128] = {};
        if (isLogKept)
        {
            snprintf(details, sizeof(details), "\n\nThe details are in DX12\\%lsFailedLog.txt next to FEAR.exe.", s_folder.c_str() + s_sharedFolder.size());
        }

        char text[1024];
        snprintf(text, sizeof(text), "DX12 mode stopped working: %s.\n\nThe game will close now. %s%s", reason, advice, details);
        MessageBoxA(nullptr, text, "EchoPatch", MB_OK | MB_ICONERROR | MB_TOPMOST | MB_SETFOREGROUND);

        // ExitProcess is never reached, it is there for [[noreturn]]
        TerminateProcess(GetCurrentProcess(), 1);
        ExitProcess(1);
    }

    // ========================
    // Formats
    // ========================

    static constexpr UINT MapRGBA = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    static constexpr UINT MapRGB1 = D3D12_ENCODE_SHADER_4_COMPONENT_MAPPING(0, 1, 2, D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1);
    static constexpr UINT MapRRR1 = D3D12_ENCODE_SHADER_4_COMPONENT_MAPPING(0, 0, 0, D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1);
    static constexpr UINT MapRRRG = D3D12_ENCODE_SHADER_4_COMPONENT_MAPPING(0, 0, 0, 1);
    static constexpr UINT MapRG11 = D3D12_ENCODE_SHADER_4_COMPONENT_MAPPING(0, 1, D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1, D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1);
    static constexpr UINT MapR111 = D3D12_ENCODE_SHADER_4_COMPONENT_MAPPING(0, D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1, D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1, D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1);
    static constexpr UINT MapBGRA = D3D12_ENCODE_SHADER_4_COMPONENT_MAPPING(2, 1, 0, 3);
    static constexpr UINT MapDepth = D3D12_ENCODE_SHADER_4_COMPONENT_MAPPING(0, 0, 0, D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1);

    static const FormatInfo s_formats[] =
    {
        // d3d                   resource                              srv                                  rtv                              dsv                            bytes  bc     d3dbpp mapping   depth
        { D3DFMT_A8R8G8B8,       DXGI_FORMAT_B8G8R8A8_UNORM,           DXGI_FORMAT_B8G8R8A8_UNORM,          DXGI_FORMAT_B8G8R8A8_UNORM,      DXGI_FORMAT_UNKNOWN,           4,     false, 4,     MapRGBA,  false },
        { D3DFMT_X8R8G8B8,       DXGI_FORMAT_B8G8R8A8_UNORM,           DXGI_FORMAT_B8G8R8A8_UNORM,          DXGI_FORMAT_B8G8R8A8_UNORM,      DXGI_FORMAT_UNKNOWN,           4,     false, 4,     MapRGB1,  false },
        { D3DFMT_A8B8G8R8,       DXGI_FORMAT_R8G8B8A8_UNORM,           DXGI_FORMAT_R8G8B8A8_UNORM,          DXGI_FORMAT_R8G8B8A8_UNORM,      DXGI_FORMAT_UNKNOWN,           4,     false, 4,     MapRGBA,  false },
        { D3DFMT_X8B8G8R8,       DXGI_FORMAT_R8G8B8A8_UNORM,           DXGI_FORMAT_R8G8B8A8_UNORM,          DXGI_FORMAT_R8G8B8A8_UNORM,      DXGI_FORMAT_UNKNOWN,           4,     false, 4,     MapRGB1,  false },
        { D3DFMT_R5G6B5,         DXGI_FORMAT_B8G8R8A8_UNORM,           DXGI_FORMAT_B8G8R8A8_UNORM,          DXGI_FORMAT_B8G8R8A8_UNORM,      DXGI_FORMAT_UNKNOWN,           4,     false, 2,     MapRGB1,  false },
        { D3DFMT_X1R5G5B5,       DXGI_FORMAT_B8G8R8A8_UNORM,           DXGI_FORMAT_B8G8R8A8_UNORM,          DXGI_FORMAT_B8G8R8A8_UNORM,      DXGI_FORMAT_UNKNOWN,           4,     false, 2,     MapRGB1,  false },
        { D3DFMT_A1R5G5B5,       DXGI_FORMAT_B8G8R8A8_UNORM,           DXGI_FORMAT_B8G8R8A8_UNORM,          DXGI_FORMAT_B8G8R8A8_UNORM,      DXGI_FORMAT_UNKNOWN,           4,     false, 2,     MapRGBA,  false },
        { D3DFMT_A4R4G4B4,       DXGI_FORMAT_B8G8R8A8_UNORM,           DXGI_FORMAT_B8G8R8A8_UNORM,          DXGI_FORMAT_B8G8R8A8_UNORM,      DXGI_FORMAT_UNKNOWN,           4,     false, 2,     MapRGBA,  false },
        { D3DFMT_X4R4G4B4,       DXGI_FORMAT_B8G8R8A8_UNORM,           DXGI_FORMAT_B8G8R8A8_UNORM,          DXGI_FORMAT_B8G8R8A8_UNORM,      DXGI_FORMAT_UNKNOWN,           4,     false, 2,     MapRGB1,  false },
        { D3DFMT_A8,             DXGI_FORMAT_A8_UNORM,                 DXGI_FORMAT_A8_UNORM,                DXGI_FORMAT_A8_UNORM,            DXGI_FORMAT_UNKNOWN,           1,     false, 1,     MapRGBA,  false },
        { D3DFMT_L8,             DXGI_FORMAT_R8_UNORM,                 DXGI_FORMAT_R8_UNORM,                DXGI_FORMAT_R8_UNORM,            DXGI_FORMAT_UNKNOWN,           1,     false, 1,     MapRRR1,  false },
        { D3DFMT_A8L8,           DXGI_FORMAT_R8G8_UNORM,               DXGI_FORMAT_R8G8_UNORM,              DXGI_FORMAT_R8G8_UNORM,          DXGI_FORMAT_UNKNOWN,           2,     false, 2,     MapRRRG,  false },
        { D3DFMT_L16,            DXGI_FORMAT_R16_UNORM,                DXGI_FORMAT_R16_UNORM,               DXGI_FORMAT_R16_UNORM,           DXGI_FORMAT_UNKNOWN,           2,     false, 2,     MapRRR1,  false },
        { D3DFMT_V8U8,           DXGI_FORMAT_R8G8_SNORM,               DXGI_FORMAT_R8G8_SNORM,              DXGI_FORMAT_R8G8_SNORM,          DXGI_FORMAT_UNKNOWN,           2,     false, 2,     MapRG11,  false },
        { D3DFMT_Q8W8V8U8,       DXGI_FORMAT_R8G8B8A8_SNORM,           DXGI_FORMAT_R8G8B8A8_SNORM,          DXGI_FORMAT_R8G8B8A8_SNORM,      DXGI_FORMAT_UNKNOWN,           4,     false, 4,     MapRGBA,  false },
        { D3DFMT_V16U16,         DXGI_FORMAT_R16G16_SNORM,             DXGI_FORMAT_R16G16_SNORM,            DXGI_FORMAT_R16G16_SNORM,        DXGI_FORMAT_UNKNOWN,           4,     false, 4,     MapRG11,  false },
        { D3DFMT_G16R16,         DXGI_FORMAT_R16G16_UNORM,             DXGI_FORMAT_R16G16_UNORM,            DXGI_FORMAT_R16G16_UNORM,        DXGI_FORMAT_UNKNOWN,           4,     false, 4,     MapRG11,  false },
        { D3DFMT_A2B10G10R10,    DXGI_FORMAT_R10G10B10A2_UNORM,        DXGI_FORMAT_R10G10B10A2_UNORM,       DXGI_FORMAT_R10G10B10A2_UNORM,   DXGI_FORMAT_UNKNOWN,           4,     false, 4,     MapRGBA,  false },
        { D3DFMT_A2R10G10B10,    DXGI_FORMAT_R10G10B10A2_UNORM,        DXGI_FORMAT_R10G10B10A2_UNORM,       DXGI_FORMAT_R10G10B10A2_UNORM,   DXGI_FORMAT_UNKNOWN,           4,     false, 4,     MapBGRA,  false },
        { D3DFMT_A16B16G16R16,   DXGI_FORMAT_R16G16B16A16_UNORM,       DXGI_FORMAT_R16G16B16A16_UNORM,      DXGI_FORMAT_R16G16B16A16_UNORM,  DXGI_FORMAT_UNKNOWN,           8,     false, 8,     MapRGBA,  false },
        { D3DFMT_R16F,           DXGI_FORMAT_R16_FLOAT,                DXGI_FORMAT_R16_FLOAT,               DXGI_FORMAT_R16_FLOAT,           DXGI_FORMAT_UNKNOWN,           2,     false, 2,     MapR111,  false },
        { D3DFMT_G16R16F,        DXGI_FORMAT_R16G16_FLOAT,             DXGI_FORMAT_R16G16_FLOAT,            DXGI_FORMAT_R16G16_FLOAT,        DXGI_FORMAT_UNKNOWN,           4,     false, 4,     MapRG11,  false },
        { D3DFMT_A16B16G16R16F,  DXGI_FORMAT_R16G16B16A16_FLOAT,       DXGI_FORMAT_R16G16B16A16_FLOAT,      DXGI_FORMAT_R16G16B16A16_FLOAT,  DXGI_FORMAT_UNKNOWN,           8,     false, 8,     MapRGBA,  false },
        { D3DFMT_R32F,           DXGI_FORMAT_R32_FLOAT,                DXGI_FORMAT_R32_FLOAT,               DXGI_FORMAT_R32_FLOAT,           DXGI_FORMAT_UNKNOWN,           4,     false, 4,     MapR111,  false },
        { D3DFMT_G32R32F,        DXGI_FORMAT_R32G32_FLOAT,             DXGI_FORMAT_R32G32_FLOAT,            DXGI_FORMAT_R32G32_FLOAT,        DXGI_FORMAT_UNKNOWN,           8,     false, 8,     MapRG11,  false },
        { D3DFMT_A32B32G32R32F,  DXGI_FORMAT_R32G32B32A32_FLOAT,       DXGI_FORMAT_R32G32B32A32_FLOAT,      DXGI_FORMAT_R32G32B32A32_FLOAT,  DXGI_FORMAT_UNKNOWN,           16,    false, 16,    MapRGBA,  false },
        { D3DFMT_DXT1,           DXGI_FORMAT_BC1_UNORM,                DXGI_FORMAT_BC1_UNORM,               DXGI_FORMAT_UNKNOWN,             DXGI_FORMAT_UNKNOWN,           8,     true,  0,     MapRGBA,  false },
        { D3DFMT_DXT2,           DXGI_FORMAT_BC2_UNORM,                DXGI_FORMAT_BC2_UNORM,               DXGI_FORMAT_UNKNOWN,             DXGI_FORMAT_UNKNOWN,           16,    true,  0,     MapRGBA,  false },
        { D3DFMT_DXT3,           DXGI_FORMAT_BC2_UNORM,                DXGI_FORMAT_BC2_UNORM,               DXGI_FORMAT_UNKNOWN,             DXGI_FORMAT_UNKNOWN,           16,    true,  0,     MapRGBA,  false },
        { D3DFMT_DXT4,           DXGI_FORMAT_BC3_UNORM,                DXGI_FORMAT_BC3_UNORM,               DXGI_FORMAT_UNKNOWN,             DXGI_FORMAT_UNKNOWN,           16,    true,  0,     MapRGBA,  false },
        { D3DFMT_DXT5,           DXGI_FORMAT_BC3_UNORM,                DXGI_FORMAT_BC3_UNORM,               DXGI_FORMAT_UNKNOWN,             DXGI_FORMAT_UNKNOWN,           16,    true,  0,     MapRGBA,  false },
        { D3DFMT_D24S8,          DXGI_FORMAT_R24G8_TYPELESS,           DXGI_FORMAT_R24_UNORM_X8_TYPELESS,   DXGI_FORMAT_UNKNOWN,             DXGI_FORMAT_D24_UNORM_S8_UINT, 4,     false, 4,     MapDepth, true  },
        { D3DFMT_D24X8,          DXGI_FORMAT_R24G8_TYPELESS,           DXGI_FORMAT_R24_UNORM_X8_TYPELESS,   DXGI_FORMAT_UNKNOWN,             DXGI_FORMAT_D24_UNORM_S8_UINT, 4,     false, 4,     MapDepth, true  },
        { D3DFMT_D24X4S4,        DXGI_FORMAT_R24G8_TYPELESS,           DXGI_FORMAT_R24_UNORM_X8_TYPELESS,   DXGI_FORMAT_UNKNOWN,             DXGI_FORMAT_D24_UNORM_S8_UINT, 4,     false, 4,     MapDepth, true  },
        { D3DFMT_D24FS8,         DXGI_FORMAT_R24G8_TYPELESS,           DXGI_FORMAT_R24_UNORM_X8_TYPELESS,   DXGI_FORMAT_UNKNOWN,             DXGI_FORMAT_D24_UNORM_S8_UINT, 4,     false, 4,     MapDepth, true  },
        { D3DFMT_D16,            DXGI_FORMAT_R16_TYPELESS,             DXGI_FORMAT_R16_UNORM,               DXGI_FORMAT_UNKNOWN,             DXGI_FORMAT_D16_UNORM,         2,     false, 2,     MapDepth, true  },
        { D3DFMT_D16_LOCKABLE,   DXGI_FORMAT_R16_TYPELESS,             DXGI_FORMAT_R16_UNORM,               DXGI_FORMAT_UNKNOWN,             DXGI_FORMAT_D16_UNORM,         2,     false, 2,     MapDepth, true  },
        { D3DFMT_D32,            DXGI_FORMAT_R32_TYPELESS,             DXGI_FORMAT_R32_FLOAT,               DXGI_FORMAT_UNKNOWN,             DXGI_FORMAT_D32_FLOAT,         4,     false, 4,     MapDepth, true  },
        { D3DFMT_D32F_LOCKABLE,  DXGI_FORMAT_R32_TYPELESS,             DXGI_FORMAT_R32_FLOAT,               DXGI_FORMAT_UNKNOWN,             DXGI_FORMAT_D32_FLOAT,         4,     false, 4,     MapDepth, true  },
    };

    const FormatInfo* GetFormatInfo(D3DFORMAT format)
    {
        for (const FormatInfo& info : s_formats)
        {
            if (info.d3d == format) return &info;
        }

        return nullptr;
    }

    DXGI_FORMAT GetSrgbFormat(DXGI_FORMAT format)
    {
        if (!g_Core->isSrgbSupported) return format;

        switch (format)
        {
            case DXGI_FORMAT_B8G8R8A8_UNORM: return DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
            case DXGI_FORMAT_R8G8B8A8_UNORM: return DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
            case DXGI_FORMAT_BC1_UNORM: return DXGI_FORMAT_BC1_UNORM_SRGB;
            case DXGI_FORMAT_BC2_UNORM: return DXGI_FORMAT_BC2_UNORM_SRGB;
            case DXGI_FORMAT_BC3_UNORM: return DXGI_FORMAT_BC3_UNORM_SRGB;
            default: return format;
        }
    }

    // ========================
    // Modules
    // ========================

    std::string DescribeModule(HMODULE module)
    {
        if (!module) return "not loaded";

        wchar_t path[MAX_PATH] = {};
        GetModuleFileNameW(module, path, MAX_PATH);
        return DescribeFile(path);
    }

    std::string DescribeFile(const wchar_t* path)
    {
        char text[1024] = {};
        snprintf(text, sizeof(text), "%ls", path);
        return text + DescribeVersion(path);
    }

    std::string DescribeVersion(const wchar_t* path)
    {
        char text[1024] = {};
        std::string result;

        // version.dll is loaded on demand so EchoPatch needs no new import
        HMODULE version = LoadLibraryW(L"version.dll");
        if (!version) return result;

        auto pGetFileVersionInfoSizeW = reinterpret_cast<DWORD(WINAPI*)(LPCWSTR, LPDWORD)>(GetProcAddress(version, "GetFileVersionInfoSizeW"));
        auto pGetFileVersionInfoW = reinterpret_cast<BOOL(WINAPI*)(LPCWSTR, DWORD, DWORD, LPVOID)>(GetProcAddress(version, "GetFileVersionInfoW"));
        auto pVerQueryValueW = reinterpret_cast<BOOL(WINAPI*)(LPCVOID, LPCWSTR, LPVOID*, PUINT)>(GetProcAddress(version, "VerQueryValueW"));
        if (!pGetFileVersionInfoSizeW || !pGetFileVersionInfoW || !pVerQueryValueW) return result;

        DWORD handle = 0;
        DWORD size = pGetFileVersionInfoSizeW(path, &handle);
        if (!size) return result;

        std::vector<uint8_t> data(size);
        if (!pGetFileVersionInfoW(path, 0, size, data.data())) return result;

        struct { WORD language, codePage; }* translation = nullptr;
        UINT length = 0;
        if (!pVerQueryValueW(data.data(), L"\\VarFileInfo\\Translation", reinterpret_cast<LPVOID*>(&translation), &length) || length < 4) return result;

        static const wchar_t* fields[] = { L"ProductName", L"CompanyName", L"FileVersion" };
        for (const wchar_t* field : fields)
        {
            wchar_t query[128];
            swprintf_s(query, L"\\StringFileInfo\\%04x%04x\\%ls", translation->language, translation->codePage, field);
            wchar_t* value = nullptr;
            if (pVerQueryValueW(data.data(), query, reinterpret_cast<LPVOID*>(&value), &length) && value && length)
            {
                snprintf(text, sizeof(text), " | %ls: %ls", field, value);
                result += text;
            }
        }

        return result;
    }

    static bool IsWrapperModule(HMODULE module)
    {
        std::string description = DescribeModule(module);
        for (auto& c : description) c = (char)tolower((unsigned char)c);
        return description.find("dgvoodoo") != std::string::npos || description.find("dxwrapper") != std::string::npos;
    }

    // Loads the System32 copy by its path, a name alone would return the game folder copy already loaded
    static HMODULE LoadSystemModule(const wchar_t* name)
    {
        wchar_t path[MAX_PATH];
        GetSystemDirectoryW(path, MAX_PATH);
        wcscat_s(path, L"\\");
        wcscat_s(path, name);
        return LoadLibraryW(path);
    }

    // Laptops run D3D9 games on the faster GPU through driver profiles, DXGI only lists it first when asked to
    // A choice made in the graphics settings of Windows still comes first
    IDXGIAdapter1* PickAdapter(IDXGIFactory4* factory)
    {
        IDXGIAdapter1* adapter = nullptr;
        IDXGIFactory6* factory6 = nullptr;
        if (SUCCEEDED(factory->QueryInterface(__uuidof(IDXGIFactory6), reinterpret_cast<void**>(&factory6))) && factory6)
        {
            for (UINT i = 0; !adapter && SUCCEEDED(factory6->EnumAdapterByGpuPreference(i, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, __uuidof(IDXGIAdapter1), reinterpret_cast<void**>(&adapter))); i++)
            {
                DXGI_ADAPTER_DESC1 desc = {};
                adapter->GetDesc1(&desc);
                if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)
                {
                    adapter->Release();
                    adapter = nullptr;
                }
            }

            factory6->Release();
        }

        if (!adapter)
        {
            factory->EnumAdapters1(0, &adapter);
        }

        return adapter;
    }

    std::string DescribeAdapter(IDXGIAdapter1* adapter)
    {
        DXGI_ADAPTER_DESC1 desc = {};
        LARGE_INTEGER driver = {};
        adapter->GetDesc1(&desc);
        adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice), &driver);

        char text[256];
        snprintf(text, sizeof(text), "%ls (vendor %04X, device %04X), driver %u.%u.%u.%u", desc.Description, desc.VendorId, desc.DeviceId,
            HIWORD(driver.HighPart), LOWORD(driver.HighPart), HIWORD(driver.LowPart), LOWORD(driver.LowPart));
        return text;
    }

    bool IsSystemModule(HMODULE module)
    {
        wchar_t path[MAX_PATH] = {}, system[MAX_PATH] = {};
        GetModuleFileNameW(module, path, MAX_PATH);
        UINT length = GetSystemDirectoryW(system, MAX_PATH);
        return length && _wcsnicmp(path, system, length) == 0;
    }

    static bool s_isUsingSystemModules = false;

    void UseSystemModules()
    {
        s_isUsingSystemModules = true;
    }

    static HMODULE LoadGraphicsModule(const wchar_t* name)
    {
        if (s_isUsingSystemModules) return LoadSystemModule(name);

        // ReShade for D3D12 installs as dxgi.dll or d3d12.dll next to the game, the search order picks it up
        HMODULE module = LoadLibraryW(name);
        if (module && IsWrapperModule(module))
        {
            Log("%ls in the search path is a D3D9 wrapper component (%s), using the System32 copy", name, DescribeModule(module).c_str());
            module = LoadSystemModule(name);
        }
        else if (!module)
        {
            Log("%ls could not be loaded (error %u), using the System32 copy", name, GetLastError());
            module = LoadSystemModule(name);
        }

        return module;
    }

    // Windows updates only change the revision of Microsoft's compiler, the rest of its version identifies it
    // Wine keeps its compiler version between Proton releases, the size and date of the file identify it
    static void GetCompilerIdentity(HMODULE module, uint32_t identity[3])
    {
        wchar_t path[MAX_PATH] = {};
        GetModuleFileNameW(module, path, MAX_PATH);

        std::string version = DescribeVersion(path);
        size_t field = version.find("FileVersion: ");
        unsigned major = 0, minor = 0, build = 0;
        if (version.find("ProductName: Microsoft") != std::string::npos && field != std::string::npos &&
            sscanf_s(version.c_str() + field + 13, "%u.%u.%u", &major, &minor, &build) == 3)
        {
            // No file has a size of 0, it marks a version
            identity[0] = 0;
            identity[1] = (major << 16) | minor;
            identity[2] = build;
            return;
        }

        WIN32_FILE_ATTRIBUTE_DATA data = {};
        GetFileAttributesExW(path, GetFileExInfoStandard, &data);
        identity[0] = data.nFileSizeLow;
        identity[1] = data.ftLastWriteTime.dwLowDateTime;
        identity[2] = data.ftLastWriteTime.dwHighDateTime;
    }

    bool Core::LoadModules()
    {
        if (d3d12Module && dxgiModule) return true;

        d3d12Module = LoadGraphicsModule(L"d3d12.dll");
        dxgiModule = LoadGraphicsModule(L"dxgi.dll");
        compilerModule = LoadLibraryW(L"d3dcompiler_47.dll");

        Log("d3d12.dll: %s", DescribeModule(d3d12Module).c_str());
        Log("dxgi.dll: %s", DescribeModule(dxgiModule).c_str());
        Log("d3dcompiler_47.dll: %s", DescribeModule(compilerModule).c_str());

        if (!d3d12Module || !dxgiModule || !compilerModule) return false;

        pD3D12CreateDevice = reinterpret_cast<decltype(pD3D12CreateDevice)>(GetProcAddress(d3d12Module, "D3D12CreateDevice"));
        pD3D12SerializeRootSignature = reinterpret_cast<decltype(pD3D12SerializeRootSignature)>(GetProcAddress(d3d12Module, "D3D12SerializeRootSignature"));
        pCreateDXGIFactory2 = reinterpret_cast<decltype(pCreateDXGIFactory2)>(GetProcAddress(dxgiModule, "CreateDXGIFactory2"));
        pD3DCompile = reinterpret_cast<decltype(pD3DCompile)>(GetProcAddress(compilerModule, "D3DCompile"));
        pD3DCreateBlob = reinterpret_cast<decltype(pD3DCreateBlob)>(GetProcAddress(compilerModule, "D3DCreateBlob"));
        GetCompilerIdentity(compilerModule, m_compilerIdentity);

        return pD3D12CreateDevice && pD3D12SerializeRootSignature && pCreateDXGIFactory2 && pD3DCompile;
    }

    // ========================
    // Requirements
    // ========================

    bool CheckRequirements(std::string& reason)
    {
        // The compatibility shim of FEAR.exe reports Vista even to RtlGetVersion
        // KUSER_SHARED_DATA has the real version
        const uint8_t* sharedUserData = reinterpret_cast<const uint8_t*>(0x7FFE0000);
        RTL_OSVERSIONINFOW version = { sizeof(version) };
        version.dwMajorVersion = *reinterpret_cast<const ULONG*>(sharedUserData + 0x26C);
        version.dwMinorVersion = *reinterpret_cast<const ULONG*>(sharedUserData + 0x270);
        version.dwBuildNumber = *reinterpret_cast<const ULONG*>(sharedUserData + 0x260);
        if (version.dwBuildNumber == 0)
        {
            using RtlGetVersion_t = LONG(WINAPI*)(PRTL_OSVERSIONINFOW);
            auto pRtlGetVersion = reinterpret_cast<RtlGetVersion_t>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion"));
            if (pRtlGetVersion)
            {
                pRtlGetVersion(&version);
            }
        }

        Log("Windows %lu.%lu build %lu", version.dwMajorVersion, version.dwMinorVersion, version.dwBuildNumber);

        if (version.dwMajorVersion < 10 || version.dwBuildNumber < 18363)
        {
            reason = "Windows 10 1909 (build 18363) or later is required";
            return false;
        }

        if (!g_Core)
        {
            g_Core = new Core();
        }

        if (!g_Core->LoadModules())
        {
            reason = "d3d12.dll, dxgi.dll or d3dcompiler_47.dll could not be loaded";
            return false;
        }

        IDXGIFactory4* factory = nullptr;
        if (FAILED(g_Core->pCreateDXGIFactory2(0, __uuidof(IDXGIFactory4), reinterpret_cast<void**>(&factory))))
        {
            reason = "CreateDXGIFactory2 failed";
            return false;
        }

        // The adapter of the primary display is the one D3D9 renders on, unless a driver profile says otherwise
        HMONITOR primary = MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY);
        IDXGIAdapter1* listedAdapter = nullptr;
        for (UINT i = 0; SUCCEEDED(factory->EnumAdapters1(i, &listedAdapter)); i++)
        {
            DXGI_ADAPTER_DESC1 desc = {};
            listedAdapter->GetDesc1(&desc);
            bool isPrimary = false;
            IDXGIOutput* output = nullptr;
            for (UINT j = 0; !isPrimary && SUCCEEDED(listedAdapter->EnumOutputs(j, &output)); j++)
            {
                DXGI_OUTPUT_DESC outputDesc = {};
                isPrimary = SUCCEEDED(output->GetDesc(&outputDesc)) && outputDesc.Monitor == primary;
                output->Release();
            }

            Log("Adapter %u: %s, %u MB dedicated, flags %u%s", i, DescribeAdapter(listedAdapter).c_str(), (UINT)(desc.DedicatedVideoMemory >> 20), desc.Flags,
                isPrimary ? ", primary display" : "");
            listedAdapter->Release();
        }

        IDXGIAdapter1* adapter = PickAdapter(factory);
        bool isInitialized = false;
        if (adapter)
        {
            DXGI_ADAPTER_DESC1 desc = {};
            adapter->GetDesc1(&desc);
            Log("Rendering on %ls", desc.Description);

            if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)
            {
                reason = "the only adapter is a software adapter";
            }
            else
            {
                isInitialized = g_Core->Initialize();
                if (!isInitialized)
                {
                    reason = "no Direct3D 12 device at feature level 11_0 (see above)";
                }
            }

            adapter->Release();
        }
        else
        {
            reason = "no adapter";
        }

        factory->Release();
        return isInitialized;
    }

    // ========================
    // Core
    // ========================

    bool Core::Initialize()
    {
        if (device) return true;
        if (!LoadModules()) return false;

        if (!CreateDeviceAndQueue()) return false;
        if (!CreateRootSignature()) return false;
        if (!CreateHeaps()) return false;
        if (!CreateBuiltInShaders()) return false;
        if (isDeviceRemoved) return false;

        LoadPipelineCache();

        return !isDeviceRemoved;
    }

    void Core::Start()
    {
        isReady = true;
        if (m_prepared.empty()) return;

        SYSTEM_INFO info;
        GetSystemInfo(&info);
        UINT count = m_libraryNames.empty() && info.dwNumberOfProcessors > 3 ? 2 : 1;
        for (UINT i = 0; i < count; i++)
        {
            HANDLE thread = CreateThread(nullptr, 0, PreparePipelines, this, 0, nullptr);
            if (!thread) break;

            SetThreadPriority(thread, THREAD_PRIORITY_BELOW_NORMAL);
            CloseHandle(thread);
        }
    }

    bool Core::CreateDeviceAndQueue()
    {
        HRESULT hr = pCreateDXGIFactory2(0, __uuidof(IDXGIFactory4), reinterpret_cast<void**>(&factory));
        if (FAILED(hr))
        {
            LogFailure(hr, "CreateDXGIFactory2", "Core");
            return false;
        }

        IDXGIFactory5* factory5 = nullptr;
        if (SUCCEEDED(factory->QueryInterface(__uuidof(IDXGIFactory5), reinterpret_cast<void**>(&factory5))) && factory5)
        {
            BOOL isTearingAllowed = FALSE;
            if (SUCCEEDED(factory5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &isTearingAllowed, sizeof(isTearingAllowed))))
            {
                isTearingSupported = isTearingAllowed != FALSE;
            }

            factory5->Release();
        }

        adapter = PickAdapter(factory);
        if (!adapter)
        {
            Log("No adapter (Core)");
            return false;
        }

        adapter->GetDesc1(&adapterDesc);

        // DRED costs a few percent of frame time, it is only on after a failed session
        if (s_sessionFailures)
        {
            auto pD3D12GetDebugInterface = reinterpret_cast<PFN_D3D12_GET_DEBUG_INTERFACE>(GetProcAddress(d3d12Module, "D3D12GetDebugInterface"));
            ID3D12DeviceRemovedExtendedDataSettings* dredSettings = nullptr;
            if (pD3D12GetDebugInterface && SUCCEEDED(pD3D12GetDebugInterface(__uuidof(ID3D12DeviceRemovedExtendedDataSettings), reinterpret_cast<void**>(&dredSettings))) && dredSettings)
            {
                dredSettings->SetAutoBreadcrumbsEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON);
                dredSettings->Release();
                Log("DX12 mode failed last time, DRED records the GPU commands where the driver supports it");
            }
        }

        hr = pD3D12CreateDevice(adapter, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), reinterpret_cast<void**>(&device));
        if (FAILED(hr))
        {
            LogFailure(hr, "D3D12CreateDevice", "Core");
            return false;
        }

        D3D12_FEATURE_DATA_FEATURE_LEVELS levels = {};
        static const D3D_FEATURE_LEVEL requested[] = { D3D_FEATURE_LEVEL_12_1, D3D_FEATURE_LEVEL_12_0, D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0 };
        levels.NumFeatureLevels = 4;
        levels.pFeatureLevelsRequested = requested;
        if (SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_FEATURE_LEVELS, &levels, sizeof(levels))))
        {
            Log("Device created on %ls, feature level %X, tearing %s", adapterDesc.Description, (unsigned)levels.MaxSupportedFeatureLevel, isTearingSupported ? "supported" : "not supported");
        }

        D3D12_COMMAND_QUEUE_DESC queueDesc = {};
        queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
        hr = device->CreateCommandQueue(&queueDesc, __uuidof(ID3D12CommandQueue), reinterpret_cast<void**>(&queue));
        if (FAILED(hr))
        {
            LogFailure(hr, "CreateCommandQueue", "Core");
            return false;
        }

        hr = device->CreateFence(0, D3D12_FENCE_FLAG_NONE, __uuidof(ID3D12Fence), reinterpret_cast<void**>(&m_fence));
        if (FAILED(hr))
        {
            LogFailure(hr, "CreateFence", "Core");
            return false;
        }

        m_fenceEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        m_queryEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);

        hr = device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, __uuidof(ID3D12CommandAllocator), reinterpret_cast<void**>(&m_currentAllocator));
        if (FAILED(hr))
        {
            LogFailure(hr, "CreateCommandAllocator", "Core");
            return false;
        }

        hr = device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, m_currentAllocator, nullptr, __uuidof(ID3D12GraphicsCommandList), reinterpret_cast<void**>(&list));
        if (FAILED(hr))
        {
            LogFailure(hr, "CreateCommandList", "Core");
            return false;
        }

        // FEAR limits the pixels of each light to its depth range with NVIDIA's depth bounds test
        D3D12_FEATURE_DATA_D3D12_OPTIONS2 options2 = {};
        isDepthBoundsSupported = SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS2, &options2, sizeof(options2))) && options2.DepthBoundsTestSupported
            && SUCCEEDED(device->QueryInterface(__uuidof(ID3D12Device2), reinterpret_cast<void**>(&m_device2)))
            && SUCCEEDED(list->QueryInterface(__uuidof(ID3D12GraphicsCommandList1), reinterpret_cast<void**>(&list1)));
        Log("Depth bounds test %s", isDepthBoundsSupported ? "supported, the lights of FEAR use it" : "not supported");

        // Without it a texture only takes views of its own format
        D3D12_FEATURE_DATA_D3D12_OPTIONS3 options3 = {};
        isSrgbSupported = SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS3, &options3, sizeof(options3))) && options3.CastingFullyTypedFormatSupported;

        return true;
    }

    bool Core::CreateRootSignature()
    {
        D3D12_DESCRIPTOR_RANGE srvRange = { D3D12_DESCRIPTOR_RANGE_TYPE_SRV, MaxSamplers, 0, 0, 0 };
        D3D12_DESCRIPTOR_RANGE samplerRange = { D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER, MaxSamplers, 0, 0, 0 };
        D3D12_DESCRIPTOR_RANGE vertexSrvRange = { D3D12_DESCRIPTOR_RANGE_TYPE_SRV, MaxVertexSamplers, 0, 0, 0 };
        D3D12_DESCRIPTOR_RANGE vertexSamplerRange = { D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER, MaxVertexSamplers, 0, 0, 0 };

        D3D12_ROOT_PARAMETER parameters[ROOT_COUNT] = {};
        parameters[ROOT_VS_CONSTANTS].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
        parameters[ROOT_VS_CONSTANTS].Descriptor.ShaderRegister = 0;
        parameters[ROOT_VS_CONSTANTS].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
        parameters[ROOT_PS_CONSTANTS].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
        parameters[ROOT_PS_CONSTANTS].Descriptor.ShaderRegister = 1;
        parameters[ROOT_PS_CONSTANTS].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
        parameters[ROOT_FF_CONSTANTS].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
        parameters[ROOT_FF_CONSTANTS].Descriptor.ShaderRegister = 2;
        parameters[ROOT_FF_CONSTANTS].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
        parameters[ROOT_PS_TEXTURES].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        parameters[ROOT_PS_TEXTURES].DescriptorTable.NumDescriptorRanges = 1;
        parameters[ROOT_PS_TEXTURES].DescriptorTable.pDescriptorRanges = &srvRange;
        parameters[ROOT_PS_TEXTURES].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
        parameters[ROOT_PS_SAMPLERS].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        parameters[ROOT_PS_SAMPLERS].DescriptorTable.NumDescriptorRanges = 1;
        parameters[ROOT_PS_SAMPLERS].DescriptorTable.pDescriptorRanges = &samplerRange;
        parameters[ROOT_PS_SAMPLERS].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
        parameters[ROOT_VS_TEXTURES].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        parameters[ROOT_VS_TEXTURES].DescriptorTable.NumDescriptorRanges = 1;
        parameters[ROOT_VS_TEXTURES].DescriptorTable.pDescriptorRanges = &vertexSrvRange;
        parameters[ROOT_VS_TEXTURES].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
        parameters[ROOT_VS_SAMPLERS].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        parameters[ROOT_VS_SAMPLERS].DescriptorTable.NumDescriptorRanges = 1;
        parameters[ROOT_VS_SAMPLERS].DescriptorTable.pDescriptorRanges = &vertexSamplerRange;
        parameters[ROOT_VS_SAMPLERS].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;

        D3D12_ROOT_SIGNATURE_DESC desc = {};
        desc.NumParameters = ROOT_COUNT;
        desc.pParameters = parameters;
        desc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

        ID3DBlob* blob = nullptr;
        ID3DBlob* errors = nullptr;
        HRESULT hr = pD3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &errors);
        if (FAILED(hr))
        {
            Log("Root signature serialization failed: %s", errors ? (const char*)errors->GetBufferPointer() : "");
            if (errors) errors->Release();
            return false;
        }

        hr = device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), __uuidof(ID3D12RootSignature), reinterpret_cast<void**>(&rootSignature));
        blob->Release();
        if (FAILED(hr))
        {
            LogFailure(hr, "CreateRootSignature", "Core");
            return false;
        }

        return true;
    }

    bool Core::CreateHeaps()
    {
        srvDescriptorSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        samplerDescriptorSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER);

        const UINT cpuSizes[D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES] = { 65536, 16, 4096, 1024 };
        for (UINT type = 0; type < D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES; type++)
        {
            D3D12_DESCRIPTOR_HEAP_DESC desc = {};
            desc.Type = (D3D12_DESCRIPTOR_HEAP_TYPE)type;
            desc.NumDescriptors = cpuSizes[type];
            HRESULT hr = device->CreateDescriptorHeap(&desc, __uuidof(ID3D12DescriptorHeap), reinterpret_cast<void**>(&m_cpuHeaps[type].heap));
            if (FAILED(hr))
            {
                LogFailure(hr, "CreateDescriptorHeap (CPU)", "Core");
                return false;
            }

            m_cpuHeaps[type].size = cpuSizes[type];
        }

        D3D12_DESCRIPTOR_HEAP_DESC srvDesc = {};
        srvDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        srvDesc.NumDescriptors = ShaderVisibleDescriptors;
        srvDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        HRESULT hr = device->CreateDescriptorHeap(&srvDesc, __uuidof(ID3D12DescriptorHeap), reinterpret_cast<void**>(&m_srvHeap));
        if (FAILED(hr))
        {
            LogFailure(hr, "CreateDescriptorHeap (shader visible)", "Core");
            return false;
        }

        for (UINT start = 0; start < ShaderVisibleDescriptors; start += DescriptorPageSize)
        {
            m_freeDescriptorPages.push_back((UINT)m_descriptorPages.size());
            DescriptorPage page;
            page.start = start;
            m_descriptorPages.push_back(page);
        }

        D3D12_DESCRIPTOR_HEAP_DESC samplerDesc = {};
        samplerDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER;
        samplerDesc.NumDescriptors = SamplerHeapSize;
        samplerDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        hr = device->CreateDescriptorHeap(&samplerDesc, __uuidof(ID3D12DescriptorHeap), reinterpret_cast<void**>(&m_samplerHeap));
        if (FAILED(hr))
        {
            LogFailure(hr, "CreateDescriptorHeap (samplers)", "Core");
            return false;
        }

        // Unbound sampler slots get a null view of each dimension
        D3D12_SHADER_RESOURCE_VIEW_DESC nullDesc = {};
        nullDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        nullDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        nullDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        nullDesc.Texture2D.MipLevels = 1;
        nullSrv2D = AllocateCpuDescriptor(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        device->CreateShaderResourceView(nullptr, &nullDesc, nullSrv2D);
        nullDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURECUBE;
        nullDesc.TextureCube.MipLevels = 1;
        nullSrvCube = AllocateCpuDescriptor(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        device->CreateShaderResourceView(nullptr, &nullDesc, nullSrvCube);
        nullDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE3D;
        nullDesc.Texture3D.MipLevels = 1;
        nullSrv3D = AllocateCpuDescriptor(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        device->CreateShaderResourceView(nullptr, &nullDesc, nullSrv3D);

        // Vertex inputs a declaration doesn't provide read zeros from this buffer with stride 0
        D3D12_HEAP_PROPERTIES heap = { D3D12_HEAP_TYPE_DEFAULT };
        D3D12_RESOURCE_DESC bufferDesc = {};
        bufferDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        bufferDesc.Width = 256;
        bufferDesc.Height = 1;
        bufferDesc.DepthOrArraySize = 1;
        bufferDesc.MipLevels = 1;
        bufferDesc.SampleDesc.Count = 1;
        bufferDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        hr = device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &bufferDesc, D3D12_RESOURCE_STATE_COMMON, nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&nullVertexBuffer.resource));
        if (FAILED(hr))
        {
            LogFailure(hr, "CreateCommittedResource (null vertex buffer)", "Core");
            return false;
        }

        nullVertexBuffer.state = D3D12_RESOURCE_STATE_COMMON;
        Transition(nullVertexBuffer, D3D12_RESOURCE_STATE_COPY_DEST);
        UploadAllocation zeros = AllocateUpload(256, 256);
        if (!zeros.cpu) return false;

        memset(zeros.cpu, 0, 256);
        list->CopyBufferRegion(nullVertexBuffer.resource, 0, zeros.resource, zeros.offset, 256);
        Transition(nullVertexBuffer, D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);

        m_shaderBlobs.push_back(nullptr);
        m_shaderHashes.push_back(0);
        m_inputLayouts.push_back(std::make_unique<InputLayout>());
        m_layoutKeys.push_back(std::string());
        return true;
    }

    struct BuiltInShader
    {
        Core* core;
        std::string source;
        const char* target;
        const char* name;
        ID3DBlob* blob;
    };

    static DWORD WINAPI CompileBuiltInShader(LPVOID parameter)
    {
        BuiltInShader* shader = static_cast<BuiltInShader*>(parameter);
        shader->blob = shader->core->Compile(shader->source, shader->target, shader->name);
        return 0;
    }

    bool Core::CreateBuiltInShaders()
    {
        std::string blit = GetBlitSource();
        std::vector<BuiltInShader> shaders;
        shaders.push_back({ this, GetFixedFunctionVSSource(false), "vs_5_0", "FixedFunctionVS", nullptr });
        shaders.push_back({ this, GetFixedFunctionVSSource(true), "vs_5_0", "FixedFunctionVS_PositionT", nullptr });
        for (UINT features = 0; features < PixelFeatureCount; features++)
        {
            shaders.push_back({ this, PixelFeatureDefines(features) + GetFixedFunctionPSSource(), "ps_5_0", "FixedFunctionPS", nullptr });
        }

        shaders.push_back({ this, "#define BLIT_VS\n" + blit, "vs_5_0", "BlitVS", nullptr });
        shaders.push_back({ this, "#define BLIT_PS\n" + blit, "ps_5_0", "BlitPS", nullptr });
        shaders.push_back({ this, "#define BLIT_RESOLVE\n" + blit, "ps_5_0", "ResolvePS", nullptr });
        shaders.push_back({ this, "#define BLIT_SCALE\n" + blit, "ps_5_0", "ScalePS", nullptr });
        shaders.push_back({ this, "#define BLIT_SCALE\n#define BLIT_GAMMA\n" + blit, "ps_5_0", "ScaleGammaPS", nullptr });

        std::vector<HANDLE> threads;
        for (BuiltInShader& shader : shaders)
        {
            HANDLE thread = CreateThread(nullptr, 0, CompileBuiltInShader, &shader, 0, nullptr);
            if (thread)
            {
                threads.push_back(thread);
            }
            else
            {
                CompileBuiltInShader(&shader);
            }
        }

        for (HANDLE thread : threads)
        {
            WaitForSingleObject(thread, INFINITE);
            CloseHandle(thread);
        }

        size_t next = 0;
        ffVertexShader[0] = RegisterShaderBlob(shaders[next++].blob);
        ffVertexShader[1] = RegisterShaderBlob(shaders[next++].blob);

        bool hasPixelShaders = true;
        for (UINT features = 0; features < PixelFeatureCount; features++)
        {
            m_ffPixelShaders[features] = RegisterShaderBlob(shaders[next++].blob);
            hasPixelShaders = hasPixelShaders && m_ffPixelShaders[features];
        }

        blitVertexShader = RegisterShaderBlob(shaders[next++].blob);
        blitPixelShader = RegisterShaderBlob(shaders[next++].blob);
        m_resolvePixelShader = RegisterShaderBlob(shaders[next++].blob);
        m_scalePixelShader[0] = RegisterShaderBlob(shaders[next++].blob);
        m_scalePixelShader[1] = RegisterShaderBlob(shaders[next++].blob);

        return ffVertexShader[0] && ffVertexShader[1] && hasPixelShaders && blitVertexShader && blitPixelShader && m_resolvePixelShader && m_scalePixelShader[0] && m_scalePixelShader[1];
    }

    // Only deleted before Start, its threads use it until the game ends
    Core::~Core()
    {
        if (list)
        {
            WaitIdle();
        }

        for (auto& entry : m_deferred)
        {
            entry.second->Release();
        }

        for (auto& entry : m_pipelines)
        {
            if (entry.second) entry.second->Release();
        }

        for (ID3DBlob* blob : m_shaderBlobs)
        {
            if (blob) blob->Release();
        }

        for (Page* page : m_uploadPages)
        {
            page->resource->Release();
            delete page;
        }

        for (Allocator& allocator : m_allocators)
        {
            allocator.allocator->Release();
        }

        for (CpuHeap& heap : m_cpuHeaps)
        {
            if (heap.heap) heap.heap->Release();
        }

        if (m_pipelineFile) fclose(m_pipelineFile);
        if (m_shaderCacheFile) fclose(m_shaderCacheFile);
        if (m_pipelineLibrary1) m_pipelineLibrary1->Release();
        if (m_pipelineLibrary) m_pipelineLibrary->Release();
        if (m_samplerHeap) m_samplerHeap->Release();
        if (m_srvHeap) m_srvHeap->Release();
        if (nullVertexBuffer.resource) nullVertexBuffer.resource->Release();
        if (list1) list1->Release();
        if (list) list->Release();
        if (m_currentAllocator) m_currentAllocator->Release();
        if (m_fence) m_fence->Release();
        if (m_fenceEvent) CloseHandle(m_fenceEvent);
        if (m_queryEvent) CloseHandle(m_queryEvent);
        if (rootSignature) rootSignature->Release();
        if (queue) queue->Release();
        if (m_device2) m_device2->Release();
        if (device) device->Release();
        if (adapter) adapter->Release();
        if (factory) factory->Release();
    }

    // ========================
    // Submission
    // ========================

    // FEAR's event query comes right after Present, signaling again would add a queue call to every frame
    UINT64 Core::SignalRecorded()
    {
        if (!m_isListEmpty) return Submit();

        return m_nextFence - 1;
    }

    UINT64 Core::Submit()
    {
        HRESULT hr = list->Close();
        if (FAILED(hr))
        {
            LogFailure(hr, "ID3D12GraphicsCommandList::Close", "Submit");

            if (isReady)
            {
                FailSession("the commands for the GPU could not be recorded, the FAILED lines of the log say why", false);
            }
        }
        else
        {
            ID3D12CommandList* lists[] = { list };
            queue->ExecuteCommandLists(1, lists);
        }

        UINT64 value = m_nextFence++;
        queue->Signal(m_fence, value);

        if (m_currentUpload)
        {
            m_currentUpload->fence = value;
            m_retiredUploadPages.push_back(m_currentUpload);
            m_currentUpload = nullptr;
        }

        if (m_currentDescriptorPage >= 0)
        {
            m_descriptorPages[m_currentDescriptorPage].fence = value;
            m_retiredDescriptorPages.push_back(m_currentDescriptorPage);
            m_currentDescriptorPage = -1;
        }

        m_allocators.push_back({ m_currentAllocator, value });
        m_currentAllocator = nullptr;
        const char* call = "ID3D12CommandAllocator::Reset";
        UINT64 completed = CompletedFence();
        if (!m_allocators.empty() && m_allocators.front().fence <= completed)
        {
            m_currentAllocator = m_allocators.front().allocator;
            m_allocators.pop_front();
            hr = m_currentAllocator->Reset();
        }
        else
        {
            hr = device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, __uuidof(ID3D12CommandAllocator), reinterpret_cast<void**>(&m_currentAllocator));
            if (FAILED(hr))
            {
                WaitForFence(m_allocators.front().fence);
                m_currentAllocator = m_allocators.front().allocator;
                m_allocators.pop_front();
                hr = m_currentAllocator->Reset();
            }
        }

        if (SUCCEEDED(hr))
        {
            call = "ID3D12GraphicsCommandList::Reset";
            hr = list->Reset(m_currentAllocator, nullptr);
        }

        if (FAILED(hr))
        {
            LogFailure(hr, call, "Submit");
            if (isReady)
            {
                FailSession("the commands for the GPU could not be recorded, the FAILED lines of the log say why", false);
            }
        }

        bindingsDirty = true;
        m_isListEmpty = true;

        if (!isDeviceRemoved)
        {
            hr = device->GetDeviceRemovedReason();
            if (FAILED(hr))
            {
                HandleDeviceRemoved("Submit");
            }
        }

        RetireCompleted();
        return value;
    }

    UINT64 Core::CompletedFence()
    {
        return m_fence->GetCompletedValue();
    }

    void Core::WaitForFence(UINT64 value)
    {
        if (m_fence->GetCompletedValue() >= value) return;

        if (value >= m_nextFence)
        {
            Submit();
        }

        HRESULT hr = m_fence->SetEventOnCompletion(value, m_fenceEvent);
        if (FAILED(hr))
        {
            LogOnce("FenceEvent", "SetEventOnCompletion failed (0x%08X), the fence is polled while waiting for the GPU", (unsigned)hr);
        }

        // A long wait alone isn't a removed device, the PC may have been put to sleep during it
        ULONGLONG start = GetTickCount64();
        while (m_fence->GetCompletedValue() < value)
        {
            if (SUCCEEDED(hr))
            {
                DWORD result = WaitForSingleObject(m_fenceEvent, 10000);
                if (result == WAIT_OBJECT_0) continue;

                // A wait that fails would return at once and spin, the fence is polled instead
                if (result != WAIT_TIMEOUT)
                {
                    hr = E_FAIL;
                    continue;
                }
            }
            else
            {
                Sleep(1);
                if (GetTickCount64() - start < 10000) continue;

                start = GetTickCount64();
            }

            Log("GPU wait over 10 seconds at fence %llu (completed %llu)", (unsigned long long)value, (unsigned long long)m_fence->GetCompletedValue());
            if (FAILED(device->GetDeviceRemovedReason()))
            {
                HandleDeviceRemoved("WaitForFence");
                break;
            }
        }
    }

    // Only for the game thread and a value already signaled, its own event lets the present thread wait too
    // A wait that timed out leaves its request behind, the event can be set early so the fence decides
    bool Core::WaitForFence(UINT64 value, DWORD milliseconds)
    {
        if (m_fence->GetCompletedValue() >= value) return true;
        if (!m_queryEvent || FAILED(m_fence->SetEventOnCompletion(value, m_queryEvent))) return false;

        ULONGLONG start = GetTickCount64();
        while (m_fence->GetCompletedValue() < value)
        {
            ULONGLONG elapsed = GetTickCount64() - start;
            if (elapsed >= milliseconds || WaitForSingleObject(m_queryEvent, (DWORD)(milliseconds - elapsed)) != WAIT_OBJECT_0) break;
        }

        return m_fence->GetCompletedValue() >= value;
    }

    void Core::WaitIdle()
    {
        UINT64 value = Submit();
        WaitForFence(value);
        RetireCompleted();
    }

    void Core::DeferRelease(IUnknown* object)
    {
        if (!object) return;

        m_deferred.push_back({ m_nextFence, object });
    }

    void Core::RetireCompleted()
    {
        UINT64 completed = CompletedFence();

        while (!m_deferred.empty() && m_deferred.front().first <= completed)
        {
            m_deferred.front().second->Release();
            m_deferred.pop_front();
        }

        while (!m_dedicatedUploads.empty() && m_dedicatedUploads.front().first <= completed)
        {
            m_dedicatedUploadBytes -= m_dedicatedUploads.front().second;
            m_dedicatedUploads.pop_front();
        }

        while (!m_retiredUploadPages.empty() && m_retiredUploadPages.front()->fence <= completed)
        {
            Page* page = m_retiredUploadPages.front();
            m_retiredUploadPages.pop_front();
            page->used = 0;
            m_freeUploadPages.push_back(page);
        }

        while (!m_retiredDescriptorPages.empty() && m_descriptorPages[m_retiredDescriptorPages.front()].fence <= completed)
        {
            UINT index = m_retiredDescriptorPages.front();
            m_retiredDescriptorPages.pop_front();
            m_descriptorPages[index].used = 0;
            m_freeDescriptorPages.push_back(index);
        }
    }

    // ========================
    // Transient Memory
    // ========================

    Core::Page* Core::NewUploadPage(UINT64 size)
    {
        D3D12_HEAP_PROPERTIES heap = { D3D12_HEAP_TYPE_UPLOAD };
        D3D12_RESOURCE_DESC desc = {};
        desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        desc.Width = size;
        desc.Height = 1;
        desc.DepthOrArraySize = 1;
        desc.MipLevels = 1;
        desc.SampleDesc.Count = 1;
        desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

        Page* page = new Page();
        HRESULT hr = device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&page->resource));
        D3D12_RANGE noRead = { 0, 0 };
        if (SUCCEEDED(hr))
        {
            hr = page->resource->Map(0, &noRead, reinterpret_cast<void**>(&page->cpu));
        }

        // Mapping fails when the 4GB address space of the game is full, the pending uploads are let go first
        // vkd3d-proton maps upload memory when it creates it, there the creation fails instead
        if ((FAILED(hr) || !page->cpu) && isReady)
        {
            LogOnce("UploadPageWait", "%s (upload page) failed (0x%08X), waiting for the pending uploads", page->resource ? "Map" : "CreateCommittedResource", (unsigned)hr);
            WaitIdle();
            if (!page->resource)
            {
                hr = device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&page->resource));
            }

            if (page->resource)
            {
                hr = page->resource->Map(0, &noRead, reinterpret_cast<void**>(&page->cpu));
            }
        }

        if (FAILED(hr) || !page->cpu)
        {
            LogFailure(hr, page->resource ? "Map (upload page)" : "CreateCommittedResource (upload page)", "AllocateUpload");
            if (isReady)
            {
                FailSession("the game ran out of memory (upload page)", false);
            }

            if (page->resource) page->resource->Release();
            delete page;
            return nullptr;
        }

        page->gpu = page->resource->GetGPUVirtualAddress();
        page->size = size;
        return page;
    }

    UploadAllocation Core::AllocateUpload(UINT64 size, UINT64 alignment)
    {
        UploadAllocation result;
        if (alignment < 4) alignment = 4;

        if (size > UploadPageSize / 2)
        {
            Page* page = NewUploadPage((size + 65535) & ~65535ull);
            if (!page) return result;

            result.cpu = page->cpu;
            result.gpu = page->gpu;
            result.resource = page->resource;
            result.offset = 0;
            result.isDedicated = true;
            DeferRelease(page->resource);
            m_dedicatedUploads.push_back({ m_nextFence, page->size });
            m_dedicatedUploadBytes += page->size;
            delete page;
            return result;
        }

        if (m_currentUpload)
        {
            UINT64 offset = (m_currentUpload->used + alignment - 1) & ~(alignment - 1);
            if (offset + size > m_currentUpload->size)
            {
                m_currentUpload->fence = m_nextFence;
                m_retiredUploadPages.push_back(m_currentUpload);
                m_currentUpload = nullptr;
            }
        }

        if (!m_currentUpload)
        {
            RetireCompleted();
            if (m_freeUploadPages.empty() && m_uploadPages.size() >= 24)
            {
                // Waits for the GPU instead of growing, the address space of a 32-bit process is limited
                UINT64 oldest = m_retiredUploadPages.empty() ? m_nextFence : m_retiredUploadPages.front()->fence;
                WaitForFence(oldest);
                RetireCompleted();
            }

            if (!m_freeUploadPages.empty())
            {
                m_currentUpload = m_freeUploadPages.back();
                m_freeUploadPages.pop_back();
            }
            else
            {
                m_currentUpload = NewUploadPage(UploadPageSize);
                if (!m_currentUpload) return result;

                m_uploadPages.push_back(m_currentUpload);
            }
        }

        UINT64 offset = (m_currentUpload->used + alignment - 1) & ~(alignment - 1);
        m_currentUpload->used = offset + size;
        result.cpu = m_currentUpload->cpu + offset;
        result.gpu = m_currentUpload->gpu + offset;
        result.resource = m_currentUpload->resource;
        result.offset = offset;
        return result;
    }

    // A large upload is unmapped once written, its address space is given back before the GPU has copied it
    // Unmapping frees nothing on vkd3d-proton, past a limit the GPU is waited for so they are released
    void Core::FinishUpload(const UploadAllocation& upload)
    {
        if (!upload.isDedicated) return;

        upload.resource->Unmap(0, nullptr);
        if (m_dedicatedUploadBytes > MaxDedicatedUploadBytes)
        {
            WaitIdle();
        }
    }

    // ========================
    // Descriptors
    // ========================

    D3D12_CPU_DESCRIPTOR_HANDLE Core::AllocateCpuDescriptor(D3D12_DESCRIPTOR_HEAP_TYPE type)
    {
        CpuHeap& heap = m_cpuHeaps[type];
        UINT index;
        if (!heap.freeList.empty())
        {
            index = heap.freeList.back();
            heap.freeList.pop_back();
        }
        else if (heap.next < heap.size)
        {
            index = heap.next++;
        }
        else
        {
            LogOnce("CpuHeap", "CPU descriptor heap %u is full", (unsigned)type);
            index = heap.size - 1;
        }

        D3D12_CPU_DESCRIPTOR_HANDLE handle = heap.heap->GetCPUDescriptorHandleForHeapStart();
        handle.ptr += (SIZE_T)index * device->GetDescriptorHandleIncrementSize(type);
        return handle;
    }

    void Core::FreeCpuDescriptor(D3D12_DESCRIPTOR_HEAP_TYPE type, D3D12_CPU_DESCRIPTOR_HANDLE handle)
    {
        if (!handle.ptr) return;

        if (type == D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV)
        {
            srvFrees++;
        }
        else
        {
            targetFrees++;
        }

        CpuHeap& heap = m_cpuHeaps[type];
        SIZE_T start = heap.heap->GetCPUDescriptorHandleForHeapStart().ptr;
        heap.freeList.push_back((UINT)((handle.ptr - start) / device->GetDescriptorHandleIncrementSize(type)));
    }

    D3D12_GPU_DESCRIPTOR_HANDLE Core::AllocateShaderVisible(UINT count, D3D12_CPU_DESCRIPTOR_HANDLE& cpuStart)
    {
        if (m_currentDescriptorPage >= 0 && m_descriptorPages[m_currentDescriptorPage].used + count > DescriptorPageSize)
        {
            m_descriptorPages[m_currentDescriptorPage].fence = m_nextFence;
            m_retiredDescriptorPages.push_back(m_currentDescriptorPage);
            m_currentDescriptorPage = -1;
        }

        if (m_currentDescriptorPage < 0)
        {
            RetireCompleted();
            if (m_freeDescriptorPages.empty())
            {
                WaitForFence(m_descriptorPages[m_retiredDescriptorPages.front()].fence);
                RetireCompleted();
            }

            m_currentDescriptorPage = m_freeDescriptorPages.back();
            m_freeDescriptorPages.pop_back();
        }

        DescriptorPage& page = m_descriptorPages[m_currentDescriptorPage];
        UINT index = page.start + page.used;
        page.used += count;

        cpuStart = m_srvHeap->GetCPUDescriptorHandleForHeapStart();
        cpuStart.ptr += (SIZE_T)index * srvDescriptorSize;
        D3D12_GPU_DESCRIPTOR_HANDLE gpu = m_srvHeap->GetGPUDescriptorHandleForHeapStart();
        gpu.ptr += (UINT64)index * srvDescriptorSize;
        return gpu;
    }

    D3D12_GPU_DESCRIPTOR_HANDLE Core::GetSamplerTable(const D3D12_SAMPLER_DESC* samplers, UINT count)
    {
        SamplerTableKey key;
        memset(&key, 0, sizeof(key));
        memcpy(key.samplers, samplers, sizeof(D3D12_SAMPLER_DESC) * std::min<UINT>(count, MaxSamplers));
        auto it = m_samplerTables.find(key);
        UINT index;
        if (it != m_samplerTables.end())
        {
            index = it->second;
        }
        else
        {
            if (m_samplerNext + count > SamplerHalfSize)
            {
                m_samplerHalfFence[m_samplerHalf] = m_nextFence;
                m_samplerHalf ^= 1;
                WaitForFence(m_samplerHalfFence[m_samplerHalf]);
                m_samplerTables.clear();
                m_samplerNext = 0;
                samplerGeneration++;
            }

            index = m_samplerHalf * SamplerHalfSize + m_samplerNext;
            m_samplerNext += count;
            D3D12_CPU_DESCRIPTOR_HANDLE cpu = m_samplerHeap->GetCPUDescriptorHandleForHeapStart();
            cpu.ptr += (SIZE_T)index * samplerDescriptorSize;
            for (UINT i = 0; i < count; i++)
            {
                D3D12_CPU_DESCRIPTOR_HANDLE target = cpu;
                target.ptr += (SIZE_T)i * samplerDescriptorSize;
                device->CreateSampler(&samplers[i], target);
            }

            m_samplerTables[key] = index;
        }

        D3D12_GPU_DESCRIPTOR_HANDLE gpu = m_samplerHeap->GetGPUDescriptorHandleForHeapStart();
        gpu.ptr += (UINT64)index * samplerDescriptorSize;
        return gpu;
    }

    // Heaps and root signature are set once per command list, after every allocation of a draw
    void Core::BindHeaps()
    {
        m_isListEmpty = false;
        if (!bindingsDirty) return;

        ID3D12DescriptorHeap* heaps[] = { m_srvHeap, m_samplerHeap };
        list->SetDescriptorHeaps(2, heaps);
        list->SetGraphicsRootSignature(rootSignature);
        bindingsDirty = false;
    }

    // ========================
    // Resources
    // ========================

    // Commands are only recorded after Transition or BindHeaps, both mark the list as not empty
    void Core::Transition(GpuResource& resource, D3D12_RESOURCE_STATES state)
    {
        m_isListEmpty = false;
        if (!resource.resource || resource.state == state) return;

        if (state == D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE && (resource.state & state)) return;

        D3D12_RESOURCE_BARRIER barrier = {};
        barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        barrier.Transition.pResource = resource.resource;
        barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        barrier.Transition.StateBefore = resource.state;
        barrier.Transition.StateAfter = state;
        list->ResourceBarrier(1, &barrier);
        resource.state = state;
        transitions++;
    }

    bool Core::ReadbackSubresource(GpuResource& resource, UINT subresource, std::vector<uint8_t>& data, UINT& rowPitch)
    {
        D3D12_RESOURCE_DESC desc = resource.resource->GetDesc();
        D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint = {};
        UINT rows = 0;
        UINT64 rowSize = 0, total = 0;
        device->GetCopyableFootprints(&desc, subresource, 1, 0, &footprint, &rows, &rowSize, &total);

        D3D12_HEAP_PROPERTIES heap = { D3D12_HEAP_TYPE_READBACK };
        D3D12_RESOURCE_DESC bufferDesc = {};
        bufferDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        bufferDesc.Width = total;
        bufferDesc.Height = 1;
        bufferDesc.DepthOrArraySize = 1;
        bufferDesc.MipLevels = 1;
        bufferDesc.SampleDesc.Count = 1;
        bufferDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        ID3D12Resource* buffer = nullptr;
        HRESULT hr = device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &bufferDesc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&buffer));
        if (FAILED(hr))
        {
            LogFailure(hr, "CreateCommittedResource (readback)", "ReadbackSubresource");
            return false;
        }

        D3D12_RESOURCE_STATES previous = resource.state;
        Transition(resource, D3D12_RESOURCE_STATE_COPY_SOURCE);
        D3D12_TEXTURE_COPY_LOCATION dst = {};
        dst.pResource = buffer;
        dst.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        dst.PlacedFootprint = footprint;
        D3D12_TEXTURE_COPY_LOCATION src = {};
        src.pResource = resource.resource;
        src.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        src.SubresourceIndex = subresource;
        list->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
        Transition(resource, previous);
        WaitIdle();

        uint8_t* mapped = nullptr;
        D3D12_RANGE range = { 0, (SIZE_T)total };
        hr = buffer->Map(0, &range, reinterpret_cast<void**>(&mapped));
        if (FAILED(hr) || !mapped)
        {
            LogFailure(hr, "Map (readback)", "ReadbackSubresource");
            buffer->Release();
            return false;
        }

        rowPitch = footprint.Footprint.RowPitch;
        bool isRead = TryResize(data, (size_t)rowPitch * rows);
        if (isRead)
        {
            memcpy(data.data(), mapped, data.size());
        }

        D3D12_RANGE noWrite = { 0, 0 };
        buffer->Unmap(0, &noWrite);
        buffer->Release();
        return isRead;
    }

    // ========================
    // Shaders and Pipelines
    // ========================

    static constexpr uint32_t ShaderCacheMagic = 0x58445045;
    static constexpr uint32_t ShaderCacheVersion = 5;
    static constexpr uint32_t PipelineCacheMagic = 0x4C504545;
    static constexpr uint32_t PipelineCacheVersion = 7;

    static UINT64 HashBytes(const void* data, size_t size)
    {
        const uint8_t* bytes = static_cast<const uint8_t*>(data);
        UINT64 hash = 0xCBF29CE484222325ull;
        for (size_t i = 0; i < size; i++)
        {
            hash = (hash ^ bytes[i]) * 0x100000001B3ull;
        }

        return hash;
    }

    static UINT64 HashShader(const std::string& source, const char* target, const uint32_t compiler[3])
    {
        UINT64 hash = HashBytes(compiler, 3 * sizeof(uint32_t));
        for (char c : source)
        {
            hash = (hash ^ (uint8_t)c) * 0x100000001B3ull;
        }

        for (const char* c = target; *c; c++)
        {
            hash = (hash ^ (uint8_t)*c) * 0x100000001B3ull;
        }

        return hash;
    }

    static void WriteShaderRecord(FILE* file, UINT64 key, const uint32_t compiler[3], const uint8_t* bytes, uint32_t size)
    {
        UINT64 checksum = HashBytes(bytes, size);
        fwrite(&key, sizeof(key), 1, file);
        fwrite(compiler, sizeof(uint32_t), 3, file);
        fwrite(&size, sizeof(size), 1, file);
        fwrite(&checksum, sizeof(checksum), 1, file);
        fwrite(bytes, size, 1, file);
    }

    void Core::LoadShaderCache()
    {
        m_isShaderCacheLoaded = true;
        if (s_folder.empty()) return;

        std::wstring path = s_sharedFolder + L"ShaderCache.bin";

        // The game that started this one can still have the file open for writing, _SH_DENYWR would fail
        FILE* file = _wfsopen(path.c_str(), L"rb", _SH_DENYNO);
        if (!file && errno != ENOENT) return;

        bool isValid = false, isComplete = false;
        uint32_t header[2] = { ShaderCacheMagic, ShaderCacheVersion };
        if (file)
        {
            uint32_t stored[2] = {};
            isValid = fread(stored, sizeof(stored), 1, file) == 1 && memcmp(stored, header, sizeof(header)) == 0;
            long end = ftell(file);
            size_t loadedSize = 0;
            while (isValid)
            {
                UINT64 key, checksum;
                uint32_t compiler[3], size;
                if (fread(&key, sizeof(key), 1, file) != 1 || fread(compiler, sizeof(compiler), 1, file) != 1 || fread(&size, sizeof(size), 1, file) != 1 ||
                    fread(&checksum, sizeof(checksum), 1, file) != 1 || size == 0 || size > 0x100000)
                {
                    break;
                }

                std::vector<uint8_t> blob(size);
                if (fread(blob.data(), size, 1, file) != 1 || HashBytes(blob.data(), size) != checksum) break;

                end = ftell(file);

                if (memcmp(compiler, m_compilerIdentity, sizeof(compiler)) == 0)
                {
                    loadedSize += size;
                    m_shaderCache[key] = std::move(blob);
                }
            }

            fseek(file, 0, SEEK_END);
            isValid = isValid && loadedSize < 32 * 1024 * 1024;
            isComplete = isValid && ftell(file) == end && ftell(file) < 64 * 1024 * 1024;
            fclose(file);
        }

        if (!isValid)
        {
            m_shaderCache.clear();
        }

        m_shaderCacheFile = OpenFile(path, isComplete ? L"ab" : L"wb");

        m_isShaderCacheHeld = !m_shaderCacheFile && isComplete && _doserrno == ERROR_SHARING_VIOLATION;
        if (m_shaderCacheFile && !isComplete)
        {
            fwrite(header, sizeof(header), 1, m_shaderCacheFile);
            for (const auto& [key, blob] : m_shaderCache)
            {
                WriteShaderRecord(m_shaderCacheFile, key, m_compilerIdentity, blob.data(), (uint32_t)blob.size());
            }

            fflush(m_shaderCacheFile);
        }
    }

    // Called from the background threads too, the cache is only used under its lock but the compiler isn't
    ID3DBlob* Core::Compile(const std::string& source, const char* target, const char* name)
    {
        UINT64 key = HashShader(source, target, m_compilerIdentity);
        {
            std::lock_guard<std::mutex> lock(m_shaderCacheMutex);
            if (!m_isShaderCacheLoaded)
            {
                LoadShaderCache();
            }

            auto cached = m_shaderCache.find(key);
            if (cached != m_shaderCache.end() && pD3DCreateBlob)
            {
                ID3DBlob* blob = nullptr;
                if (SUCCEEDED(pD3DCreateBlob(cached->second.size(), &blob)))
                {
                    memcpy(blob->GetBufferPointer(), cached->second.data(), cached->second.size());
                    return blob;
                }
            }
        }

        ID3DBlob* blob = nullptr;
        ID3DBlob* errors = nullptr;
        HRESULT hr = pD3DCompile(source.c_str(), source.size(), name, nullptr, nullptr, "main", target, 0, 0, &blob, &errors);
        if (FAILED(hr) || !blob)
        {
            static std::atomic<UINT> s_failures = 0;
            UINT failures = ++s_failures;
            if (failures <= 100)
            {
                Log("Shader compilation failed for %s (%s, 0x%08X): %.512s", name, target, (unsigned)hr, errors ? (const char*)errors->GetBufferPointer() : "no message");
            }
            else if (failures == 101)
            {
                Log("100 shaders failed to compile, the next failures are not logged");
            }

            if (failures <= 5)
            {
                Log("Source of %s:\n%s", name, source.c_str());
            }

            if (errors) errors->Release();
            if (blob) blob->Release();
            return nullptr;
        }

        if (errors) errors->Release();

        std::lock_guard<std::mutex> lock(m_shaderCacheMutex);
        const uint8_t* bytes = static_cast<const uint8_t*>(blob->GetBufferPointer());
        uint32_t size = (uint32_t)blob->GetBufferSize();
        m_shaderCache[key].assign(bytes, bytes + size);
        if (!m_shaderCacheFile && m_isShaderCacheHeld)
        {
            m_shaderCacheFile = OpenFile(s_sharedFolder + L"ShaderCache.bin", L"ab");
            m_isShaderCacheHeld = !m_shaderCacheFile && _doserrno == ERROR_SHARING_VIOLATION;
        }

        if (m_shaderCacheFile)
        {
            WriteShaderRecord(m_shaderCacheFile, key, m_compilerIdentity, bytes, size);
            fflush(m_shaderCacheFile);
        }

        return blob;
    }

    std::shared_ptr<Core::PendingShader> Core::CompileInBackground(const std::string& source, const char* target, const char* name, bool isLater)
    {
        UINT64 key = HashShader(source, target, m_compilerIdentity);
        std::shared_ptr<PendingShader> pending;
        {
            std::lock_guard<std::mutex> lock(m_shaderCacheMutex);
            if (!m_isShaderCacheLoaded)
            {
                LoadShaderCache();
            }

            if (m_shaderCache.count(key)) return nullptr;

            auto it = m_pendingShaders.find(key);
            if (it != m_pendingShaders.end()) return it->second;

            pending = std::make_shared<PendingShader>();
            pending->source = source;
            pending->name = name;
            pending->target = target;
            pending->key = key;
            m_pendingShaders[key] = pending;
        }

        RunInBackground([this, pending]() { BuildPendingShader(*pending); }, isLater);
        return pending;
    }

    void Core::BuildPendingShader(PendingShader& pending)
    {
        {
            std::lock_guard<std::mutex> lock(pending.mutex);
            if (pending.isStarted) return;
            pending.isStarted = true;
        }

        ID3DBlob* blob = Compile(pending.source, pending.target, pending.name.c_str());
        {
            std::lock_guard<std::mutex> lock(m_shaderCacheMutex);
            m_pendingShaders.erase(pending.key);
        }

        pending.source.clear();
        pending.source.shrink_to_fit();

        std::lock_guard<std::mutex> lock(pending.mutex);
        pending.blob = blob;
        pending.isDone = true;
        pending.done.notify_all();
    }

    // The caller gets its own reference to the blob
    ID3DBlob* Core::WaitForShader(PendingShader& pending)
    {
        BuildPendingShader(pending);

        std::unique_lock<std::mutex> lock(pending.mutex);
        pending.done.wait(lock, [&pending]() { return pending.isDone; });
        if (pending.blob) pending.blob->AddRef();
        return pending.blob;
    }

    void Core::RunInBackground(std::function<void()> job, bool isLater)
    {
        {
            std::lock_guard<std::mutex> lock(m_jobMutex);
            if (m_backgroundThreads == 0)
            {
                SYSTEM_INFO info;
                GetSystemInfo(&info);
                UINT count = std::clamp<UINT>(info.dwNumberOfProcessors > 2 ? info.dwNumberOfProcessors - 2 : 1, 1, 4);
                for (UINT i = 0; i < count; i++)
                {
                    HANDLE thread = CreateThread(nullptr, 0, BackgroundThread, this, 0, nullptr);
                    if (!thread) break;

                    SetThreadPriority(thread, THREAD_PRIORITY_BELOW_NORMAL);
                    CloseHandle(thread);
                    m_backgroundThreads++;
                }
            }

            if (m_backgroundThreads)
            {
                (isLater ? m_laterJobs : m_jobs).push_back(std::move(job));
                m_jobReady.notify_one();
                return;
            }
        }

        job();
    }

    DWORD WINAPI Core::BackgroundThread(LPVOID parameter)
    {
        Core* core = static_cast<Core*>(parameter);
        for (;;)
        {
            std::function<void()> job;
            {
                std::unique_lock<std::mutex> lock(core->m_jobMutex);
                core->m_jobReady.wait(lock, [core]() { return !core->m_jobs.empty() || !core->m_laterJobs.empty(); });
                std::deque<std::function<void()>>& jobs = core->m_jobs.empty() ? core->m_laterJobs : core->m_jobs;
                job = std::move(jobs.front());
                jobs.pop_front();
            }

            job();
        }
    }

    UINT Core::RegisterShaderBlob(ID3DBlob* blob)
    {
        if (!blob) return 0;

        UINT64 hash = HashBytes(blob->GetBufferPointer(), blob->GetBufferSize());
        auto it = m_shaderIds.find(hash);
        if (it != m_shaderIds.end())
        {
            blob->Release();
            return it->second;
        }

        UINT id = (UINT)m_shaderBlobs.size();
        m_shaderBlobs.push_back(blob);
        m_shaderHashes.push_back(hash);
        m_shaderIds[hash] = id;
        return id;
    }

    // Keyed by the hash of the game's bytecode and the variant key, 0 is a variant that doesn't translate
    bool Core::FindVariant(UINT64 shader, UINT64 key, UINT& id, std::shared_ptr<PendingShader>& pending) const
    {
        auto it = m_variants.find({ shader, key });
        if (it == m_variants.end()) return false;

        id = it->second.id;
        pending = it->second.pending;
        return true;
    }

    void Core::KeepVariant(UINT64 shader, UINT64 key, UINT id, std::shared_ptr<PendingShader> pending)
    {
        m_variants[{ shader, key }] = { id, std::move(pending) };
    }

    void Core::ForgetVariant(UINT64 shader, UINT64 key, const PendingShader& pending)
    {
        auto it = m_variants.find({ shader, key });
        if (it != m_variants.end() && it->second.pending.get() == &pending)
        {
            m_variants.erase(it);
        }
    }

    UINT Core::RegisterInputLayout(const std::vector<D3D12_INPUT_ELEMENT_DESC>& elements, const std::vector<std::string>& names, const std::string& key)
    {
        auto it = m_inputLayoutIds.find(key);
        if (it != m_inputLayoutIds.end()) return it->second;

        auto layout = std::make_unique<InputLayout>();
        layout->names = names;
        layout->elements = elements;
        for (size_t i = 0; i < layout->elements.size(); i++)
        {
            layout->elements[i].SemanticName = layout->names[i].c_str();
        }

        UINT id = (UINT)m_inputLayouts.size();
        m_inputLayouts.push_back(std::move(layout));
        m_layoutKeys.push_back(key);
        m_inputLayoutIds[key] = id;
        return id;
    }

    // Layout keys list the elements as "SEMANTICindex:format:slot:offset;"
    UINT Core::RegisterLayoutFromKey(const std::string& key)
    {
        if (key.empty()) return 0;

        std::vector<D3D12_INPUT_ELEMENT_DESC> elements;
        std::vector<std::string> names;
        for (size_t position = 0; position < key.size();)
        {
            size_t end = key.find(';', position);
            if (end == std::string::npos) return 0;

            std::string part = key.substr(position, end - position);
            size_t digits = part.find_first_of("0123456789");
            unsigned index, format, slot, offset;
            if (digits == std::string::npos || sscanf_s(part.c_str() + digits, "%u:%u:%u:%u", &index, &format, &slot, &offset) != 4) return 0;

            D3D12_INPUT_ELEMENT_DESC element = {};
            element.SemanticIndex = index;
            element.Format = (DXGI_FORMAT)format;
            element.InputSlot = slot;
            element.AlignedByteOffset = offset;
            element.InputSlotClass = D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA;
            elements.push_back(element);
            names.push_back(part.substr(0, digits));
            position = end + 1;
        }

        return RegisterInputLayout(elements, names, key);
    }

    static D3D12_BLEND AlphaBlendFactor(UINT8 blend)
    {
        // Color factors aren't allowed for the alpha channel
        switch (blend)
        {
            case D3D12_BLEND_SRC_COLOR: return D3D12_BLEND_SRC_ALPHA;
            case D3D12_BLEND_INV_SRC_COLOR: return D3D12_BLEND_INV_SRC_ALPHA;
            case D3D12_BLEND_DEST_COLOR: return D3D12_BLEND_DEST_ALPHA;
            case D3D12_BLEND_INV_DEST_COLOR: return D3D12_BLEND_INV_DEST_ALPHA;
        }

        return (D3D12_BLEND)blend;
    }

    // The plain description has no depth bounds test, a pipeline with it is described as a stream of parts
    template <D3D12_PIPELINE_STATE_SUBOBJECT_TYPE Type, typename T>
    struct alignas(void*) PipelineStreamPart
    {
        D3D12_PIPELINE_STATE_SUBOBJECT_TYPE type = Type;
        T value;
    };

    struct DepthBoundsPipelineStream
    {
        PipelineStreamPart<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_ROOT_SIGNATURE, ID3D12RootSignature*> rootSignature;
        PipelineStreamPart<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_VS, D3D12_SHADER_BYTECODE> vs;
        PipelineStreamPart<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_PS, D3D12_SHADER_BYTECODE> ps;
        PipelineStreamPart<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_BLEND, D3D12_BLEND_DESC> blend;
        PipelineStreamPart<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_SAMPLE_MASK, UINT> sampleMask;
        PipelineStreamPart<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_RASTERIZER, D3D12_RASTERIZER_DESC> rasterizer;
        PipelineStreamPart<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_DEPTH_STENCIL1, D3D12_DEPTH_STENCIL_DESC1> depthStencil;
        PipelineStreamPart<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_INPUT_LAYOUT, D3D12_INPUT_LAYOUT_DESC> inputLayout;
        PipelineStreamPart<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_PRIMITIVE_TOPOLOGY, D3D12_PRIMITIVE_TOPOLOGY_TYPE> topology;
        PipelineStreamPart<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_RENDER_TARGET_FORMATS, D3D12_RT_FORMAT_ARRAY> targets;
        PipelineStreamPart<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_DEPTH_STENCIL_FORMAT, DXGI_FORMAT> depthFormat;
        PipelineStreamPart<D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_SAMPLE_DESC, DXGI_SAMPLE_DESC> sample;
    };

    static void FillDepthBoundsStream(DepthBoundsPipelineStream& stream, const D3D12_GRAPHICS_PIPELINE_STATE_DESC& desc)
    {
        const D3D12_DEPTH_STENCIL_DESC& depth = desc.DepthStencilState;
        stream.rootSignature.value = desc.pRootSignature;
        stream.vs.value = desc.VS;
        stream.ps.value = desc.PS;
        stream.blend.value = desc.BlendState;
        stream.sampleMask.value = desc.SampleMask;
        stream.rasterizer.value = desc.RasterizerState;
        stream.depthStencil.value = { depth.DepthEnable, depth.DepthWriteMask, depth.DepthFunc, depth.StencilEnable, depth.StencilReadMask, depth.StencilWriteMask, depth.FrontFace, depth.BackFace, TRUE };
        stream.inputLayout.value = desc.InputLayout;
        stream.topology.value = desc.PrimitiveTopologyType;
        stream.targets.value.NumRenderTargets = desc.NumRenderTargets;
        memcpy(stream.targets.value.RTFormats, desc.RTVFormats, sizeof(desc.RTVFormats));
        stream.depthFormat.value = desc.DSVFormat;
        stream.sample.value = desc.SampleDesc;
    }

    // Called from the preparing threads too, it only uses what it is given
    ID3D12PipelineState* Core::BuildPipeline(const PipelineKey& key, ID3DBlob* vs, ID3DBlob* ps, const InputLayout* layout, UINT64 name, HRESULT& result)
    {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC desc = {};
        desc.pRootSignature = rootSignature;
        desc.VS = { vs->GetBufferPointer(), vs->GetBufferSize() };
        desc.PS = { ps->GetBufferPointer(), ps->GetBufferSize() };

        desc.BlendState.IndependentBlendEnable = TRUE;
        for (UINT i = 0; i < MaxRenderTargets; i++)
        {
            D3D12_RENDER_TARGET_BLEND_DESC& rt = desc.BlendState.RenderTarget[i];
            rt.BlendEnable = key.blendEnable ? TRUE : FALSE;
            rt.SrcBlend = (D3D12_BLEND)key.srcBlend;
            rt.DestBlend = (D3D12_BLEND)key.destBlend;
            rt.BlendOp = (D3D12_BLEND_OP)key.blendOp;
            rt.SrcBlendAlpha = AlphaBlendFactor(key.srcBlendAlpha);
            rt.DestBlendAlpha = AlphaBlendFactor(key.destBlendAlpha);
            rt.BlendOpAlpha = (D3D12_BLEND_OP)key.blendOpAlpha;
            rt.LogicOp = D3D12_LOGIC_OP_NOOP;
            rt.RenderTargetWriteMask = key.writeMask[i];
        }

        desc.SampleMask = 0xFFFFFFFF;

        desc.RasterizerState.FillMode = (D3D12_FILL_MODE)key.fillMode;
        desc.RasterizerState.CullMode = (D3D12_CULL_MODE)key.cullMode;
        desc.RasterizerState.FrontCounterClockwise = FALSE;
        desc.RasterizerState.DepthBias = key.depthBias;
        desc.RasterizerState.SlopeScaledDepthBias = key.slopeScaledDepthBias;
        desc.RasterizerState.DepthClipEnable = TRUE;
        desc.RasterizerState.MultisampleEnable = key.sampleCount > 1;

        desc.DepthStencilState.DepthEnable = key.depthEnable;
        desc.DepthStencilState.DepthWriteMask = key.depthWrite ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO;
        desc.DepthStencilState.DepthFunc = (D3D12_COMPARISON_FUNC)key.depthFunc;
        desc.DepthStencilState.StencilEnable = key.stencilEnable;
        desc.DepthStencilState.StencilReadMask = key.stencilReadMask;
        desc.DepthStencilState.StencilWriteMask = key.stencilWriteMask;
        desc.DepthStencilState.FrontFace = { (D3D12_STENCIL_OP)key.stencilFail, (D3D12_STENCIL_OP)key.stencilDepthFail, (D3D12_STENCIL_OP)key.stencilPass, (D3D12_COMPARISON_FUNC)key.stencilFunc };
        if (key.twoSided)
        {
            desc.DepthStencilState.BackFace = { (D3D12_STENCIL_OP)key.ccwFail, (D3D12_STENCIL_OP)key.ccwDepthFail, (D3D12_STENCIL_OP)key.ccwPass, (D3D12_COMPARISON_FUNC)key.ccwFunc };
        }
        else
        {
            desc.DepthStencilState.BackFace = desc.DepthStencilState.FrontFace;
        }

        if (layout)
        {
            desc.InputLayout.pInputElementDescs = layout->elements.data();
            desc.InputLayout.NumElements = (UINT)layout->elements.size();
        }

        desc.PrimitiveTopologyType = (D3D12_PRIMITIVE_TOPOLOGY_TYPE)key.topologyType;
        desc.NumRenderTargets = std::min<UINT>(key.renderTargetCount, MaxRenderTargets);
        for (UINT i = 0; i < desc.NumRenderTargets; i++)
        {
            desc.RTVFormats[i] = (DXGI_FORMAT)key.renderTargetFormats[i];
        }

        desc.DSVFormat = (DXGI_FORMAT)key.depthFormat;
        desc.SampleDesc.Count = std::max<UINT>(1, key.sampleCount);

        bool isStream = key.depthBounds && m_device2;
        DepthBoundsPipelineStream stream = {};
        D3D12_PIPELINE_STATE_STREAM_DESC streamDesc = { sizeof(stream), &stream };
        if (isStream)
        {
            FillDepthBoundsStream(stream, desc);
        }

        wchar_t libraryName[24];
        swprintf_s(libraryName, L"%016llX", (unsigned long long)name);
        ID3D12PipelineState* pipeline = nullptr;
        bool isFromLibrary = false;
        if (m_pipelineLibrary && m_libraryNames.count(name) && (!isStream || m_pipelineLibrary1))
        {
            std::lock_guard<std::mutex> lock(m_libraryMutex);
            HRESULT hr = isStream ? m_pipelineLibrary1->LoadPipeline(libraryName, &streamDesc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&pipeline)) : m_pipelineLibrary->LoadGraphicsPipeline(libraryName, &desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&pipeline));
            isFromLibrary = SUCCEEDED(hr);
        }

        if (isFromLibrary) return pipeline;

        HRESULT hr = isStream ? m_device2->CreatePipelineState(&streamDesc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&pipeline)) : device->CreateGraphicsPipelineState(&desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&pipeline));
        if (FAILED(hr))
        {
            if (hr != result)
            {
                LogFailure(hr, isStream ? "CreatePipelineState" : "CreateGraphicsPipelineState", "GetPipeline");
                Log("  vs %u ps %u layout %u topology %u rts %u fmt %u ds %u samples %u depth bounds %u", key.vsId, key.psId, key.layoutId, key.topologyType, key.renderTargetCount, key.renderTargetFormats[0], key.depthFormat, key.sampleCount, key.depthBounds);
            }

            result = hr;
            return nullptr;
        }

        if (m_pipelineLibrary)
        {
            std::lock_guard<std::mutex> lock(m_libraryMutex);
            if (SUCCEEDED(m_pipelineLibrary->StorePipeline(libraryName, pipeline)))
            {
                m_hasLibraryChanged = true;
            }
        }

        return pipeline;
    }

    // The name stays the same between sessions, it hashes the bytecode and the layout instead of their ids
    UINT64 Core::PipelineName(const PipelineKey& key)
    {
        struct
        {
            UINT64 vs, ps, layout;
            PipelineKey key;
        } stable;
        memset(&stable, 0, sizeof(stable));
        stable.vs = m_shaderHashes[key.vsId];
        stable.ps = m_shaderHashes[key.psId];
        stable.layout = HashBytes(m_layoutKeys[key.layoutId].data(), m_layoutKeys[key.layoutId].size());
        stable.key = key;
        stable.key.vsId = stable.key.psId = stable.key.layoutId = 0;
        return HashBytes(&stable, sizeof(stable));
    }

    ID3D12PipelineState* Core::GetPipeline(const PipelineKey& key)
    {
        HRESULT hr = S_OK;
        {
            // A removed device ends the wait, its message box can block the thread building the pipeline
            std::unique_lock<std::mutex> lock(m_pipelineMutex);
            while (m_buildingPipelines.count(key) && !isDeviceRemoved)
            {
                m_pipelineBuilt.wait_for(lock, std::chrono::milliseconds(100));
            }

            auto it = m_pipelines.find(key);
            if (it != m_pipelines.end()) return it->second;

            auto failed = m_failedPipelines.find(key);
            if (failed != m_failedPipelines.end())
            {
                if (m_nextFence < failed->second.retryFence) return nullptr;

                hr = failed->second.result;
            }

            m_buildingPipelines.insert(key);
        }

        ID3DBlob* vs = GetShaderBlob(key.vsId);
        ID3DBlob* ps = GetShaderBlob(key.psId);
        const InputLayout* layout = key.layoutId && key.layoutId < m_inputLayouts.size() ? m_inputLayouts[key.layoutId].get() : nullptr;

        ID3D12PipelineState* pipeline = nullptr;
        if (vs && ps)
        {
            pipeline = BuildPipeline(key, vs, ps, layout, PipelineName(key), hr);
        }

        {
            std::lock_guard<std::mutex> lock(m_pipelineMutex);
            m_buildingPipelines.erase(key);

            // A pipeline the runtime rejects stays failed, one out of memory is tried again a few times first
            if (!pipeline && vs && ps && hr != E_INVALIDARG && !isDeviceRemoved && !m_pipelines.count(key))
            {
                FailedPipeline& failed = m_failedPipelines[key];
                if (failed.attempts < MaxPipelineRetries)
                {
                    failed.retryFence = m_nextFence + (1ull << failed.attempts);
                    failed.attempts++;
                    failed.result = hr;
                    return nullptr;
                }
            }

            m_failedPipelines.erase(key);
            auto result = m_pipelines.emplace(key, pipeline);
            if (!result.second)
            {
                if (pipeline) pipeline->Release();
                pipeline = result.first->second;
            }
        }

        if (pipeline)
        {
            RecordPipeline(key);
        }

        return pipeline;
    }

    // ========================
    // Pipeline Cache
    // ========================

    void Core::RecordPipeline(const PipelineKey& key)
    {
        if (!m_pipelineFile) return;

        UINT64 name = PipelineName(key);
        if (!m_recordedPipelines.emplace(name, key).second) return;

        auto recordShader = [this](UINT id)
        {
            UINT64 hash = m_shaderHashes[id];
            if (!m_recordedShaders.insert(hash).second) return;

            uint8_t tag = 1;
            uint32_t size = (uint32_t)m_shaderBlobs[id]->GetBufferSize();
            fwrite(&tag, sizeof(tag), 1, m_pipelineFile);
            fwrite(&hash, sizeof(hash), 1, m_pipelineFile);
            fwrite(&size, sizeof(size), 1, m_pipelineFile);
            fwrite(m_shaderBlobs[id]->GetBufferPointer(), size, 1, m_pipelineFile);
        };

        recordShader(key.vsId);
        recordShader(key.psId);

        const std::string& layoutKey = m_layoutKeys[key.layoutId];
        UINT64 layoutHash = HashBytes(layoutKey.data(), layoutKey.size());
        if (m_recordedLayouts.insert(layoutHash).second)
        {
            uint8_t tag = 2;
            uint32_t length = (uint32_t)layoutKey.size();
            fwrite(&tag, sizeof(tag), 1, m_pipelineFile);
            fwrite(&layoutHash, sizeof(layoutHash), 1, m_pipelineFile);
            fwrite(&length, sizeof(length), 1, m_pipelineFile);
            fwrite(layoutKey.data(), length, 1, m_pipelineFile);
        }

        PipelineKey stable = key;
        stable.vsId = stable.psId = stable.layoutId = 0;
        uint8_t tag = 3;
        fwrite(&tag, sizeof(tag), 1, m_pipelineFile);
        fwrite(&m_shaderHashes[key.vsId], sizeof(UINT64), 1, m_pipelineFile);
        fwrite(&m_shaderHashes[key.psId], sizeof(UINT64), 1, m_pipelineFile);
        fwrite(&layoutHash, sizeof(layoutHash), 1, m_pipelineFile);
        fwrite(&stable, sizeof(stable), 1, m_pipelineFile);
        fflush(m_pipelineFile);
    }

    // The library holds pipelines compiled by the driver, they only load on the same driver and GPU
    void Core::LoadPipelineLibrary(bool isUsable)
    {
        ID3D12Device1* device1 = nullptr;
        if (SUCCEEDED(device->QueryInterface(__uuidof(ID3D12Device1), reinterpret_cast<void**>(&device1))))
        {
            FILE* file = isUsable ? OpenFile(FolderPath(L"PipelineLibrary.bin"), L"rb") : nullptr;
            if (file)
            {
                fseek(file, 0, SEEK_END);
                long size = ftell(file);
                fseek(file, 0, SEEK_SET);
                if (size > 0 && size < 256 * 1024 * 1024)
                {
                    m_libraryData.resize(size);
                    if (fread(m_libraryData.data(), size, 1, file) != 1)
                    {
                        m_libraryData.clear();
                    }
                }

                fclose(file);
            }

            HRESULT hr = E_FAIL;
            if (!m_libraryData.empty())
            {
                hr = device1->CreatePipelineLibrary(m_libraryData.data(), m_libraryData.size(), __uuidof(ID3D12PipelineLibrary), reinterpret_cast<void**>(&m_pipelineLibrary));
                if (FAILED(hr))
                {
                    Log("Pipeline library not loaded (0x%08X), the driver or the GPU changed", (unsigned)hr);
                }
            }

            if (FAILED(hr))
            {
                std::vector<uint8_t>().swap(m_libraryData);
                hr = device1->CreatePipelineLibrary(nullptr, 0, __uuidof(ID3D12PipelineLibrary), reinterpret_cast<void**>(&m_pipelineLibrary));
                if (FAILED(hr))
                {
                    Log("Pipeline libraries not supported (0x%08X)", (unsigned)hr);
                    m_pipelineLibrary = nullptr;
                }
            }

            if (m_pipelineLibrary && isDepthBoundsSupported)
            {
                m_pipelineLibrary->QueryInterface(__uuidof(ID3D12PipelineLibrary1), reinterpret_cast<void**>(&m_pipelineLibrary1));
            }

            device1->Release();
        }
    }

    void Core::LoadPipelineCache()
    {
        if (s_folder.empty()) return;

        std::wstring path = FolderPath(L"Pipelines.bin");
        FILE* file = OpenFile(path, L"rb");
        bool isValid = false, isComplete = false;
        std::unordered_map<UINT64, UINT> layoutIds = { { HashBytes("", 0), 0u } };

        uint32_t header[6] = { PipelineCacheMagic, PipelineCacheVersion, sizeof(PipelineKey) };
        GetCompilerIdentity(compilerModule, header + 3);
        if (file)
        {
            fseek(file, 0, SEEK_END);
            bool isSmall = ftell(file) < 32 * 1024 * 1024;
            fseek(file, 0, SEEK_SET);

            uint32_t stored[6] = {};
            isValid = isSmall && fread(stored, sizeof(stored), 1, file) == 1 && memcmp(stored, header, sizeof(header)) == 0;
            while (isValid)
            {
                uint8_t tag;
                if (fread(&tag, sizeof(tag), 1, file) != 1)
                {
                    isComplete = true;
                    break;
                }

                UINT64 hash;
                uint32_t size;
                if (tag == 1)
                {
                    ID3DBlob* blob = nullptr;
                    if (fread(&hash, sizeof(hash), 1, file) != 1 || fread(&size, sizeof(size), 1, file) != 1 || size == 0 || size > 0x100000) break;
                    if (!pD3DCreateBlob || FAILED(pD3DCreateBlob(size, &blob))) break;
                    if (fread(blob->GetBufferPointer(), size, 1, file) != 1 || HashBytes(blob->GetBufferPointer(), size) != hash)
                    {
                        blob->Release();
                        break;
                    }

                    RegisterShaderBlob(blob);
                    m_recordedShaders.insert(hash);
                }
                else if (tag == 2)
                {
                    if (fread(&hash, sizeof(hash), 1, file) != 1 || fread(&size, sizeof(size), 1, file) != 1 || size > 4096) break;

                    std::string key(size, '\0');
                    if ((size && fread(&key[0], size, 1, file) != 1) || HashBytes(key.data(), size) != hash) break;

                    layoutIds[hash] = RegisterLayoutFromKey(key);
                    m_recordedLayouts.insert(hash);
                }
                else if (tag == 3)
                {
                    UINT64 hashes[3];
                    PipelineKey key;
                    if (fread(hashes, sizeof(hashes), 1, file) != 1 || fread(&key, sizeof(key), 1, file) != 1) break;

                    if (key.renderTargetCount == 0 || key.renderTargetCount > MaxRenderTargets || key.sampleCount == 0 || key.sampleCount > D3D12_MAX_MULTISAMPLE_SAMPLE_COUNT ||
                        key.topologyType < D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT || key.topologyType > D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE || key.depthBounds > 1)
                    {
                        break;
                    }

                    if (key.depthBounds && !isDepthBoundsSupported) continue;

                    auto vs = m_shaderIds.find(hashes[0]);
                    auto ps = m_shaderIds.find(hashes[1]);
                    auto layout = layoutIds.find(hashes[2]);
                    if (vs == m_shaderIds.end() || ps == m_shaderIds.end() || layout == layoutIds.end()) continue;

                    key.vsId = vs->second;
                    key.psId = ps->second;
                    key.layoutId = layout->second;
                    UINT64 name = PipelineName(key);
                    if (!m_recordedPipelines.emplace(name, key).second) continue;

                    const InputLayout* inputLayout = key.layoutId ? m_inputLayouts[key.layoutId].get() : nullptr;
                    m_prepared.push_back({ key, GetShaderBlob(key.vsId), GetShaderBlob(key.psId), inputLayout, name });
                    m_libraryNames.insert(name);
                }
                else
                {
                    break;
                }
            }

            fclose(file);
        }

        LoadPipelineLibrary(isValid);
        if (m_libraryData.empty())
        {
            m_libraryNames.clear();
        }

        if (isValid && isComplete)
        {
            m_pipelineFile = OpenFile(path, L"ab");
        }
        else
        {
            m_pipelineFile = OpenFile(path, L"wb");
            if (m_pipelineFile)
            {
                fwrite(header, sizeof(header), 1, m_pipelineFile);
                m_recordedShaders.clear();
                m_recordedLayouts.clear();
                m_recordedPipelines.clear();
                for (const PreparedPipeline& prepared : m_prepared)
                {
                    RecordPipeline(prepared.key);
                }
            }
        }
    }

    DWORD WINAPI Core::PreparePipelines(LPVOID parameter)
    {
        Core* core = static_cast<Core*>(parameter);
        for (size_t i = core->m_nextPrepared++; i < core->m_prepared.size(); i = core->m_nextPrepared++)
        {
            core->PreparePipeline(core->m_prepared[i]);
        }

        return 0;
    }

    void Core::PreparePipeline(const PreparedPipeline& prepared)
    {
        if (isDeviceRemoved) return;

        {
            std::lock_guard<std::mutex> lock(m_pipelineMutex);
            if (m_pipelines.count(prepared.key) || !m_buildingPipelines.insert(prepared.key).second) return;
        }

        HRESULT result = S_OK;
        ID3D12PipelineState* pipeline = BuildPipeline(prepared.key, prepared.vs, prepared.ps, prepared.layout, prepared.name, result);

        std::lock_guard<std::mutex> lock(m_pipelineMutex);
        m_buildingPipelines.erase(prepared.key);
        m_pipelineBuilt.notify_all();
        if (pipeline && !m_pipelines.emplace(prepared.key, pipeline).second) pipeline->Release();
    }

    // A pipeline only fits targets with its own number of samples
    void Core::PrepareSampleCount(UINT samples, DXGI_FORMAT depthFormat)
    {
        std::vector<PipelineKey> keys;
        for (const auto& [name, recordedKey] : m_recordedPipelines)
        {
            UINT8 format = recordedKey.renderTargetFormats[0];
            if ((format != DXGI_FORMAT_B8G8R8A8_UNORM && format != DXGI_FORMAT_B8G8R8A8_UNORM_SRGB) || (recordedKey.depthFormat && recordedKey.depthFormat != depthFormat)) continue;

            PipelineKey key = recordedKey;
            key.sampleCount = (UINT8)samples;
            if (!m_recordedPipelines.count(PipelineName(key)))
            {
                keys.push_back(key);
            }
        }

        for (const PipelineKey& key : keys)
        {
            RecordPipeline(key);

            const InputLayout* layout = key.layoutId ? m_inputLayouts[key.layoutId].get() : nullptr;
            PreparedPipeline prepared = { key, GetShaderBlob(key.vsId), GetShaderBlob(key.psId), layout, PipelineName(key) };
            RunInBackground([this, prepared]() { PreparePipeline(prepared); }, true);
        }
    }

    void Core::SavePipelineCache()
    {
        std::lock_guard<std::mutex> lock(m_libraryMutex);
        if (!m_pipelineLibrary || !m_hasLibraryChanged || s_folder.empty()) return;

        SIZE_T size = m_pipelineLibrary->GetSerializedSize();
        std::vector<uint8_t> data(size);
        HRESULT hr = m_pipelineLibrary->Serialize(data.data(), size);
        if (FAILED(hr))
        {
            LogFailure(hr, "ID3D12PipelineLibrary::Serialize", "SavePipelineCache");
            return;
        }

        std::wstring path = FolderPath(L"PipelineLibrary.bin");
        std::wstring temporary = path + L".tmp";
        FILE* file = OpenFile(temporary, L"wb");
        if (!file) return;

        bool isWritten = fwrite(data.data(), size, 1, file) == 1;
        fclose(file);
        if (isWritten && MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
        {
            m_hasLibraryChanged = false;
        }
    }

    void Core::HandleDeviceRemoved(const char* site)
    {
        if (isDeviceRemoved.exchange(true)) return;

        HRESULT reason = device ? device->GetDeviceRemovedReason() : E_FAIL;
        Log("DEVICE REMOVED at %s, reason 0x%08X", site, (unsigned)reason);

        ID3D12DeviceRemovedExtendedData* dred = nullptr;
        if (device && SUCCEEDED(device->QueryInterface(__uuidof(ID3D12DeviceRemovedExtendedData), reinterpret_cast<void**>(&dred))) && dred)
        {
            D3D12_DRED_AUTO_BREADCRUMBS_OUTPUT breadcrumbs = {};
            if (SUCCEEDED(dred->GetAutoBreadcrumbsOutput(&breadcrumbs)))
            {
                for (const D3D12_AUTO_BREADCRUMB_NODE* node = breadcrumbs.pHeadAutoBreadcrumbNode; node; node = node->pNext)
                {
                    UINT completed = node->pLastBreadcrumbValue ? *node->pLastBreadcrumbValue : 0;
                    Log("  DRED list %p: %u of %u operations completed", (void*)node->pCommandList, completed, node->BreadcrumbCount);
                    if (completed < node->BreadcrumbCount && node->pCommandHistory)
                    {
                        Log("  DRED first incomplete operation: %u", (unsigned)node->pCommandHistory[completed]);
                    }
                }
            }

            D3D12_DRED_PAGE_FAULT_OUTPUT fault = {};
            if (SUCCEEDED(dred->GetPageFaultAllocationOutput(&fault)))
            {
                Log("  DRED page fault at GPU VA 0x%llX", (unsigned long long)fault.PageFaultVA);
            }

            dred->Release();
        }

        if (!isReady) return;

        // D3D9 recovers with a Reset, DX12 mode can't since even managed textures only exist on the GPU
        char text[128];
        snprintf(text, sizeof(text), "the GPU stopped responding (device removed, 0x%08X)", (unsigned)reason);
        FailSession(text, false);
    }
}
