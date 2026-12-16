#include "GameCompat.hpp"

#include <RED4ext/CName.hpp>
#include <RED4ext/Detail/AddressHashes.hpp>
#include <RED4ext/Scripting/Functions.hpp>

#include <atomic>

namespace WA::GameCompat
{
namespace
{
namespace Hashes = RED4ext::Detail::AddressHashes;

constexpr uint32_t kFunctionCtor = 3595897725;
constexpr uint32_t kGlobalFunctionVtable = 3637513294;
constexpr uint32_t kNextFunctionIndex = 4107604748;
constexpr uint32_t kNativeGlobals = Hashes::OpcodeHandlers;
constexpr uint32_t kFirstGlobalIndex = 255;

struct Named
{
    uint32_t hash;
    const char* name;
};

constexpr Named kCommon[] = {
    {Hashes::CRTTISystem_Get, "CRTTISystem_Get"},
    {Hashes::Memory_Vault, "Memory_Vault"},
    {Hashes::Memory_Vault_Alloc, "Memory_Vault_Alloc"},
    {Hashes::Memory_Vault_AllocAligned, "Memory_Vault_AllocAligned"},
    {Hashes::Memory_Vault_Realloc, "Memory_Vault_Realloc"},
    {Hashes::Memory_Vault_ReallocAligned, "Memory_Vault_ReallocAligned"},
    {Hashes::Memory_Vault_Unk1, "Memory_Vault_Unk1"},
    {Hashes::CNamePool_AddCstr, "CNamePool_AddCstr"},
    {Hashes::DynArray_Realloc, "DynArray_Realloc"},
    {Hashes::CString_ctor_str, "CString_ctor_str"},
    {Hashes::CString_dtor, "CString_dtor"},
    {Hashes::OpcodeHandlers, "OpcodeHandlers"},
};

constexpr Named kCurrent[] = {
    {kFunctionCtor, "CBaseFunction_ctor"},
    {kGlobalFunctionVtable, "CGlobalFunction_vtbl"},
    {kNextFunctionIndex, "NextFunctionIndex"},
    {kNativeGlobals, "NativeGlobals"},
};

struct Addresses
{
    uintptr_t legacyCtor = 0;
    uintptr_t functionCtor = 0;
    uintptr_t globalVtable = 0;
    uintptr_t nextIndex = 0;
    uintptr_t nativeGlobals = 0;
};

std::atomic<ResolveFn> s_resolve{nullptr};
Mode s_mode = Mode::Unsupported;
Addresses s_addresses;

template<size_t N>
void AppendMissing(const Named (&aList)[N], std::string& aOut)
{
    for (const auto& entry : aList)
    {
        if (Resolve(entry.hash))
            continue;
        if (!aOut.empty())
            aOut += ", ";
        aOut += entry.name;
    }
}
}

void SetResolver(ResolveFn aResolve)
{
    s_resolve = aResolve;
    s_mode = Mode::Unsupported;
    s_addresses = {};
}

uintptr_t Resolve(uint32_t aHash)
{
    const auto resolve = s_resolve.load();
    return resolve ? resolve(aHash) : 0;
}

Report Check()
{
    Report report;
    s_addresses = {};
    AppendMissing(kCommon, report.missing);

    Mode mode = Mode::Legacy;
    s_addresses.legacyCtor = Resolve(Hashes::CGlobalFunction_ctor);
    if (!s_addresses.legacyCtor)
    {
        mode = Mode::Current;
        AppendMissing(kCurrent, report.missing);
        s_addresses.functionCtor = Resolve(kFunctionCtor);
        s_addresses.globalVtable = Resolve(kGlobalFunctionVtable);
        s_addresses.nextIndex = Resolve(kNextFunctionIndex);
        s_addresses.nativeGlobals = Resolve(kNativeGlobals);
    }

    s_mode = report.missing.empty() ? mode : Mode::Unsupported;
    report.mode = s_mode;
    return report;
}

Mode GetMode()
{
    return s_mode;
}

const char* ModeName(Mode aMode)
{
    switch (aMode)
    {
    case Mode::Legacy:
        return "legacy";
    case Mode::Current:
        return "current";
    default:
        return "unsupported";
    }
}

RED4ext::CGlobalFunction* ConstructGlobal(void* aMemory, uint64_t aFullName, uint64_t aShortName, void* aHandler)
{
    auto* memory = static_cast<RED4ext::CGlobalFunction*>(aMemory);
    const RED4ext::CName fullName(aFullName);
    const RED4ext::CName shortName(aShortName);

    switch (s_mode)
    {
    case Mode::Legacy:
    {
        using Ctor = RED4ext::CGlobalFunction* (*)(RED4ext::CGlobalFunction*, RED4ext::CName, RED4ext::CName, void*);
        reinterpret_cast<Ctor>(s_addresses.legacyCtor)(memory, fullName, shortName, aHandler);
        return memory;
    }
    case Mode::Current:
    {
        using Ctor = RED4ext::CBaseFunction* (*)(RED4ext::CBaseFunction*, RED4ext::CName, RED4ext::CName,
                                                 RED4ext::CBaseFunction::Flags);
        reinterpret_cast<Ctor>(s_addresses.functionCtor)(memory, fullName, shortName,
                                                         {.isNative = true, .isStatic = true});
        *reinterpret_cast<uintptr_t*>(memory) = s_addresses.globalVtable;
        auto& nextIndex = *reinterpret_cast<uint32_t*>(s_addresses.nextIndex);
        const uint32_t index = kFirstGlobalIndex + nextIndex++;
        reinterpret_cast<void**>(s_addresses.nativeGlobals)[index] = aHandler;
        memory->regIndex = index;
        return memory;
    }
    default:
        return nullptr;
    }
}
}
