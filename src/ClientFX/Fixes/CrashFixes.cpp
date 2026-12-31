#pragma once

#include "../../Globals.cpp"
#include "FixTranslucentRendering.cpp"
#include "../../Core/EngineInterface.cpp"

void(__thiscall* BaseFXSetParent)(int, int, int, int, int) = nullptr;
void(__thiscall* BaseFXClearParentInformation)(int) = nullptr;

// Same layout as 'LTObjRef', the engine calls it while the object still exists
struct ParentObjectRef
{
    virtual ~ParentObjectRef() {}
    virtual void OnObjDelete();
    virtual void SetReceiver(int) {}
    virtual int GetReceiver() { return 0; }

    DWORD prev = (DWORD)&prev;
    DWORD next = (DWORD)&prev;
    DWORD hObject = 0;
    int effect = 0;
};

static std::unordered_map<int, ParentObjectRef> parentObjectRefs;

// ===========================
// CrashFixes
// ===========================

// 'CClientFXInstance::OnLinkBroken' only releases effects bound to its own parent, not to an attachment
void ParentObjectRef::OnObjDelete()
{
    DWORD& state = *(DWORD*)(effect + 0x18);

    // FS_ACTIVE, FS_SHUTTINGDOWN
    if (state & 0x2)
    {
        state |= 0x4;
    }

    // ReleaseTargetObject, lightning without a target uses its parent
    EngineInterface::CallOffset<void>(effect, 0x1C, hObject);

    // Stays at 'm_tParentTransform', this also deletes the reference
    BaseFXSetParent(effect, 0, -1, -1, effect + 0x24);
}

static void __fastcall BaseFXSetParent_Hook(int thisPtr, int, int hParent, int hNodeAttach, int hSocketAttach, int tTransform)
{
    BaseFXSetParent(thisPtr, hParent, hNodeAttach, hSocketAttach, tTransform);

    // 'm_hParentObject', can be an attachment of 'hParent'
    DWORD hParentObject = *(DWORD*)(thisPtr + 0x5C);
    if (hParentObject == 0)
        return;

    ParentObjectRef& ref = parentObjectRefs[thisPtr];
    ref.hObject = hParentObject;
    ref.effect = thisPtr;
    EngineInterface::CallGame<int>(*(DWORD*)pLTClientFXAddr, EngineInterface::Slot::LinkObjRef, hParentObject, &ref);
}

// Called before a new parent is set and by the destructor
static void __fastcall BaseFXClearParentInformation_Hook(int thisPtr, int)
{
    auto it = parentObjectRefs.find(thisPtr);
    if (it != parentObjectRefs.end())
    {
        *(DWORD*)(it->second.prev + 0x4) = it->second.next;
        *(DWORD*)it->second.next = it->second.prev;
        parentObjectRefs.erase(it);
    }

    BaseFXClearParentInformation(thisPtr);
}

static void ApplyCrashFixesClientFXPatch()
{
    if (!CrashFixes) return;

    DWORD addr_BaseFXSetParent = ScanModuleSignature(g_State.GameClientFX, "8B F1 E8 ?? ?? ?? ?? 8B 44 24 ?? 89 46 5C 8B 44 24 ?? 8B 08", "BaseFXSetParent", 1);
    DWORD addr_BaseFXClearParentInformation = ScanModuleSignature(g_State.GameClientFX, "56 8B F1 8B 46 60 57 33 FF 3B C7 74 19 8B 0D", "BaseFXClearParentInformation");

    if (addr_BaseFXSetParent == 0 ||
        addr_BaseFXClearParentInformation == 0)
        return;

    pLTClientFXAddr = MemoryHelper::ReadMemory<DWORD>(addr_BaseFXClearParentInformation + 0xF);
    HookHelper::ApplyHookReplaceable((void*)addr_BaseFXClearParentInformation, &BaseFXClearParentInformation_Hook, (LPVOID*)&BaseFXClearParentInformation);
    HookHelper::ApplyHookReplaceable((void*)addr_BaseFXSetParent, &BaseFXSetParent_Hook, (LPVOID*)&BaseFXSetParent);
}
