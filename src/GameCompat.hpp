#pragma once

#include <cstdint>
#include <string>

namespace RED4ext
{
struct CGlobalFunction;
}

namespace WA::GameCompat
{
enum class Mode
{
    Unsupported,
    Legacy,
    Current,
};

using ResolveFn = uintptr_t (*)(uint32_t aHash);

struct Report
{
    Mode mode = Mode::Unsupported;
    std::string missing;
};

void SetResolver(ResolveFn aResolve);
uintptr_t Resolve(uint32_t aHash);
Report Check();
Mode GetMode();
const char* ModeName(Mode aMode);
RED4ext::CGlobalFunction* ConstructGlobal(void* aMemory, uint64_t aFullName, uint64_t aShortName, void* aHandler);
}
