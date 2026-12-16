#include "Core.hpp"
#include "GameCompat.hpp"
#include "Log.hpp"
#include "Natives.hpp"
#include "Version.hpp"

#include <RED4ext/RED4ext.hpp>

#include <cwctype>
#include <filesystem>
#include <string>

namespace
{
RED4ext::v1::PluginHandle s_handle = nullptr;
const RED4ext::v1::Sdk* s_sdk = nullptr;

void LogToRed4ext(WA::Log::Level aLevel, const char* aMessage)
{
    if (!s_sdk || !s_sdk->logger)
        return;
    switch (aLevel)
    {
    case WA::Log::Level::Debug:
        s_sdk->logger->Debug(s_handle, aMessage);
        break;
    case WA::Log::Level::Info:
        s_sdk->logger->Info(s_handle, aMessage);
        break;
    case WA::Log::Level::Warn:
        s_sdk->logger->Warn(s_handle, aMessage);
        break;
    case WA::Log::Level::Error:
        s_sdk->logger->Error(s_handle, aMessage);
        break;
    }
}

uintptr_t ResolveAddress(uint32_t aHash)
{
    static const auto resolve = []() -> WA::GameCompat::ResolveFn {
        const auto module = GetModuleHandleW(L"RED4ext.dll");
        if (!module)
            return nullptr;
        return reinterpret_cast<WA::GameCompat::ResolveFn>(GetProcAddress(module, "RED4ext_ResolveAddress"));
    }();
    return resolve ? resolve(aHash) : 0;
}

std::filesystem::path ModuleDirectory(HMODULE aModule)
{
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(aModule, path, MAX_PATH);
    return std::filesystem::path(path).parent_path();
}

std::string GameVersion()
{
    const auto* runtime = s_sdk ? s_sdk->runtime : nullptr;
    if (!runtime)
        return "unknown";
    return std::to_string(runtime->major) + "." + std::to_string(runtime->minor) + "." +
           std::to_string(runtime->patch);
}

std::filesystem::path FindOldScripts()
{
    const auto root = ModuleDirectory(nullptr).parent_path().parent_path() / L"r6" / L"scripts";
    std::error_code error;
    std::filesystem::recursive_directory_iterator it(root, std::filesystem::directory_options::skip_permission_denied,
                                                     error);
    for (const std::filesystem::recursive_directory_iterator end; !error && it != end; it.increment(error))
    {
        std::wstring name = it->path().filename().wstring();
        for (auto& c : name)
            c = static_cast<wchar_t>(std::towlower(c));
        if (name.starts_with(L"wootinganalog.") && name.ends_with(L".reds") && it->is_regular_file(error))
            return it->path();
    }
    return {};
}

void AddScripts(const std::filesystem::path& aOldScripts)
{
    if (!aOldScripts.empty())
    {
        WA_LOG_WARN("Using old scripts from %s. Delete them, this version brings its own.",
                    aOldScripts.parent_path().string().c_str());
        return;
    }

    std::error_code error;
    const auto scripts = ModuleDirectory(s_handle) / L"scripts";
    if (!std::filesystem::exists(scripts, error))
    {
        WA_LOG_ERROR("Scripts folder missing: %s", scripts.string().c_str());
        return;
    }
    if (!s_sdk->scripts || !s_sdk->scripts->Add(s_handle, scripts.c_str()))
    {
        WA_LOG_ERROR("RED4ext did not accept the scripts folder %s", scripts.string().c_str());
        return;
    }
    WA_LOG_INFO("Scripts: %s", scripts.string().c_str());
}

bool OnRunningUpdate(RED4ext::CGameApplication*)
{
    WA::Core::OnRunningUpdate();
    return false;
}

void PostRegisterTypes()
{
    WA::Natives::Register();
}
}

RED4EXT_C_EXPORT bool RED4EXT_CALL Main(RED4ext::v1::PluginHandle aHandle, RED4ext::v1::EMainReason aReason,
                                        const RED4ext::v1::Sdk* aSdk)
{
    switch (aReason)
    {
    case RED4ext::v1::EMainReason::Load:
    {
        s_handle = aHandle;
        s_sdk = aSdk;
        WA::Log::SetSink(&LogToRed4ext);

        WA::GameCompat::SetResolver(&ResolveAddress);
        const auto report = WA::GameCompat::Check();
        const auto oldScripts = FindOldScripts();
        if (report.mode == WA::GameCompat::Mode::Unsupported)
        {
            WA_LOG_ERROR("%s %s is off: game %s is not supported yet (missing %s). The game runs without it.",
                         WA_MOD_NAME, WA_VERSION_STRING, GameVersion().c_str(), report.missing.c_str());
            if (!oldScripts.empty())
                WA_LOG_ERROR("Delete %s or RED4ext will close the game over its missing script functions.",
                             oldScripts.parent_path().string().c_str());
            break;
        }
        WA_LOG_INFO("Game %s, %s engine layout", GameVersion().c_str(), WA::GameCompat::ModeName(report.mode));

        AddScripts(oldScripts);
        RED4ext::CRTTISystem::Get()->AddPostRegisterCallback(&PostRegisterTypes);

        RED4ext::v1::GameState running{};
        running.OnUpdate = &OnRunningUpdate;
        aSdk->gameStates->Add(aHandle, RED4ext::EGameStateType::Running, &running);

        WA::Core::InitInfo info;
        info.pluginModule = aHandle;
        info.attach = [](void* aTarget, void* aDetour, void** aOriginal) {
            return s_sdk->hooking->Attach(s_handle, aTarget, aDetour, aOriginal);
        };
        WA::Core::Initialize(info);
        break;
    }
    case RED4ext::v1::EMainReason::Unload:
    {
        WA::Core::Shutdown();
        WA::Log::SetSink(nullptr);
        break;
    }
    }
    return true;
}

RED4EXT_C_EXPORT void RED4EXT_CALL Query(RED4ext::v1::PluginInfo* aInfo)
{
    aInfo->name = L"Wooting Analog";
    aInfo->author = L"cp77wooting";
    aInfo->version = RED4EXT_V1_SEMVER(WA_VERSION_MAJOR, WA_VERSION_MINOR, WA_VERSION_PATCH);
    aInfo->runtime = RED4EXT_V1_RUNTIME_VERSION_INDEPENDENT;
    aInfo->sdk = RED4EXT_V1_SDK_VERSION_CURRENT;
}

RED4EXT_C_EXPORT uint32_t RED4EXT_CALL Supports()
{
    return RED4EXT_API_VERSION_1;
}
