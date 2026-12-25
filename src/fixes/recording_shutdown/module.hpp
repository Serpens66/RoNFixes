#pragma once
#include "core/module.hpp"
#include <cstdint>

namespace rf::recording_shutdown {
ModuleCheck check(const BuildIdentity&);
std::vector<HookRequest> hooks(const BuildIdentity&);
std::vector<HookRequest> hooks_at(std::uintptr_t base);
}
