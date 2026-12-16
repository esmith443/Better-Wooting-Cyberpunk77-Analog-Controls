#include "Natives.hpp"

#include "Core.hpp"
#include "GameCompat.hpp"
#include "Log.hpp"
#include "Version.hpp"

#include <RED4ext/RED4ext.hpp>

#include <cstring>
#include <initializer_list>
#include <iterator>
#include <string>

namespace WA::Natives
{
namespace
{
void SetContext(RED4ext::IScriptable*, RED4ext::CStackFrame* aFrame, void*, int64_t)
{
    int32_t context = 0;
    RED4ext::GetParameter(aFrame, &context);
    aFrame->code++;
    Core::SetContext(context);
}

void SetOption(RED4ext::IScriptable*, RED4ext::CStackFrame* aFrame, void*, int64_t)
{
    RED4ext::CString name;
    float value = 0.f;
    RED4ext::GetParameter(aFrame, &name);
    RED4ext::GetParameter(aFrame, &value);
    aFrame->code++;
    Core::SetOption(name.c_str(), value);
}

void GetStatus(RED4ext::IScriptable*, RED4ext::CStackFrame* aFrame, RED4ext::CString* aOut, int64_t)
{
    aFrame->code++;
    if (aOut)
        *aOut = RED4ext::CString(Core::GetStatus().c_str());
}

void GetDeviceName(RED4ext::IScriptable*, RED4ext::CStackFrame* aFrame, RED4ext::CString* aOut, int64_t)
{
    aFrame->code++;
    if (aOut)
        *aOut = RED4ext::CString(Core::GetDeviceName().c_str());
}

void GetVersion(RED4ext::IScriptable*, RED4ext::CStackFrame* aFrame, RED4ext::CString* aOut, int64_t)
{
    aFrame->code++;
    if (aOut)
        *aOut = RED4ext::CString(WA_VERSION_STRING);
}

void IsActive(RED4ext::IScriptable*, RED4ext::CStackFrame* aFrame, bool* aOut, int64_t)
{
    aFrame->code++;
    if (aOut)
        *aOut = Core::IsActive();
}

void TakeAnnouncement(RED4ext::IScriptable*, RED4ext::CStackFrame* aFrame, RED4ext::CString* aOut, int64_t)
{
    aFrame->code++;
    if (aOut)
        *aOut = RED4ext::CString(Core::TakeAnnouncement().c_str());
}

void Log(RED4ext::IScriptable*, RED4ext::CStackFrame* aFrame, void*, int64_t)
{
    RED4ext::CString message;
    RED4ext::GetParameter(aFrame, &message);
    aFrame->code++;
    Core::ScriptLog(message.c_str());
}

void IsDebug(RED4ext::IScriptable*, RED4ext::CStackFrame* aFrame, bool* aOut, int64_t)
{
    aFrame->code++;
    if (aOut)
        *aOut = Core::IsDebug();
}

void TakeSnapshotRequest(RED4ext::IScriptable*, RED4ext::CStackFrame* aFrame, bool* aOut, int64_t)
{
    aFrame->code++;
    if (aOut)
        *aOut = Core::TakeSnapshotRequest();
}

void GetValue(RED4ext::IScriptable*, RED4ext::CStackFrame* aFrame, float* aOut, int64_t)
{
    int32_t index = 0;
    RED4ext::GetParameter(aFrame, &index);
    aFrame->code++;
    if (aOut)
        *aOut = Core::GetValue(index);
}

struct Param
{
    const char* type;
    const char* name;
};

template<typename Handler>
bool Add(RED4ext::CRTTISystem* aRtti, const char* aName, Handler aHandler, std::initializer_list<Param> aParams,
         const char* aReturnType = nullptr)
{
    RED4ext::Memory::RTTIFunctionAllocator allocator;
    auto memory = allocator.Alloc<RED4ext::CGlobalFunction>();
    if (!memory)
    {
        WA_LOG_ERROR("Script function %s: out of memory", aName);
        return false;
    }

    std::memset(static_cast<void*>(memory), 0, sizeof(RED4ext::CGlobalFunction));
    const auto name = RED4ext::CNamePool::Add(aName);
    auto func = GameCompat::ConstructGlobal(memory, name.hash, name.hash, reinterpret_cast<void*>(aHandler));
    if (!func)
    {
        WA_LOG_ERROR("Script function %s: not supported on this game version", aName);
        return false;
    }

    func->flags = {.isNative = true, .isStatic = true};
    for (const auto& param : aParams)
        func->AddParam(param.type, param.name);
    if (aReturnType)
        func->SetReturnType(aReturnType);
    aRtti->RegisterFunction(func);
    return true;
}
}

void Register()
{
    auto rtti = RED4ext::CRTTISystem::Get();
    const bool added[] = {
        Add(rtti, "WootingAnalog_SetContext", &SetContext, {{"Int32", "context"}}),
        Add(rtti, "WootingAnalog_SetOption", &SetOption, {{"String", "name"}, {"Float", "value"}}),
        Add(rtti, "WootingAnalog_GetStatus", &GetStatus, {}, "String"),
        Add(rtti, "WootingAnalog_GetDeviceName", &GetDeviceName, {}, "String"),
        Add(rtti, "WootingAnalog_GetVersion", &GetVersion, {}, "String"),
        Add(rtti, "WootingAnalog_IsActive", &IsActive, {}, "Bool"),
        Add(rtti, "WootingAnalog_TakeAnnouncement", &TakeAnnouncement, {}, "String"),
        Add(rtti, "WootingAnalog_Log", &Log, {{"String", "message"}}),
        Add(rtti, "WootingAnalog_IsDebug", &IsDebug, {}, "Bool"),
        Add(rtti, "WootingAnalog_TakeSnapshotRequest", &TakeSnapshotRequest, {}, "Bool"),
        Add(rtti, "WootingAnalog_GetValue", &GetValue, {{"Int32", "index"}}, "Float"),
    };

    int count = 0;
    for (const bool ok : added)
        count += ok ? 1 : 0;
    WA_LOG_INFO("Script functions: %d/%d registered (%s path)", count, static_cast<int>(std::size(added)),
                GameCompat::ModeName(GameCompat::GetMode()));
}
}
