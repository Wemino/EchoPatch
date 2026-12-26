#pragma once

#include "../../Globals.cpp"
#include "../../Addresses.cpp"
#include "../../Core/EngineInterface.cpp"

void(__cdecl* WriteSaveObjects)(DWORD, DWORD, DWORD, DWORD) = nullptr;

// =========================
// OptimizeSaveSpeed
// =========================

// Byte offsets in the virtual table of 'ILTOutStream'
static constexpr DWORD OutStream_Write = 0x4;
static constexpr DWORD OutStream_HasErrorOccurred = 0xC;
static constexpr DWORD OutStream_SeekTo = 0x14;
static constexpr DWORD OutStream_GetPos = 0x18;

// Same virtual functions as 'ILTOutStream', writes to memory
struct SaveStream
{
    DWORD file = 0;
    std::vector<uint8_t> buffer{};
    size_t position = 0;
    bool isDirect = false;

    virtual void Release() {}

    virtual int Write(const void* source, uint32_t size)
    {
        if (size == 0)
            return 0;

        if (!isDirect && size > buffer.capacity() - position)
        {
            Flush();
        }

        if (isDirect)
            return EngineInterface::CallOffset<int>(file, OutStream_Write, source, size);

        if (position + size > buffer.size())
        {
            buffer.resize(position + size);
        }

        memcpy(buffer.data() + position, source, size);
        position += size;
        return 0;
    }

    virtual int WriteString(const char* text)
    {
        uint16_t length = text ? (uint16_t)strlen(text) : 0;
        Write(&length, sizeof(length));
        return Write(text, length);
    }

    virtual bool HasErrorOccurred() { return EngineInterface::CallOffset<bool>(file, OutStream_HasErrorOccurred); }

    virtual bool CanSeek() { return true; }

    virtual int SeekTo(uint64_t offset)
    {
        if (!isDirect && offset > buffer.capacity())
        {
            Flush();
        }

        if (isDirect)
            return EngineInterface::CallOffset<int>(file, OutStream_SeekTo, offset);

        position = (size_t)offset;
        return 0;
    }

    virtual uint64_t GetPos()
    {
        return isDirect ? EngineInterface::CallOffset<uint64_t>(file, OutStream_GetPos) : position;
    }

    void Flush()
    {
        if (isDirect) return;

        isDirect = true;
        EngineInterface::CallOffset<int>(file, OutStream_Write, (const void*)buffer.data(), (uint32_t)buffer.size());
        EngineInterface::CallOffset<int>(file, OutStream_SeekTo, (uint64_t)position);
    }
};

static SaveStream saveStream{};

static void __cdecl WriteSaveObjects_Hook(DWORD file, DWORD objects, DWORD param, DWORD flags)
{
    saveStream.file = file;
    saveStream.buffer.clear();
    saveStream.position = 0;
    saveStream.isDirect = false;

    WriteSaveObjects((DWORD)&saveStream, objects, param, flags);
    saveStream.Flush();
}

static void ApplyOptimizeSaveSpeed()
{
    if (!OptimizeSaveSpeed || g_State.CurrentFEARGame == FEARMP) return;

    saveStream.buffer.reserve(6 * 1024 * 1024);

    DWORD addr_SaveObjects = GetAddress(Addr::SaveObjects);
    WriteSaveObjects = reinterpret_cast<decltype(WriteSaveObjects)>(MemoryHelper::ResolveRelativeAddress(addr_SaveObjects, 0x62));
    MemoryHelper::MakeCALL(addr_SaveObjects + 0x61, reinterpret_cast<uintptr_t>(&WriteSaveObjects_Hook));
}
